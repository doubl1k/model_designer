#include "ConfigManager.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <set>

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QQmlEngine>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>

#include "Translations.h"

namespace {

std::atomic<int> g_logRank{1};
bool g_handlerInstalled = false;

int levelRank(const std::string& level) {
    if (level == "debug") return 0;
    if (level == "info") return 1;
    if (level == "warning") return 2;
    return 3;
}

void logHandler(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    int rank = 3;
    switch (type) {
        case QtDebugMsg: rank = 0; break;
        case QtInfoMsg: rank = 1; break;
        case QtWarningMsg: rank = 2; break;
        default: rank = 3; break;
    }
    if (type != QtFatalMsg && rank < g_logRank.load()) return;
    const QByteArray line = qFormatLogMessage(type, context, message).toLocal8Bit();
    std::fprintf(stderr, "%s\n", line.constData());
    std::fflush(stderr);
    if (type == QtFatalMsg) std::abort();
}

std::string toStd(const QString& s) {
    const QByteArray b = s.toUtf8();
    return std::string(b.constData(), static_cast<std::size_t>(b.size()));
}
QString fromStd(const std::string& s) { return QString::fromUtf8(s.data(), static_cast<qsizetype>(s.size())); }

bool toParamValue(const config::ParamDesc& d, const QVariant& v, config::ParamValue& out) {
    switch (d.kind) {
        case config::ParamKind::Number:
        case config::ParamKind::Integer: {
            bool ok = false;
            const double x = v.toDouble(&ok);
            if (!ok) return false;
            out = x;
            return true;
        }
        case config::ParamKind::Enum:
        case config::ParamKind::Text:
        case config::ParamKind::Language:
            if (!v.canConvert<QString>()) return false;
            out = toStd(v.toString());
            return true;
        case config::ParamKind::List: {
            std::vector<std::string> items;
            for (const QString& s : v.toStringList()) items.push_back(toStd(s));
            out = std::move(items);
            return true;
        }
    }
    return false;
}

config::Issue makeIssue(config::Issue::Severity sev, config::Source src, const QString& where, Message m) {
    config::Issue i;
    i.severity = sev;
    i.source = src;
    i.where = toStd(where);
    i.message = std::move(m);
    return i;
}

QString describe(const config::Issue& i) {
    const QString where = i.where.empty() ? QString::fromLatin1(config::sourceName(i.source)) : fromStd(i.where);
    Message m("config.issue");
    m.arg(toStd(where)).arg(i.message);
    return translations::format(m);
}

QString describeAll(const std::vector<config::Issue>& issues, bool errorsOnly) {
    QStringList lines;
    for (const config::Issue& i : issues) {
        if (errorsOnly && i.severity != config::Issue::Severity::Error) continue;
        lines << describe(i);
    }
    return lines.join(QLatin1Char('\n'));
}

}

ConfigManager::ConfigManager(QObject* parent) : QObject(parent) {
    saveTimer_.setSingleShot(true);
    watchTimer_.setSingleShot(true);
    connect(&saveTimer_, &QTimer::timeout, this, [this] { saveNow(); });
    connect(&watchTimer_, &QTimer::timeout, this, &ConfigManager::onWatchTimeout);
    connect(&watcher_, &QFileSystemWatcher::fileChanged, this, [this] { watchTimer_.start(); });
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, [this] { watchTimer_.start(); });
}

ConfigManager::~ConfigManager() { flush(); }

ConfigManager* ConfigManager::instance() {
    static ConfigManager* manager = new ConfigManager(QCoreApplication::instance());
    return manager;
}

ConfigManager* ConfigManager::create(QQmlEngine*, QJSEngine*) {
    ConfigManager* manager = instance();
    QJSEngine::setObjectOwnership(manager, QJSEngine::CppOwnership);
    return manager;
}

QString ConfigManager::language() const { return fromStd(snapshot()->language); }
double ConfigManager::fovYDeg() const { return snapshot()->camera.fovYDeg; }
double ConfigManager::orbitDegPerPixel() const { return snapshot()->camera.orbitDegPerPixel; }
double ConfigManager::gridStep() const { return snapshot()->grid.step; }
bool ConfigManager::autoCheckUpdates() const { return snapshot()->updates.autoCheck == "on"; }
QString ConfigManager::logLevel() const { return fromStd(snapshot()->logging.level); }
QString ConfigManager::lastOpenDir() const { return fromStd(snapshot()->paths.lastOpenDir); }

