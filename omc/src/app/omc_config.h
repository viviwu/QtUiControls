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
    int id = 0;             ///< /data/permission 的记录编号（配置中可缺省）
    QString category;
    QString name;
    QString info;           ///< 权限说明（接口返回或配置）
    int permissionId = 0;
    int state = 1;          ///< 1 正常 / 0 禁用
};

/// 模块业务动作的接口定义（如重置密码、作废、权限配置、用户角色授权）
struct OmcApiActionDef {
    QString method = QStringLiteral("PUT");
    QString path;
    QString specialUpdate;  ///< 附加到查询串的 special_update 值
    QJsonObject body;       ///< 请求体模板，值支持 $id / ${field} / $role_id_list 占位
    QString roleModule;     ///< roles 动作：候选角色所属模块（严格隔离管理员/交易员角色）
    QString userKey;        ///< roles 动作：提交请求体中的用户编号键（admin_user_id / trader_id）
    QString queryUserKey;   ///< roles 动作：查询已绑定角色时的用户编号键（adminuser_id / trader_id）
    QString label;          ///< 操作展示名称（缺省按动作编号回退）
    QString whenField;      ///< 条件显示字段（如 username）：仅当记录该字段匹配时在右键菜单出现
    QStringList whenPrefixes; ///< 字段值以任一前缀开头时显示（如 V / P 开头的交易员才显示资金账号绑定）
    bool whenNegate = false;  ///< true 表示不匹配前缀时显示
};

/// 关联记录定义（一对多 / 多对多）：行右键菜单的「新增 / 绑定解绑」动作与数量列双击查看
struct OmcLinkDef {
    QString id;             ///< 关联标识（如 products / traders / accounts / vips）
    QString action;         ///< 触发的动作 id（api.actions 中的键；为空表示仅用于数量列双击查看）
    QString module;         ///< 关联 / 候选记录所在模块（如 product / inst_trader / indi_acct / product_acct）
    QString foreignKey;     ///< 子模块中指向父记录的外键字段（如 institution_id / trader_username）
    QString parentField;    ///< 父记录中提供外键值的字段（缺省使用父记录 id）
    QString parentIdKey;    ///< 新增子记录时写入父记录 id 的字段（如 indi_acct 的 trader_id）
    QString countField;     ///< 父记录中的数量字段（如 cust_count / tradeuser_count / acc_count）
    QString idField = QStringLiteral("id"); ///< 候选记录主键字段（如 product_acct 的 id）
    QString boundField;     ///< 绑定关系字段（离线模式：值等于父 id 即已绑定，如 trader_id / leader_id）
    QStringList columns;    ///< 关联列表展示字段（缺省取模块 Schema 的表格列）
    QStringList clearFields; ///< 解除绑定时离线清空的字段（如 trader_username / trader_name）
    QHash<QString, QString> inherit; ///< 新增子记录时从父记录继承的字段：子字段 → 父字段
    QStringList immutableInEdit;     ///< 编辑子记录时只读展示、禁止修改的字段 key
    QString emptyHint;      ///< 关联列表为空时的提示文案
    QString title;          ///< 弹窗标题（如 新增/解除绑定、管理产品情况）
    bool create = false;    ///< 动作语义为「新增子记录」（如新增产品信息、新增绑定资金账户）
    bool bind = false;      ///< 动作语义为「绑定 / 解除绑定」（弹出可勾选列表）
    bool unbindOnly = false; ///< 绑定列表仅用于解除绑定（勾选待解除项，提交保留列表）
    // 绑定关系的在线接口（GET 查询候选 / PUT 提交绑定关系）
    QString queryPath;
    QString updatePath;
    QString updateSpecial;
    QString queryKey;       ///< 查询参数名（如 trader_id）
    QString updateKey;      ///< 提交父记录 id 的键（如 trader_id）
    QString listKey;        ///< 提交编号数组的键（如 account_id_list / leader_trade_id_list）
};

/// 关联子模块定义（如产品信息 → 产品资金账号）：用于行右键菜单维护一对多子记录
struct OmcChildDef {
    QString module;     ///< 子模块 key（通常为不出现在导航中的隐藏模块）
    QString foreignKey; ///< 子模块中指向本模块记录的外键字段（如 cust_id）
    QString countField; ///< 本模块记录中的子记录数量字段（如 acc_count）
    QString label;      ///< 子记录展示名称（如 资金账号）
    QHash<QString, QString> inherit; ///< 新增子记录时从父记录继承的字段：子字段 → 父字段
    QStringList immutableInEdit;     ///< 编辑子记录时只读展示、禁止修改的字段 key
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
    QString rbacCategory; ///< RBAC 类别：admin（管理用户/管理员角色）| trader（交易用户/交易员角色）
    bool canCreate = true;
    bool canEdit = true;
    bool canDelete = true;
    QStringList actions;
    bool refreshLast = false; ///< 右键菜单中「刷新表单」放在最后（如原版机构交易员）
    OmcApiDef api;
    OmcChildDef child; ///< 关联子模块（为空表示无子记录操作）
    QList<OmcLinkDef> links; ///< 关联记录（新增子记录 / 绑定解绑 / 数量列双击查看）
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
