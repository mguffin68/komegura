#include "api.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QJSEngine>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>

namespace {
constexpr int kTimeoutMs = 45000;
const QString kApiRoot = QStringLiteral("/api/v2");

QString s(const char *text) { return QString::fromUtf8(text); }
}

QNetworkAccessManager *ImageNetworkFactory::create(QObject *parent)
{
    auto *net = new QNetworkAccessManager(parent);
    auto *cache = new QNetworkDiskCache(net);
    cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + s("/images"));
    cache->setMaximumCacheSize(256 * 1024 * 1024);
    net->setCache(cache);
    return net;
}

QJSEngine *Api::s_engine = nullptr;

Api::Api(QObject *parent) : QObject(parent)
{
    m_net.setRedirectPolicy(QNetworkRequest::SameOriginRedirectPolicy);
    m_devicePoll.setSingleShot(true);
    connect(&m_devicePoll, &QTimer::timeout, this, &Api::pollDevice);
    load();
    if (m_deviceId.isEmpty()) {
        m_deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        save();
    }
}

QString Api::storePath()
{
    QString state = qEnvironmentVariable("XDG_STATE_HOME");
    if (state.isEmpty())
        state = QDir::homePath() + s("/.local/state");
    return state + s("/komegura/session.json");
}

void Api::load()
{
    QFile f(storePath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto o = QJsonDocument::fromJson(f.readAll()).object();
    m_server = o.value(s("server")).toString();
    m_access = o.value(s("access_token")).toString();
    m_refresh = o.value(s("refresh_token")).toString();
    m_username = o.value(s("username")).toString();
    m_profileId = o.value(s("profile_id")).toString();
    m_profileName = o.value(s("profile_name")).toString();
    m_profileToken = o.value(s("profile_token")).toString();
    m_deviceId = o.value(s("device_id")).toString();
}

// The file holds sign-in tokens, so only the owner may read it. The
// permissions are set before anything is written.
void Api::save() const
{
    QDir().mkpath(QFileInfo(storePath()).path());
    QSaveFile f(storePath());
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFile::ReadOwner | QFile::WriteOwner)) {
        qWarning("Could not save the sign-in to %s", qPrintable(storePath()));
        return;
    }
    f.write(QJsonDocument(QJsonObject{
        {s("server"), m_server}, {s("access_token"), m_access}, {s("refresh_token"), m_refresh},
        {s("username"), m_username}, {s("profile_id"), m_profileId}, {s("profile_name"), m_profileName},
        {s("profile_token"), m_profileToken}, {s("device_id"), m_deviceId}}).toJson());
    f.commit();
}

QUrl Api::resolve(const QString &target) const
{
    if (target.isEmpty())
        return {};
    const QUrl url(target);
    if (!url.isRelative())
        return url;
    // Some fields carry the full path and others one relative to the API root.
    const QString path = target.startsWith(u'/') ? target : u'/' + target;
    return QUrl(m_server + (path.startsWith(kApiRoot + u'/') ? QString() : kApiRoot) + path);
}

Api::Result Api::parse(QNetworkReply *reply)
{
    Result r;
    r.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto doc = QJsonDocument::fromJson(reply->readAll());
    r.data = doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
    r.ok = r.status >= 200 && r.status < 300 && reply->error() == QNetworkReply::NoError;
    if (r.ok)
        return r;
    const auto o = doc.object();
    // The type may be a bare name or a URI that ends in one.
    r.type = o.value(s("type")).toString().section(u'/', -1);
    r.message = o.value(s("detail")).toString();
    if (r.message.isEmpty())
        r.message = o.value(s("title")).toString();
    if (r.status == 0) {
        r.message = reply->error() == QNetworkReply::OperationCanceledError
            ? tr("The server took too long to answer.")
            : tr("Can't reach the server: %1").arg(reply->errorString());
    } else if (r.message.isEmpty()) {
        r.message = tr("The server answered with an error (%1).").arg(r.status);
    }
    return r;
}

void Api::request(const QByteArray &method, const QString &path, const QJsonObject &body, Callback done)
{
    dispatch(method, path, body, std::move(done), Auth::Refreshing);
}

