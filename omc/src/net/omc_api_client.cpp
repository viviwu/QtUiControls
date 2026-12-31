/**
* @file
* @brief OmcApiClient 实现
* @author wuxw
*/

#include "net/omc_api_client.h"

#include <QEventLoop>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

#ifdef FAKE_DATA_MODE
#include "app/omc_config.h"
#include "net/omc_fake_backend.h"
#endif

namespace {

/// 简化 Cookie 容器：忽略 Domain / Path / 过期时间，按名称覆盖保存（OMS 会话 Cookie 直接绑定 IP）
class OmcCookieJar : public QNetworkCookieJar {
public:
    explicit OmcCookieJar(QObject *parent = nullptr)
        : QNetworkCookieJar(parent)
    {
    }

    QList<QNetworkCookie> cookiesForUrl(const QUrl &) const override { return allCookies(); }
    void clearCookies() { setAllCookies(QList<QNetworkCookie>()); }

    bool setCookiesFromUrl(const QList<QNetworkCookie> &cookieList, const QUrl &) override
    {
        QList<QNetworkCookie> current = allCookies();
        for (const QNetworkCookie &cookie : cookieList) {
            bool replaced = false;
            for (int i = 0; i < current.size(); ++i) {
                if (current.at(i).name() == cookie.name()) {
                    current[i] = cookie;
                    replaced = true;
                    break;
                }
            }
            if (!replaced)
                current.append(cookie);
        }
        setAllCookies(current);
        return true;
    }
};

QString formatMac(const QNetworkInterface &iface)
{
    const QString raw = iface.hardwareAddress().trimmed().toUpper();
    if (raw.isEmpty() || raw == QLatin1String("00:00:00:00:00:00"))
        return QString();
    QString mac = raw;
    mac.replace(QLatin1Char(':'), QLatin1Char('-'));
    return mac;
}

} // namespace

QString OmcApiResponse::message() const
{
    if (!transportOk)
        return errMsg.isEmpty() ? QStringLiteral("网络请求失败") : errMsg;
    if (code == 0)
        return QString();
    if (code == -2 && errMsg.contains(QStringLiteral("no login"), Qt::CaseInsensitive))
        return QStringLiteral("登录会话已失效，请重新登录");
    if (!errMsg.isEmpty())
        return errMsg;
    return QStringLiteral("接口返回错误（code=%1）").arg(code);
}

OmcApiClient::OmcApiClient(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
    m_manager->setCookieJar(new OmcCookieJar(this));
}

OmcApiClient::~OmcApiClient() = default;

void OmcApiClient::setHost(const QString &ip, int port)
{
    m_host = ip.trimmed();
    m_port = port > 0 ? port : 9999;
}

QString OmcApiClient::baseUrl() const
{
    return QStringLiteral("http://%1:%2").arg(m_host).arg(m_port);
}

bool OmcApiClient::hasPermission(int permissionId) const
{
    return m_permissions.contains(permissionId);
}

OmcApiResponse OmcApiClient::login(const QString &username, const QString &password)
{
    logout();
    QJsonObject body;
    body.insert(QStringLiteral("username"), username);
    body.insert(QStringLiteral("password"), password);
    body.insert(QStringLiteral("auth_mac"), localMacAddress());
    body.insert(QStringLiteral("auth_ip"), localIpAddress());

    OmcApiResponse response = post(QStringLiteral("/login"), body);
    if (!response.ok()) {
        if (response.errMsg.isEmpty())
            response.errMsg = QStringLiteral("登录失败，请检查账号或密码");
        return response;
    }

    const QJsonObject info = response.data.isEmpty() ? QJsonObject() : response.data.first().toObject();
    m_username = info.value(QStringLiteral("username")).toString(username);
    m_displayName = info.value(QStringLiteral("name")).toString();
    m_permissions.clear();
    const QJsonArray permissionArray = info.value(QStringLiteral("user_permissions")).toArray();
    for (const QJsonValue &value : permissionArray)
        m_permissions.append(value.toInt());
    m_loggedIn = true;
    return response;
}

void OmcApiClient::logout()
{
    m_loggedIn = false;
    m_username.clear();
    m_displayName.clear();
    m_permissions.clear();
    if (auto *jar = static_cast<OmcCookieJar *>(m_manager->cookieJar()))
        jar->clearCookies();
#ifdef FAKE_DATA_MODE
    if (m_fake)
        m_fake->resetSession();
#endif
}

OmcApiResponse OmcApiClient::get(const QString &path, const QMultiMap<QString, QString> &params)
{
    return request(QByteArrayLiteral("GET"), path, nullptr, params);
}

