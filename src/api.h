#pragma once
#include <QJSValue>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlNetworkAccessManagerFactory>
#include <QTimer>
#include <QUrl>
#include <functional>

class QNetworkReply;
class QJSEngine;

// Talks to one Silo server over /api/v2 and owns the saved sign-in.
class Api : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString server READ server NOTIFY sessionChanged)
    Q_PROPERTY(bool exposed READ exposed NOTIFY sessionChanged)
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY sessionChanged)
    Q_PROPERTY(QString username READ username NOTIFY sessionChanged)
    Q_PROPERTY(QString profileId READ profileId NOTIFY sessionChanged)
    Q_PROPERTY(QString profileName READ profileName NOTIFY sessionChanged)
public:
    struct Result {
        bool ok = false;
        int status = 0; // 0 when the server could not be reached
        QJsonValue data;
        QString type;   // problem type, for example "session_expired"
        QString message;
    };
    using Callback = std::function<void(const Result &)>;

    explicit Api(QObject *parent = nullptr);
    static void setEngine(QJSEngine *engine) { s_engine = engine; }

    QString server() const { return m_server; }
    // True when what is sent can be read on its way across the internet.
    bool exposed() const;
    bool signedIn() const { return !m_access.isEmpty(); }
    QString username() const { return m_username; }
    QString profileId() const { return m_profileId; }
    QString profileName() const { return m_profileName; }
    QString deviceId() const { return m_deviceId; }

    void request(const QByteArray &method, const QString &path, const QJsonObject &body, Callback done);
    // Only web addresses come back; a link to anything else, such as a local
    // file, gives an empty one.
    QUrl resolve(const QString &pathOrUrl) const;
    bool isOwn(const QUrl &url) const; // on the connected server itself
    static QString withScheme(const QString &address);
    // Waits briefly for sign-outs the server has not confirmed yet.
    void shutdown();

    // JavaScript callbacks receive (ok, data, message, status).
    Q_INVOKABLE void get(const QString &path, const QJSValue &done);
    Q_INVOKABLE void send(const QString &method, const QString &path, const QVariantMap &body, const QJSValue &done);
    Q_INVOKABLE QUrl image(const QString &pathOrUrl) const { return resolve(pathOrUrl); }

    Q_INVOKABLE void connectTo(const QString &address, const QJSValue &done);
    Q_INVOKABLE void login(const QString &username, const QString &password, const QJSValue &done);
    Q_INVOKABLE void startDeviceLogin(const QJSValue &done);
    Q_INVOKABLE void cancelDeviceLogin();
    Q_INVOKABLE void selectProfile(const QString &id, const QString &name, const QString &token);
    Q_INVOKABLE void leaveProfile();
    Q_INVOKABLE void signOut();

signals:
    void sessionChanged();
    void signedOut(const QString &reason);
    void signOutUnconfirmed(); // the server could not be told
    void endingChanged();
    void deviceLoginFinished(bool ok, const QString &message);

private:
    // Anonymous requests never carry the sign-in, so they are safe to send to
    // another server and while signing in as somebody else.
    enum class Auth { Refreshing, Once, Anonymous };
    void dispatch(const QByteArray &method, const QString &path, const QJsonObject &body, Callback done, Auth auth);
    // What it takes to end a session on its server after it is gone here.
    struct Ended { QString server, access, refresh; int attempt = 0; };
    void logout();
    void endOnServer(Ended ended);
    void endLater(Ended ended);
    void endingDone();
    QNetworkRequest makeRequest(const QUrl &url) const;
    void refresh(std::function<void(bool)> done);
    void acceptTokens(const QJsonObject &tokens);
    void pollDevice();
    void clearSession();
    void load();
    void save() const;
    static QString storePath();
    static Result parse(QNetworkReply *reply);
    static void call(QJSValue done, const Result &r);

    static QJSEngine *s_engine;
    QNetworkAccessManager m_net;
    QString m_server, m_access, m_refresh, m_username;
    QString m_profileId, m_profileName, m_profileToken, m_deviceId;
    QList<std::function<void(bool)>> m_refreshWaiters;
    bool m_refreshing = false;
    int m_ending = 0; // sign-outs still to be confirmed
    int m_session = 0; // tells late answers that their session is over
    QTimer m_devicePoll;
    QString m_deviceCode;
};

// Gives QML images an on-disk cache.
class ImageNetworkFactory : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override;
};
