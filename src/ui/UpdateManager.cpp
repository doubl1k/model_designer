#include "UpdateManager.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#ifndef VE_UPDATE_REPO
#define VE_UPDATE_REPO "doubl1k/model_designer"
#endif
#ifndef VE_UPDATE_SIGNER_THUMBPRINT
#define VE_UPDATE_SIGNER_THUMBPRINT ""
#endif

namespace {
constexpr qint64 kMaxInstallerBytes = 500LL * 1024 * 1024;
constexpr qint64 kMaxSumsBytes = 1024 * 1024;
constexpr qint64 kMaxFeedBytes = 2LL * 1024 * 1024;
constexpr int kTimeoutMs = 20000;
}

UpdateManager* UpdateManager::instance() {
    static UpdateManager* manager = new UpdateManager(QCoreApplication::instance());
    return manager;
}

UpdateManager* UpdateManager::create(QQmlEngine*, QJSEngine*) {
    UpdateManager* manager = instance();
    QJSEngine::setObjectOwnership(manager, QJSEngine::CppOwnership);
    return manager;
}

UpdateManager::UpdateManager(QObject* parent) : QObject(parent), net_(new QNetworkAccessManager(this)) {
    const QString repo = QStringLiteral(VE_UPDATE_REPO);
    feedUrl_ = QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(repo);
    assetPrefix_ = QStringLiteral("https://github.com/%1/releases/download/").arg(repo);
#ifndef NDEBUG
    if (qEnvironmentVariableIsSet("VE_UPDATE_FEED")) feedUrl_ = qEnvironmentVariable("VE_UPDATE_FEED");
    if (qEnvironmentVariableIsSet("VE_UPDATE_ASSET_PREFIX"))
        assetPrefix_ = qEnvironmentVariable("VE_UPDATE_ASSET_PREFIX");
#endif
}

UpdateManager::~UpdateManager() { abortReply(); }

QString UpdateManager::currentVersion() const { return QCoreApplication::applicationVersion(); }

QString UpdateManager::stateName() const {
    switch (state_) {
        case State::Idle: return QStringLiteral("idle");
        case State::Checking: return QStringLiteral("checking");
        case State::UpToDate: return QStringLiteral("upToDate");
        case State::Available: return QStringLiteral("available");
        case State::Downloading: return QStringLiteral("downloading");
        case State::Verifying: return QStringLiteral("verifying");
        case State::Ready: return QStringLiteral("ready");
        case State::Failed: return QStringLiteral("failed");
    }
    return QStringLiteral("idle");
}

QVersionNumber UpdateManager::parseVersion(const QString& text) {
    QString s = text.trimmed();
    if (s.startsWith(QLatin1Char('v')) || s.startsWith(QLatin1Char('V'))) s.remove(0, 1);
    qsizetype suffix = 0;
    const QVersionNumber v = QVersionNumber::fromString(s, &suffix);
    if (v.isNull() || suffix != s.size()) return QVersionNumber();
    return v;
}

bool UpdateManager::isNewer(const QVersionNumber& candidate, const QVersionNumber& current) {
    if (candidate.isNull() || current.isNull()) return false;
    return QVersionNumber::compare(candidate, current) > 0;
}