OmcApiResponse OmcApiClient::post(const QString &path, const QJsonObject &body,
                                  const QMultiMap<QString, QString> &params)
{
    return request(QByteArrayLiteral("POST"), path, &body, params);
}

OmcApiResponse OmcApiClient::put(const QString &path, const QJsonObject &body,
                                 const QMultiMap<QString, QString> &params)
{
    return request(QByteArrayLiteral("PUT"), path, &body, params);
}

OmcApiResponse OmcApiClient::remove(const QString &path, const QMultiMap<QString, QString> &params)
{
    return request(QByteArrayLiteral("DELETE"), path, nullptr, params);
}

#ifdef FAKE_DATA_MODE
void OmcApiClient::enableFakeData(const OmcConfig *config, const QString &dataDir, bool seed)
{
    m_fake = std::make_unique<OmcFakeBackend>(config, dataDir, seed);
}
#endif

QString OmcApiClient::buildUrl(const QString &path, const QMultiMap<QString, QString> &params) const
{
    QString url = baseUrl() + path;
    if (!params.isEmpty()) {
        QUrlQuery query;
        for (auto it = params.constBegin(); it != params.constEnd(); ++it)
            query.addQueryItem(it.key(), it.value());
        url += QLatin1Char('?') + query.toString(QUrl::FullyEncoded);
    }
    return url;
}

OmcApiResponse OmcApiClient::request(const QByteArray &method, const QString &path,
                                     const QJsonObject *body,
                                     const QMultiMap<QString, QString> &params)
{
    OmcApiResponse response;
#ifdef FAKE_DATA_MODE
    if (m_fake) {
        const QJsonObject envelope = m_fake->handle(method, path, body, params);
        return parseResponse(QJsonDocument(envelope).toJson(QJsonDocument::Compact), 200);
    }
#endif
    if (m_host.isEmpty()) {
        response.errMsg = QStringLiteral("未配置站点地址");
        return response;
    }

    QNetworkRequest request{QUrl(buildUrl(path, params))};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QByteArray payload;
    if (body)
        payload = QJsonDocument(*body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = nullptr;
    if (method == "GET")
        reply = m_manager->get(request);
    else if (method == "POST")
        reply = m_manager->post(request, payload);
    else if (method == "PUT")
        reply = m_manager->put(request, payload);
    else if (method == "DELETE")
        reply = m_manager->deleteResource(request);
    else {
        response.errMsg = QStringLiteral("不支持的请求方法：%1").arg(QString::fromLatin1(method));
        return response;
    }

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(m_timeoutMs);
    loop.exec();

    if (!reply->isFinished()) {
        reply->abort();
        reply->deleteLater();
        response.errMsg = QStringLiteral("请求超时（%1 毫秒）").arg(m_timeoutMs);
        return response;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray bytes = reply->readAll();
    const QString networkError = reply->errorString();
    const bool networkOk = reply->error() == QNetworkReply::NoError;
    reply->deleteLater();

    if (bytes.trimmed().isEmpty()) {
        response.errMsg = networkOk ? QStringLiteral("服务端返回空响应（HTTP %1）").arg(httpStatus)
                                    : networkError;
        return response;
    }

    return parseResponse(bytes, httpStatus);
}

OmcApiResponse OmcApiClient::parseResponse(const QByteArray &bytes, int httpStatus)
{
    OmcApiResponse response;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        response.transportOk = true;
        response.code = -1;
        response.errMsg = QStringLiteral("响应解析失败（HTTP %1）").arg(httpStatus);
        return response;
    }

    response.transportOk = true;
    response.raw = document.object();
    response.code = response.raw.value(QStringLiteral("code")).toInt(-1);
    response.errMsg = response.raw.value(QStringLiteral("err_msg")).toString();
    response.data = response.raw.value(QStringLiteral("data")).toArray();
    response.itemCnt = response.raw.value(QStringLiteral("item_cnt")).toInt(response.data.size());
    response.allCnt = response.raw.contains(QStringLiteral("all_cnt"))
        ? response.raw.value(QStringLiteral("all_cnt")).toInt()
        : -1;

    if (response.code == -2 && response.errMsg.contains(QStringLiteral("no login"), Qt::CaseInsensitive))
        emit sessionExpired();
    return response;
}

QString OmcApiClient::localMacAddress()
{
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        if (iface.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;
        const QString mac = formatMac(iface);
        if (!mac.isEmpty())
            return mac;
    }
    return QString();
}

QString OmcApiClient::localIpAddress()
{
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        if (iface.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;
        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress address = entry.ip();
            if (address.protocol() == QAbstractSocket::IPv4Protocol && !address.isLoopback())
                return address.toString();
        }
    }
    return QString();
}
