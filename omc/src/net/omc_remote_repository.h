/**
* @file
* @brief OmcRemoteRepository：把 OMS HTTP 接口适配为通用记录仓储（服务端过滤 / 分页 / 增删改 / 业务动作）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"
#include "storage/record_repository.h"

#include <QJsonObject>
#include <QMultiMap>
#include <QString>

class OmcApiClient;
struct OmcApiResponse;

/**
 * @brief 远程记录仓储（OMS HTTP）
 *
 * 继承 RecordRepository，把通用记录查询映射到 OMS 接口：
 *  - queryPage：fixedQuery + 日期范围（begin_date/end_date）+ 字段条件作为查询参数；
 *    无字段条件时携带 offset/limit 做服务端分页，服务端返回 all_cnt 作为总条数；
 *  - insert / update / delete：按 OmcApiDef 配置的方法与路径调用；
 *  - executeAction：按动作模板（$id / ${field} / $password 等占位）构造请求；
 *  - 服务端返回的原始记录会按 RecordSchema 归一化（数字时间戳 → ISO 8601、
 *    数组字段 → 逗号拼接、枚举 / 布尔 / 浮点类型对齐、密码字段脱敏置空）。
 */
class OmcRemoteRepository : public RecordRepository {
public:
    OmcRemoteRepository(OmcApiClient *client, const OmcApiDef &api);
    ~OmcRemoteRepository() override = default;

    RecordPage queryPage(const RecordQuery &query, QString *error = nullptr) const override;

    const OmcApiDef &api() const { return m_api; }
    QString moduleKey() const { return m_moduleKey; }

    /// 执行业务动作（请求体模板占位由 context 提供：id / password / permission_id_list / 字段值）
    bool executeAction(const QString &actionId, const QJsonObject &record, const QJsonObject &context,
                       QString *error = nullptr, QJsonObject *response = nullptr);

    /// 读取角色当前已配置的权限编号（GET /data/role_permission?role_id=）
    QList<int> fetchRolePermissionIds(qint64 roleId, QString *error = nullptr) const;
    /// 读取系统全部权限定义（GET /data/permission），失败时不填充 out 并返回错误
    bool fetchAllPermissions(QList<OmcPermission> *out, QString *error = nullptr) const;
    /// 读取用户已绑定的角色编号（GET /data/adminuser_role?adminuser_id= 或 /data/tradeuser_role?trader_id=）
    QList<int> fetchBoundRoleIds(qint64 userId, const QString &path, const QString &queryKey,
                                 QString *error = nullptr) const;

protected:
    bool openStorage(const QString &location, QString *error) override;
    void closeStorage() override;
    QList<QJsonObject> query(const QString &keyword, QString *error) const override;
    std::optional<QJsonObject> fetch(qint64 id, QString *error) const override;
    std::optional<qint64> insertRecord(const QJsonObject &record, QString *error) override;
    bool updateRecord(const QJsonObject &record, QString *error) override;
    bool deleteRecord(qint64 id, QString *error) override;
    int countRecords(QString *error) const override;
    /// 远程写入后不按主键整表回读，直接返回提交内容（分页/查询仍由接口完成）
    bool readBackAfterWrite() const override { return false; }

private:
    QMultiMap<QString, QString> buildParams(const RecordQuery &query, bool paging) const;
    QJsonObject normalizeApiRecord(const QJsonObject &raw) const;
    QJsonObject buildWriteBody(const QJsonObject &record, bool forCreate) const;
    QJsonObject buildActionBody(const QJsonObject &templ, const QJsonObject &context) const;
    QJsonValue substitute(const QJsonValue &value, const QJsonObject &context) const;
    OmcApiResponse send(const QString &method, const QString &path, const QJsonObject *body,
                        const QMultiMap<QString, QString> &params) const;
    QString describe(const OmcApiResponse &response) const;
    QList<QJsonObject> fetchAllRows(QString *error) const;

    OmcApiClient *m_client = nullptr;
    OmcApiDef m_api;
    QString m_moduleKey;
};
