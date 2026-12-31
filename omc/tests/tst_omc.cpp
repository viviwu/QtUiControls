/**
* @file
* @brief OMC 单元测试：配置加载、示例数据、仓储 CRUD、显示规则、权限编号与登录认证
* @author wuxw
*/

#include "app/omc_config.h"
#include "app/omc_store.h"
#include "model/record_table_model.h"
#include "model/record_validator.h"
#include "net/omc_api_client.h"
#include "net/omc_remote_repository.h"
#include "rbac/rbac_change_preview.h"
#include "rbac/rbac_permission_selector.h"
#include "rbac/rbac_role_editor.h"
#include "rbac/rbac_service.h"
#include "rbac/rbac_user_role_editor.h"
#include "storage/record_repository.h"
#include "view/child_record_picker.h"
#include "view/login_window.h"
#include "view/omc_module_page.h"
#include "view/omc_theme.h"
#include "view/record_edit_dialog.h"
#include "view/record_form_widget.h"
#include "view/role_permission_dialog.h"
#include "viewmodel/record_view_model.h"

#include <QAction>
#include <QDir>
#include <QGuiApplication>
#include <QJsonArray>
#include <QMenu>
#include <QLabel>
#include <QPushButton>
#include <QStyleHints>
#include <QLineEdit>
#include <QJsonObject>
#include <QRegularExpressionValidator>
#include <QTemporaryDir>
#include <QtTest>
#include <QValidator>
#include <QWidget>
#include <memory>

class TestOmc : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void configLoadsAllModules();
    void seedDataImportedForEveryModule();
    void repositoryCrudRoundTrip();
    void queryPaginationAndFilters();
    void apiDefinitionsLoaded();
    void tableDisplayRules();
    void tableColumnsMatchLegacy();
    void formFieldsFollowLegacyRules();
    void fieldVisibilityControlsTableAndForms();
    void legacyFieldValidationRules();
    void productChildAccounts();
    void formLabelAndFieldSizing();
    void themeDualPalettes();
    void permissionIdHelpers();
    void rbacFramework();
    void loginAuthentication();
#ifdef FAKE_DATA_MODE
    void fakeApiWorkflow();
#endif

private:
    OmcConfig m_config;
};

void TestOmc::initTestCase()
{
    QString error;
    QVERIFY2(OmcConfig::loadFromFile(QStringLiteral(OMC_CONFIG_PATH), &m_config, &error),
             qPrintable(error));
}

void TestOmc::configLoadsAllModules()
{
    QCOMPARE(m_config.modules.size(), 23);
    QCOMPARE(m_config.groups.size(), 8);
    QVERIFY(m_config.module(QStringLiteral("legacy_acct")) != nullptr);
    const OmcModuleDef *product = m_config.module(QStringLiteral("product"));
    QVERIFY(product != nullptr);
    QCOMPARE(product->child.module, QStringLiteral("product_acct"));
    QCOMPARE(product->child.foreignKey, QStringLiteral("cust_id"));
    QCOMPARE(product->child.countField, QStringLiteral("acc_count"));
    QCOMPARE(product->api.actions.value(QStringLiteral("child_create")).label,
             QStringLiteral("新增产品资金账号"));
    QVERIFY(m_config.module(QStringLiteral("product_acct")) != nullptr);
    QVERIFY(!m_config.module(QStringLiteral("legacy_acct"))->actions.contains(QStringLiteral("roles")));
    QVERIFY(!m_config.module(QStringLiteral("indi_acct"))->actions.contains(QStringLiteral("roles")));
    QCOMPARE(m_config.module(QStringLiteral("inst_trader"))->schema.title,
             QStringLiteral("机构交易员"));
    QVERIFY(m_config.module(QStringLiteral("market_gateway")) != nullptr);
    QVERIFY(m_config.module(QStringLiteral("quote_gateway")) == nullptr);
    QVERIFY(m_config.module(QStringLiteral("trader_migration")) != nullptr);

    const OmcModuleDef *legacy = m_config.module(QStringLiteral("legacy_acct"));
    QVERIFY(legacy != nullptr);
    QCOMPARE(legacy->schema.fields.size(), 27);
    QCOMPARE(legacy->schema.filterFields.size(), 3);
    QVERIFY(!legacy->canCreate && legacy->canEdit && !legacy->canDelete);

    const OmcModuleDef *order = m_config.module(QStringLiteral("order"));
    QVERIFY(order != nullptr);
    QVERIFY(!order->canCreate && !order->canEdit && !order->canDelete);

    const OmcModuleDef *gateway = m_config.module(QStringLiteral("trade_gateway"));
    QVERIFY(gateway != nullptr);
    QVERIFY(!gateway->canCreate && !gateway->canEdit && !gateway->canDelete);

    const OmcModuleDef *role = m_config.module(QStringLiteral("adminuser_role"));
    QVERIFY(role != nullptr);
    QVERIFY(role->actions.contains(QStringLiteral("permissions")));
    QCOMPARE(m_config.permissions.value(QStringLiteral("adminuser_role")).size(), 24);
    QCOMPARE(m_config.permissions.value(QStringLiteral("tradeuser_role")).size(), 3);

    // 与旧版 OMC 对齐：列顺序 / 列名覆盖 / 条件动作 / 关联定义
    QCOMPARE(legacy->schema.tableFields().first().key, QStringLiteral("account_no"));
    QCOMPARE(legacy->schema.tableFields().last().key, QStringLiteral("id"));
    QCOMPARE(legacy->schema.field(QStringLiteral("total_amt"))->name, QStringLiteral("所有资金"));
    QCOMPARE(m_config.module(QStringLiteral("operator"))->schema.tableFields().first().key,
             QStringLiteral("username"));
    QCOMPARE(m_config.module(QStringLiteral("indi_acct"))->schema.tableFields().first().key,
             QStringLiteral("trader_username"));
    QCOMPARE(m_config.module(QStringLiteral("position"))->schema.tableFields().size(), 17);
    QCOMPARE(m_config.module(QStringLiteral("order"))->schema.tableFields().size(), 19);
    QCOMPARE(m_config.module(QStringLiteral("order"))->schema.field(QStringLiteral("account_no"))->name,
             QStringLiteral("账户号码"));

    const OmcModuleDef *instTrader = m_config.module(QStringLiteral("inst_trader"));
    QVERIFY(instTrader != nullptr);
    QVERIFY(instTrader->refreshLast);
    QCOMPARE(instTrader->links.size(), 2);
    QVERIFY(instTrader->api.actions.value(QStringLiteral("bind_accounts")).whenField
            == QStringLiteral("username"));
    QCOMPARE(instTrader->api.actions.value(QStringLiteral("bind_accounts")).whenPrefixes,
             QStringList({QStringLiteral("V"), QStringLiteral("P")}));
    QVERIFY(instTrader->api.actions.value(QStringLiteral("bind_vips")).whenNegate);
    QCOMPARE(instTrader->api.actions.value(QStringLiteral("reset_password")).body.value(QStringLiteral("password")).toString(),
             QStringLiteral("123321"));

    const OmcModuleDef *institution = m_config.module(QStringLiteral("institution"));
    QCOMPARE(institution->links.size(), 2);
    QCOMPARE(institution->links.at(0).columns, QStringList({QStringLiteral("name"), QStringLiteral("cust_code"),
                                                             QStringLiteral("state")}));
    QVERIFY(institution->links.at(0).emptyHint.contains(QStringLiteral("产品信息")));

    const OmcModuleDef *indiTrader = m_config.module(QStringLiteral("indi_trader"));
    QCOMPARE(indiTrader->links.size(), 2);
    QVERIFY(indiTrader->links.at(1).unbindOnly);
    QCOMPARE(indiTrader->api.actions.value(QStringLiteral("reset_password")).body.value(QStringLiteral("password")).toString(),
             QStringLiteral("123123"));

    const OmcModuleDef *operatorDef = m_config.module(QStringLiteral("operator"));
    QCOMPARE(operatorDef->api.createDefaults.value(QStringLiteral("username")).toString(),
             QStringLiteral("user@csco"));
    QCOMPARE(operatorDef->api.createDefaults.value(QStringLiteral("password")).toString(),
             QStringLiteral("Pw.122333"));
    QVERIFY(!m_config.module(QStringLiteral("legacy_acct"))->canDelete);
    QVERIFY(!m_config.module(QStringLiteral("agreement"))->canDelete);
    QVERIFY(m_config.module(QStringLiteral("agreement"))->schema.tableFields().first().key
            == QStringLiteral("agreement_type"));
    QVERIFY(m_config.module(QStringLiteral("trader_migration"))->schema.tableFields().size() == 5);
}

void TestOmc::seedDataImportedForEveryModule()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcStore store(&m_config, dir.path(), true);
    for (const OmcModuleDef &def : m_config.modules) {
        const int expected = m_config.seedData.value(def.key).toArray().size();
        QVERIFY2(expected > 0, qPrintable(def.key));
        QCOMPARE(store.count(def.key), expected);
        QVERIFY(store.errorFor(def.key).isEmpty());
    }

    // 重新打开同一目录：数据来自文件而不是再次导入
    OmcStore reopened(&m_config, dir.path(), false);
    QCOMPARE(reopened.count(QStringLiteral("order")), 5305);
    QCOMPARE(reopened.count(QStringLiteral("execution")), 5298);
    QCOMPARE(reopened.count(QStringLiteral("position")), 495);
    QCOMPARE(reopened.count(QStringLiteral("legacy_acct")), 10);
}

