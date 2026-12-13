#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

#include "UpdateManager.h"

namespace {

const QString kPrefix = QStringLiteral("https://github.com/doubl1k/model_designer/releases/download/");

QByteArray releaseJson(const QString& tag, const QString& prefix, bool draft = false) {
    return QStringLiteral(R"({"tag_name":"%1","draft":%2,"prerelease":false,"body":"notes","assets":[
        {"name":"3DConstructor-Setup-1.2.0.exe","browser_download_url":"%3%1/3DConstructor-Setup-1.2.0.exe"},
        {"name":"SHA256SUMS.txt","browser_download_url":"%3%1/SHA256SUMS.txt"}]})")
        .arg(tag, draft ? "true" : "false", prefix).toUtf8();
}

class FakeServer : public QObject {
public:
    QMap<QString, QByteArray> routes;
    QTcpServer server;
    FakeServer() {
        QVERIFY2(server.listen(QHostAddress::LocalHost, 0), "listen");
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* s = server.nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    const QByteArray req = s->readAll();
                    const QString path = QString::fromLatin1(req.split(' ').value(1));
                    const bool ok = routes.contains(path);
                    const QByteArray body = routes.value(path);
                    QByteArray reply = ok ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 404 Not Found\r\n";
                    reply += "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                    s->write(reply);
                    s->disconnectFromHost();
                });
            }
        });
    }
    QString base() const { return QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()); }
};

bool waitForState(UpdateManager* m, const QString& state, int ms = 5000) {
    QElapsedTimer t;
    t.start();
    while (m->stateName() != state && t.elapsed() < ms) QTest::qWait(20);
    return m->stateName() == state;
}

}

