/**
* @file
* @brief OmcFakeBackend：FAKE_DATA_MODE 下的本地模拟 OMS 接口后端
* @author wuxw
*/

#pragma once

#include <QHash>
#include <QJsonObject>
#include <QMultiMap>
#include <QString>

#include <memory>

class OmcConfig;
class OmcModuleDef;
class OmcStore;
class RecordRepository;

/**
 * @brief 本地模拟 OMS HTTP 接口（仅 FAKE_DATA_MODE 编译）
 *
 * OmcApiClient 在发出真实网络请求前调用本类，按 method/path/params 构造与 OMS 相同格式的
 * JSON 信封，再由 OmcApiClient 的统一响应解析流程解析。列表、筛选、分页、增删改与业务动作
 * 的数据都来自本地 RecordRepository（JsonRecordRepository + omc.seed.json 扩增样例）。
 */
class OmcFakeBackend {
public:
    OmcFakeBackend(const OmcConfig *config, const QString &dataDir, bool seed);
    ~OmcFakeBackend();

    QJsonObject handle(const QByteArray &method, const QString &path, const QJsonObject *body,
                       const QMultiMap<QString, QString> &params);
    void resetSession();

private:
    void prepareUniqueSeedIds(const QString &moduleKey, int idOffset);
    bool forcePatchRecord(const QString &moduleKey, qint64 id, const QJsonObject &patch, QString *error);
    QJsonObject handleLogin(const QJsonObject *body);
    QJsonObject handleList(const QString &path, const QMultiMap<QString, QString> &params);
    QJsonObject handleWrite(const QByteArray &method, const QString &path, const QJsonObject *body,
                            const QMultiMap<QString, QString> &params);
    QJsonObject handlePermissionCatalog() const;
    QJsonObject handleRolePermission(const QByteArray &method, const QJsonObject *body,
                                     const QMultiMap<QString, QString> &params);
    QJsonObject handleAdminUserRole(const QByteArray &method, const QJsonObject *body,
                                    const QMultiMap<QString, QString> &params);
    QJsonObject handleTradeUserRole(const QByteArray &method, const QJsonObject *body,
                                    const QMultiMap<QString, QString> &params);
    QJsonObject handleIndiTraderAccounts(const QMultiMap<QString, QString> &params);
    QJsonObject handleIndiTraderAccountLinks(const QByteArray &method, const QJsonObject *body);
    QJsonObject handleInstTraderAccountLinks(const QByteArray &method, const QJsonObject *body,
                                             const QMultiMap<QString, QString> &params);
    QJsonObject handleInstTraderVipLinks(const QByteArray &method, const QJsonObject *body,
                                         const QMultiMap<QString, QString> &params);

    const OmcModuleDef *moduleForList(const QString &path,
                                      const QMultiMap<QString, QString> &params) const;
    const OmcModuleDef *moduleForWrite(const QByteArray &method, const QString &path,
                                       const QJsonObject *body) const;
    const OmcModuleDef *activeRoleModule(qint64 roleId) const;
    const OmcModuleDef *activeTraderModule(qint64 traderId) const;
    RecordRepository *repository(const QString &moduleKey) const;

    const OmcConfig *m_config = nullptr;
    std::unique_ptr<OmcStore> m_localStore;
    QString m_dataDir;
    bool m_seed = true;
    QHash<QString, QString> m_lastModuleByPath;
    QString m_lastRoleModule;
    QString m_lastTraderModule;
};