QStringList ConfigManager::recentFiles() const {
    QStringList list;
    for (const std::string& s : snapshot()->recentFiles) list << fromStd(s);
    return list;
}

QUrl ConfigManager::lastOpenDirUrl() const {
    const QString dir = lastOpenDir();
    return QDir(dir).exists() ? QUrl::fromLocalFile(dir) : QUrl();
}

QString ConfigManager::sourceOf(const QString& key) const {
    const auto it = store_.live().origins.find(toStd(key));
    if (it == store_.live().origins.end()) return QString();
    QString text = QString::fromLatin1(config::sourceName(it->second.source));
    if (it->second.source != config::Source::Default && !it->second.where.empty())
        text += QStringLiteral(": ") + fromStd(it->second.where);
    return text;
}

QString ConfigManager::takeStartupMessages() {
    const QString text = startupMessages_.join(QLatin1Char('\n'));
    startupMessages_.clear();
    return text;
}

void ConfigManager::report(const config::Issue& issue) {
    const QString text = describe(issue);
    qWarning().noquote() << "config:" << text;
    if (started_) emit noticeOccurred(text);
    else startupMessages_ << text;
}

void ConfigManager::note(const QString& text) {
    if (started_) emit noticeOccurred(text);
    else startupMessages_ << text;
}

config::Layer ConfigManager::loadFixedLayer(config::Source src, const QString& fileName, QString& description,
                                            QString& state) {
    description = fileName;
    state = QStringLiteral("absent");
    const QString dir = configDirForLayers_;
    const QStringList candidates{QDir(dir).filePath(fileName), QStringLiteral(":/config/") + fileName};
    for (const QString& path : candidates) {
        if (!QFileInfo::exists(path)) continue;
        description = path;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            state = QStringLiteral("unreadable");
            report(makeIssue(config::Issue::Severity::Warning, src, path,
                             Message("config.fileUnreadable").arg(toStd(path)).arg(toStd(file.errorString()))));
            continue;
        }
        const QByteArray bytes = file.readAll();
        try {
            config::Layer layer = config::parseLayer(json::parse(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()))), src, toStd(path));
            state = QStringLiteral("loaded");
            return layer;
        } catch (const LocalizedError& e) {

            state = QStringLiteral("damaged, ignored");
            report(makeIssue(config::Issue::Severity::Error, src, path, e.message()));
            return config::Layer();
        }
    }
    return config::Layer();
}

ConfigManager::ReadState ConfigManager::readUserFile(QByteArray& bytes, QString& error) const {
    if (userPath_.isEmpty() || !QFileInfo::exists(userPath_)) return ReadState::Missing;
    QFile file(userPath_);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return ReadState::Unreadable;
    }
    bytes = file.readAll();
    return ReadState::Ok;
}

bool ConfigManager::parseCommandLine(const Options& options, std::vector<config::TextEntry>& cli, QString& cliProfile,
                                     QString& cliConfig, bool& printConfig) {
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("3D Constructor"));

    const QCommandLineOption configOpt(QStringLiteral("config"), QStringLiteral("Path of the user configuration file."), QStringLiteral("path"));
    const QCommandLineOption profileOpt(QStringLiteral("profile"), QStringLiteral("Profile: development, testing or production."), QStringLiteral("name"));
    const QCommandLineOption printOpt(QStringLiteral("print-config"), QStringLiteral("Print the effective configuration with the source of every value and exit."));
    const QCommandLineOption helpOpt(QStringList{QStringLiteral("h"), QStringLiteral("help")}, QStringLiteral("Show this help."));
    parser.addOption(configOpt);
    parser.addOption(profileOpt);
    parser.addOption(printOpt);
    parser.addOption(helpOpt);

    std::set<QString> valueOptions{QStringLiteral("config"), QStringLiteral("profile")};
    std::set<QString> flagOptions{QStringLiteral("print-config"), QStringLiteral("help")};
    for (const config::ParamDesc& d : config::params()) {
        if (!d.cliOption) continue;
        const QString name = QString::fromLatin1(d.cliOption);
        parser.addOption(QCommandLineOption(name, QStringLiteral("Overrides %1.").arg(QString::fromLatin1(d.key)), QStringLiteral("value")));
        valueOptions.insert(name);
    }

    QStringList filtered;
    const QStringList& args = options.arguments;
    if (!args.isEmpty()) filtered << args.first();
    for (qsizetype i = 1; i < args.size(); ++i) {
        const QString& a = args.at(i);
        if (a == QLatin1String("-h")) {
            filtered << a;
            continue;
        }
        if (!a.startsWith(QLatin1String("--"))) continue;
        const QString name = a.mid(2).section(QLatin1Char('='), 0, 0);
        if (flagOptions.count(name)) {
            filtered << a;
        } else if (valueOptions.count(name)) {
            filtered << a;
            if (!a.contains(QLatin1Char('=')) && i + 1 < args.size()) filtered << args.at(++i);
        }
    }

    if (!parser.parse(filtered)) {
        const QString text = translations::format(Message("config.cliError").arg(toStd(parser.errorText())));
        QTextStream(stderr) << text << Qt::endl;
        startupMessages_ << text;
        exitCode_ = 2;
        return false;
    }
    if (parser.isSet(helpOpt)) {
        QTextStream(stdout) << parser.helpText() << Qt::endl;
        exitCode_ = 0;
        return false;
    }
    printConfig = parser.isSet(printOpt);
    cliProfile = parser.value(profileOpt);
    cliConfig = parser.value(configOpt);
    for (const config::ParamDesc& d : config::params()) {
        if (!d.cliOption) continue;
        const QString name = QString::fromLatin1(d.cliOption);
        if (parser.isSet(name)) cli.push_back({d.key, toStd(parser.value(name)), "--" + std::string(d.cliOption)});
    }
    return true;
}