void TestOmc::repositoryCrudRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcStore store(&m_config, dir.path(), true);
    RecordViewModel *vm = store.viewModel(QStringLiteral("legacy_acct"));
    QVERIFY(vm != nullptr);
    QCOMPARE(vm->totalCount(), 10);

    qint64 newId = 0;
    QJsonObject values;
    values.insert(QStringLiteral("account_no"), QStringLiteral("13888888"));
    values.insert(QStringLiteral("name"), QStringLiteral("单元测试账户"));
    values.insert(QStringLiteral("password"), QStringLiteral("secret1"));
    QVERIFY(vm->createRecord(values, &newId));
    QVERIFY(newId > 0);
    QCOMPARE(vm->totalCount(), 11);

    QJsonObject update = values;
    update.insert(QStringLiteral("name"), QStringLiteral("单元测试账户-改"));
    QVERIFY(vm->updateRecord(newId, update));
    const auto latest = vm->recordById(newId);
    QVERIFY(latest.has_value());
    QCOMPARE(latest->value(QStringLiteral("name")).toString(), QStringLiteral("单元测试账户-改"));
    QCOMPARE(latest->value(QStringLiteral("state")).toInt(), 1);

    // 非法枚举值被拒绝
    QJsonObject invalid = update;
    invalid.insert(QStringLiteral("type"), 99);
    QVERIFY(!vm->updateRecord(newId, invalid));

    QVERIFY(vm->deleteRecord(newId));
    QCOMPARE(vm->totalCount(), 10);
}

void TestOmc::queryPaginationAndFilters()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcStore store(&m_config, dir.path(), true);
    RecordViewModel *order = store.viewModel(QStringLiteral("order"));
    QVERIFY(order != nullptr);

    RecordQuery query;
    query.limit = 100;
    query.offset = 0;
    query.dateField = QStringLiteral("create_time");
    QVERIFY(order->setQuery(query));
    QCOMPARE(order->visibleCount(), 100);
    QCOMPARE(order->totalCount(), 5305);

    query.offset = 300;
    QVERIFY(order->setQuery(query));
    QCOMPARE(order->visibleCount(), 100);
    QCOMPARE(order->totalCount(), 5305);

    // 带字段条件时忽略分页，一次返回全部匹配记录
    query.offset = 0;
    query.filters.insert(QStringLiteral("symbol"), QStringLiteral("000001.SZ"));
    QVERIFY(order->setQuery(query));
    QCOMPARE(order->visibleCount(), 258);
    QCOMPARE(order->totalCount(), 258);
    QVERIFY(order->isFiltered());

    // 日期范围过滤
    query.filters.clear();
    query.beginDate = QStringLiteral("20250820");
    query.endDate = QStringLiteral("20250820");
    QVERIFY(order->setQuery(query));
    QCOMPARE(order->visibleCount(), 28);
    QCOMPARE(order->totalCount(), 28);
    QVERIFY(!order->isFiltered());

    // 每页条数小于总数时分页
    query.beginDate.clear();
    query.endDate.clear();
    query.limit = 20;
    QVERIFY(order->setQuery(query));
    QCOMPARE(order->visibleCount(), 20);
    QCOMPARE(order->totalCount(), 5305);
}

void TestOmc::apiDefinitionsLoaded()
{
    const OmcModuleDef *legacy = m_config.module(QStringLiteral("legacy_acct"));
    QVERIFY(legacy != nullptr);
    QVERIFY(legacy->api.enabled);
    QCOMPARE(legacy->api.listPath, QStringLiteral("/data/account"));
    QCOMPARE(legacy->api.fixedQuery.value(QStringLiteral("cust_id")), QStringLiteral("0"));
    QVERIFY(!legacy->api.actions.contains(QStringLiteral("nullify")));
    QCOMPARE(legacy->api.createDefaults.value(QStringLiteral("cust_id")).toInt(), 0);

    const OmcModuleDef *order = m_config.module(QStringLiteral("order"));
    QVERIFY(order != nullptr);
    QVERIFY(order->api.dateRange);
    QCOMPARE(order->api.dateField, QStringLiteral("create_time"));
    QVERIFY(order->api.queryFields.contains(QStringLiteral("account_no")));
    QVERIFY(order->api.queryFields.contains(QStringLiteral("symbol")));

    const OmcModuleDef *trader = m_config.module(QStringLiteral("indi_trader"));
    QVERIFY(trader != nullptr);
    QCOMPARE(trader->api.listPath, QStringLiteral("/data/tradeuser"));
    QCOMPARE(trader->api.fixedQuery.value(QStringLiteral("cust_id")), QStringLiteral("-1"));
    QVERIFY(trader->api.actions.contains(QStringLiteral("reset_password")));
    QCOMPARE(trader->api.createDefaults.value(QStringLiteral("username")).toString(),
             QStringLiteral("S${cust_code}"));

    const OmcModuleDef *role = m_config.module(QStringLiteral("adminuser_role"));
    QVERIFY(role != nullptr);
    QVERIFY(role->api.actions.contains(QStringLiteral("permissions")));
    QCOMPARE(role->api.actions.value(QStringLiteral("permissions")).specialUpdate,
             QStringLiteral("role_permission"));

    const OmcModuleDef *config = m_config.module(QStringLiteral("config"));
    QVERIFY(config != nullptr);
    QCOMPARE(config->api.listPath, QStringLiteral("/data/config"));
    QVERIFY(config->canCreate && config->canEdit && !config->canDelete);
}

void TestOmc::tableDisplayRules()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcStore store(&m_config, dir.path(), true);

    RecordViewModel *operatorVm = store.viewModel(QStringLiteral("operator"));
    QVERIFY(operatorVm != nullptr);
    const int passwordColumn = operatorVm->tableModel()->columnByKey(QStringLiteral("password"));
    QVERIFY(passwordColumn >= 0);
    QCOMPARE(operatorVm->tableModel()->index(0, passwordColumn).data(Qt::DisplayRole).toString(),
             QStringLiteral("••••••"));

    // 盈亏字段：正数带 +、负数带 -，千分位两位小数
    RecordViewModel *positionVm = store.viewModel(QStringLiteral("position"));
    QVERIFY(positionVm != nullptr);
    qint64 posId = 0;
    QJsonObject posValues;
    posValues.insert(QStringLiteral("account_no"), QStringLiteral("10018899"));
    posValues.insert(QStringLiteral("symbol"), QStringLiteral("000001.SZ"));
    posValues.insert(QStringLiteral("float_pnl"), -1234.5);
    posValues.insert(QStringLiteral("day_pnl"), 1234.5);
    QVERIFY(positionVm->createRecord(posValues, &posId));
    const int posRow = positionVm->tableModel()->rowById(posId);
    QVERIFY(posRow >= 0);
    const int pnlColumn = positionVm->tableModel()->columnByKey(QStringLiteral("float_pnl"));
    const int dayPnlColumn = positionVm->tableModel()->columnByKey(QStringLiteral("day_pnl"));
    QVERIFY(pnlColumn >= 0 && dayPnlColumn >= 0);
    QCOMPARE(positionVm->tableModel()->index(posRow, pnlColumn).data(Qt::DisplayRole).toString(),
             QStringLiteral("-1,234.50"));
    QCOMPARE(positionVm->tableModel()->index(posRow, dayPnlColumn).data(Qt::DisplayRole).toString(),
             QStringLiteral("+1,234.50"));
    QVERIFY(positionVm->deleteRecord(posId));

    RecordViewModel *orderVm = store.viewModel(QStringLiteral("order"));
    QVERIFY(orderVm != nullptr);
    const int statusColumn = orderVm->tableModel()->columnByKey(QStringLiteral("order_status"));
    QVERIFY(statusColumn >= 0);
    QCOMPARE(orderVm->tableModel()->index(0, statusColumn).data(Qt::DisplayRole).toString(),
             QStringLiteral("全部成交"));
    QCOMPARE(orderVm->tableModel()->index(0, statusColumn).data(RecordTableModel::RawValueRole).toInt(), 8);
    const int amountColumn = orderVm->tableModel()->columnByKey(QStringLiteral("trade_amount"));
    QVERIFY(amountColumn >= 0);
    QCOMPARE(orderVm->tableModel()->index(0, amountColumn).data(Qt::DisplayRole).toString(),
             QStringLiteral("3,710.00"));
    const int createTimeColumn = orderVm->tableModel()->columnByKey(QStringLiteral("create_time"));
    QVERIFY(createTimeColumn >= 0);
    QCOMPARE(orderVm->tableModel()->index(0, createTimeColumn).data(Qt::DisplayRole).toString(),
             QStringLiteral("2026-12-21 06:42:37"));
}

