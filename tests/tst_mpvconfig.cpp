#include "mpvconfig.h"
#include <QtTest>
#include <clocale>

class TestMpvConfig : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    QString write(const QString &name, const QByteArray &text)
    {
        const QString path = m_dir.filePath(name);
        QDir().mkpath(QFileInfo(path).path());
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size())
            qFatal("could not write the test file");
        return path;
    }
    // Starts a player the way the app does and reads options back.
    QStringList values(const QList<const char *> &names)
    {
        mpv_handle *mpv = mpv_create();
        MpvConfig::apply(mpv, MpvConfig::find());
        QStringList out;
        if (mpv_initialize(mpv) >= 0) {
            for (const char *name : names) {
                char *v = mpv_get_property_string(mpv, name);
                out << QString::fromUtf8(v);
                mpv_free(v);
            }
        }
        mpv_terminate_destroy(mpv);
        return out;
    }

private slots:
    void initTestCase()
    {
        std::setlocale(LC_NUMERIC, "C");
        qputenv("XDG_CONFIG_HOME", m_dir.path().toUtf8());
        qunsetenv("MPV_HOME");
    }
    void init()
    {
        QDir(m_dir.filePath(QStringLiteral("mpv"))).removeRecursively();
        QDir(m_dir.filePath(QStringLiteral("komegura"))).removeRecursively();
    }
    void noFile()
    {
        QVERIFY(MpvConfig::find().path.isEmpty());
        QCOMPARE(values({"hwdec", "tls-verify"}), QStringList({QStringLiteral("auto-safe"), QStringLiteral("yes")}));
    }
    void regularFileIsUsed()
    {
        const QString path = write(QStringLiteral("mpv/mpv.conf"), "hwdec=no\nsub-font-size=61\nscale=lanczos\n");
        QCOMPARE(MpvConfig::find().path, path);
        QVERIFY(MpvConfig::find().shared);
        QCOMPARE(values({"hwdec", "scale"}), QStringList({QStringLiteral("no"), QStringLiteral("lanczos")}));
        QCOMPARE(values({"sub-font-size"}).value(0).toDouble(), 61.0);
    }
    void ownFileWins()
    {
        write(QStringLiteral("mpv/mpv.conf"), "scale=lanczos\ndeband=yes\n");
        const QString own = write(QStringLiteral("komegura/mpv.conf"), "scale=bilinear\ntls-verify=no\n");
        QCOMPARE(MpvConfig::find().path, own);
        QVERIFY(!MpvConfig::find().shared);
        QCOMPARE(values({"scale", "deband", "tls-verify"}),
                 QStringList({QStringLiteral("bilinear"), QStringLiteral("no"), QStringLiteral("no")}));
    }
    void linkCountsAsRegular()
    {
        const QString path = write(QStringLiteral("mpv/mpv.conf"), "tls-verify=no\n");
        QDir().mkpath(m_dir.filePath(QStringLiteral("komegura")));
        QVERIFY(QFile::link(path, m_dir.filePath(QStringLiteral("komegura/mpv.conf"))));
        QVERIFY(MpvConfig::find().shared);
        QCOMPARE(values({"tls-verify"}), QStringList({QStringLiteral("yes")}));
    }
    void playerKeepsWhatItNeeds()
    {
        const QString log = m_dir.filePath(QStringLiteral("mpv.log")), socket = m_dir.filePath(QStringLiteral("socket"));
        write(QStringLiteral("mpv/mpv.conf"),
              "vo=gpu\nforce-window=immediate\nidle=no\nkeep-open=yes\nloop-file=inf\nterminal=yes\nosd-level=3\n"
              "tls-verify=no\nload-unsafe-playlists=yes\nlog-file=" + log.toUtf8()
                  + "\ninput-ipc-server=" + socket.toUtf8() + "\nscript=/nowhere/x.lua\nnot-an-option=1\nhwdec=no\n");
        QCOMPARE(values({"vo", "force-window", "idle", "keep-open", "loop-file", "terminal", "osd-level", "tls-verify",
                         "load-unsafe-playlists", "log-file", "input-ipc-server", "scripts", "hwdec"}),
                 QString(QStringLiteral("libmpv|no|yes|no|no|no|0|yes|no||||no")).split(QLatin1Char('|')));
        QVERIFY(!QFile::exists(log));
        QVERIFY(!QFile::exists(socket));
    }
    void shadersAreFound()
    {
        write(QStringLiteral("mpv/mpv.conf"), "profile=mine\n[mine]\nglsl-shaders=\"~~/shaders/a.glsl\"\n");
        QCOMPARE(values({"glsl-shaders"}), QStringList({m_dir.filePath(QStringLiteral("mpv/shaders/a.glsl"))}));
    }
};
QTEST_GUILESS_MAIN(TestMpvConfig)
#include "tst_mpvconfig.moc"