bool UpdateManager::parseRelease(const QByteArray& json, const QString& assetPrefix, ReleaseInfo& out,
                                 QString& errorCode) {
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        errorCode = QStringLiteral("bad_response");
        return false;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("draft")).toBool() || root.value(QStringLiteral("prerelease")).toBool()) {
        errorCode = QStringLiteral("no_release");
        return false;
    }
    ReleaseInfo info;
    info.tag = root.value(QStringLiteral("tag_name")).toString();
    info.version = parseVersion(info.tag);
    if (info.version.isNull()) {
        errorCode = QStringLiteral("bad_version");
        return false;
    }
    info.notes = root.value(QStringLiteral("body")).toString().left(4000);
    const QJsonArray assets = root.value(QStringLiteral("assets")).toArray();
    for (const QJsonValue& v : assets) {
        const QJsonObject a = v.toObject();
        const QString name = a.value(QStringLiteral("name")).toString();
        const QUrl url(a.value(QStringLiteral("browser_download_url")).toString());
        const bool isInstaller = name.startsWith(QStringLiteral("3DConstructor-Setup-")) &&
                                 name.endsWith(QStringLiteral(".exe"));
        const bool isSums = name == QStringLiteral("SHA256SUMS.txt");
        if (!isInstaller && !isSums) continue;
        if (!url.toString().startsWith(assetPrefix)) {
            errorCode = QStringLiteral("untrusted_url");
            return false;
        }
        if (isInstaller) { info.installerName = name; info.installerUrl = url; }
        if (isSums) info.sumsUrl = url;
    }
    if (info.installerUrl.isEmpty() || info.sumsUrl.isEmpty()) {
        errorCode = QStringLiteral("no_asset");
        return false;
    }
    out = info;
    return true;
}

QString UpdateManager::expectedHash(const QByteArray& sums, const QString& fileName) {
    const QList<QByteArray> lines = sums.split('\n');
    for (const QByteArray& raw : lines) {
        const QString line = QString::fromUtf8(raw).trimmed();
        const qsizetype sp = line.indexOf(QLatin1Char(' '));
        if (sp != 64) continue;
        QString name = line.mid(sp).trimmed();
        if (name.startsWith(QLatin1Char('*'))) name.remove(0, 1);
        if (name != fileName) continue;
        const QString hash = line.left(64).toLower();
        static const QString hex = QStringLiteral("0123456789abcdef");
        for (const QChar c : hash)
            if (!hex.contains(c)) return QString();
        return hash;
    }
    return QString();
}

bool UpdateManager::fileHashMatches(const QString& path, const QString& expectedHex) {
    if (expectedHex.size() != 64) return false;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return false;
    return QString::fromLatin1(h.result().toHex()).compare(expectedHex, Qt::CaseInsensitive) == 0;
}

bool UpdateManager::signerAccepted(const QString& status, const QString& thumbprint, const QString& pinnedList) {
    const QString st = status.trimmed();
    if (st != QLatin1String("Valid") && st != QLatin1String("UnknownError") && st != QLatin1String("NotTrusted"))
        return false;
    const QString tp = thumbprint.trimmed().remove(QLatin1Char(' ')).toUpper();
    if (tp.size() < 40) return false;
    const QStringList pins = pinnedList.toUpper().split(QRegularExpression(QStringLiteral("[,;\\s]+")), Qt::SkipEmptyParts);
    return pins.contains(tp);
}

void UpdateManager::setState(State s) {
    if (state_ == s) return;
    state_ = s;
    emit stateChanged();
}

void UpdateManager::fail(const QString& code, const QString& detail) {
    qWarning("update: %s %s", qPrintable(code), qPrintable(detail));
    abortReply();
    errorCode_ = code;
    errorDetail_ = detail;
    if (silent_ && (state_ == State::Checking)) {
        state_ = State::Idle;
        emit stateChanged();
        return;
    }
    setState(State::Failed);
}

void UpdateManager::abortReply() {
    if (reply_) {
        reply_->disconnect(this);
        reply_->abort();
        reply_->deleteLater();
        reply_.clear();
    }
    if (file_) {
        file_->close();
        file_.reset();
    }
}

QNetworkReply* UpdateManager::get(const QUrl& url, bool binary) {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("3DConstructor/%1").arg(QCoreApplication::applicationVersion()));
    req.setRawHeader("Accept", binary ? "application/octet-stream" : "application/vnd.github+json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(kTimeoutMs);
    QNetworkReply* r = net_->get(req);
    reply_ = r;
    return r;
}