void TestOmc::tableColumnsMatchLegacy()
{
    OmcStore store(&m_config, QDir::tempPath() + QStringLiteral("/omc_tst_columns"), false);
    const QHash<QString, QStringList> expected{
        {QStringLiteral("order"),
         {QStringLiteral("account_no"), QStringLiteral("symbol"), QStringLiteral("side"),
          QStringLiteral("order_type"), QStringLiteral("price"), QStringLiteral("volume"),
          QStringLiteral("trade_price"), QStringLiteral("trade_amount"), QStringLiteral("cancel_volume"),
          QStringLiteral("biz_order_id"), QStringLiteral("order_status"), QStringLiteral("create_time"),
          QStringLiteral("update_time"), QStringLiteral("cancel_time"), QStringLiteral("strategy_id"),
          QStringLiteral("sub_account_id"), QStringLiteral("sys_order_id"), QStringLiteral("rej_msg"),
          QStringLiteral("cl_order_id")}},
        {QStringLiteral("cancel_order"),
         {QStringLiteral("account_no"), QStringLiteral("biz_order_id"),
          QStringLiteral("biz_order_id_2_cancel"), QStringLiteral("create_time"),
          QStringLiteral("update_time"), QStringLiteral("order_status"), QStringLiteral("cancel_msg"),
          QStringLiteral("strategy_id"), QStringLiteral("strategy_type"), QStringLiteral("sub_account_id"),
          QStringLiteral("sys_order_id"), QStringLiteral("cl_order_id")}},
        {QStringLiteral("execution"),
         {QStringLiteral("exec_id"), QStringLiteral("account_no"), QStringLiteral("symbol"),
          QStringLiteral("order_side"), QStringLiteral("exec_price"), QStringLiteral("exec_volume"),
          QStringLiteral("exec_amount"), QStringLiteral("exec_type"), QStringLiteral("cl_order_id"),
          QStringLiteral("sys_order_id"), QStringLiteral("biz_order_id"), QStringLiteral("exec_time"),
          QStringLiteral("strategy_id"), QStringLiteral("sub_account_id"), QStringLiteral("client_id"),
          QStringLiteral("id")}},
        {QStringLiteral("position"),
         {QStringLiteral("account_no"), QStringLiteral("strategy_id"), QStringLiteral("sub_account_id"),
          QStringLiteral("symbol"), QStringLiteral("total_pos"), QStringLiteral("total_avail"),
          QStringLiteral("total_frozen"), QStringLiteral("onway_vol"), QStringLiteral("avrg_price"),
          QStringLiteral("amount"), QStringLiteral("cost"), QStringLiteral("day_pnl"),
          QStringLiteral("float_pnl"), QStringLiteral("cum_pnl"), QStringLiteral("id"),
          QStringLiteral("create_time"), QStringLiteral("update_time")}},
        {QStringLiteral("signlog"),
         {QStringLiteral("account_no"), QStringLiteral("account_type"), QStringLiteral("client_info"),
          QStringLiteral("sign_time"), QStringLiteral("mac_address"), QStringLiteral("lan_ip"),
          QStringLiteral("wan_ip"), QStringLiteral("client_name"), QStringLiteral("client_num"),
          QStringLiteral("mark"), QStringLiteral("sign_result"), QStringLiteral("sign_message"),
          QStringLiteral("id")}},
        {QStringLiteral("indi_acct"),
         {QStringLiteral("trader_username"), QStringLiteral("trader_name"), QStringLiteral("cust_code"),
          QStringLiteral("account_no"), QStringLiteral("type"), QStringLiteral("counter_name"),
          QStringLiteral("counter_type"), QStringLiteral("state"), QStringLiteral("is_primary"),
          QStringLiteral("currency_type"), QStringLiteral("info"), QStringLiteral("name"),
          QStringLiteral("password"), QStringLiteral("market_val"), QStringLiteral("sec_market_val"),
          QStringLiteral("total_amt"), QStringLiteral("avail_amt"), QStringLiteral("withdraw_amt"),
          QStringLiteral("frozen_amt"), QStringLiteral("buy_frozen_amt"), QStringLiteral("cum_pnl"),
          QStringLiteral("float_pnl"), QStringLiteral("day_fee"), QStringLiteral("day_pnl"),
          QStringLiteral("lastday_amt"), QStringLiteral("id"), QStringLiteral("cust_id")}},
    };
    for (auto it = expected.constBegin(); it != expected.constEnd(); ++it) {
        RecordViewModel *vm = store.viewModel(it.key());
        QVERIFY2(vm != nullptr, qPrintable(it.key()));
        for (const QString &key : it.value()) {
            QVERIFY2(vm->tableModel()->columnByKey(key) >= 0,
                     qPrintable(QStringLiteral("%1 缺少表格列 %2").arg(it.key(), key)));
        }
    }
    // 网关字段名与接口一致（username），且旧表展示的字段全部可见
    for (const QString &key : {QStringLiteral("trade_gateway"), QStringLiteral("market_gateway")}) {
        RecordViewModel *vm = store.viewModel(key);
        QVERIFY(vm != nullptr);
        QVERIFY2(vm->tableModel()->columnByKey(QStringLiteral("username")) >= 0, qPrintable(key));
        QVERIFY2(vm->tableModel()->columnByKey(QStringLiteral("sess_discarded_msg_cnt")) >= 0, qPrintable(key));
        QVERIFY2(vm->tableModel()->columnByKey(QStringLiteral("last_logout_time")) >= 0, qPrintable(key));
        QVERIFY2(vm->tableModel()->columnByKey(QStringLiteral("last_kicked_out_time")) >= 0, qPrintable(key));
        QVERIFY2(vm->tableModel()->columnByKey(QStringLiteral("last_sess_lost_time")) >= 0, qPrintable(key));
    }
    QVERIFY(store.viewModel(QStringLiteral("market_gateway"))->tableModel()->columnByKey(QStringLiteral("subscribed_symbols")) >= 0);
    QVERIFY(store.viewModel(QStringLiteral("agreement"))->tableModel()->columnByKey(QStringLiteral("agreement_content")) >= 0);
    QVERIFY(store.viewModel(QStringLiteral("sec_info"))->tableModel()->columnByKey(QStringLiteral("sec_full_name")) >= 0);
    QVERIFY(store.viewModel(QStringLiteral("sec_info"))->tableModel()->columnByKey(QStringLiteral("limit_ask_qty_unit")) >= 0);
    QVERIFY(store.viewModel(QStringLiteral("sec_type_info"))->tableModel()->columnByKey(QStringLiteral("multiple")) >= 0);
    QVERIFY(store.viewModel(QStringLiteral("legacy_acct"))->tableModel()->columnByKey(QStringLiteral("lastday_amt")) >= 0);
    QVERIFY(store.viewModel(QStringLiteral("indi_trader"))->tableModel()->columnByKey(QStringLiteral("password")) >= 0);
}

void TestOmc::formFieldsFollowLegacyRules()
{
    const OmcModuleDef *legacy = m_config.module(QStringLiteral("legacy_acct"));
    QVERIFY(legacy != nullptr);
    {
        RecordEditDialog create(legacy->schema, RecordEditDialog::Mode::Create);
        QVERIFY(create.editor(QStringLiteral("account_no")) != nullptr);
        QVERIFY(create.editor(QStringLiteral("password")) != nullptr);
        QVERIFY(create.editor(QStringLiteral("name")) == nullptr);
        QVERIFY(create.editor(QStringLiteral("state")) == nullptr);
        QVERIFY(create.editor(QStringLiteral("total_amt")) == nullptr);
    }
    {
        RecordEditDialog edit(legacy->schema, RecordEditDialog::Mode::Edit);
        QJsonObject record;
        record.insert(QStringLiteral("id"), 7);
        record.insert(QStringLiteral("account_no"), QStringLiteral("10014643"));
        record.insert(QStringLiteral("name"), QStringLiteral("旧名称"));
        record.insert(QStringLiteral("total_amt"), 12345.67);
        record.insert(QStringLiteral("password"), QString());
        edit.setRecord(record);
        QVERIFY(edit.editor(QStringLiteral("account_no")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("password")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("name")) == nullptr);
        QVERIFY(edit.editor(QStringLiteral("total_amt")) == nullptr);
        // 隐藏字段原值必须保留，不能被表单空值覆盖
        const QJsonObject values = edit.values();
        QCOMPARE(values.value(QStringLiteral("name")).toString(), QStringLiteral("旧名称"));
        QCOMPARE(values.value(QStringLiteral("total_amt")).toDouble(), 12345.67);
        QCOMPARE(values.value(QStringLiteral("account_no")).toString(), QStringLiteral("10014643"));
    }
    {
        const OmcModuleDef *trader = m_config.module(QStringLiteral("indi_trader"));
        QVERIFY(trader != nullptr);
        RecordEditDialog edit(trader->schema, RecordEditDialog::Mode::Edit);
        QVERIFY(edit.editor(QStringLiteral("name")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("auth_ip")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("password")) == nullptr);
        QVERIFY(edit.editor(QStringLiteral("username")) == nullptr);
        QVERIFY(edit.editor(QStringLiteral("cust_code")) == nullptr);
        QVERIFY(edit.editor(QStringLiteral("acc_count")) == nullptr);
        QVERIFY(edit.editor(QStringLiteral("role_name")) == nullptr);
        RecordEditDialog create(trader->schema, RecordEditDialog::Mode::Create);
        QVERIFY(create.editor(QStringLiteral("cust_code")) != nullptr);
        QVERIFY(create.editor(QStringLiteral("username")) == nullptr);
    }
    {
        const OmcModuleDef *config = m_config.module(QStringLiteral("config"));
        QVERIFY(config != nullptr);
        RecordEditDialog edit(config->schema, RecordEditDialog::Mode::Edit);
        QVERIFY(edit.editor(QStringLiteral("description")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("module_name")) == nullptr);
        QVERIFY(edit.editor(QStringLiteral("instance_name")) == nullptr);
        RecordEditDialog create(config->schema, RecordEditDialog::Mode::Create);
        QVERIFY(create.editor(QStringLiteral("module_name")) != nullptr);
        QVERIFY(create.editor(QStringLiteral("instance_name")) != nullptr);
    }
    {
        const OmcModuleDef *agreement = m_config.module(QStringLiteral("agreement"));
        QVERIFY(agreement != nullptr);
        RecordEditDialog edit(agreement->schema, RecordEditDialog::Mode::Edit);
        QVERIFY(edit.editor(QStringLiteral("agreement_content")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("agreement_version")) == nullptr);
    }
    {
        const OmcModuleDef *role = m_config.module(QStringLiteral("adminuser_role"));
        QVERIFY(role != nullptr);
        RecordEditDialog edit(role->schema, RecordEditDialog::Mode::Edit);
        QVERIFY(edit.editor(QStringLiteral("name")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("info")) != nullptr);
        QVERIFY(edit.editor(QStringLiteral("permission_ids")) == nullptr);
        QVERIFY(edit.editor(QStringLiteral("create_time")) == nullptr);
    }
}

