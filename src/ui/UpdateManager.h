#pragma once

#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QString>
#include <QUrl>
#include <QVersionNumber>
#include <QtQml/qqmlregistration.h>
#include <memory>

class QFile;
class QJSEngine;
class QNetworkAccessManager;
class QNetworkReply;

class UpdateManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(QString state READ stateName NOTIFY stateChanged)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY infoChanged)
    Q_PROPERTY(QString releaseNotes READ releaseNotes NOTIFY infoChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString errorCode READ errorCode NOTIFY stateChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY stateChanged)
public:
    enum class State { Idle, Checking, UpToDate, Available, Downloading, Verifying, Ready, Failed };

    struct ReleaseInfo {
        QVersionNumber version;
        QString tag;
        QString notes;
        QString installerName;
        QUrl installerUrl;
        QUrl sumsUrl;
    };

    static UpdateManager* instance();
    static UpdateManager* create(QQmlEngine* engine, QJSEngine* jsEngine);
    ~UpdateManager() override;

    QString currentVersion() const;
    QString stateName() const;
    State state() const { return state_; }
    QString latestVersion() const { return info_.version.isNull() ? QString() : info_.version.toString(); }
    QString releaseNotes() const { return info_.notes; }
    double progress() const { return progress_; }
    QString errorCode() const { return errorCode_; }
    QString errorDetail() const { return errorDetail_; }

    Q_INVOKABLE void checkForUpdates(bool silent = false);
    Q_INVOKABLE void downloadUpdate();
    Q_INVOKABLE bool launchInstaller();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void dismiss();

    static bool isNewer(const QVersionNumber& candidate, const QVersionNumber& current);
    static QVersionNumber parseVersion(const QString& text);
    static bool parseRelease(const QByteArray& json, const QString& assetPrefix, ReleaseInfo& out,
                             QString& errorCode);
    static QString expectedHash(const QByteArray& sums, const QString& fileName);
    static bool fileHashMatches(const QString& path, const QString& expectedHex);
    static bool signerAccepted(const QString& status, const QString& thumbprint, const QString& pinnedList);

signals:
    void stateChanged();
    void infoChanged();
    void progressChanged();
    void updateAvailable();

private:
    explicit UpdateManager(QObject* parent = nullptr);
    void setState(State s);
    void fail(const QString& code, const QString& detail = QString());
    QNetworkReply* get(const QUrl& url, bool binary);
    void onCheckFinished();
    void fetchChecksums();
    void onChecksumsFinished();
    void fetchInstaller();
    void onInstallerFinished();
    void verifySignature();
    void abortReply();
    QString downloadDir() const;

    QNetworkAccessManager* net_ = nullptr;
    QPointer<QNetworkReply> reply_;
    std::unique_ptr<QFile> file_;
    State state_ = State::Idle;
    ReleaseInfo info_;
    QString errorCode_;
    QString errorDetail_;
    QString expectedHash_;
    QString installerPath_;
    QString feedUrl_;
    QString assetPrefix_;
    double progress_ = 0;
    bool silent_ = false;
    bool tooLarge_ = false;
    bool diskError_ = false;
};