bool ConfigManager::initialize(const QStringList& arguments) {
    Options options;
    options.arguments = arguments;
    return initialize(options);
}

bool ConfigManager::initialize(const Options& options) {
    started_ = false;
    watchEnabled_ = options.watch;
    saveTimer_.setInterval(options.saveDelayMs);
    watchTimer_.setInterval(options.reloadDelayMs);

    std::vector<config::TextEntry> cliEntries;
    QString cliProfile, cliConfig;
    bool printConfig = false;
    if (!parseCommandLine(options, cliEntries, cliProfile, cliConfig, printConfig)) return false;

    const config::ProfileChoice choice = config::chooseProfile(
        cliProfile.isEmpty() ? std::nullopt : std::optional<std::string>(toStd(cliProfile)));
    profile_ = fromStd(choice.name);
    if (choice.issue) report(*choice.issue);

    std::vector<config::SourceInfo> sources{{config::Source::Default, "built into the program", "always"}};

    configDirForLayers_ = options.configDir.isEmpty() ? QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("config")) : options.configDir;
    QString description, state;
    store_.setLayer(config::Source::App, loadFixedLayer(config::Source::App, QStringLiteral("default.json"), description, state));
    sources.push_back({config::Source::App, toStd(description), toStd(state)});
    store_.setLayer(config::Source::Profile, loadFixedLayer(config::Source::Profile, QStringLiteral("profile.%1.json").arg(profile_), description, state));
    sources.push_back({config::Source::Profile, toStd(description), toStd(state)});

    if (!cliConfig.isEmpty()) userPath_ = cliConfig;
    else if (!options.userFile.isEmpty()) userPath_ = options.userFile;
    else {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        if (!dir.isEmpty()) userPath_ = QDir(dir).filePath(QStringLiteral("config.json"));
    }
    userPath_ = userPath_.isEmpty() ? userPath_ : QDir::cleanPath(QFileInfo(userPath_).absoluteFilePath());
    store_.setUserWhere(toStd(userPath_));

    QString userState = QStringLiteral("absent");
    bool migratedFile = false;
    if (userPath_.isEmpty()) {
        persistence_ = false;
        userState = QStringLiteral("no location");
        report(makeIssue(config::Issue::Severity::Warning, config::Source::User, QString(), Message("config.dirUnavailable")));
        store_.loadUserStartup(std::string(), true);
    } else {
        QByteArray bytes;
        QString readError;
        const ReadState rs = readUserFile(bytes, readError);
        if (rs == ReadState::Unreadable) {

            persistence_ = false;
            userState = QStringLiteral("unreadable");
            report(makeIssue(config::Issue::Severity::Warning, config::Source::User, userPath_,
                             Message("config.fileUnreadable").arg(toStd(userPath_)).arg(toStd(readError))));
            store_.loadUserStartup(std::string(), true);
        } else {
            const config::StartupInfo info = store_.loadUserStartup(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())), rs == ReadState::Missing);
            userState = rs == ReadState::Missing ? QStringLiteral("absent") : QStringLiteral("loaded");
            if (info.damaged) {
                userState = QStringLiteral("DAMAGED, moved aside");
                quarantineUserFile(info.issues.empty() ? QString() : describe(info.issues.front()));
            }
            migratedFile = info.migrated;
        }
    }
    sources.push_back({config::Source::User, toStd(userPath_), toStd(userState)});

    config::Layer cliLayer = config::parseTextLayer(cliEntries, config::Source::Cli);
    sources.push_back({config::Source::Cli, "command-line options", cliLayer.values.empty() ? "nothing set" : "in use"});
    store_.setLayer(config::Source::Cli, std::move(cliLayer));

    for (const config::Issue& i : store_.commitInitial()) report(i);
    msaaSamples_ = snapshot()->graphics.msaaSamples;

    if (options.installLogging && !g_handlerInstalled) {
        qSetMessagePattern(QStringLiteral("[%{type}] %{if-category}%{category}: %{endif}%{message}"));
        qInstallMessageHandler(logHandler);
        g_handlerInstalled = true;
    }
    appliedLogLevel_ = fromStd(snapshot()->logging.level);
    if (options.installLogging) g_logRank.store(levelRank(snapshot()->logging.level));

    if (printConfig) {
        report_ = fromStd(config::formatReport(store_.live(), toStd(profile_), sources));
        QTextStream(stdout) << report_ << Qt::flush;
        exitCode_ = 0;
        return false;
    }

    if (options.migrateLegacy) migrateLegacyLanguage();
    if (migratedFile && persistence_) saveNow();

    if (watchEnabled_ && !userPath_.isEmpty()) rearmWatcher();
    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &ConfigManager::flush, Qt::UniqueConnection);

    qDebug("config: profile '%s', user file %s", qPrintable(profile_), qPrintable(userPath_));
    started_ = true;
    return true;
}