void TestOmc::fieldVisibilityControlsTableAndForms()
{
    // 字段级可见性：inTable / inCreate / inEdit 相互独立，默认 inCreate / inEdit 跟随 editable
    QJsonObject json{{QStringLiteral("key"), QStringLiteral("secret")},
                     {QStringLiteral("name"), QStringLiteral("密钥")},
                     {QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("editable"), false}};
    Field field;
    QString error;
    QVERIFY2(Field::fromJson(json, &field, &error), qPrintable(error));
    QVERIFY(field.isTableVisible);
    QVERIFY(!field.isCreateVisible);
    QVERIFY(!field.isEditVisible);

    json.insert(QStringLiteral("inCreate"), true);
    json.insert(QStringLiteral("inEdit"), true);
    QVERIFY2(Field::fromJson(json, &field, &error), qPrintable(error));
    QVERIFY(field.isCreateVisible);
    QVERIFY(field.isEditVisible);

    // 自动生成字段（主键 / 时间戳）默认只读且不进入新建、编辑表单
    json = QJsonObject{{QStringLiteral("key"), QStringLiteral("id")},
                       {QStringLiteral("name"), QStringLiteral("编号")},
                       {QStringLiteral("type"), QStringLiteral("int")},
                       {QStringLiteral("autoFill"), QStringLiteral("primaryKey")}};
    QVERIFY2(Field::fromJson(json, &field, &error), qPrintable(error));
    QVERIFY(!field.isEditable);
    QVERIFY(!field.isCreateVisible);
    QVERIFY(!field.isEditVisible);
    Field autoField = Field::integer(QStringLiteral("create_time"), QStringLiteral("创建时间"))
                          .autoFillWith(AutoFill::CreatedAt);
    QVERIFY(!autoField.isCreateVisible && !autoField.isEditVisible);

    // 资金账号：password 列 inTable=false 但出现在新建 / 编辑表单；id 只在表格不进入表单
    const OmcModuleDef *legacy = m_config.module(QStringLiteral("legacy_acct"));
    QVERIFY(legacy != nullptr);
    const Field *password = legacy->schema.field(QStringLiteral("password"));
    QVERIFY(password != nullptr);
    QVERIFY(!password->isTableVisible);
    QVERIFY(password->isCreateVisible && password->isEditVisible);
    const Field *idField = legacy->schema.field(QStringLiteral("id"));
    QVERIFY(idField != nullptr);
    QVERIFY(idField->isTableVisible);
    QVERIFY(!idField->isCreateVisible && !idField->isEditVisible);
    for (const Field &item : legacy->schema.tableFields())
        QVERIFY(item.key != QStringLiteral("password"));
    QCOMPARE(legacy->schema.formFields(true).size(), 2);
    QCOMPARE(legacy->schema.formFields(false).size(), 2);

    // 个人资金账号：新建表单展示只读的交易员信息 + 可输入的账号字段；编辑仅柜台节点可输入
    const OmcModuleDef *acct = m_config.module(QStringLiteral("indi_acct"));
    QVERIFY(acct != nullptr);
    RecordEditDialog create(acct->schema, RecordEditDialog::Mode::Create);
    QWidget *traderUser = create.editor(QStringLiteral("trader_username"));
    QVERIFY(traderUser != nullptr);
    auto *traderEdit = qobject_cast<QLineEdit *>(traderUser);
    QVERIFY(traderEdit != nullptr);
    QVERIFY(traderEdit->isReadOnly());
    QVERIFY(create.editor(QStringLiteral("account_no")) != nullptr);
    QVERIFY(create.editor(QStringLiteral("state")) == nullptr);
    QVERIFY(create.editor(QStringLiteral("id")) == nullptr);
    RecordEditDialog edit(acct->schema, RecordEditDialog::Mode::Edit);
    QVERIFY(edit.editor(QStringLiteral("counter_name")) != nullptr);
    QVERIFY(edit.editor(QStringLiteral("account_no")) == nullptr);
    QVERIFY(edit.editor(QStringLiteral("cust_code")) == nullptr);
}

void TestOmc::legacyFieldValidationRules()
{
    const OmcModuleDef *trader = m_config.module(QStringLiteral("indi_trader"));
    QVERIFY(trader != nullptr);
    const Field *ip = trader->schema.field(QStringLiteral("auth_ip"));
    const Field *mac = trader->schema.field(QStringLiteral("auth_mac"));
    const Field *name = trader->schema.field(QStringLiteral("name"));
    const Field *code = trader->schema.field(QStringLiteral("cust_code"));
    QVERIFY(ip && mac && name && code);
    QVERIFY(ip->isRequired && mac->isRequired && name->isRequired && code->isRequired);
    QVERIFY(!ip->regexPattern.isEmpty() && !mac->regexPattern.isEmpty());
    QVERIFY(!name->regexPattern.isEmpty() && !code->regexPattern.isEmpty());

    auto valid = [](const Field &field, const QString &text) {
        QString error;
        QVERIFY2(RecordValidator::validateField(field, text, &error), qPrintable(error));
    };
    auto invalid = [](const Field &field, const QString &text) {
        QString error;
        QVERIFY2(!RecordValidator::validateField(field, text, &error),
                 qPrintable(QStringLiteral("%1 本应不合法: %2").arg(field.name, text)));
        QVERIFY(!error.isEmpty());
    };

    // IP：单地址、分号分隔多地址、通配符 *；拒绝非法段与非 IPv4
    valid(*ip, QStringLiteral("10.0.1.255"));
    valid(*ip, QStringLiteral("10.0.1.255;172.16.97.125"));
    valid(*ip, QStringLiteral("*"));
    invalid(*ip, QStringLiteral("256.1.1.1"));
    invalid(*ip, QStringLiteral("10.0.1.1;10.0.1.999"));
    invalid(*ip, QStringLiteral("10.0.1.1,"));
    invalid(*ip, QStringLiteral("not-an-ip"));

    // MAC：大写十六进制、分号分隔多 MAC、通配符 *；拒绝小写与错误段数
    valid(*mac, QStringLiteral("A0-B1-C2-DE-34-FB"));
    valid(*mac, QStringLiteral("A0-B1-C2-DE-34-FB;00-15-5D-D2-6C-CB"));
    valid(*mac, QStringLiteral("*"));
    invalid(*mac, QStringLiteral("a0-b1-c2-de-34-fb"));
    invalid(*mac, QStringLiteral("A0-B1-C2-DE-34"));
    invalid(*mac, QStringLiteral("A0-B1-C2-DE-34-FB;GG-15-5D-D2-6C-CB"));

    // 原版姓名 / 客户代码规则
    valid(*name, QStringLiteral("张三"));
    valid(*name, QStringLiteral("X产品2号"));
    invalid(*name, QStringLiteral("A"));
    invalid(*name, QStringLiteral("张三@"));
    valid(*code, QStringLiteral("87654321"));
    invalid(*code, QStringLiteral("01234567"));
    invalid(*code, QStringLiteral("1234567"));

    // 表单输入阶段即挂接 QRegularExpressionValidator
    RecordEditDialog dialog(trader->schema, RecordEditDialog::Mode::Edit);
    auto *ipEdit = qobject_cast<QLineEdit *>(dialog.editor(QStringLiteral("auth_ip")));
    auto *macEdit = qobject_cast<QLineEdit *>(dialog.editor(QStringLiteral("auth_mac")));
    QVERIFY(ipEdit && macEdit);
    const QValidator *ipValidator = ipEdit->validator();
    const QValidator *macValidator = macEdit->validator();
    QVERIFY(ipValidator && macValidator);
    int pos = 0;
    QString badIp = QStringLiteral("999.1.1.1");
    QString goodIp = QStringLiteral("10.0.1.255");
    QString goodMac = QStringLiteral("A0-B1-C2-DE-34-FB");
    QString badMac = QStringLiteral("ZZ-B1-C2-DE-34-FB");
    QCOMPARE(ipValidator->validate(badIp, pos), QValidator::Invalid);
    QCOMPARE(ipValidator->validate(goodIp, pos), QValidator::Acceptable);
    QCOMPARE(macValidator->validate(goodMac, pos), QValidator::Acceptable);
    QCOMPARE(macValidator->validate(badMac, pos), QValidator::Invalid);

    // 仓储层拒绝不合法的 IP / MAC
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcStore store(&m_config, dir.path(), true);
    RecordViewModel *vm = store.viewModel(QStringLiteral("indi_trader"));
    QVERIFY(vm != nullptr);
    qint64 newId = 0;
    QJsonObject bad;
    bad.insert(QStringLiteral("name"), QStringLiteral("测试交易员"));
    bad.insert(QStringLiteral("cust_code"), QStringLiteral("87654321"));
    bad.insert(QStringLiteral("auth_ip"), QStringLiteral("999.0.0.1"));
    bad.insert(QStringLiteral("auth_mac"), QStringLiteral("A0-B1-C2-DE-34-FB"));
    QVERIFY(!vm->createRecord(bad, &newId));

    QJsonObject good = bad;
    good.insert(QStringLiteral("auth_ip"), QStringLiteral("10.0.1.255;172.16.97.125"));
    QVERIFY(vm->createRecord(good, &newId));
    QVERIFY(newId > 0);
    QJsonObject update = good;
    update.insert(QStringLiteral("auth_mac"), QStringLiteral("A0-B1-C2-DE-34"));
    QVERIFY(!vm->updateRecord(newId, update));
}

