#pragma once

#include <memory>

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include "core/ConfigStore.h"

class QJSEngine;
class QQmlEngine;

class ConfigManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY configChanged)
    Q_PROPERTY(double fovYDeg READ fovYDeg WRITE setFovYDeg NOTIFY configChanged)
    Q_PROPERTY(double orbitDegPerPixel READ orbitDegPerPixel WRITE setOrbitDegPerPixel NOTIFY configChanged)
    Q_PROPERTY(double gridStep READ gridStep WRITE setGridStep NOTIFY configChanged)
    Q_PROPERTY(QString logLevel READ logLevel WRITE setLogLevel NOTIFY configChanged)
    Q_PROPERTY(bool autoCheckUpdates READ autoCheckUpdates WRITE setAutoCheckUpdates NOTIFY configChanged)
    Q_PROPERTY(QStringList recentFiles READ recentFiles NOTIFY configChanged)
    Q_PROPERTY(QString lastOpenDir READ lastOpenDir NOTIFY configChanged)
    Q_PROPERTY(QUrl lastOpenDirUrl READ lastOpenDirUrl NOTIFY configChanged)
    Q_PROPERTY(bool restartPending READ restartPending NOTIFY configChanged)
    Q_PROPERTY(QString userConfigPath READ userConfigPath CONSTANT)
    Q_PROPERTY(QString profile READ profile CONSTANT)

public:
    struct Options {
        QStringList arguments;
        QString configDir;
        QString userFile;
        bool watch = true;
        bool installLogging = true;
        bool migrateLegacy = true;
        int saveDelayMs = 500;
        int reloadDelayMs = 300;
    };

    ~ConfigManager() override;

    static ConfigManager* instance();
    static ConfigManager* create(QQmlEngine* engine, QJSEngine* jsEngine);

    bool initialize(const Options& options);
    bool initialize(const QStringList& arguments);
    int exitCode() const { return exitCode_; }

    std::shared_ptr<const config::AppConfig> snapshot() const { return store_.snapshot(); }

    int startupMsaaSamples() const { return msaaSamples_; }

    QString language() const;
    void setLanguage(const QString& code) { setValue(QStringLiteral("language"), code); }
    double fovYDeg() const;
    void setFovYDeg(double v) { setValue(QStringLiteral("camera.fovYDeg"), v); }
    double orbitDegPerPixel() const;
    void setOrbitDegPerPixel(double v) { setValue(QStringLiteral("camera.orbitDegPerPixel"), v); }
    double gridStep() const;
    void setGridStep(double v) { setValue(QStringLiteral("grid.step"), v); }
    QString logLevel() const;
    void setLogLevel(const QString& v) { setValue(QStringLiteral("logging.level"), v); }
    bool autoCheckUpdates() const;
    void setAutoCheckUpdates(bool v) { setValue(QStringLiteral("updates.autoCheck"), v ? QStringLiteral("on") : QStringLiteral("off")); }
    QStringList recentFiles() const;
    QString lastOpenDir() const;
    QUrl lastOpenDirUrl() const;
    bool restartPending() const { return !store_.pendingRestart().empty(); }
    QString userConfigPath() const { return userPath_; }
    QString profile() const { return profile_; }

    Q_INVOKABLE bool setValue(const QString& key, const QVariant& value);
    Q_INVOKABLE void resetToDefaults();
    Q_INVOKABLE QString sourceOf(const QString& key) const;
    Q_INVOKABLE void rememberFile(const QString& path);
    Q_INVOKABLE QString takeStartupMessages();
    Q_INVOKABLE QUrl fileUrl(const QString& path) const { return QUrl::fromLocalFile(path); }

    void flush();
    bool saveNow();

    void reloadNow() { onWatchTimeout(); }
    QStringList startupMessages() const { return startupMessages_; }
    QString printedReport() const { return report_; }

signals:
    void configChanged();
    void errorOccurred(const QString& message);
    void noticeOccurred(const QString& message);

private:
    friend class ConfigManagerTest;
    explicit ConfigManager(QObject* parent = nullptr);

    enum class ReadState { Ok, Missing, Unreadable };

    config::Layer loadFixedLayer(config::Source src, const QString& fileName, QString& description, QString& state);
    ReadState readUserFile(QByteArray& bytes, QString& error) const;
    bool parseCommandLine(const Options& options, std::vector<config::TextEntry>& cli, QString& cliProfile,
                          QString& cliConfig, bool& printConfig);
    void quarantineUserFile(const QString& reason);
    void rearmWatcher();
    void onWatchTimeout();
    void handleChange(const config::Change& change, bool fromReload);
    void applyEffects();
    void scheduleSave();
    void migrateLegacyLanguage();
    void report(const config::Issue& issue);
    void note(const QString& text);

    config::ConfigStore store_;
    QFileSystemWatcher watcher_;
    QTimer saveTimer_;
    QTimer watchTimer_;

    QString userPath_;
    QString configDirForLayers_;
    QString profile_ = QStringLiteral("production");
    QString report_;
    QStringList startupMessages_;
    QByteArray lastWritten_;
    QString appliedLogLevel_;
    int exitCode_ = 0;
    int msaaSamples_ = 4;
    bool started_ = false;
    bool persistence_ = true;
    bool backedUp_ = false;
    bool saveErrorShown_ = false;
    bool watchEnabled_ = true;
};