void ConfigManager::quarantineUserFile(const QString& reason) {
    const QString target = userPath_ + QStringLiteral(".corrupt-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QFile file(userPath_);
    if (file.rename(target)) {
        report(makeIssue(config::Issue::Severity::Error, config::Source::User, userPath_,
                         Message("config.fileCorrupt").arg(toStd(target)).arg(toStd(reason))));
    } else {
        persistence_ = false;
        report(makeIssue(config::Issue::Severity::Error, config::Source::User, userPath_,
                         Message("config.fileCorruptNotMoved").arg(toStd(userPath_)).arg(toStd(file.errorString()))));
    }
}

void ConfigManager::migrateLegacyLanguage() {

    QSettings legacy;
    if (!legacy.contains(QStringLiteral("language"))) return;
    const QString code = legacy.value(QStringLiteral("language")).toString();
    bool remove = store_.userValues().count("language") > 0;
    if (!remove) {
        const config::Change ch = store_.setUserValue("language", toStd(code));

        remove = !ch.applied || (persistence_ && saveNow());
    }
    if (remove) {
        legacy.remove(QStringLiteral("language"));
        legacy.sync();
    }
}

void ConfigManager::rearmWatcher() {

    const QFileInfo info(userPath_);
    QStringList want;
    if (info.exists()) want << info.absoluteFilePath();
    if (info.absoluteDir().exists()) want << info.absolutePath();
    const QStringList have = watcher_.files() + watcher_.directories();
    for (const QString& path : want)
        if (!have.contains(path)) watcher_.addPath(path);
}

void ConfigManager::onWatchTimeout() {
    rearmWatcher();
    if (saveTimer_.isActive()) {
        saveTimer_.stop();
        saveNow();
    }
    QByteArray bytes;
    QString error;
    const ReadState rs = readUserFile(bytes, error);
    if (rs == ReadState::Unreadable) {
        emit errorOccurred(translations::format(Message("config.reloadRejected").arg(toStd(
            translations::format(Message("config.fileUnreadable").arg(toStd(userPath_)).arg(toStd(error)))))));
        return;
    }
    if (rs == ReadState::Ok && bytes == lastWritten_) return;

    if (rs == ReadState::Ok && bytes.trimmed().isEmpty()) return;

    const config::Change change = store_.reloadUser(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())), rs == ReadState::Missing);
    handleChange(change, true);
}

