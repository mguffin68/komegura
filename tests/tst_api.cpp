#include "api.h"
#include <QFile>
#include <QJSEngine>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

// Answers each request with what the test hands it and keeps what was asked.
class FakeServer : public QTcpServer
{
public:
    QStringList asked;
    bool hangs = false; // leaves the connection open, as in a long answer
    std::function<QByteArray(const QString &)> answer;

    explicit FakeServer(quint16 port = 0)
    {
        listen(QHostAddress::LocalHost, port);
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto *c = nextPendingConnection();
            connect(c, &QTcpSocket::readyRead, this, [this, c] {
                const QByteArray in = c->property("in").toByteArray() + c->readAll();
                c->setProperty("in", in);
                const auto end = in.indexOf("\r\n\r\n");
                const auto at = in.toLower().indexOf("content-length: ");
                const auto length = at < 0 ? 0 : in.mid(at + 16, in.indexOf('\r', at) - at - 16).toInt();
                if (end < 0 || in.size() < end + 4 + length)
                    return;
                const auto auth = in.toLower().indexOf("authorization: ");
                const QString line = QString::fromUtf8(in.split(' ').at(1))
                    + (auth < 0 ? QString() : u' ' + QString::fromUtf8(in.mid(auth + 22, in.indexOf('\r', auth) - auth - 22)));
                asked << line;
                c->write(answer(line));
                if (!hangs)
                    c->disconnectFromHost();
            });
        });
    }
    QString address() const { return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()); }
};

static QByteArray reply(int status, const QByteArray &body = "{}")
{
    return "HTTP/1.1 " + QByteArray::number(status) + " x\r\nConnection: close\r\nContent-Length: "
        + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

class TestApi : public QObject
{
    Q_OBJECT
    QTemporaryDir m_state;
    QJSEngine m_engine;

    void signedInTo(const QString &server)
    {
        QDir(m_state.path()).mkpath(QStringLiteral("komegura"));
        QFile f(m_state.filePath(QStringLiteral("komegura/session.json")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{\"server\":\"" + server.toUtf8() + "\",\"access_token\":\"old\",\"refresh_token\":\"r\",\"device_id\":\"d\"}");
    }

private slots:
    void initTestCase()
    {
        qputenv("XDG_STATE_HOME", m_state.path().toUtf8());
        Api::setEngine(&m_engine);
    }

    void publicAddressesAreEncrypted_data()
    {
        QTest::addColumn<QString>("typed");
        QTest::addColumn<QString>("used");
        const std::pair<const char *, const char *> rows[] = {
            {"silo.example.com", "https://silo.example.com"}, {"silo.example.com:8096", "https://silo.example.com:8096"},
            {"10.example.com", "https://10.example.com"}, {"172.200.1.1", "https://172.200.1.1"},
            {"8.8.8.8:80", "https://8.8.8.8:80"}, {"[2001:db8::1]:80", "https://[2001:db8::1]:80"},
            {"10.0.0.5", "http://10.0.0.5"}, {"172.16.0.9:8096", "http://172.16.0.9:8096"},
            {"192.168.1.2", "http://192.168.1.2"}, {"127.0.0.1:80", "http://127.0.0.1:80"}, {"[::1]:80", "http://[::1]:80"},
            {"nas", "http://nas"}, {"nas:8096", "http://nas:8096"}, {"nas.local:8096", "http://nas.local:8096"},
            {"http://silo.example.com", "http://silo.example.com"}};
        for (const auto &[typed, used] : rows)
            QTest::newRow(typed) << QString::fromLatin1(typed) << QString::fromLatin1(used);
    }
    void publicAddressesAreEncrypted()
    {
        QFETCH(QString, typed);
        QTEST(Api::withScheme(typed), "used");
    }

    void warnsOnlyAboutPublicClearText()
    {
        signedInTo(QStringLiteral("http://silo.example.com"));
        QVERIFY(Api().exposed());
        signedInTo(QStringLiteral("https://silo.example.com"));
        QVERIFY(!Api().exposed());
        signedInTo(QStringLiteral("http://192.168.1.2:8096"));
        QVERIFY(!Api().exposed());
    }

    void onlyWebLinksAreOpened()
    {
        signedInTo(QStringLiteral("http://host:1800"));
        const Api api;
        QCOMPARE(api.resolve(QStringLiteral("/a")), QUrl(QStringLiteral("http://host:1800/api/v2/a")));
        QCOMPARE(api.resolve(QStringLiteral("https://cdn.example.com/a")), QUrl(QStringLiteral("https://cdn.example.com/a")));
        for (const char *bad : {"file:///etc/passwd", "FILE:///etc/passwd", "smb://host/a", "edl://a", "qrc:/a", "data:text/plain,a"})
            QVERIFY2(api.resolve(QString::fromLatin1(bad)).isEmpty(), bad);
    }

    void recognisesItsOwnServer()
    {
        signedInTo(QStringLiteral("http://host:1800"));
        const Api api;
        QVERIFY(api.isOwn(QUrl(QStringLiteral("http://host:1800/a"))));
        for (const char *other : {"http://host:18001/a", "http://host:1800@evil/a", "http://host/a", "https://host:1800/a", "http://host.evil:1800/a"})
            QVERIFY2(!api.isOwn(QUrl(QString::fromLatin1(other))), other);
        signedInTo(QStringLiteral("https://host/silo"));
        const Api nested;
        QVERIFY(nested.isOwn(QUrl(QStringLiteral("https://host:443/silo/a"))));
        QVERIFY(!nested.isOwn(QUrl(QStringLiteral("https://host/silo2/a"))));
    }

    void signOutRenewsAnExpiredToken()
    {
        FakeServer server;
        server.answer = [](const QString &r) {
            return r.contains(QStringLiteral("refresh")) ? reply(200, R"({"access_token":"new","refresh_token":"r2"})")
                 : reply(r.endsWith(QStringLiteral("new")) ? 204 : 401);
        };
        signedInTo(server.address());
        Api api;
        api.signOut();
        QVERIFY(!api.signedIn());
        api.shutdown();
        QCOMPARE(server.asked, (QStringList{QStringLiteral("/api/v2/auth/logout old"), QStringLiteral("/api/v2/auth/refresh"),
                                            QStringLiteral("/api/v2/auth/logout new")}));
    }

    void signOutSaysWhenTheServerIsAway()
    {
        signedInTo(QStringLiteral("http://127.0.0.1:1"));
        Api api;
        QSignalSpy told(&api, &Api::signOutUnconfirmed);
        api.signOut();
        QTRY_COMPARE(told.count(), 1);
    }

    void hugeAnswersAreRefused()
    {
        FakeServer server;
        server.hangs = true;
        server.answer = [](const QString &) { return QByteArray("HTTP/1.1 200 x\r\nContent-Length: 4000000000\r\n\r\n{"); };
        signedInTo(server.address());
        Api api;
        Api::Result got;
        bool done = false;
        api.request("GET", QStringLiteral("/a"), {}, [&](const Api::Result &r) { got = r; done = true; });
        QTRY_VERIFY(done);
        QVERIFY(!got.ok);
        QVERIFY2(got.message.contains(QStringLiteral("too large")), qPrintable(got.message));
    }
};

QTEST_GUILESS_MAIN(TestApi)
#include "tst_api.moc"
