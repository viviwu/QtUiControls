/**
* @file
* @brief OmcStore：按模块懒加载 JSON 仓储与 RecordViewModel，首次打开时写入示例数据
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"

#include <QHash>
#include <QObject>
#include <QString>

class OmcApiClient;
class RecordRepository;
class RecordViewModel;
struct RecordQuery;
struct RecordPage;

/**
 * @brief OMC 数据存储中心（在线接口 / 离线演示双模式）
 *
 * 在线模式：设置 OmcApiClient 后，每个模块由 OmcRemoteRepository 直连 OMS HTTP 接口
 * （服务端过滤、分页与增删改）。
 * 离线演示模式：未设置客户端时，每个模块对应一个独立的 JSON 文件
 * （<dataDir>/<moduleKey>.json），使用框架的 JsonRecordRepository 持久化；
 * 数据文件不存在且允许写入示例数据时，自动导入 omc.seed.json 中对应模块的记录。
 */
class OmcStore : public QObject {
    Q_OBJECT
public:
    OmcStore(const OmcConfig *config, const QString &dataDir, bool seed,
             QObject *parent = nullptr);
    ~OmcStore() override;

    /// 设置接口客户端后切换为在线模式（必须在首次访问模块前调用）
    void setApiClient(OmcApiClient *client);
    bool isOnline() const { return m_client != nullptr; }
    OmcApiClient *apiClient() const { return m_client; }

    QString dataDir() const { return m_dataDir; }
    const OmcConfig *config() const { return m_config; }

    RecordRepository *repository(const QString &moduleKey);
    RecordViewModel *viewModel(const QString &moduleKey);

    /// 记录总数（只读统计，用于工作台概览；在线模式只发一次 limit=1 的查询）
    int count(const QString &moduleKey);
    /// 分页查询（工作台等只读展示优先使用，在线模式由接口 offset/limit 完成）
    RecordPage queryPage(const QString &moduleKey, const RecordQuery &query);
    /// 分页查询并直接返回本次错误信息（避免读取到上一次调用残留的 errorFor）
    RecordPage queryPage(const QString &moduleKey, const RecordQuery &query, QString *error);
    /// 读取全部记录（离线演示 / 兼容用途；在线模式会按接口上限一次拉取）
    QList<QJsonObject> records(const QString &moduleKey);

    QString lastError() const { return m_lastError; }
    QString errorFor(const QString &moduleKey) const { return m_errors.value(moduleKey); }

private:
    bool ensureOpen(const QString &moduleKey);

    const OmcConfig *m_config = nullptr;
    OmcApiClient *m_client = nullptr;
    QString m_dataDir;
    bool m_seed = true;
    QHash<QString, RecordRepository *> m_repositories;
    QHash<QString, RecordViewModel *> m_viewModels;
    QHash<QString, QString> m_errors;
    QString m_lastError;
};