void UpdateManager::checkForUpdates(bool silent) {
    if (state_ == State::Checking || state_ == State::Downloading || state_ == State::Verifying) return;
    silent_ = silent;
    errorCode_.clear();
    errorDetail_.clear();
    info_ = ReleaseInfo();
    progress_ = 0;
    emit infoChanged();
    emit progressChanged();
    setState(State::Checking);
    QNetworkReply* r = get(QUrl(feedUrl_), false);
    connect(r, &QNetworkReply::finished, this, &UpdateManager::onCheckFinished);
}

void UpdateManager::onCheckFinished() {
    QNetworkReply* r = reply_;
    if (!r) return;
    const QByteArray body = r->read(kMaxFeedBytes + 1);
    const QNetworkReply::NetworkError err = r->error();
    const QString text = r->errorString();
    r->deleteLater();
    reply_.clear();
    if (err != QNetworkReply::NoError) {
        if (err == QNetworkReply::ContentNotFoundError) {
            setState(State::UpToDate);
            return;
        }
        fail(QStringLiteral("network"), text);
        return;
    }
    if (body.size() > kMaxFeedBytes) { fail(QStringLiteral("bad_response")); return; }
    ReleaseInfo info;
    QString code;
    if (!parseRelease(body, assetPrefix_, info, code)) {
        if (code == QLatin1String("no_release")) { setState(State::UpToDate); return; }
        fail(code);
        return;
    }
    const QVersionNumber current = parseVersion(currentVersion());
    if (!isNewer(info.version, current)) {
        info_ = info;
        emit infoChanged();
        setState(State::UpToDate);
        return;
    }
    info_ = info;
    emit infoChanged();
    setState(State::Available);
    emit updateAvailable();
}

QString UpdateManager::downloadDir() const {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
        .filePath(QStringLiteral("3DConstructor-update"));
}

void UpdateManager::downloadUpdate() {
    if (state_ != State::Available) return;
    progress_ = 0;
    emit progressChanged();
    setState(State::Downloading);
    QDir dir(downloadDir());
    dir.removeRecursively();
    if (!QDir().mkpath(downloadDir())) { fail(QStringLiteral("disk"), downloadDir()); return; }
    fetchChecksums();
}

void UpdateManager::fetchChecksums() {
    QNetworkReply* r = get(info_.sumsUrl, true);
    connect(r, &QNetworkReply::finished, this, &UpdateManager::onChecksumsFinished);
}

void UpdateManager::onChecksumsFinished() {
    QNetworkReply* r = reply_;
    if (!r) return;
    const QByteArray body = r->read(kMaxSumsBytes + 1);
    const QNetworkReply::NetworkError err = r->error();
    const QString text = r->errorString();
    r->deleteLater();
    reply_.clear();
    if (err != QNetworkReply::NoError) { fail(QStringLiteral("network"), text); return; }
    if (body.size() > kMaxSumsBytes) { fail(QStringLiteral("bad_response")); return; }
    expectedHash_ = expectedHash(body, info_.installerName);
    if (expectedHash_.isEmpty()) { fail(QStringLiteral("no_checksum")); return; }
    fetchInstaller();
}

void UpdateManager::fetchInstaller() {
    installerPath_ = QDir(downloadDir()).filePath(info_.installerName);
    file_ = std::make_unique<QFile>(installerPath_ + QStringLiteral(".part"));
    if (!file_->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString detail = file_->errorString();
        file_.reset();
        fail(QStringLiteral("disk"), detail);
        return;
    }
    tooLarge_ = false;
    diskError_ = false;
    QNetworkReply* r = get(info_.installerUrl, true);
    connect(r, &QNetworkReply::readyRead, this, [this, r] {
        if (!file_ || tooLarge_ || diskError_) return;
        const QByteArray chunk = r->readAll();
        if (file_->size() + chunk.size() > kMaxInstallerBytes) { tooLarge_ = true; r->abort(); return; }
        if (file_->write(chunk) != chunk.size()) { diskError_ = true; r->abort(); }
    });
    connect(r, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total <= 0) return;
        progress_ = double(received) / double(total);
        emit progressChanged();
    });
    connect(r, &QNetworkReply::finished, this, &UpdateManager::onInstallerFinished);
}

