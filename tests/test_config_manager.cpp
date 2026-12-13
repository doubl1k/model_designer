#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "ConfigManager.h"

namespace {

void writeFile(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(f.errorString()));
    f.write(data);
}

QByteArray readFile(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

}

class ConfigManagerTest : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir_;

    QString configDir() const { return dir_.filePath(QStringLiteral("config")); }
    QString userFile() const { return dir_.filePath(QStringLiteral("user/config.json")); }

    ConfigManager::Options options(const QStringList& args = {}) const {
        ConfigManager::Options o;
        o.arguments = QStringList{QStringLiteral("app")} + args;
        o.configDir = configDir();
        o.userFile = userFile();
        o.installLogging = false;
        o.migrateLegacy = false;
        o.saveDelayMs = 20;
        o.reloadDelayMs = 20;
        return o;
    }

private slots:
    void init() {
        QVERIFY(dir_.isValid());
        QDir(dir_.path()).removeRecursively();
        QDir().mkpath(dir_.path());
        writeFile(configDir() + QStringLiteral("/default.json"), R"({"schemaVersion":1,"logging":{"level":"info"}})");
    }

    void priority_cli_over_file_over_default() {
        writeFile(userFile(), R"({"schemaVersion":1,"camera":{"fovYDeg":60}})");
        {
            ConfigManager m;
            QVERIFY(m.initialize(options({QStringLiteral("--fov=80")})));
            QCOMPARE(m.fovYDeg(), 80.0);
            QVERIFY(m.sourceOf(QStringLiteral("camera.fovYDeg")).contains(QStringLiteral("command line")));
        }
        {
            ConfigManager m;
            QVERIFY(m.initialize(options()));
            QCOMPARE(m.fovYDeg(), 60.0);
        }
        QFile::remove(userFile());
        {
            ConfigManager m;
            QVERIFY(m.initialize(options()));
            QCOMPARE(m.fovYDeg(), 45.0);
        }
    }

    void cli_value_separate_from_option_name() {
        ConfigManager m;
        QVERIFY(m.initialize(options({QStringLiteral("--fov"), QStringLiteral("90"), QStringLiteral("-platform"), QStringLiteral("offscreen")})));
        QCOMPARE(m.fovYDeg(), 90.0);
    }

    void profile_from_cli() {
        writeFile(configDir() + QStringLiteral("/profile.development.json"), R"({"schemaVersion":1,"logging":{"level":"debug"}})");
        ConfigManager m;
        QVERIFY(m.initialize(options({QStringLiteral("--profile=development")})));
        QCOMPARE(m.profile(), QStringLiteral("development"));
        QCOMPARE(m.logLevel(), QStringLiteral("debug"));
    }

    void wrong_type_and_range_drop_only_that_key() {
        writeFile(userFile(), R"({"schemaVersion":1,"camera":{"fovYDeg":"abc"},"grid":{"step":25},"animation":{"fps":0}})");
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        QCOMPARE(m.fovYDeg(), 45.0);
        QCOMPARE(m.gridStep(), 25.0);
        QCOMPARE(m.snapshot()->animation.fps, 60);
        QVERIFY(m.startupMessages().size() >= 2);
    }

    void negative_corrupted_json_is_moved_aside() {
        writeFile(userFile(), R"({"schemaVersion":1,"camera":{"fovYDeg":6)");
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        QCOMPARE(m.fovYDeg(), 45.0);
        QVERIFY(!QFileInfo::exists(userFile()));
        const QStringList moved = QDir(QFileInfo(userFile()).absolutePath()).entryList({QStringLiteral("config.json.corrupt-*")});
        QCOMPARE(moved.size(), 1);
        QVERIFY(readFile(QFileInfo(userFile()).absolutePath() + QLatin1Char('/') + moved.first()).contains("fovYDeg"));
        QVERIFY(!m.startupMessages().isEmpty());

        QVERIFY(m.setValue(QStringLiteral("camera.fovYDeg"), 55));
        QVERIFY(m.saveNow());
        QVERIFY(readFile(userFile()).contains("55"));
    }

    void negative_unavailable_directory_does_not_crash() {

        const QString blocker = dir_.filePath(QStringLiteral("blocker"));
        writeFile(blocker, "x");
        ConfigManager::Options o = options();
        o.userFile = blocker + QStringLiteral("/sub/config.json");
        ConfigManager m;
        QVERIFY(m.initialize(o));
        QCOMPARE(m.fovYDeg(), 45.0);
        QSignalSpy errors(&m, &ConfigManager::errorOccurred);
        QVERIFY(m.setValue(QStringLiteral("camera.fovYDeg"), 50));
        QCOMPARE(m.fovYDeg(), 50.0);
        QVERIFY(!m.saveNow());
        QCOMPARE(errors.count(), 1);
        QVERIFY(!m.saveNow());
        QCOMPARE(errors.count(), 1);
    }

    void negative_user_location_missing_entirely() {
        ConfigManager::Options o = options();
        o.userFile.clear();

        ConfigManager m;
        QVERIFY(m.initialize(o));
        QVERIFY(m.fovYDeg() > 0);
    }

    void negative_invalid_cli_value_is_reported() {
        ConfigManager m;
        QVERIFY(m.initialize(options({QStringLiteral("--fov=wide")})));
        QCOMPARE(m.fovYDeg(), 45.0);
        QVERIFY(!m.startupMessages().isEmpty());
    }

    void save_is_debounced_and_idempotent() {
        QByteArray first;
        {
            ConfigManager m;
            QVERIFY(m.initialize(options()));
            QVERIFY(!QFileInfo::exists(userFile()));
            m.setValue(QStringLiteral("camera.fovYDeg"), 61);
            m.setValue(QStringLiteral("camera.fovYDeg"), 62);
            m.setValue(QStringLiteral("camera.fovYDeg"), 63);
            QVERIFY(!QFileInfo::exists(userFile()));
            QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(userFile()), 2000);
            first = readFile(userFile());
            QVERIFY(first.contains("63"));
            QVERIFY(!first.contains("nearPlane"));
        }
        {
            ConfigManager m;
            QVERIFY(m.initialize(options()));
            QCOMPARE(m.fovYDeg(), 63.0);
            m.flush();
            QVERIFY(m.saveNow());
            QCOMPARE(readFile(userFile()), first);
        }
        QVERIFY(readFile(configDir() + QStringLiteral("/default.json")).contains("\"info\""));
    }

    void value_overridden_by_cli_is_saved_but_not_effective() {
        ConfigManager m;
        QVERIFY(m.initialize(options({QStringLiteral("--fov=70")})));
        QSignalSpy notices(&m, &ConfigManager::noticeOccurred);
        QVERIFY(m.setValue(QStringLiteral("camera.fovYDeg"), 55));
        QCOMPARE(m.fovYDeg(), 70.0);
        QCOMPARE(notices.count(), 1);
        QVERIFY(m.saveNow());
        QVERIFY(readFile(userFile()).contains("55"));
        QVERIFY(!readFile(userFile()).contains("70"));
    }

    void remember_file_keeps_recent_list_short() {
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        for (int i = 0; i < 15; ++i) m.rememberFile(dir_.filePath(QStringLiteral("scene%1.json").arg(i)));
        QCOMPARE(m.recentFiles().size(), 10);
        QVERIFY(m.recentFiles().first().endsWith(QStringLiteral("scene14.json")));
        QCOMPARE(m.lastOpenDir(), QDir(dir_.path()).absolutePath());
    }

    void migrates_v0_file_and_keeps_backup() {
        writeFile(userFile(), R"({"language":"ru","fov":65,"gridStep":5})");
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        QCOMPARE(m.fovYDeg(), 65.0);
        QCOMPARE(m.gridStep(), 5.0);
        QVERIFY(readFile(userFile()).contains("\"camera\""));
        QVERIFY(readFile(userFile() + QStringLiteral(".bak")).contains("\"fov\""));
    }

    void hot_reload_applies_valid_change() {
        writeFile(userFile(), R"({"schemaVersion":1,"logging":{"level":"debug"}})");
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        QCOMPARE(m.logLevel(), QStringLiteral("debug"));
        QSignalSpy changed(&m, &ConfigManager::configChanged);
        writeFile(userFile(), R"({"schemaVersion":1,"logging":{"level":"error"}})");
        QTRY_COMPARE_WITH_TIMEOUT(m.logLevel(), QStringLiteral("error"), 3000);
        QVERIFY(changed.count() >= 1);
    }

    void hot_reload_rejects_corrupted_file_and_keeps_snapshot() {
        writeFile(userFile(), R"({"schemaVersion":1,"camera":{"fovYDeg":60}})");
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        const auto before = m.snapshot();
        QSignalSpy errors(&m, &ConfigManager::errorOccurred);
        writeFile(userFile(), R"({"schemaVersion":1,"camera":{"fovYDeg":9)");
        QTRY_VERIFY_WITH_TIMEOUT(errors.count() >= 1, 3000);
        QCOMPARE(m.fovYDeg(), 60.0);
        QCOMPARE(m.snapshot(), before);

        writeFile(userFile(), R"({"schemaVersion":1,"camera":{"fovYDeg":75}})");
        QTRY_COMPARE_WITH_TIMEOUT(m.fovYDeg(), 75.0, 3000);
    }

    void hot_reload_restart_only_parameter_is_not_applied() {
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        QCOMPARE(m.startupMsaaSamples(), 4);
        QSignalSpy notices(&m, &ConfigManager::noticeOccurred);
        writeFile(userFile(), R"({"schemaVersion":1,"graphics":{"msaaSamples":8}})");
        QTRY_VERIFY_WITH_TIMEOUT(notices.count() >= 1, 3000);
        QVERIFY(notices.first().first().toString().contains(QStringLiteral("graphics.msaaSamples")));
        QCOMPARE(m.snapshot()->graphics.msaaSamples, 4);
        QCOMPARE(m.startupMsaaSamples(), 4);
        QVERIFY(m.restartPending());
    }

    void own_save_does_not_trigger_reload_loop() {
        ConfigManager m;
        QVERIFY(m.initialize(options()));
        m.setValue(QStringLiteral("grid.step"), 20);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(userFile()), 2000);
        QSignalSpy changed(&m, &ConfigManager::configChanged);
        QTest::qWait(300);
        QCOMPARE(changed.count(), 0);
    }

    void print_config_lists_sources_and_stops_startup() {
        writeFile(userFile(), R"({"schemaVersion":1,"camera":{"fovYDeg":60}})");
        ConfigManager m;
        QVERIFY(!m.initialize(options({QStringLiteral("--print-config"), QStringLiteral("--fov=80")})));
        QCOMPARE(m.exitCode(), 0);
        QVERIFY(m.printedReport().contains(QStringLiteral("camera.fovYDeg")));
        QVERIFY(m.printedReport().contains(QStringLiteral("[command line: --fov]")));
    }

    void help_stops_startup() {
        ConfigManager m;
        QVERIFY(!m.initialize(options({QStringLiteral("--help")})));
        QCOMPARE(m.exitCode(), 0);
    }

    void unknown_profile_falls_back_to_production() {
        ConfigManager m;
        QVERIFY(m.initialize(options({QStringLiteral("--profile=staging")})));
        QCOMPARE(m.profile(), QStringLiteral("production"));
        QVERIFY(!m.startupMessages().isEmpty());
    }
};

QTEST_GUILESS_MAIN(ConfigManagerTest)
#include "test_config_manager.moc"
