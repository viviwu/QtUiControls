/**
* @file
* @brief OmcConfig：加载 OMC 应用配置（菜单分组、模块 Schema、站点、账号、权限与示例数据）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

/// 侧边栏菜单分组（如「客户管理」包含多个模块）
struct OmcGroupDef {
    QString name;
    QStringList modules;
};

/// 登录站点
struct OmcSite {
    QString name;
    QString ip;
};

/// OMC 管理员账号
struct OmcUser {
    QString username;
    QString password;
    QString name;
    QString role;
};

/// 角色可配置的功能权限项
struct OmcPermission {
    QString category;
    QString name;
    int permissionId = 0;
};

/// 模块业务动作的接口定义（如重置密码、作废、权限配置）
struct OmcApiActionDef {
    QString method = QStringLiteral("PUT");
    QString path;
    QString specialUpdate;  ///< 附加到查询串的 special_update 值
    QJsonObject body;       ///< 请求体模板，值支持 $id / ${field} 占位
};

/**
 * @brief 模块与 OMS HTTP 接口的映射（omc.json 中每个模块的 "api" 块）
 *
 * 在线模式下由 OmcRemoteRepository 使用：列表查询走 listPath（字段过滤 → 查询参数，
 * 日期范围 → begin_date/end_date，无字段过滤时携带 offset/limit 分页）；新增 / 修改 /
 * 删除按配置的方法与路径调用；业务动作按 actions 模板构造请求。
 * 离线演示模式下同一份配置用于本地过滤（queryFields / dateRange / dateField）。
 */
struct OmcApiDef {
    bool enabled = false;
    QString listPath;
    QString createPath;
    QString createMethod = QStringLiteral("POST");
    QString updatePath;
    QString updateMethod = QStringLiteral("PUT");
    QString deletePath;
    QString deleteMethod = QStringLiteral("DELETE");
    QString updateSpecial;              ///< 修改时附加的 special_update 参数
    bool dateRange = false;             ///< 是否显示日期范围并携带 begin_date/end_date
    QString dateField;                  ///< 离线过滤使用的日期字段
    bool requireFilter = false;         ///< 在线模式必须填写至少一个条件字段才能查询（如 sec_info 的 stock_code）
    QStringList queryFields;            ///< 服务端支持的条件字段（显示为输入框）
    QHash<QString, QString> fixedQuery; ///< 固定查询参数（如 cust_id=-1）
    QJsonObject createDefaults;         ///< 新增时合并的默认值（支持 ${field} 占位）
    QHash<QString, OmcApiActionDef> actions; ///< 动作 id → 接口定义
};

/// 单个业务模块定义（菜单项 + 通用记录 Schema + 可用操作 + 接口映射）
struct OmcModuleDef {
    QString key;
    QString group;
    QString icon;
    bool canCreate = true;
    bool canEdit = true;
    bool canDelete = true;
    QStringList actions;
    OmcApiDef api;
    RecordSchema schema;
};

/**
 * @brief OMC 应用配置
 *
 * 由 config/omc.json 驱动：分组菜单、模块字段定义（RecordSchema）、登录站点与账号、
 * 角色权限清单，以及配套的示例数据文件 config/omc.seed.json。
 * 新增业务模块时只需在 omc.json 中追加分组项与模块 Schema，无需改动 C++。
 */
class OmcConfig {
public:
    QString appName = QStringLiteral("OMC");
    QString appTitle = QStringLiteral("CSP-OMC 运营运维管理端");
    QString appSubtitle;
    QString version;

    QList<OmcGroupDef> groups;
    QList<OmcSite> sites;
    QList<OmcUser> users;
    QHash<QString, QList<OmcPermission>> permissions; ///< 模块 key → 权限清单
    QList<OmcModuleDef> modules;
    QHash<QString, int> moduleIndex;                  ///< 模块 key → modules 下标
    QJsonObject seedData;                             ///< 模块 key → 示例记录数组

    QString configPath;
    QString configDir;

    static bool loadFromFile(const QString &path, OmcConfig *config, QString *error = nullptr);

    const OmcModuleDef *module(const QString &key) const;
    const OmcUser *authenticate(const QString &username, const QString &password) const;
    QString siteLabel(const OmcSite &site) const;
};
