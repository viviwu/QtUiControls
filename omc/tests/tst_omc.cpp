/**
* @file
* @brief OMC 单元测试：配置加载、示例数据、仓储 CRUD、显示规则、权限编号与登录认证
* @author wuxw
*/

#include "app/omc_config.h"
#include "app/omc_store.h"
#include "model/record_table_model.h"
#include "model/record_validator.h"
#include "view/record_edit_dialog.h"
#include "view/record_form_widget.h"
#include "view/role_permission_dialog.h"
#include "viewmodel/record_view_model.h"

#include <QDir>
#include <QJsonArray>
#include <QLineEdit>
#include <QJsonObject>
#include <QRegularExpressionValidator>
#include <QTemporaryDir>
#include <QtTest>
#include <QValidator>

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
    void permissionIdHelpers();
    void loginAuthentication();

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
    QCOMPARE(m_config.modules.size(), 21);
    QCOMPARE(m_config.groups.size(), 6);
    QVERIFY(m_config.module(QStringLiteral("legacy_acct")) != nullptr);
    QVERIFY(m_config.module(QStringLiteral("market_gateway")) != nullptr);
    QVERIFY(m_config.module(QStringLiteral("quote_gateway")) == nullptr);
    QVERIFY(m_config.module(QStringLiteral("trader_migration")) == nullptr);

    const OmcModuleDef *legacy = m_config.module(QStringLiteral("legacy_acct"));
    QVERIFY(legacy != nullptr);
    QCOMPARE(legacy->schema.fields.size(), 27);
    QCOMPARE(legacy->schema.filterFields.size(), 3);
    QVERIFY(legacy->canCreate && legacy->canEdit && legacy->canDelete);

    const OmcModuleDef *order = m_config.module(QStringLiteral("order"));
    QVERIFY(order != nullptr);
    QVERIFY(!order->canCreate && !order->canEdit && !order->canDelete);

    const OmcModuleDef *gateway = m_config.module(QStringLiteral("trade_gateway"));
    QVERIFY(gateway != nullptr);
    QVERIFY(!gateway->canCreate && !gateway->canEdit && !gateway->canDelete);

    const OmcModuleDef *role = m_config.module(QStringLiteral("adminuser_role"));
    QVERIFY(role != nullptr);
    QVERIFY(role->actions.contains(QStringLiteral("permissions")));
    QCOMPARE(m_config.permissions.value(QStringLiteral("adminuser_role")).size(), 27);
    QCOMPARE(m_config.permissions.value(QStringLiteral("tradeuser_role")).size(), 27);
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
    QCOMPARE(reopened.count(QStringLiteral("order")), 398);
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
    QCOMPARE(order->totalCount(), 398);

    query.offset = 300;
    QVERIFY(order->setQuery(query));
    QCOMPARE(order->visibleCount(), 98);
    QCOMPARE(order->totalCount(), 398);

    // 带字段条件时忽略分页，一次返回全部匹配记录
    query.offset = 0;
    query.filters.insert(QStringLiteral("symbol"), QStringLiteral("000001.SZ"));
    QVERIFY(order->setQuery(query));
    QCOMPARE(order->visibleCount(), 187);
    QCOMPARE(order->totalCount(), 187);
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
    QCOMPARE(order->totalCount(), 398);
}

void TestOmc::apiDefinitionsLoaded()
{
    const OmcModuleDef *legacy = m_config.module(QStringLiteral("legacy_acct"));
    QVERIFY(legacy != nullptr);
    QVERIFY(legacy->api.enabled);
    QCOMPARE(legacy->api.listPath, QStringLiteral("/data/account"));
    QCOMPARE(legacy->api.fixedQuery.value(QStringLiteral("cust_id")), QStringLiteral("0"));
    QVERIFY(legacy->api.actions.contains(QStringLiteral("nullify")));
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
    QVERIFY(config->canCreate && config->canEdit && config->canDelete);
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

void TestOmc::permissionIdHelpers()
{
    QCOMPARE(RolePermissionDialog::parseIds(QStringLiteral("101,102,101,x,0")), QList<int>({101, 102}));
    QCOMPARE(RolePermissionDialog::joinIds({102, 101, 102}), QStringLiteral("101,102"));
    RolePermissionDialog dialog(QStringLiteral("superuser"),
                                m_config.permissions.value(QStringLiteral("adminuser_role")),
                                {10000, 10121});
    QCOMPARE(dialog.permissionCount(), 27);
    QCOMPARE(dialog.selectedIds(), QList<int>({10000, 10121}));
}

void TestOmc::loginAuthentication()
{
    QVERIFY(m_config.authenticate(QStringLiteral("admin"), QStringLiteral("admin123")) != nullptr);
    QVERIFY(m_config.authenticate(QStringLiteral("ops"), QStringLiteral("ops123")) != nullptr);
    QVERIFY(m_config.authenticate(QStringLiteral("admin"), QStringLiteral("bad")) == nullptr);
    QVERIFY(m_config.authenticate(QStringLiteral("nobody"), QStringLiteral("admin123")) == nullptr);
}

QTEST_MAIN(TestOmc)
#include "tst_omc.moc"