void ConfigManager::handleChange(const config::Change& change, bool fromReload) {
    if (!change.applied) {
        const QString details = describeAll(change.issues, true);
        qWarning().noquote() << "config: change rejected:" << details;
        if (fromReload) emit errorOccurred(translations::format(Message("config.reloadRejected").arg(toStd(details))));
        else emit errorOccurred(details);
        emit configChanged();
        return;
    }
    for (const config::Issue& i : change.issues) report(i);
    QStringList notes;
    for (const std::string& key : change.restartKeys)
        notes << translations::format(Message("config.restartRequired").arg(key));
    if (!notes.isEmpty()) emit noticeOccurred(notes.join(QLatin1Char('\n')));

    applyEffects();
    qDebug("config: snapshot applied, %d value(s) changed", static_cast<int>(change.changedKeys.size()));
    emit configChanged();
}

void ConfigManager::applyEffects() {
    const QString level = fromStd(snapshot()->logging.level);
    if (level == appliedLogLevel_) return;
    const int newRank = levelRank(toStd(level));
    const int oldRank = g_logRank.load();

    if (newRank >= oldRank) qInfo("logging.level: %s -> %s", qPrintable(appliedLogLevel_), qPrintable(level));
    if (g_handlerInstalled) g_logRank.store(newRank);
    if (newRank < oldRank) qInfo("logging.level: %s -> %s", qPrintable(appliedLogLevel_), qPrintable(level));
    appliedLogLevel_ = level;
}

bool ConfigManager::setValue(const QString& key, const QVariant& value) {
    const config::ParamDesc* d = config::findParam(toStd(key));
    config::ParamValue pv;
    if (!d || !toParamValue(*d, value, pv)) {
        const Message m = d ? Message(d->kind == config::ParamKind::Integer ? "config.expectedInteger"
                                      : d->kind == config::ParamKind::Number ? "config.expectedNumber" : "config.expectedString").arg(toStd(key))
                            : Message("config.unknownKey").arg(toStd(key));
        emit errorOccurred(translations::format(m));
        emit configChanged();
        return false;
    }
    const config::Change change = store_.setUserValue(toStd(key), pv);
    handleChange(change, false);
    if (!change.applied) return false;
    if (change.overriddenBy) {
        const QString by = QString::fromLatin1(config::sourceName(change.overriddenBy->source)) +
                           (change.overriddenBy->where.empty() ? QString() : QStringLiteral(": ") + fromStd(change.overriddenBy->where));
        emit noticeOccurred(translations::format(Message("config.overridden").arg(toStd(key)).arg(toStd(by))));
    }
    scheduleSave();
    return true;
}

void ConfigManager::resetToDefaults() {
    handleChange(store_.resetUser(true), false);
    scheduleSave();
}

void ConfigManager::rememberFile(const QString& path) {
    const QFileInfo info(path);
    const QString abs = info.absoluteFilePath();
    QStringList list = recentFiles();
    list.removeAll(abs);
    list.prepend(abs);
    while (static_cast<std::size_t>(list.size()) > config::kMaxRecentFiles) list.removeLast();
    setValue(QStringLiteral("recentFiles"), list);
    setValue(QStringLiteral("paths.lastOpenDir"), info.absolutePath());
}

void ConfigManager::scheduleSave() {
    if (!persistence_ || userPath_.isEmpty()) return;
    saveTimer_.start();
}

void ConfigManager::flush() {
    if (saveTimer_.isActive()) {
        saveTimer_.stop();
        saveNow();
    }
}

bool ConfigManager::saveNow() {
    if (!persistence_ || userPath_.isEmpty()) return false;
    const bool exists = QFileInfo::exists(userPath_);
    if (!exists && !store_.userDiffersFromBase()) return true;

    const std::string text = store_.serializeUser();
    const QByteArray bytes(text.data(), static_cast<qsizetype>(text.size()));
    if (exists && bytes == lastWritten_) return true;

    const QString dir = QFileInfo(userPath_).absolutePath();
    if (!QDir().mkpath(dir)) {
        if (!saveErrorShown_) {
            saveErrorShown_ = true;
            emit errorOccurred(translations::format(Message("config.saveFailed").arg(toStd(userPath_)).arg(toStd(dir))));
        }
        return false;
    }
    if (exists && !backedUp_) {
        const QString bak = userPath_ + QStringLiteral(".bak");
        QFile::remove(bak);
        QFile::copy(userPath_, bak);
        backedUp_ = true;
    }
    QSaveFile file(userPath_);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        if (!saveErrorShown_) {
            saveErrorShown_ = true;
            emit errorOccurred(translations::format(Message("config.saveFailed").arg(toStd(userPath_)).arg(toStd(file.errorString()))));
        }
        return false;
    }
    saveErrorShown_ = false;
    lastWritten_ = bytes;
    if (watchEnabled_) rearmWatcher();
    return true;
}
