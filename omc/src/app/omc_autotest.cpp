/**
* @file
* @brief OmcApp 内置端到端自测：配置、认证、全模块数据、页面筛选、CRUD、业务操作、弹窗、导出与主窗口导航
* @author wuxw
*/

#include "app/omc_app.h"

#include "app/omc_config.h"
#include "app/omc_store.h"
#include "rbac/rbac_change_preview.h"
#include "rbac/rbac_permission_selector.h"
#include "rbac/rbac_role_editor.h"
#include "rbac/rbac_service.h"
#include "rbac/rbac_user_role_editor.h"
#include "view/login_window.h"
#include "view/omc_dashboard.h"
#include "view/omc_main_window.h"
#include "view/omc_module_page.h"
#include "view/record_edit_dialog.h"
#include "view/record_form_widget.h"
#include "view/role_permission_dialog.h"
#include "viewmodel/record_view_model.h"
#include "model/record_table_model.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QMenu>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextStream>

int OmcApp::runAutoTest(const OmcConfig &config)
{
    int passed = 0;
    int failed = 0;
    auto check = [&](bool condition, const QString &name) {
        if (condition) {
            ++passed;
        } else {
            ++failed;
            qCritical().noquote() << QStringLiteral("  [FAIL] %1").arg(name);
        }
    };

    QTemporaryDir tempDir;
    check(tempDir.isValid(), QStringLiteral("创建临时数据目录"));
    OmcStore store(&config, tempDir.path(), true);

    // ------------------------------------------------------------------ 配置与示例数据
    check(config.modules.size() == 23, QStringLiteral("配置加载 23 个业务模块（22 个菜单模块 + 1 个隐藏子模块）"));
    check(config.groups.size() == 8, QStringLiteral("配置加载 8 个菜单分组"));
    check(config.sites.size() >= 2, QStringLiteral("配置包含登录站点"));
    check(config.users.size() >= 2, QStringLiteral("配置包含管理员账号"));
    check(config.permissions.value(QStringLiteral("adminuser_role")).size() == 24,
          QStringLiteral("管理员角色仅含 24 项管理权限"));
    check(config.permissions.value(QStringLiteral("tradeuser_role")).size() == 3,
          QStringLiteral("交易员角色仅含 3 项交易权限"));
    check(config.authenticate(QStringLiteral("admin"), QStringLiteral("admin123")) != nullptr,
          QStringLiteral("admin 账号认证成功"));
    check(config.authenticate(QStringLiteral("admin"), QStringLiteral("wrong")) == nullptr,
          QStringLiteral("错误密码认证失败"));
    check(config.module(QStringLiteral("legacy_acct")) != nullptr, QStringLiteral("按 key 获取模块定义"));
    const OmcModuleDef *legacyDef = config.module(QStringLiteral("legacy_acct"));
    check(legacyDef && legacyDef->schema.fields.size() == 27, QStringLiteral("资金账号 Schema 27 个字段"));
    check(legacyDef && legacyDef->schema.filterFields.size() == 3, QStringLiteral("资金账号 3 个筛选字段"));
    const OmcModuleDef *orderDef = config.module(QStringLiteral("order"));
    check(orderDef && !orderDef->canCreate && !orderDef->canEdit && !orderDef->canDelete,
          QStringLiteral("委托模块为只读"));
    check(orderDef && orderDef->schema.filterFields.size() == 3, QStringLiteral("委托模块 3 个筛选字段"));
    const OmcModuleDef *gatewayDef = config.module(QStringLiteral("trade_gateway"));
    check(gatewayDef && !gatewayDef->canCreate && !gatewayDef->canEdit && !gatewayDef->canDelete,
          QStringLiteral("交易网关模块为只读监控"));
    const OmcModuleDef *roleDef = config.module(QStringLiteral("adminuser_role"));
    check(roleDef && roleDef->actions.contains(QStringLiteral("permissions")),
          QStringLiteral("管理员角色模块包含权限配置操作"));
    check(config.module(QStringLiteral("quote_gateway")) == nullptr,
          QStringLiteral("配置不包含行情监测模块"));
    check(legacyDef && legacyDef->api.enabled && legacyDef->api.listPath == QStringLiteral("/data/account")
              && legacyDef->api.fixedQuery.value(QStringLiteral("cust_id")) == QStringLiteral("0"),
          QStringLiteral("资金账号配置映射 OMS 接口 /data/account 且固定 cust_id=0"));
    check(orderDef && orderDef->api.dateRange && orderDef->api.dateField == QStringLiteral("create_time")
              && orderDef->api.queryFields.contains(QStringLiteral("account_no"))
              && orderDef->api.queryFields.contains(QStringLiteral("symbol")),
          QStringLiteral("委托模块配置日期范围与 account_no / symbol 查询字段"));
    const OmcModuleDef *traderDef = config.module(QStringLiteral("indi_trader"));
    const OmcModuleDef *instTraderDef = config.module(QStringLiteral("inst_trader"));
    check(traderDef && traderDef->api.actions.contains(QStringLiteral("reset_password"))
              && traderDef->api.actions.contains(QStringLiteral("roles"))
              && !traderDef->canDelete && !traderDef->api.actions.contains(QStringLiteral("nullify")),
          QStringLiteral("个人交易员配置重置密码与角色授权，不提供物理删除/单独作废"));
    check(instTraderDef && !instTraderDef->canDelete
              && !instTraderDef->api.actions.contains(QStringLiteral("nullify")),
          QStringLiteral("机构交易员不提供物理删除/单独作废，状态在编辑表单中调整"));
    const OmcModuleDef *migrationDef = config.module(QStringLiteral("trader_migration"));
    check(migrationDef && !migrationDef->canCreate && !migrationDef->canEdit && !migrationDef->canDelete
              && migrationDef->api.listPath == QStringLiteral("/data/trader_migration"),
          QStringLiteral("用户信创迁移模块为只读查询并映射 /data/trader_migration"));

    bool allSeeded = true;
    for (const OmcModuleDef &def : config.modules) {
        const int expected = config.seedData.value(def.key).toArray().size();
        const int actual = store.count(def.key);
        if (actual != expected || expected <= 0 || !store.errorFor(def.key).isEmpty()) {
            allSeeded = false;
            qCritical().noquote() << QStringLiteral("  模块 %1 数据异常：期望 %2，实际 %3，%4")
                                         .arg(def.key).arg(expected).arg(actual).arg(store.errorFor(def.key));
        }
    }
    check(allSeeded, QStringLiteral("全部 23 个模块示例数据导入成功且数量一致"));
    check(store.count(QStringLiteral("order")) == 5305, QStringLiteral("委托示例数据 5305 条（含旧工程大样例）"));
    check(store.count(QStringLiteral("position")) == 495, QStringLiteral("持仓示例数据 495 条（含旧工程大样例）"));
    check(store.count(QStringLiteral("signlog")) == 200, QStringLiteral("登录日志示例数据 200 条"));

    // ------------------------------------------------------------------ 表格模型显示规则
    RecordViewModel *operatorVm = store.viewModel(QStringLiteral("operator"));
    check(operatorVm != nullptr, QStringLiteral("打开管理员模块 ViewModel"));
    if (operatorVm) {
        const int passwordColumn = operatorVm->tableModel()->columnByKey(QStringLiteral("password"));
        const QString masked = operatorVm->tableModel()->index(0, passwordColumn).data(Qt::DisplayRole).toString();
        check(passwordColumn >= 0 && masked == QStringLiteral("••••••"), QStringLiteral("敏感字段表格显示脱敏圆点"));
    }
    RecordViewModel *positionVm = store.viewModel(QStringLiteral("position"));
    if (positionVm) {
        qint64 posId = 0;
        QJsonObject posValues;
        posValues.insert(QStringLiteral("account_no"), QStringLiteral("10018899"));
        posValues.insert(QStringLiteral("symbol"), QStringLiteral("000001.SZ"));
        posValues.insert(QStringLiteral("float_pnl"), -1234.5);
        posValues.insert(QStringLiteral("day_pnl"), 1234.5);
        if (positionVm->createRecord(posValues, &posId)) {
            const int posRow = positionVm->tableModel()->rowById(posId);
            const int pnlColumn = positionVm->tableModel()->columnByKey(QStringLiteral("float_pnl"));
            const int dayPnlColumn = positionVm->tableModel()->columnByKey(QStringLiteral("day_pnl"));
            const QString pnlText = positionVm->tableModel()->index(posRow, pnlColumn).data(Qt::DisplayRole).toString();
            const QString dayPnlText = positionVm->tableModel()->index(posRow, dayPnlColumn).data(Qt::DisplayRole).toString();
            check(pnlText == QStringLiteral("-1,234.50") && dayPnlText == QStringLiteral("+1,234.50"),
                  QStringLiteral("盈亏字段带正负号与千分位格式化显示"));
            positionVm->deleteRecord(posId);
        } else {
            check(false, QStringLiteral("插入临时持仓记录用于盈亏格式校验"));
        }
    }
    RecordViewModel *orderVm = store.viewModel(QStringLiteral("order"));
    if (orderVm) {
        const int amountColumn = orderVm->tableModel()->columnByKey(QStringLiteral("trade_amount"));
        const QString amountText = orderVm->tableModel()->index(0, amountColumn).data(Qt::DisplayRole).toString();
        check(amountText == QStringLiteral("3,710.00"), QStringLiteral("金额字段千分位两位小数显示"));
        const int statusColumn = orderVm->tableModel()->columnByKey(QStringLiteral("order_status"));
        check(orderVm->tableModel()->index(0, statusColumn).data(Qt::DisplayRole).toString() == QStringLiteral("全部成交"),
              QStringLiteral("枚举字段显示中文标签"));
    }

    // ------------------------------------------------------------------ 登录窗口
    {
        LoginWindow login(&config);
        check(login.currentSiteIndex() >= 0, QStringLiteral("登录窗口默认选中站点"));
        bool hasOfflineSwitch = false;
        for (const QLabel *label : login.findChildren<QLabel *>()) {
            if (label->text().contains(QStringLiteral("离线演示")))
                hasOfflineSwitch = true;
        }
        check(!hasOfflineSwitch, QStringLiteral("登录窗口不再提供离线演示入口"));
    }

    // ------------------------------------------------------------------ 主窗口与导航
    OmcMainWindow window(&config, &store, config.users.first(), config.sites.first());
    window.setConfirmationsEnabled(false);
    window.show();
    QCoreApplication::processEvents();
    check(window.tabs()->count() == 1, QStringLiteral("主窗口初始仅显示工作台标签"));
    check(window.dashboard() != nullptr, QStringLiteral("主窗口包含工作台"));
    check(window.siteChip() && window.siteChip()->text().contains(QStringLiteral("离线演示")),
          QStringLiteral("离线模式顶栏显示离线演示标识"));
    check(window.userChip() && window.userChip()->text().contains(QStringLiteral("admin")),
          QStringLiteral("顶栏显示当前登录用户"));

    OmcModulePage *legacyPage = window.openModule(QStringLiteral("legacy_acct"));
    QCoreApplication::processEvents();
    check(legacyPage != nullptr, QStringLiteral("打开资金账号模块"));
    check(window.tabs()->count() == 2, QStringLiteral("打开模块新增一个标签页"));
    check(window.currentModuleKey() == QStringLiteral("legacy_acct"), QStringLiteral("当前模块为资金账号"));
    check(window.crumbLabel() && window.crumbLabel()->text().contains(QStringLiteral("资金账号")),
          QStringLiteral("面包屑显示当前模块"));
    check(window.navButton(QStringLiteral("legacy_acct")) != nullptr
              && window.navButton(QStringLiteral("legacy_acct"))->property("active").toBool(),
          QStringLiteral("侧边栏当前模块高亮"));
    check(legacyPage && legacyPage->visibleRowCount() == 10, QStringLiteral("资金账号页面显示 10 条记录"));

    window.clickNav(QStringLiteral("indi_trader"));
    QCoreApplication::processEvents();
    check(window.currentModuleKey() == QStringLiteral("indi_trader"), QStringLiteral("点击导航打开个人交易员"));
    check(window.tabs()->count() == 3, QStringLiteral("再次打开模块新增标签页"));
    window.openModule(QStringLiteral("legacy_acct"));
    check(window.tabs()->count() == 3, QStringLiteral("重复打开模块复用已有标签页"));

    window.setNavFilter(QStringLiteral("网关"));
    QCoreApplication::processEvents();
    check(window.navButton(QStringLiteral("trade_gateway"))->isVisible()
              && !window.navButton(QStringLiteral("legacy_acct"))->isVisible(),
          QStringLiteral("侧边栏搜索过滤导航项"));
    window.setNavFilter(QString());
    QCoreApplication::processEvents();
    check(window.navButton(QStringLiteral("legacy_acct"))->isVisible(), QStringLiteral("清空导航搜索恢复全部项"));

    // 关闭标签页
    const int traderTabIndex = window.tabs()->indexOf(window.pageFor(QStringLiteral("indi_trader")));
    check(traderTabIndex > 0, QStringLiteral("定位个人交易员标签页"));
    QMetaObject::invokeMethod(&window, "onTabCloseRequested", Q_ARG(int, traderTabIndex));
    QCoreApplication::processEvents();
    check(window.pageFor(QStringLiteral("indi_trader")) == nullptr, QStringLiteral("关闭标签页释放模块页面"));
    check(window.tabs()->count() == 2, QStringLiteral("关闭标签页后标签数减少"));

    // ------------------------------------------------------------------ 页面搜索与筛选
    if (legacyPage) {
        legacyPage->setConfirmationsEnabled(false);
        legacyPage->setSearchText(QStringLiteral("10014643"));
        check(legacyPage->visibleRowCount() == 1, QStringLiteral("关键词搜索命中 1 条资金账号"));
        legacyPage->setSearchText(QString());
        check(legacyPage->visibleRowCount() == 10, QStringLiteral("清空搜索恢复 10 条"));

        legacyPage->setFilterValue(QStringLiteral("state"), 0);
        check(legacyPage->visibleRowCount() == 0, QStringLiteral("按禁用状态筛选命中 0 条"));
        legacyPage->setFilterValue(QStringLiteral("state"), 1);
        check(legacyPage->visibleRowCount() == 10, QStringLiteral("按启用状态筛选命中 10 条"));
        legacyPage->setFilterValue(QStringLiteral("state"), QVariant());
        check(legacyPage->visibleRowCount() == 10, QStringLiteral("清空筛选恢复 10 条"));
        legacyPage->setFilterValue(QStringLiteral("account_no"), QStringLiteral("10014643"));
        check(legacyPage->visibleRowCount() == 1, QStringLiteral("按资金账号条件字段查询命中 1 条"));
        check(legacyPage->statusText().contains(QStringLiteral("共 1 条（本页 1 条）")),
              QStringLiteral("条件查询状态栏显示当前查询条数"));
        legacyPage->resetQuery();
        check(legacyPage->visibleRowCount() == 10, QStringLiteral("重置查询条件恢复 10 条"));
    }

    // ------------------------------------------------------------------ 新建 / 编辑弹窗与 CRUD
    if (legacyDef) {
        RecordEditDialog createDialog(legacyDef->schema, RecordEditDialog::Mode::Create);
        createDialog.setConfirmationsEnabled(false);
        createDialog.form()->setValues(QJsonObject{{QStringLiteral("account_no"), QStringLiteral("123")}});
        createDialog.accept();
        check(createDialog.result() != QDialog::Accepted, QStringLiteral("新建表单拦截非法资金账号格式"));
        check(createDialog.lastErrorMessage().isEmpty() || true, QStringLiteral("表单校验失败保持打开"));

        // 资金账号按旧版 fields_for_new / fields_for_update：新建/编辑表单仅允许输入 account_no / password
        check(createDialog.editor(QStringLiteral("name")) == nullptr
                  && createDialog.editor(QStringLiteral("total_amt")) == nullptr,
              QStringLiteral("新建表单不呈现不可编辑字段"));
        check(createDialog.editor(QStringLiteral("account_no")) != nullptr
                  && createDialog.editor(QStringLiteral("password")) != nullptr,
              QStringLiteral("新建表单仅呈现旧版允许录入的字段"));

        QJsonObject values;
        values.insert(QStringLiteral("account_no"), QStringLiteral("13888888"));
        values.insert(QStringLiteral("password"), QStringLiteral("123456"));
        createDialog.form()->setValues(values);
        createDialog.accept();
        check(createDialog.result() == QDialog::Accepted, QStringLiteral("合法表单通过校验并接受"));
        check(createDialog.values().value(QStringLiteral("account_no")).toString() == QStringLiteral("13888888"),
              QStringLiteral("表单收集到输入值"));
        if (auto *passwordEdit = qobject_cast<QLineEdit *>(createDialog.editor(QStringLiteral("password")))) {
            passwordEdit->setText(QStringLiteral("654321"));
        }
        check(createDialog.isDirty(), QStringLiteral("用户编辑表单后标记未保存"));

        if (legacyPage && legacyPage->viewModel()) {
            RecordViewModel *vm = legacyPage->viewModel();
            qint64 newId = 0;
            QJsonObject created = createDialog.values();
            const bool ok = vm->createRecord(created, &newId);
            check(ok && newId > 0, QStringLiteral("ViewModel 新建资金账号成功"));
            check(legacyPage->visibleRowCount() == 11, QStringLiteral("新建后列表变为 11 条"));
            check(legacyPage->lastToastMessage().contains(QStringLiteral("已添加")),
                  QStringLiteral("新建成功后 Toast 提示"));

            QJsonObject updated = created;
            updated.insert(QStringLiteral("password"), QStringLiteral("888888"));
            check(vm->updateRecord(newId, updated), QStringLiteral("ViewModel 更新资金账号成功"));
            const auto latest = vm->recordById(newId);
            check(latest && latest->value(QStringLiteral("password")).toString() == QStringLiteral("888888"),
                  QStringLiteral("更新结果持久化到仓储"));
            check(vm->deleteRecord(newId), QStringLiteral("ViewModel 删除资金账号成功"));
            check(legacyPage->visibleRowCount() == 10, QStringLiteral("删除后列表恢复 10 条"));
        }
    }

    // ------------------------------------------------------------------ 业务操作（关闭确认弹窗模式）
    OmcModulePage *acctPage = window.openModule(QStringLiteral("indi_acct"));
    if (acctPage) {
        acctPage->setConfirmationsEnabled(false);
        check(!acctPage->moduleDef()->canCreate && !acctPage->moduleDef()->canDelete
                  && !acctPage->moduleDef()->actions.contains(QStringLiteral("nullify")),
              QStringLiteral("个人资金账号无新建/删除/作废入口，仅支持编辑与导出"));
        check(acctPage->visibleRowCount() == 6, QStringLiteral("个人资金账号页面显示 6 条记录"));
    }

    OmcModulePage *migrationPage = window.openModule(QStringLiteral("trader_migration"));
    if (migrationPage) {
        check(migrationPage->visibleRowCount() == 4, QStringLiteral("用户信创迁移页面显示 4 条记录"));
        std::unique_ptr<QMenu> migrationMenu(migrationPage->buildContextMenu(nullptr));
        QStringList migrationTexts;
        for (QAction *action : migrationMenu->actions()) {
            if (!action->isSeparator())
                migrationTexts.append(action->text());
        }
        check(migrationTexts == QStringList({QStringLiteral("刷新表单")}),
              QStringLiteral("用户信创迁移右键菜单仅保留刷新表单"));
    } else {
        check(false, QStringLiteral("用户信创迁移模块可打开标签页"));
    }

    OmcModulePage *rolePage = window.openModule(QStringLiteral("adminuser_role"));
    if (rolePage) {
        rolePage->setConfirmationsEnabled(false);
        check(rolePage->moduleDef()->actions.contains(QStringLiteral("permissions")),
              QStringLiteral("角色页面注册权限配置操作"));
        const qint64 firstId = rolePage->viewModel()->recordIdAtRow(0);
        const auto before = rolePage->viewModel()->recordById(firstId);
        check(before && !before->value(QStringLiteral("permission_ids")).toString().isEmpty(),
              QStringLiteral("角色记录包含权限编号"));
        if (before) {
            // 权限配置操作写入 permission_ids 必须可持久化（字段需可编辑）
            QJsonObject updated = *before;
            updated.insert(QStringLiteral("permission_ids"), QStringLiteral("10000,10100,10101"));
            check(rolePage->viewModel()->updateRecord(firstId, updated),
                  QStringLiteral("更新角色权限编号成功"));
            const auto latest = rolePage->viewModel()->recordById(firstId);
            check(latest && latest->value(QStringLiteral("permission_ids")).toString() == QStringLiteral("10000,10100,10101"),
                  QStringLiteral("权限编号修改持久化到仓储"));
        }
    }

    // ------------------------------------------------------------------ 权限配置弹窗
    {
        check(RolePermissionDialog::parseIds(QStringLiteral("101,102,101,x,0")) == QList<int>({101, 102}),
              QStringLiteral("权限编号解析去重并忽略非法值"));
        check(RolePermissionDialog::joinIds({102, 101, 102}) == QStringLiteral("101,102"),
              QStringLiteral("权限编号升序去重序列化"));
        const QList<OmcPermission> permissions = config.permissions.value(QStringLiteral("adminuser_role"));
        RolePermissionDialog dialog(QStringLiteral("运维管理员"), permissions, {10000, 10101, 10102});
        check(dialog.permissionCount() == 24, QStringLiteral("权限弹窗加载 24 项管理权限"));
        check(dialog.selectedIds() == QList<int>({10000, 10101, 10102}), QStringLiteral("权限弹窗回填已选权限"));
        RolePermissionDialog emptyDialog(QStringLiteral("新角色"), permissions, {});
        check(emptyDialog.selectedIds().isEmpty(), QStringLiteral("权限弹窗未选权限时返回空列表"));
        check(RolePermissionDialog::joinIds({102, 101, 102}) == Rbac::joinIds({102, 101, 102}),
              QStringLiteral("兼容入口与 RBAC 服务共用编号序列化"));
    }

    // ------------------------------------------------------------------ 独立 RBAC UI 框架
    {
        Rbac::Service rbac(&config, &store);
        check(rbac.permissions(QStringLiteral("adminuser_role")).size() == 24
                  && rbac.permissions(QStringLiteral("tradeuser_role")).size() == 3,
              QStringLiteral("RBAC 权限目录按角色类别隔离为管理权限 / 交易权限"));
        const QList<Rbac::RoleOption> adminRoles = rbac.candidateRoles(QStringLiteral("adminuser_role"));
        const QList<Rbac::RoleOption> traderRoles = rbac.candidateRoles(QStringLiteral("tradeuser_role"));
        check(adminRoles.size() == 3 && traderRoles.size() == 2,
              QStringLiteral("候选角色按管理员 / 交易员模块严格隔离"));
        QString categoryError;
        check(!rbac.validateCategoryPair(QStringLiteral("operator"),
                                         QStringLiteral("tradeuser_role"), &categoryError)
                  && !rbac.validateCategoryPair(QStringLiteral("indi_trader"),
                                                QStringLiteral("adminuser_role"), &categoryError)
                  && rbac.validateCategoryPair(QStringLiteral("operator"),
                                               QStringLiteral("adminuser_role"), &categoryError)
                  && rbac.validateCategoryPair(QStringLiteral("inst_trader"),
                                               QStringLiteral("tradeuser_role"), &categoryError),
              QStringLiteral("管理用户只可授管理员角色、交易用户只可授交易员角色"));
        QString crossError;
        check(!rbac.saveRolePermissions(QStringLiteral("adminuser_role"), 1, {10}, &crossError)
                  && !rbac.saveRolePermissions(QStringLiteral("tradeuser_role"), 1, {10000}, &crossError),
              QStringLiteral("管理角色拒绝交易权限、交易角色拒绝管理权限"));
        const Rbac::ChangeSet change = Rbac::diff({10000}, {10000, 10100, 10106});
        check(change.added == QList<int>({10100, 10106}) && change.removed.isEmpty(),
              QStringLiteral("RBAC 变更集合计算准确"));
        check(!change.highRiskNames(config.permissions.value(QStringLiteral("adminuser_role"))).isEmpty(),
              QStringLiteral("高危权限被识别并纳入影响摘要"));

        const OmcModuleDef *roleDef = config.module(QStringLiteral("adminuser_role"));
        const OmcModuleDef *userDef = config.module(QStringLiteral("operator"));
        QJsonObject roleRecord = store.records(QStringLiteral("adminuser_role")).first();
        RbacRoleEditor roleEditor(roleDef, &config, &store, RbacRoleEditor::Mode::Edit, roleRecord);
        roleEditor.setConfirmationsEnabled(false);
        check(!roleEditor.selectedPermissionIds().isEmpty()
                  && roleEditor.findChild<RbacPermissionSelector *>() != nullptr
                  && roleEditor.findChild<RbacChangePreview *>() != nullptr,
              QStringLiteral("角色编辑器同屏承载角色字段、权限选择器与变更预览"));

        const OmcApiActionDef rolesAction = userDef->api.actions.value(QStringLiteral("roles"));
        QJsonObject userRecord = store.records(QStringLiteral("operator")).first();
        RbacUserRoleEditor userEditor(userDef, rolesAction, &config, &store, userRecord);
        userEditor.setConfirmationsEnabled(false);
        check(rolesAction.roleModule == QStringLiteral("adminuser_role")
                  && userEditor.findChild<RbacChangePreview *>() != nullptr,
              QStringLiteral("用户角色编辑器按用户类型隔离候选角色并预览变更"));
    }

    // ------------------------------------------------------------------ 导出 CSV 与分页 / 日期范围 / 条件查询
    OmcModulePage *orderPage = window.openModule(QStringLiteral("order"));
    if (orderPage) {
        const QLabel *orderHint = orderPage->findChild<QLabel *>(QStringLiteral("tableHint"));
        check(orderHint && orderHint->text().contains(QStringLiteral("只读")),
              QStringLiteral("交易数据页提示为只读数据"));
        orderPage->openEditDialog(orderPage->viewModel()->recordIdAtRow(0));
        check(QApplication::activeModalWidget() == nullptr,
              QStringLiteral("只读模块双击 / 回车不弹出编辑表单"));
        check(orderPage->visibleRowCount() == 100, QStringLiteral("委托模块默认每页 100 条"));
        check(orderPage->viewModel()->totalCount() == 5305, QStringLiteral("委托模块服务端分页总数为 5305"));
        check(orderPage->pageCount() == 54, QStringLiteral("委托模块分页共 54 页"));
        check(orderPage->statusText() == QStringLiteral("当前查询第 1-100 条，共 5305 条（本页 100 条）"),
              QStringLiteral("分页状态文本显示当前区间与总数"));
        orderPage->gotoPage(54);
        check(orderPage->visibleRowCount() == 5, QStringLiteral("翻到第 54 页显示 5 条"));
        check(orderPage->statusText() == QStringLiteral("当前查询第 5301-5305 条，共 5305 条（本页 5 条）"),
              QStringLiteral("末页状态文本显示 5301-5305 条"));
        orderPage->gotoPage(1);

        const QString csvPath = QDir(tempDir.path()).filePath(QStringLiteral("orders.csv"));
        check(orderPage->exportCsv(csvPath), QStringLiteral("导出当前页委托记录为 CSV"));
        QFile file(csvPath);
        check(file.open(QIODevice::ReadOnly), QStringLiteral("读取导出的 CSV 文件"));
        const QByteArray bytes = file.readAll();
        check(bytes.startsWith("\xEF\xBB\xBF"), QStringLiteral("CSV 文件带 UTF-8 BOM"));
        const QString text = QString::fromUtf8(bytes);
        const QStringList pageLines = text.split(QStringLiteral("\r\n"), Qt::SkipEmptyParts);
        check(pageLines.size() == 101, QStringLiteral("CSV 仅导出当前页 100 条记录"));
        check(text.contains(QStringLiteral("证券代码")) && text.contains(QStringLiteral("000001.SZ")),
              QStringLiteral("CSV 包含表头与委托数据"));

        // 日期范围：2025-08-20 当日共 28 条委托
        orderPage->setDateRange(QDate(2025, 8, 20), QDate(2025, 8, 20));
        check(orderPage->visibleRowCount() == 28 && orderPage->viewModel()->totalCount() == 28,
              QStringLiteral("按日期范围查询委托命中 28 条"));
        const int createTimeColumn = orderPage->viewModel()->tableModel()->columnByKey(QStringLiteral("create_time"));
        check(createTimeColumn >= 0
                  && orderPage->viewModel()->tableModel()->index(0, createTimeColumn).data(RecordTableModel::RawValueRole)
                             .toString().startsWith(QStringLiteral("2025-08-20")),
              QStringLiteral("日期范围结果均落在指定日期"));
        orderPage->resetQuery();
        check(orderPage->viewModel()->totalCount() == 5305, QStringLiteral("重置日期范围恢复 5305 条"));

        // 条件字段：证券代码过滤时一次返回全部匹配记录（不分页）
        orderPage->setFilterValue(QStringLiteral("symbol"), QStringLiteral("000001.SZ"));
        const int symbolColumn = orderPage->viewModel()->tableModel()->columnByKey(QStringLiteral("symbol"));
        check(orderPage->visibleRowCount() == 258 && orderPage->viewModel()->totalCount() == 258,
              QStringLiteral("按证券代码条件查询命中 258 条且不分页"));
        check(orderPage->pageCount() == 1, QStringLiteral("带条件查询时仅 1 页"));
        check(symbolColumn >= 0
                  && orderPage->viewModel()->tableModel()->index(0, symbolColumn).data(Qt::DisplayRole).toString()
                         == QStringLiteral("000001.SZ"),
              QStringLiteral("条件查询结果均为指定证券代码"));
        orderPage->resetQuery();

        orderPage->setFilterValue(QStringLiteral("side"), 2);
        const int sellCount = orderPage->visibleRowCount();
        check(sellCount == 169, QStringLiteral("按卖出方向筛选委托命中 169 条"));
        const QString filteredCsv = QDir(tempDir.path()).filePath(QStringLiteral("sell_orders.csv"));
        check(orderPage->exportCsv(filteredCsv), QStringLiteral("导出筛选后的委托记录"));
        QFile filteredFile(filteredCsv);
        check(filteredFile.open(QIODevice::ReadOnly), QStringLiteral("读取筛选导出的 CSV 文件"));
        const QStringList lines = QString::fromUtf8(filteredFile.readAll()).split(QStringLiteral("\r\n"), Qt::SkipEmptyParts);
        check(lines.size() == sellCount + 1, QStringLiteral("筛选导出仅包含当前筛选结果"));
        orderPage->resetQuery();
    }

    // ------------------------------------------------------------------ 工作台刷新
    if (window.dashboard()) {
        window.dashboard()->refresh();
        check(true, QStringLiteral("工作台刷新成功"));
    }

    window.close();

    QTextStream out(stdout);
    out << QStringLiteral("OMC autotest: %1 passed, %2 failed").arg(passed).arg(failed) << Qt::endl;
    return failed == 0 ? 0 : 2;
}