void Api::dispatch(const QByteArray &method, const QString &path, const QJsonObject &body, Callback done, Auth auth)
{
    QNetworkRequest req(resolve(path));
    req.setTransferTimeout(kTimeoutMs);
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("X-Silo-Device-Id", m_deviceId.toUtf8());
    req.setRawHeader("X-Silo-Device-Name", QSysInfo::machineHostName().toUtf8());
    req.setRawHeader("X-Silo-Device-Platform", "Linux");
    req.setRawHeader("X-Client-Name", "Komegura");
    req.setRawHeader("X-Client-Version", APP_VERSION);
    req.setRawHeader("X-Client-Platform", "Linux");
    req.setRawHeader("X-Silo-Client-Family", "desktop");
    const QString usedToken = auth == Auth::Anonymous ? QString() : m_access;
    const int session = m_session;
    if (!usedToken.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + usedToken.toUtf8());
    if (!usedToken.isEmpty() && !m_profileId.isEmpty())
        req.setRawHeader("X-Profile-Id", m_profileId.toUtf8());
    if (!usedToken.isEmpty() && !m_profileToken.isEmpty())
        req.setRawHeader("X-Profile-Token", m_profileToken.toUtf8());

    QByteArray payload;
    if (!body.isEmpty()) {
        req.setHeader(QNetworkRequest::ContentTypeHeader, s("application/json"));
        payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    }

    auto *reply = m_net.sendCustomRequest(req, method, payload);
    connect(reply, &QNetworkReply::finished, this, [=, this] {
        reply->deleteLater();
        const Result r = parse(reply);
        if (session != m_session)
            return done(r);
        if (r.status == 401 && auth == Auth::Refreshing && !usedToken.isEmpty()) {
            const auto retry = [=, this](bool ok) {
                if (ok)
                    dispatch(method, path, body, done, Auth::Once);
                else
                    done(r);
            };
            // Another request may have refreshed the token meanwhile.
            if (m_access != usedToken && !m_access.isEmpty())
                retry(true);
            else
                refresh(retry);
            return;
        }
        if (r.status == 403 && r.type == s("profile_verification_required") && !m_profileId.isEmpty())
            leaveProfile();
        done(r);
    });
}

// Refresh tokens rotate, so concurrent failures must share one refresh.
void Api::refresh(std::function<void(bool)> done)
{
    m_refreshWaiters.append(std::move(done));
    if (m_refreshing)
        return;
    m_refreshing = true;

    QNetworkRequest req(resolve(s("/auth/refresh")));
    req.setTransferTimeout(kTimeoutMs);
    req.setHeader(QNetworkRequest::ContentTypeHeader, s("application/json"));
    auto *reply = m_net.post(req, QJsonDocument(QJsonObject{{s("refresh_token"), m_refresh}}).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, session = m_session] {
        reply->deleteLater();
        if (session != m_session)
            return; // must not touch the sign-in that replaced this one
        const Result r = parse(reply);
        m_refreshing = false;
        if (r.ok)
            acceptTokens(r.data.toObject());
        const auto waiters = std::exchange(m_refreshWaiters, {});
        for (const auto &w : waiters)
            w(r.ok);
        // Only a 401 means the session is over; anything else may pass.
        if (r.status == 401) {
            clearSession();
            emit signedOut(tr("Your sign-in has expired. Sign in again."));
        }
    });
}

void Api::acceptTokens(const QJsonObject &t)
{
    m_access = t.value(s("access_token")).toString();
    m_refresh = t.value(s("refresh_token")).toString();
    const auto user = t.value(s("user")).toObject();
    if (!user.isEmpty())
        m_username = user.value(s("username")).toString();
    save();
    emit sessionChanged();
}

void Api::clearSession()
{
    m_access.clear();
    m_refresh.clear();
    m_username.clear();
    m_profileId.clear();
    m_profileName.clear();
    m_profileToken.clear();
    ++m_session;
    m_refreshing = false;
    const auto waiters = std::exchange(m_refreshWaiters, {});
    save();
    emit sessionChanged();
    for (const auto &w : waiters)
        w(false);
}

void Api::call(QJSValue done, const Result &r)
{
    if (!done.isCallable())
        return;
    const QJSValue res = done.call({QJSValue(r.ok), s_engine->toScriptValue(r.data.toVariant()),
                                    QJSValue(r.message), QJSValue(r.status)});
    if (res.isError())
        qWarning("%s:%d: %s", qPrintable(res.property(s("fileName")).toString()),
                 res.property(s("lineNumber")).toInt(), qPrintable(res.toString()));
}

void Api::get(const QString &path, const QJSValue &done)
{
    request("GET", path, {}, [done](const Result &r) { call(done, r); });
}

void Api::send(const QString &method, const QString &path, const QVariantMap &body, const QJSValue &done)
{
    request(method.toLatin1(), path, QJsonObject::fromVariantMap(body), [done](const Result &r) { call(done, r); });
}