void TestOmc::productChildAccounts()
{
    const OmcModuleDef *product = m_config.module(QStringLiteral("product"));
    const OmcModuleDef *acct = m_config.module(QStringLiteral("product_acct"));
    QVERIFY(product != nullptr);
    QVERIFY(acct != nullptr);
    QCOMPARE(product->child.module, QStringLiteral("product_acct"));
    QVERIFY(product->api.actions.value(QStringLiteral("child_create")).label
            == QStringLiteral("新增产品资金账号"));
    QVERIFY(product->child.inherit.value(QStringLiteral("cust_name")) == QStringLiteral("name"));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcStore store(&m_config, dir.path(), true);
    RecordRepository *repo = store.repository(QStringLiteral("product_acct"));
    QVERIFY(repo != nullptr);

    RecordQuery query;
    query.filters.insert(QStringLiteral("cust_id"), QStringLiteral("1"));
    query.limit = -1;
    QString error;
    RecordPage page = store.queryPage(QStringLiteral("product_acct"), query, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(page.rows.size(), 1);
    QCOMPARE(page.rows.first().value(QStringLiteral("cust_name")).toString(),
             QStringLiteral("集中1号"));

    QJsonObject created;
    created.insert(QStringLiteral("cust_id"), 1);
    created.insert(QStringLiteral("cust_name"), QStringLiteral("集中1号"));
    created.insert(QStringLiteral("cust_code"), QStringLiteral("18013330"));
    created.insert(QStringLiteral("institution_id"), QStringLiteral("集中资管"));
    created.insert(QStringLiteral("account_no"), QStringLiteral("10014645"));
    created.insert(QStringLiteral("name"), QStringLiteral("集中1号"));
    created.insert(QStringLiteral("type"), 1);
    created.insert(QStringLiteral("counter_name"), QStringLiteral("stock_trade"));
    created.insert(QStringLiteral("counter_type"), 1);
    created.insert(QStringLiteral("state"), 1);
    created.insert(QStringLiteral("is_primary"), 1);
    created.insert(QStringLiteral("currency_type"), 1);
    const std::optional<QJsonObject> inserted = repo->insert(created, &error);
    QVERIFY2(inserted.has_value(), qPrintable(error));
    const qint64 newId = inserted->value(QStringLiteral("id")).toVariant().toLongLong();
    QVERIFY(newId > 0);
    QCOMPARE(store.queryPage(QStringLiteral("product_acct"), query, &error).rows.size(), 2);

    QJsonObject updated = *inserted;
    updated.insert(QStringLiteral("state"), 0);
    QVERIFY2(repo->update(updated, &error).has_value(), qPrintable(error));
    QVERIFY(repo->remove(newId, &error));
    QCOMPARE(store.queryPage(QStringLiteral("product_acct"), query, &error).rows.size(), 1);

    ChildRecordPickerDialog picker(acct->schema, QStringLiteral("资金账号情况"),
                                   QStringLiteral("测试"), nullptr);
    picker.setRecords(page.rows);
    QCOMPARE(picker.recordCount(), 1);
    QCOMPARE(picker.selectedRecordId(),
             page.rows.first().value(QStringLiteral("id")).toVariant().toLongLong());

    // 产品信息右键菜单：基础菜单 + 原版 OMC 的产品资金账号维护入口
    OmcModulePage productPage(product, &m_config, &store);
    std::unique_ptr<QMenu> menu(productPage.buildContextMenu(nullptr));
    QStringList menuTexts;
    const QList<QAction *> actions = menu->actions();
    for (QAction *action : actions) {
        if (!action->isSeparator())
            menuTexts.append(action->text());
    }
    QCOMPARE(menuTexts, QStringList({QStringLiteral("修改信息"), QStringLiteral("刷新表单"),
                                                                          QStringLiteral("新增产品资金账号"),
                                     QStringLiteral("修改产品资金账号"),
                                     QStringLiteral("删除产品资金账号")}));
    // 行级操作统一在右键菜单，顶部卡片不铺操作按钮（仅保留导出 / 新建）
    QVERIFY(productPage.findChildren<QPushButton *>(QStringLiteral("actionButton")).isEmpty());
    QVERIFY(productPage.findChildren<QPushButton *>(QStringLiteral("deleteButton")).isEmpty());

    // 点击「查询」时即使条件未变化也必须重新加载（此前 setQuery 相同条件直接返回导致不刷新）
    QSignalSpy reloadSpy(productPage.viewModel(), &RecordViewModel::modelReloaded);
    productPage.applyQuery();
    QVERIFY(reloadSpy.count() >= 1);

    // 机构交易员：不提供物理删除，状态在编辑表单中通过状态选项调整
    const OmcModuleDef *instTrader = m_config.module(QStringLiteral("inst_trader"));
    QVERIFY(instTrader != nullptr);
    QVERIFY(!instTrader->canDelete);
    QVERIFY(!instTrader->actions.contains(QStringLiteral("nullify")));
    OmcModulePage instPage(instTrader, &m_config, &store);
    std::unique_ptr<QMenu> instMenu(instPage.buildContextMenu(nullptr));
    for (QAction *action : instMenu->actions())
        QVERIFY(!action->text().startsWith(QStringLiteral("删除")));
    RecordEditDialog instEdit(instTrader->schema, RecordEditDialog::Mode::Edit);
    QVERIFY(instEdit.editor(QStringLiteral("state")) != nullptr);
}

void TestOmc::formLabelAndFieldSizing()
{
    const OmcModuleDef *instTrader = m_config.module(QStringLiteral("inst_trader"));
    QVERIFY(instTrader != nullptr);

    RecordEditDialog dialog(instTrader->schema, RecordEditDialog::Mode::Edit);
    dialog.show();
    QCoreApplication::processEvents();

    // 长字段名与“· 只读”后缀必须完整显示，且同一表单的标签列宽保持一致
    QLabel *readonlyLabel = dialog.findChild<QLabel *>(QStringLiteral("label_institution_id"));
    QLabel *thresholdLabel = dialog.findChild<QLabel *>(QStringLiteral("label_max_cancel_order_rank"));
    QVERIFY(readonlyLabel != nullptr);
    QVERIFY(thresholdLabel != nullptr);
    QVERIFY(readonlyLabel->text().contains(QStringLiteral("只读")));
    QCOMPARE(readonlyLabel->width(), thresholdLabel->width());
    QVERIFY(readonlyLabel->width() >= readonlyLabel->sizeHint().width());
    QVERIFY(thresholdLabel->width() >= thresholdLabel->sizeHint().width());

    // 右侧输入组件限制最大宽度，不再随弹窗剩余空间无限拉伸
    const QStringList keys = {QStringLiteral("institution_id"), QStringLiteral("name"),
                              QStringLiteral("auth_mac"), QStringLiteral("auth_ip"),
                              QStringLiteral("state"), QStringLiteral("role_name"),
                              QStringLiteral("max_cancel_order_rank"),
                              QStringLiteral("max_lock_order_amount")};
    for (const QString &key : keys) {
        QWidget *editor = dialog.editor(key);
        QVERIFY2(editor != nullptr, qPrintable(key));
        QVERIFY2(editor->width() <= 280, qPrintable(QStringLiteral("%1: %2px").arg(key).arg(editor->width())));
    }
    QVERIFY(dialog.width() <= 480);
}

void TestOmc::themeDualPalettes()
{
    using namespace OmcTheme;
    const Mode original = mode();

    bool ok = false;
    QCOMPARE(modeKey(Mode::System), QStringLiteral("system"));
    QCOMPARE(modeKey(Mode::Light), QStringLiteral("light"));
    QCOMPARE(modeKey(Mode::Dark), QStringLiteral("dark"));
    QCOMPARE(modeFromKey(QStringLiteral("dark"), &ok), Mode::Dark);
    QVERIFY(ok);
    QCOMPARE(modeFromKey(QStringLiteral("典雅白"), &ok), Mode::Light);
    QVERIFY(ok);
    QCOMPARE(modeFromKey(QStringLiteral("跟随系统"), &ok), Mode::System);
    QVERIFY(ok);
    QCOMPARE(modeFromKey(QStringLiteral("unknown"), &ok), Mode::System);
    QVERIFY(!ok);
    QCOMPARE(modeLabel(Mode::Light), QStringLiteral("典雅白"));
    QCOMPARE(modeLabel(Mode::Dark), QStringLiteral("时尚黑"));
    QCOMPARE(modeLabel(Mode::System), QStringLiteral("跟随系统"));

    const QString light = omcStyleSheet(Palette::Light);
    const QString dark = omcStyleSheet(Palette::Dark);
    QVERIFY(!light.contains(QRegularExpression(QStringLiteral("\\{\\{[a-zA-Z]+\\}\\}"))));
    QVERIFY(!dark.contains(QRegularExpression(QStringLiteral("\\{\\{[a-zA-Z]+\\}\\}"))));
    QVERIFY(light != dark);

    // 中性黑白灰按主题切换；品牌橙与状态色保持统一，品牌文字和浅底随明暗主题调整
    QCOMPARE(color(QStringLiteral("bg"), Palette::Light), QStringLiteral("#F3F5F9"));
    QCOMPARE(color(QStringLiteral("bg"), Palette::Dark), QStringLiteral("#0E1015"));
    QCOMPARE(color(QStringLiteral("surface"), Palette::Light), QStringLiteral("#FFFFFF"));
    QCOMPARE(color(QStringLiteral("surface"), Palette::Dark), QStringLiteral("#181B22"));
    QCOMPARE(color(QStringLiteral("text"), Palette::Light), QStringLiteral("#101828"));
    QCOMPARE(color(QStringLiteral("text"), Palette::Dark), QStringLiteral("#F2F4F8"));
    QCOMPARE(color(QStringLiteral("brand")), QStringLiteral("#EB5A17"));
    QCOMPARE(color(QStringLiteral("brandPrimary")), QStringLiteral("#CC4A12"));
    QCOMPARE(color(QStringLiteral("brandText"), Palette::Light), QStringLiteral("#B84310"));
    QCOMPARE(color(QStringLiteral("brandText"), Palette::Dark), QStringLiteral("#FB923C"));
    QCOMPARE(color(QStringLiteral("brandSoft"), Palette::Light), QStringLiteral("#FFF1E6"));
    QCOMPARE(color(QStringLiteral("brandSoft"), Palette::Dark), QStringLiteral("#3A2117"));
    QCOMPARE(color(QStringLiteral("tableSelBg"), Palette::Light), QStringLiteral("#FFF1E6"));
    QCOMPARE(color(QStringLiteral("tableSelBg"), Palette::Dark), QStringLiteral("#3A2117"));
    QVERIFY(!light.contains(QStringLiteral("#2563EB")));
    QVERIFY(!dark.contains(QStringLiteral("#2563EB")));
    for (const QString &accent : {QStringLiteral("#EB5A17"), QStringLiteral("#CC4A12"),
                                  QStringLiteral("#087443"),
                                  QStringLiteral("#D92D20"), QStringLiteral("#067647"),
                                  QStringLiteral("#F79009")}) {
        QCOMPARE(light.count(accent), dark.count(accent));
    }

    setMode(Mode::Dark, false);
    QCOMPARE(mode(), Mode::Dark);
    QVERIFY(isDark());
    QCOMPARE(qApp->palette().window().color().name().toUpper(), scheme().bg.toUpper());
    QVERIFY(qApp->styleSheet().contains(scheme().bg));

    setMode(Mode::Light, false);
    QVERIFY(!isDark());
    QCOMPARE(qApp->palette().window().color().name().toUpper(), scheme().bg.toUpper());

    std::unique_ptr<QMenu> menu(createThemeMenu(nullptr));
    QCOMPARE(menu->actions().size(), 3);
    QCOMPARE(menu->actions().at(0)->text(), QStringLiteral("典雅白"));
    QCOMPARE(menu->actions().at(1)->text(), QStringLiteral("时尚黑"));
    QCOMPARE(menu->actions().at(2)->text(), QStringLiteral("跟随系统"));

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    // 跟随系统：模拟系统外观切换，应自动应用对应配色（offscreen 平台无系统外观则验证回退）
    setMode(Mode::System, false);
    if (QStyleHints *hints = QGuiApplication::styleHints()) {
        const Qt::ColorScheme savedScheme = hints->colorScheme();
        if (savedScheme != Qt::ColorScheme::Unknown) {
            hints->setColorScheme(Qt::ColorScheme::Dark);
            QCOMPARE(effectivePalette(), Palette::Dark);
            QCOMPARE(qApp->palette().window().color().name().toUpper(), scheme().bg.toUpper());
            hints->setColorScheme(Qt::ColorScheme::Light);
            QCOMPARE(effectivePalette(), Palette::Light);
            QCOMPARE(qApp->palette().window().color().name().toUpper(), scheme().bg.toUpper());
            hints->setColorScheme(savedScheme);
        } else {
            QVERIFY(effectivePalette() == Palette::Light || effectivePalette() == Palette::Dark);
        }
    }
#endif

    setMode(original, false);
}

void TestOmc::permissionIdHelpers()
{
    QCOMPARE(RolePermissionDialog::parseIds(QStringLiteral("101,102,101,x,0")), QList<int>({101, 102}));
    QCOMPARE(RolePermissionDialog::joinIds({102, 101, 102}), QStringLiteral("101,102"));
    RolePermissionDialog dialog(QStringLiteral("superuser"),
                                m_config.permissions.value(QStringLiteral("adminuser_role")),
                                {10000, 10121});
    QCOMPARE(dialog.permissionCount(), 24);
    QCOMPARE(dialog.selectedIds(), QList<int>({10000, 10121}));
}

void TestOmc::loginAuthentication()
{
    QVERIFY(m_config.authenticate(QStringLiteral("admin"), QStringLiteral("admin123")) != nullptr);
    QVERIFY(m_config.authenticate(QStringLiteral("ops"), QStringLiteral("ops123")) != nullptr);
    QVERIFY(m_config.authenticate(QStringLiteral("admin"), QStringLiteral("bad")) == nullptr);
    QVERIFY(m_config.authenticate(QStringLiteral("nobody"), QStringLiteral("admin123")) == nullptr);

    LoginWindow login(&m_config);
    auto *brand = login.findChild<QWidget *>(QStringLiteral("loginBrand"));
    auto *panel = login.findChild<QWidget *>(QStringLiteral("loginPanel"));
    QVERIFY(brand && panel);
    QCOMPARE(brand->width(), static_cast<int>(login.width() * 0.618));
    QCOMPARE(panel->x(), brand->width());
    QCOMPARE(panel->width(), login.width() - brand->width());
    QVERIFY(qAbs(double(brand->width()) / login.width() - 0.618) < 0.001);
}

void TestOmc::rbacFramework()
{
    // 编号规范化与变更计算
    QCOMPARE(Rbac::normalizeIds({102, 101, 102, 0, -1}), QList<int>({101, 102}));
    QCOMPARE(Rbac::parseIds(QStringLiteral("101,102,101,x,0")), QList<int>({101, 102}));
    QCOMPARE(Rbac::joinIds({102, 101, 102}), QStringLiteral("101,102"));
    const Rbac::ChangeSet change = Rbac::diff({10000, 10100}, {10000, 10106, 10108});
    QCOMPARE(change.added, QList<int>({10106, 10108}));
    QCOMPARE(change.removed, QList<int>({10100}));
    QVERIFY(Rbac::isHighRiskPermission(10100));
    QVERIFY(Rbac::isHighRiskPermission(0, QStringLiteral("重启系统")));
    QVERIFY(!Rbac::isHighRiskPermission(10105, QStringLiteral("登录日志")));
    QVERIFY(Rbac::isHighRiskRole(QStringLiteral("系统管理员")));
    QVERIFY(!Rbac::isHighRiskRole(QStringLiteral("交易风控员")));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcStore store(&m_config, dir.path(), true);
    Rbac::Service service(&m_config, &store);

    // 权限清单：离线回退配置且来源标记正确
    QString error;
    bool fromServer = true;
    const QList<OmcPermission> permissions = service.permissions(QStringLiteral("adminuser_role"),
                                                                 &error, &fromServer);
    QVERIFY(error.isEmpty());
    QVERIFY(!fromServer);
    QCOMPARE(permissions.size(), 24);
    QVERIFY(change.highRiskNames(permissions).contains(QStringLiteral("系统配置")));
    QCOMPARE(Rbac::allowedPermissionCategory(QStringLiteral("admin")), QStringLiteral("管理权限"));
    QCOMPARE(Rbac::allowedPermissionCategory(QStringLiteral("trader")), QStringLiteral("交易权限"));
    const QList<OmcPermission> traderPermissions = service.permissions(QStringLiteral("tradeuser_role"),
                                                                        &error, &fromServer);
    QVERIFY(error.isEmpty());
    QVERIFY(!fromServer);
    QCOMPARE(traderPermissions.size(), 3);
    for (const OmcPermission &item : traderPermissions)
        QCOMPARE(item.category, QStringLiteral("交易权限"));
    for (const OmcPermission &item : permissions)
        QCOMPARE(item.category, QStringLiteral("管理权限"));

    // 双向类别隔离：管理角色不接收交易权限，交易角色不接收管理权限
    QVERIFY(!Rbac::permissionAllowedForCategory(QStringLiteral("admin"), traderPermissions.first()));
    QVERIFY(!Rbac::permissionAllowedForCategory(QStringLiteral("trader"), permissions.first()));
    QVERIFY(!service.saveRolePermissions(QStringLiteral("adminuser_role"), 1, {10}, &error));
    QVERIFY(error.contains(QStringLiteral("不属于")));
    QVERIFY(!service.saveRolePermissions(QStringLiteral("tradeuser_role"), 1, {10000}, &error));
    QVERIFY(error.contains(QStringLiteral("不属于")));

    // 资金账号不是登录用户，不提供角色授权；仅 operator / indi_trader / inst_trader 具备 roles 动作
    QStringList userRoleModules;
    for (const OmcModuleDef &def : m_config.modules) {
        if (def.api.actions.contains(QStringLiteral("roles")))
            userRoleModules.append(def.key);
    }
    QCOMPARE(userRoleModules, QStringList({QStringLiteral("indi_trader"),
                                           QStringLiteral("inst_trader"),
                                           QStringLiteral("operator")}));
    QVERIFY(!service.validateCategoryPair(QStringLiteral("operator"),
                                          QStringLiteral("tradeuser_role"), &error));
    QVERIFY(error.contains(QStringLiteral("不匹配")));
    QVERIFY(!service.validateCategoryPair(QStringLiteral("indi_trader"),
                                          QStringLiteral("adminuser_role"), &error));
    QVERIFY(error.contains(QStringLiteral("不匹配")));
    QVERIFY(service.validateCategoryPair(QStringLiteral("operator"),
                                         QStringLiteral("adminuser_role"), &error));
    QVERIFY(service.validateCategoryPair(QStringLiteral("indi_trader"),
                                         QStringLiteral("tradeuser_role"), &error));

    // 候选角色严格按用户类型隔离
    const QList<Rbac::RoleOption> adminRoles = service.candidateRoles(QStringLiteral("adminuser_role"), &error);
    const QList<Rbac::RoleOption> traderRoles = service.candidateRoles(QStringLiteral("tradeuser_role"), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(adminRoles.size(), 3);
    QCOMPARE(traderRoles.size(), 2);
    // 管理员角色与交易员角色按模块隔离：各自只包含对应模块的种子角色
    QStringList adminNames, traderNames;
    for (const Rbac::RoleOption &option : adminRoles)
        adminNames.append(option.name);
    for (const Rbac::RoleOption &option : traderRoles)
        traderNames.append(option.name);
    QVERIFY(adminNames.contains(QStringLiteral("superuser")));
    QVERIFY(!adminNames.contains(QStringLiteral("通用交易员")));
    QVERIFY(traderNames.contains(QStringLiteral("通用交易员")));
    QVERIFY(!traderNames.contains(QStringLiteral("superuser")));

    // 角色权限与用户角色的离线保存链路
    QJsonObject roleRecord = store.records(QStringLiteral("adminuser_role")).first();
    const qint64 roleId = roleRecord.value(QStringLiteral("id")).toVariant().toLongLong();
    QList<int> rolePermIds = service.rolePermissionIds(QStringLiteral("adminuser_role"), roleId,
                                                       roleRecord, &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(rolePermIds, QList<int>({10000, 10100}));
    QVERIFY(service.saveRolePermissions(QStringLiteral("adminuser_role"), roleId,
                                        {10105, 10106}, &error));
    QVERIFY(error.isEmpty());
    roleRecord = store.records(QStringLiteral("adminuser_role")).first();
    QCOMPARE(service.rolePermissionIds(QStringLiteral("adminuser_role"), roleId, roleRecord, &error),
             QList<int>({10105, 10106}));

    const OmcApiActionDef rolesAction = m_config.module(QStringLiteral("operator"))
                                            ->api.actions.value(QStringLiteral("roles"));
    QCOMPARE(rolesAction.roleModule, QStringLiteral("adminuser_role"));
    QCOMPARE(rolesAction.userKey, QStringLiteral("admin_user_id"));
    QCOMPARE(rolesAction.queryUserKey, QStringLiteral("adminuser_id"));
    QJsonObject user;
    user.insert(QStringLiteral("id"), 1);
    user.insert(QStringLiteral("role_ids"), QStringLiteral("1"));
    QCOMPARE(service.boundRoleIds(QStringLiteral("operator"), rolesAction, 1, user, &error),
             QList<int>({1}));
    QVERIFY(service.saveUserRoles(QStringLiteral("operator"), rolesAction, user, {1, 2}, &error));
    const auto updatedUser = store.viewModel(QStringLiteral("operator"))->recordById(1);
    QVERIFY(updatedUser.has_value());
    QCOMPARE(updatedUser->value(QStringLiteral("role_ids")).toString(), QStringLiteral("1,2"));

    // 权限选择器交互：搜索、仅看已选、变更摘要
    RbacPermissionSelector selector;
    selector.setConfirmationsEnabled(false);
    selector.setPermissions(permissions);
    selector.setCheckedIds({10000, 10105});
    QCOMPARE(selector.selectedIds(), QList<int>({10000, 10105}));
    QCOMPARE(selector.changeSummary({10000, 10105}), QStringLiteral("无变更"));
    QVERIFY(selector.changeSummary({10000}).contains(QStringLiteral("新增 1 项")));
    selector.setOnlySelectedVisible(true);
    QVERIFY(selector.findChild<QLineEdit *>(QStringLiteral("permSearch")) != nullptr);
    QVERIFY(selector.findChild<RbacChangePreview *>() == nullptr);

    RolePermissionDialog dialog(QStringLiteral("运维管理员"), permissions, {10000, 10105});
    dialog.setConfirmationsEnabled(false);
    QCOMPARE(dialog.permissionCount(), 24);
    QCOMPARE(dialog.selectedIds(), QList<int>({10000, 10105}));
    QCOMPARE(dialog.changeSummary(), QStringLiteral("无变更"));

    // 独立 RBAC 编辑器：同屏展示角色信息与权限、用户授权角色隔离
    const OmcModuleDef *roleDef = m_config.module(QStringLiteral("adminuser_role"));
    const OmcModuleDef *userDef = m_config.module(QStringLiteral("operator"));
    RbacRoleEditor roleEditor(roleDef, &m_config, &store, RbacRoleEditor::Mode::Edit, roleRecord);
    roleEditor.setConfirmationsEnabled(false);
    QCOMPARE(roleEditor.selectedPermissionIds(), QList<int>({10105, 10106}));
    QVERIFY(roleEditor.findChild<RbacPermissionSelector *>() != nullptr);
    QVERIFY(roleEditor.findChild<RbacChangePreview *>() != nullptr);
    QJsonObject userRecord = store.records(QStringLiteral("operator")).first();
    RbacUserRoleEditor userEditor(userDef, rolesAction, &m_config, &store, userRecord);
    userEditor.setConfirmationsEnabled(false);
    QVERIFY(userEditor.findChild<RbacChangePreview *>() != nullptr);
}

#ifdef FAKE_DATA_MODE
void TestOmc::fakeApiWorkflow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    OmcApiClient client;
    client.enableFakeData(&m_config, dir.path(), true);
    client.setHost(QStringLiteral("127.0.0.1"));

    // 登录仍由 API 客户端完成：错误凭据失败，配置账号返回权限清单
    QVERIFY(!client.login(QStringLiteral("admin"), QStringLiteral("wrong")).ok());
    const OmcApiResponse adminLogin = client.login(QStringLiteral("admin"), QStringLiteral("admin123"));
    QVERIFY2(adminLogin.ok(), qPrintable(adminLogin.message()));
    QVERIFY(client.hasPermission(10000));
    const OmcApiResponse opsLogin = client.login(QStringLiteral("ops"), QStringLiteral("ops123"));
    QVERIFY2(opsLogin.ok(), qPrintable(opsLogin.message()));
    QVERIFY(client.hasPermission(10001));
    QVERIFY(!client.hasPermission(10000));
    QVERIFY(client.login(QStringLiteral("admin"), QStringLiteral("admin123")).ok());

    // 所有模块都通过 OmcRemoteRepository → OmcApiClient → 模拟 OMS 响应查询
    for (const OmcModuleDef &def : m_config.modules) {
        OmcRemoteRepository repo(&client, def.api);
        QString error;
        QVERIFY2(repo.open(def.key, def.schema, &error), qPrintable(def.key + QStringLiteral("：") + error));
        RecordQuery query;
        query.limit = 20;
        query.dateField = def.api.dateField;
        if (def.api.dateRange) {
            query.beginDate = QStringLiteral("20230101");
            query.endDate = QStringLiteral("20991231");
        }
        if (def.key == QLatin1String("sec_info"))
            query.filters.insert(QStringLiteral("stock_code"), QStringLiteral("000001"));
        const RecordPage page = repo.queryPage(query, &error);
        QVERIFY2(error.isEmpty(), qPrintable(def.key + QStringLiteral("：") + error));
        QVERIFY2(!page.rows.isEmpty(), qPrintable(def.key));
    }

    const OmcModuleDef *orderDef = m_config.module(QStringLiteral("order"));
    QVERIFY(orderDef != nullptr);
    {
        OmcRemoteRepository repo(&client, orderDef->api);
        QString error;
        QVERIFY(repo.open(orderDef->key, orderDef->schema, &error));
        RecordQuery query;
        query.limit = 5;
        query.dateField = orderDef->api.dateField;
        query.beginDate = QStringLiteral("20230101");
        query.endDate = QStringLiteral("20991231");
        const RecordPage first = repo.queryPage(query, &error);
        query.offset = 5;
        const RecordPage second = repo.queryPage(query, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(first.rows.size(), 5);
        QCOMPARE(second.rows.size(), 5);
        QCOMPARE(first.totalCount, 5305);
        QVERIFY(first.rows.first().value(QStringLiteral("id")).toVariant().toLongLong()
                != second.rows.first().value(QStringLiteral("id")).toVariant().toLongLong());
        query.offset = 0;
        query.filters.insert(QStringLiteral("symbol"), QStringLiteral("000001.SZ"));
        const RecordPage filtered = repo.queryPage(query, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(filtered.totalCount, 258);
    }

    // 通过同一套 HTTP 信封完成新增 / 修改 / 删除
    const OmcModuleDef *configDef = m_config.module(QStringLiteral("config"));
    QVERIFY(configDef != nullptr);
    {
        OmcRemoteRepository repo(&client, configDef->api);
        QString error;
        QVERIFY(repo.open(configDef->key, configDef->schema, &error));
        QJsonObject input;
        input.insert(QStringLiteral("module_name"), QStringLiteral("FAKE_API_TEST"));
        input.insert(QStringLiteral("instance_name"), QStringLiteral("tmp"));
        input.insert(QStringLiteral("config_item_name"), QStringLiteral("fake"));
        input.insert(QStringLiteral("config_item_value"), QStringLiteral("1"));
        input.insert(QStringLiteral("description"), QStringLiteral("fake api temp"));
        const std::optional<QJsonObject> inserted = repo.insert(input, &error);
        QVERIFY2(inserted.has_value(), qPrintable(error));
        const qint64 id = inserted->value(QStringLiteral("id")).toVariant().toLongLong();
        QJsonObject updated = *inserted;
        updated.insert(QStringLiteral("description"), QStringLiteral("fake api updated"));
        const std::optional<QJsonObject> after = repo.update(updated, &error);
        QVERIFY2(after.has_value(), qPrintable(error));
        QCOMPARE(after->value(QStringLiteral("description")).toString(), QStringLiteral("fake api updated"));
        QVERIFY2(repo.remove(id, &error), qPrintable(error));
    }

    // 管理员 / 交易员角色的权限读取与保存分别命中各自角色模块
    const OmcModuleDef *adminRole = m_config.module(QStringLiteral("adminuser_role"));
    const OmcModuleDef *tradeRole = m_config.module(QStringLiteral("tradeuser_role"));
    QVERIFY(adminRole && tradeRole);
    OmcRemoteRepository adminRoleRepo(&client, adminRole->api);
    OmcRemoteRepository tradeRoleRepo(&client, tradeRole->api);
    QString error;
    QVERIFY(adminRoleRepo.open(adminRole->key, adminRole->schema, &error));
    QVERIFY(tradeRoleRepo.open(tradeRole->key, tradeRole->schema, &error));
    RecordQuery roleQuery;
    roleQuery.limit = 10;
    const QJsonObject adminRoleRecord = adminRoleRepo.queryPage(roleQuery, &error).rows.first();
    const qint64 adminRoleId = adminRoleRecord.value(QStringLiteral("id")).toVariant().toLongLong();
    QVERIFY2(!adminRoleRepo.fetchRolePermissionIds(adminRoleId, &error).isEmpty(), qPrintable(error));
    QJsonObject roleContext;
    QJsonArray permissionIds;
    permissionIds.append(10000);
    permissionIds.append(10001);
    roleContext.insert(QStringLiteral("permission_id_list"), permissionIds);
    QVERIFY2(adminRoleRepo.executeAction(QStringLiteral("permissions"), adminRoleRecord, roleContext, &error),
             qPrintable(error));
    QCOMPARE(adminRoleRepo.fetchRolePermissionIds(adminRoleId, &error), QList<int>({10000, 10001}));

    const QJsonObject tradeRoleRecord = tradeRoleRepo.queryPage(roleQuery, &error).rows.first();
    const int tradeRoleId = tradeRoleRecord.value(QStringLiteral("id")).toInt();
    QVERIFY(tradeRoleId > 1000);
    QVERIFY2(!tradeRoleRepo.fetchRolePermissionIds(tradeRoleId, &error).isEmpty(), qPrintable(error));
    QJsonObject tradeRoleContext;
    QJsonArray tradePermissionIds;
    tradePermissionIds.append(8);
    tradePermissionIds.append(10);
    tradeRoleContext.insert(QStringLiteral("permission_id_list"), tradePermissionIds);
    QVERIFY2(tradeRoleRepo.executeAction(QStringLiteral("permissions"), tradeRoleRecord, tradeRoleContext, &error),
             qPrintable(error));
    QCOMPARE(tradeRoleRepo.fetchRolePermissionIds(tradeRoleId, &error),
             QList<int>({8, 10}));

    // 交易员角色绑定动作：机构交易员 / 个人交易员主键不冲突
    const OmcModuleDef *instTrader = m_config.module(QStringLiteral("inst_trader"));
    QVERIFY(instTrader != nullptr);
    OmcRemoteRepository instRepo(&client, instTrader->api);
    QVERIFY(instRepo.open(instTrader->key, instTrader->schema, &error));
    RecordQuery oneRow;
    oneRow.limit = 1;
    const QJsonObject instTraderRecord = instRepo.queryPage(oneRow, &error).rows.first();
    const qint64 instTraderId = instTraderRecord.value(QStringLiteral("id")).toVariant().toLongLong();
    QVERIFY(instTraderId > 1000);
    QJsonObject roleBinding;
    QJsonArray roleIds;
    roleIds.append(tradeRoleId);
    roleBinding.insert(QStringLiteral("role_id_list"), roleIds);
    QVERIFY2(instRepo.executeAction(QStringLiteral("roles"), instTraderRecord, roleBinding, &error),
             qPrintable(error));
    QCOMPARE(instRepo.fetchBoundRoleIds(instTraderId, QStringLiteral("/data/tradeuser_role"),
                                        QStringLiteral("trader_id"), &error),
             QList<int>({tradeRoleId}));

    // 机构交易员绑定资金账号：GET 候选状态与 PUT 提交都经 HTTP 接口
    QMultiMap<QString, QString> bindQuery;
    bindQuery.insert(QStringLiteral("trader_id"), QString::number(instTraderId));
    const OmcApiResponse accountsResponse = client.get(QStringLiteral("/data/pro_tradeuser_account"), bindQuery);
    QVERIFY2(accountsResponse.ok(), qPrintable(accountsResponse.message()));
    QVERIFY(!accountsResponse.data.isEmpty());
    const qint64 productAccountId = accountsResponse.data.first().toObject()
                                        .value(QStringLiteral("id")).toVariant().toLongLong();
    QJsonObject bindBody;
    bindBody.insert(QStringLiteral("trader_id"), instTraderId);
    QJsonArray accountIds;
    accountIds.append(productAccountId);
    bindBody.insert(QStringLiteral("account_id_list"), accountIds);
    QMultiMap<QString, QString> bindParams;
    bindParams.insert(QStringLiteral("special_update"), QStringLiteral("tradeuser_account"));
    const OmcApiResponse bindResponse = client.put(QStringLiteral("/data/pro_tradeuser_account"),
                                                   bindBody, bindParams);
    QVERIFY2(bindResponse.ok(), qPrintable(bindResponse.message()));
    bool foundBinding = false;
    for (const QJsonValue &value : client.get(QStringLiteral("/data/pro_tradeuser_account"), bindQuery).data) {
        const QJsonObject row = value.toObject();
        if (row.value(QStringLiteral("id")).toVariant().toLongLong() == productAccountId)
            foundBinding = row.value(QStringLiteral("trader_id")).toVariant().toLongLong() == instTraderId;
    }
    QVERIFY(foundBinding);
    {
        LoginWindow login(&m_config, &client);
        QVERIFY(!login.attemptLogin(QStringLiteral("admin"), QStringLiteral("wrong")));
        QVERIFY(login.attemptLogin(QStringLiteral("admin"), QStringLiteral("admin123")));
        QCOMPARE(login.user().username, QStringLiteral("admin"));
        QVERIFY(!login.site().ip.isEmpty());
    }
    client.logout();
}
#endif

QTEST_MAIN(TestOmc)
#include "tst_omc.moc"