class UpdateManagerTest : public QObject {
    Q_OBJECT
private slots:
    void versionsCompareNumerically() {
        QVERIFY(UpdateManager::isNewer(UpdateManager::parseVersion("1.10.0"), UpdateManager::parseVersion("1.9.0")));
        QVERIFY(!UpdateManager::isNewer(UpdateManager::parseVersion("1.9.0"), UpdateManager::parseVersion("1.10.0")));
        QVERIFY(!UpdateManager::isNewer(UpdateManager::parseVersion("v1.0.0"), UpdateManager::parseVersion("1.0.0")));
        QVERIFY(UpdateManager::isNewer(UpdateManager::parseVersion("v2.0"), UpdateManager::parseVersion("1.9.9")));
        QVERIFY(UpdateManager::parseVersion("1.2.0-beta").isNull());
        QVERIFY(UpdateManager::parseVersion("abc").isNull());
        QVERIFY(UpdateManager::parseVersion("").isNull());
    }
    void releaseParsing() {
        UpdateManager::ReleaseInfo info;
        QString code;
        QVERIFY(UpdateManager::parseRelease(releaseJson("v1.2.0", kPrefix), kPrefix, info, code));
        QCOMPARE(info.version.toString(), QString("1.2.0"));
        QCOMPARE(info.installerName, QString("3DConstructor-Setup-1.2.0.exe"));
        QVERIFY(!UpdateManager::parseRelease("not json", kPrefix, info, code));
        QCOMPARE(code, QString("bad_response"));
        QVERIFY(!UpdateManager::parseRelease(releaseJson("v1.2.0", kPrefix, true), kPrefix, info, code));
        QCOMPARE(code, QString("no_release"));
        QVERIFY(!UpdateManager::parseRelease(releaseJson("nightly", kPrefix), kPrefix, info, code));
        QCOMPARE(code, QString("bad_version"));
        QVERIFY(!UpdateManager::parseRelease(releaseJson("v1.2.0", "https://evil.example/"), kPrefix, info, code));
        QCOMPARE(code, QString("untrusted_url"));
        QVERIFY(!UpdateManager::parseRelease(R"({"tag_name":"v1.2.0","assets":[]})", kPrefix, info, code));
        QCOMPARE(code, QString("no_asset"));
    }
    void checksumLookup() {
        const QByteArray sums =
            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa  other.exe\r\n"
            "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB *app-setup.exe\r\n";
        QCOMPARE(UpdateManager::expectedHash(sums, "app-setup.exe"), QString(64, 'b'));
        QVERIFY(UpdateManager::expectedHash(sums, "missing.exe").isEmpty());
        QVERIFY(UpdateManager::expectedHash("zz  app-setup.exe", "app-setup.exe").isEmpty());
        QVERIFY(UpdateManager::expectedHash(QByteArray(64, 'g') + "  x.exe", "x.exe").isEmpty());
    }
    void signerRules() {
        const QString tp(40, 'A');
        QVERIFY(UpdateManager::signerAccepted("Valid", tp, tp));
        QVERIFY(UpdateManager::signerAccepted("UnknownError", tp.toLower(), tp));
        QVERIFY(!UpdateManager::signerAccepted("HashMismatch", tp, tp));
        QVERIFY(!UpdateManager::signerAccepted("NotSigned", "", tp));
        QVERIFY(!UpdateManager::signerAccepted("Valid", QString(40, 'B'), tp));
        QVERIFY(UpdateManager::signerAccepted("Valid", QString(40, 'B'), tp + "," + QString(40, 'B')));
    }
    void downloadsAndVerifies() {
#ifdef NDEBUG
        QSKIP("test hooks exist in debug builds only");
#else
        FakeServer srv;
        const QString prefix = srv.base() + "/dl/";
        const QByteArray payload(300000, 'x');
        const QString hash = QString::fromLatin1(QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex());
        srv.routes["/feed"] = releaseJson("v9.9.9", prefix);
        srv.routes["/dl/v9.9.9/3DConstructor-Setup-1.2.0.exe"] = payload;
        srv.routes["/dl/v9.9.9/SHA256SUMS.txt"] = (hash + "  3DConstructor-Setup-1.2.0.exe\n").toUtf8();
        qputenv("VE_UPDATE_FEED", (srv.base() + "/feed").toUtf8());
        qputenv("VE_UPDATE_ASSET_PREFIX", prefix.toUtf8());
        QCoreApplication::setApplicationVersion("1.0.0");

        UpdateManager* m = UpdateManager::instance();
        QSignalSpy available(m, &UpdateManager::updateAvailable);
        m->checkForUpdates(false);
        QVERIFY(waitForState(m, "available"));
        QCOMPARE(available.count(), 1);
        QCOMPARE(m->latestVersion(), QString("9.9.9"));

        m->downloadUpdate();
        QVERIFY(waitForState(m, "ready", 10000));
        QVERIFY(m->progress() > 0.99);

        QCoreApplication::setApplicationVersion("9.9.9");
        m->dismiss();
        m->checkForUpdates(false);
        QVERIFY(waitForState(m, "upToDate"));

        QCoreApplication::setApplicationVersion("1.0.0");
        srv.routes["/dl/v9.9.9/3DConstructor-Setup-1.2.0.exe"] = QByteArray(300000, 'y');
        m->dismiss();
        m->checkForUpdates(false);
        QVERIFY(waitForState(m, "available"));
        m->downloadUpdate();
        QVERIFY(waitForState(m, "failed", 10000));
        QCOMPARE(m->errorCode(), QString("hash_mismatch"));
        QVERIFY(!QFile::exists(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                                   .filePath("3DConstructor-update/3DConstructor-Setup-1.2.0.exe")));

        m->dismiss();
        srv.server.close();
        m->checkForUpdates(false);
        QVERIFY(waitForState(m, "failed"));
        QCOMPARE(m->errorCode(), QString("network"));
        m->dismiss();
        m->checkForUpdates(true);
        QVERIFY(waitForState(m, "idle"));
#endif
    }
};

QTEST_GUILESS_MAIN(UpdateManagerTest)
#include "test_update_manager.moc"