void Api::connectTo(const QString &address, const QJSValue &done)
{
    QString text = address.trimmed();
    while (text.endsWith(u'/'))
        text.chop(1);
    if (!text.contains(s("://"))) {
        // A bare name on the public internet should not send a password in
        // clear text; a LAN address or a port usually has no certificate.
        const QString host = text.section(u':', 0, 0);
        const bool local = text.contains(u':') || !host.contains(u'.') || host.endsWith(s(".local"))
            || host.startsWith(s("192.168.")) || host.startsWith(s("10.")) || host.startsWith(s("172."));
        text = (local ? s("http://") : s("https://")) + text;
    }
    const QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || (url.scheme() != s("http") && url.scheme() != s("https"))) {
        call(done, {false, 0, {}, {}, tr("That doesn't look like a server address.")});
        return;
    }
    dispatch("GET", text + kApiRoot + s("/system/identity"), {}, [=, this](const Result &r) {
        Result out = r;
        if (r.ok && r.data.toObject().value(s("server_id")).toString().isEmpty()) {
            out.ok = false;
            out.message = tr("There is no Silo server at that address.");
        } else if (!r.ok && r.status == 404) {
            out.message = tr("There is no Silo server at that address, or it is too old.");
        }
        // The current server and sign-in stay until the new address has answered.
        if (out.ok && text != m_server) {
            logout();
            m_server = text;
            save();
            emit sessionChanged();
        }
        call(done, out);
    }, Auth::Anonymous);
}

void Api::login(const QString &username, const QString &password, const QJSValue &done)
{
    dispatch("POST", s("/auth/login"), {{s("username"), username}, {s("password"), password}}, [=, this](const Result &r) {
        if (r.ok) {
            logout(); // whoever was signed in until now
            acceptTokens(r.data.toObject());
        }
        call(done, r);
    }, Auth::Anonymous);
}

void Api::startDeviceLogin(const QJSValue &done)
{
    cancelDeviceLogin();
    dispatch("POST", s("/auth/device/start"),
            {{s("client_purpose"), s("device_login")},
             {s("device_name"), s("Komegura on ") + QSysInfo::machineHostName()},
             {s("device_platform"), s("Linux")}},
            [=, this](const Result &r) {
                if (r.ok) {
                    const auto o = r.data.toObject();
                    m_deviceCode = o.value(s("device_code")).toString();
                    m_devicePoll.start(qMax(2, o.value(s("interval")).toInt(5)) * 1000);
                }
                call(done, r);
            }, Auth::Anonymous);
}

void Api::pollDevice()
{
    const QString code = m_deviceCode;
    dispatch("POST", s("/auth/device/poll"), {{s("device_code"), code}}, [this, code](const Result &r) {
        if (code != m_deviceCode || code.isEmpty())
            return; // canceled or replaced meanwhile
        const auto o = r.data.toObject();
        const QString status = o.value(s("status")).toString();
        // A lost connection or a rate limit is not an answer; ask again.
        if (status == s("pending") || r.status == 0 || r.status == 429 || r.status >= 500) {
            m_devicePoll.start(qMax(2, o.value(s("poll_after")).toInt(5)) * 1000);
            return;
        }
        m_deviceCode.clear();
        const auto tokens = o.value(s("tokens")).toObject();
        if (status == s("approved") && !tokens.isEmpty()) {
            logout(); // whoever was signed in until now
            acceptTokens(tokens);
            emit deviceLoginFinished(true, {});
        } else {
            emit deviceLoginFinished(false, status == s("denied") ? tr("The sign-in was declined.")
                                          : status == s("expired") ? tr("The code expired. Try again.")
                                          : r.ok ? tr("The sign-in was canceled.") : r.message);
        }
    }, Auth::Anonymous);
}

void Api::cancelDeviceLogin()
{
    m_devicePoll.stop();
    if (!m_deviceCode.isEmpty())
        dispatch("POST", s("/auth/device/cancel"), {{s("device_code"), m_deviceCode}}, [](const Result &) {}, Auth::Anonymous);
    m_deviceCode.clear();
}

void Api::selectProfile(const QString &id, const QString &name, const QString &token)
{
    m_profileId = id;
    m_profileName = name;
    m_profileToken = token;
    save();
    emit sessionChanged();
}

void Api::leaveProfile()
{
    selectProfile({}, {}, {});
}

void Api::logout()
{
    if (!signedIn())
        return;
    dispatch("POST", s("/auth/logout"), {}, [](const Result &) {}, Auth::Once);
    clearSession();
}

void Api::signOut()
{
    logout();
    emit signedOut({});
}
