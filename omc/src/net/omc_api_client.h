/**
* @file
* @brief OmcApiClient：OMS HTTP 接口客户端（Cookie 会话、同步请求、登录与权限解析）
* @author wuxw
*/

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMultiMap>
#include <QObject>
#include <QString>

#include <memory>

class QNetworkAccessManager;
class QNetworkReply;
class OmcConfig;
class OmcFakeBackend;

/// 一次 OMS HTTP 接口调用的结果
struct OmcApiResponse {
    bool transportOk = false; ///< 网络层是否成功收到响应
    int code = -1;            ///< 业务返回码（0 成功；-2 未登录；-3 账号或密码错误…）
    QString errMsg;           ///< 服务端错误信息或网络错误描述
    QJsonArray data;          ///< 记录数组
    int allCnt = -1;          ///< all_cnt：满足条件的总条数（服务端未返回时为 -1）
    int itemCnt = 0;          ///< item_cnt：本次返回的条数
    QJsonObject raw;          ///< 原始响应对象

    bool ok() const { return transportOk && code == 0; }
    /// 面向用户的错误描述
    QString message() const;
};

/**
 * @brief OMS HTTP 接口客户端
 *
 * 对应测试/生产环境 OMS 的 HTTP 服务（http://<ip>:9999）：
 *  - POST /login 携带 {username, password, auth_mac, auth_ip}，成功后服务端通过 Set-Cookie 下发会话；
 *  - 业务接口统一返回信封 {code, data, item_cnt, err_msg, all_cnt?}；
 *  - 请求采用「事件循环等待 + 超时」的同步封装，便于复用同步的仓储 / 表单流程。
 */
class OmcApiClient : public QObject {
    Q_OBJECT
public:
    explicit OmcApiClient(QObject *parent = nullptr);
    ~OmcApiClient() override;

    void setHost(const QString &ip, int port = 9999);
    QString host() const { return m_host; }
    int port() const { return m_port; }
    QString baseUrl() const;

    /// 登录：成功后保存会话 Cookie、当前用户与权限清单
    OmcApiResponse login(const QString &username, const QString &password);
    void logout();
    bool isLoggedIn() const { return m_loggedIn; }

    QString username() const { return m_username; }
    QString displayName() const { return m_displayName; }
    QList<int> permissions() const { return m_permissions; }
    bool hasPermission(int permissionId) const;

    OmcApiResponse get(const QString &path, const QMultiMap<QString, QString> &params = {});
    OmcApiResponse post(const QString &path, const QJsonObject &body,
                        const QMultiMap<QString, QString> &params = {});
    OmcApiResponse put(const QString &path, const QJsonObject &body,
                       const QMultiMap<QString, QString> &params = {});
    OmcApiResponse remove(const QString &path, const QMultiMap<QString, QString> &params = {});

#ifdef FAKE_DATA_MODE
    /// 编译期 FAKE_DATA_MODE：用本地 RecordRepository 生成模拟 OMS 响应，不发起网络请求
    void enableFakeData(const OmcConfig *config, const QString &dataDir, bool seed);
#endif

signals:
    /// 接口返回「no login」时发出，提示上层重新登录
    void sessionExpired();

private:
    OmcApiResponse request(const QByteArray &method, const QString &path, const QJsonObject *body,
                           const QMultiMap<QString, QString> &params);
    OmcApiResponse parseResponse(const QByteArray &bytes, int httpStatus);
    QString buildUrl(const QString &path, const QMultiMap<QString, QString> &params) const;
    static QString localMacAddress();
    static QString localIpAddress();

    QNetworkAccessManager *m_manager = nullptr;
    QString m_host;
    int m_port = 9999;
    bool m_loggedIn = false;
    QString m_username;
    QString m_displayName;
    QList<int> m_permissions;
    int m_timeoutMs = 12000;
#ifdef FAKE_DATA_MODE
    std::unique_ptr<OmcFakeBackend> m_fake;
#endif
};