void UpdateManager::onInstallerFinished() {
    QNetworkReply* r = reply_;
    if (!r) return;
    const QNetworkReply::NetworkError err = r->error();
    const QString text = r->errorString();
    r->deleteLater();
    reply_.clear();
    if (file_) { file_->close(); }
    if (tooLarge_) { fail(QStringLiteral("too_large")); return; }
    if (diskError_) { fail(QStringLiteral("disk")); return; }
    if (err != QNetworkReply::NoError) { fail(QStringLiteral("network"), text); return; }

    setState(State::Verifying);
    const QString partPath = file_ ? file_->fileName() : QString();
    file_.reset();
    QFile::remove(installerPath_);
    if (!QFile::rename(partPath, installerPath_)) { fail(QStringLiteral("disk"), partPath); return; }

    if (!fileHashMatches(installerPath_, expectedHash_)) {
        QFile::remove(installerPath_);
        fail(QStringLiteral("hash_mismatch"));
        return;
    }
    verifySignature();
}

void UpdateManager::verifySignature() {
    const QString pinned = QStringLiteral(VE_UPDATE_SIGNER_THUMBPRINT);
#ifdef Q_OS_WIN
    if (!pinned.trimmed().isEmpty()) {
        auto* proc = new QProcess(this);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("VE_UPDATE_FILE"), installerPath_);
        proc->setProcessEnvironment(env);
        connect(proc, &QProcess::finished, this, [this, proc, pinned](int code, QProcess::ExitStatus st) {
            const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
            proc->deleteLater();
            const QStringList parts = out.split(QLatin1Char('|'));
            if (st != QProcess::NormalExit || code != 0 || parts.size() != 2 ||
                !signerAccepted(parts[0], parts[1], pinned)) {
                QFile::remove(installerPath_);
                fail(QStringLiteral("bad_signature"), out);
                return;
            }
            progress_ = 1;
            emit progressChanged();
            setState(State::Ready);
        });
        connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
            proc->deleteLater();
            QFile::remove(installerPath_);
            fail(QStringLiteral("bad_signature"), QStringLiteral("powershell"));
        });
        proc->start(QStringLiteral("powershell.exe"),
                    {QStringLiteral("-NoProfile"), QStringLiteral("-NonInteractive"),
                     QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"), QStringLiteral("-Command"),
                     QStringLiteral("$s = Get-AuthenticodeSignature -LiteralPath $env:VE_UPDATE_FILE; "
                                    "$t = ''; if ($s.SignerCertificate) { $t = $s.SignerCertificate.Thumbprint }; "
                                    "Write-Output ([string]$s.Status + '|' + $t)")});
        return;
    }
#endif
    if (pinned.trimmed().isEmpty())
        qWarning("update: signer thumbprint is not pinned, only SHA-256 was checked");
    progress_ = 1;
    emit progressChanged();
    setState(State::Ready);
}

bool UpdateManager::launchInstaller() {
    if (state_ != State::Ready) return false;
#ifdef Q_OS_WIN
    const QStringList args = {QStringLiteral("/SILENT"), QStringLiteral("/SUPPRESSMSGBOXES"),
                              QStringLiteral("/NORESTART"), QStringLiteral("/SP-"),
                              QStringLiteral("/CLOSEAPPLICATIONS")};
    if (!QProcess::startDetached(installerPath_, args)) {
        fail(QStringLiteral("install_start"), installerPath_);
        return false;
    }
    QCoreApplication::quit();
    return true;
#else
    fail(QStringLiteral("unsupported"));
    return false;
#endif
}

void UpdateManager::cancel() {
    if (state_ != State::Checking && state_ != State::Downloading) return;
    abortReply();
    QDir(downloadDir()).removeRecursively();
    setState(info_.version.isNull() ? State::Idle : State::Available);
}

void UpdateManager::dismiss() {
    if (state_ == State::Checking || state_ == State::Downloading || state_ == State::Verifying) return;
    setState(State::Idle);
}
