/**
* @file
* @brief addressbook 集成测试：配置加载、示例数据、字段映射、主窗口 CRUD 流程与「只改配置新增字段」
* @author wuxw
*/

#include "app/record_config.h"
#include "model/record_lifecycle.h"
#include "model/record_table_model.h"
#include "model/record_validator.h"
#include "storage/record_repository.h"
#include "view/record_edit_dialog.h"
#include "view/record_form_widget.h"
#include "view/record_manager_window.h"
#include "viewmodel/record_view_model.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <functional>

namespace {

QString configPath()
{
    return QStringLiteral(ADDRESSBOOK_CONFIG_DIR "/addressbook.json");
}

bool loadAddressConfig(RecordConfig *config, QString *error)
{
    return RecordConfig::loadFromFile(configPath(), config, error);
}

QString dataFilePath(const QTemporaryDir &dir, StorageBackend backend)
{
    switch (backend) {
    case StorageBackend::Sqlite:
        return dir.filePath(QStringLiteral("addressbook.db"));
    case StorageBackend::Json:
        return dir.filePath(QStringLiteral("addressbook.json"));
    case StorageBackend::Csv:
        return dir.filePath(QStringLiteral("addressbook.csv"));
    }
    return dir.filePath(QStringLiteral("addressbook.db"));
}

/**
 * @brief 弹窗打开后（模态 exec 的嵌套事件循环中）执行 handler
 *
 * QTest 的鼠标事件会在双击过程中处理事件循环，因此不能用 singleShot(0) 抢跑；
 * 这里用轮询定时器等到弹窗真正可见后再交互，避免测试阻塞在模态弹窗上。
 */
void onDialogOpened(QWidget *window, std::function<void(RecordEditDialog *)> handler)
{
    auto *timer = new QTimer(window);
    timer->setInterval(10);
    QObject::connect(timer, &QTimer::timeout, window, [timer, window, handler]() {
        auto *dialog = window->findChild<RecordEditDialog *>();
        if (!dialog || !dialog->isVisible())
            return;
        timer->stop();
        timer->deleteLater();
        handler(dialog);
    });
    timer->start();
    QTimer::singleShot(5000, timer, &QObject::deleteLater);
}

} // namespace

class TestAddressBook : public QObject {
    Q_OBJECT
private slots:
    void configAndSeed();
    void formMapsAllFieldTypes();
    void windowEndToEnd();
    void configDrivenNewField_data();
    void configDrivenNewField();
};

void TestAddressBook::configAndSeed()
{
    RecordConfig config;
    QString error;
    QVERIFY2(loadAddressConfig(&config, &error), qPrintable(error));
    const RecordSchema &schema = config.schema;

    QCOMPARE(schema.name, QStringLiteral("contacts"));
    QCOMPARE(schema.title, QStringLiteral("通讯录"));
    QCOMPARE(schema.recordLabel, QStringLiteral("联系人"));
    QCOMPARE(schema.displayField, QStringLiteral("name"));
    QVERIFY(config.defaultBackend == StorageBackend::Sqlite);
    QCOMPARE(config.storageFile, QStringLiteral("addressbook.db"));
    QVERIFY(config.seedFile.endsWith(QStringLiteral("addressbook.seed.json")));
    QVERIFY(QFileInfo::exists(config.seedFile));

    QCOMPARE(schema.fields.size(), 15);
    QCOMPARE(schema.primaryKey(), QStringLiteral("id"));
    QCOMPARE(schema.tableFields().size(), 11);
    QCOMPARE(schema.searchFieldKeys().size(), 7);

    const Field *idField = schema.field(QStringLiteral("id"));
    QVERIFY(idField && idField->type == FieldType::Int && !idField->isEditable);
    QVERIFY(idField->autoFill == AutoFill::PrimaryKey);
    // 数字枚举：0=未知 / 1=男 / 2=女 / 3=其他，存储 int，界面显示 label
    const Field *gender = schema.field(QStringLiteral("gender"));
    QVERIFY(gender && gender->type == FieldType::Enum && gender->isEditable);
    QCOMPARE(gender->enumOptions.size(), 4);
    QCOMPARE(gender->enumOptions.at(0).value, 0);
    QCOMPARE(gender->enumOptions.at(0).label, QStringLiteral("未知"));
    QCOMPARE(gender->enumOptions.at(1).value, 1);
    QCOMPARE(gender->enumOptions.at(1).label, QStringLiteral("男"));
    QCOMPARE(gender->enumOptions.at(2).value, 2);
    QCOMPARE(gender->enumOptions.at(2).label, QStringLiteral("女"));
    QCOMPARE(gender->enumOptions.at(3).value, 3);
    QCOMPARE(gender->enumOptions.at(3).label, QStringLiteral("其他"));
    QCOMPARE(gender->enumFallbackValue(), 0);
    QVERIFY(gender->tableStyle == TableStyle::Badge);
    QVERIFY(gender->isTableVisible);
    QVERIFY(gender->options.isEmpty());
    // 字符串枚举（OptionStr）：有限候选词数组，原样存储
    const Field *source = schema.field(QStringLiteral("source"));
    QVERIFY(source && source->type == FieldType::OptionStr && source->isRequired && source->isEditable);
    QCOMPARE(source->options, (QStringList{QStringLiteral("手动录入"), QStringLiteral("名片扫描"),
                                           QStringLiteral("批量导入"), QStringLiteral("接口同步")}));
    QVERIFY(source->optionFallback().isEmpty());
    QVERIFY(source->tableStyle == TableStyle::Badge);
    QVERIFY(source->isTableVisible);
    QVERIFY(source->enumOptions.isEmpty());
    const Field *email = schema.field(QStringLiteral("email"));
    QVERIFY(email && !email->isTableVisible && email->type == FieldType::String && !email->regexPattern.isEmpty());
    const Field *rating = schema.field(QStringLiteral("rating"));
    QVERIFY(rating && rating->type == FieldType::Double && rating->tableStyle == TableStyle::Stars);
    QCOMPARE(rating->decimalPlaces, 1);
    const Field *favorite = schema.field(QStringLiteral("favorite"));
    QVERIFY(favorite && favorite->type == FieldType::Bool && favorite->trueText == QStringLiteral("常用"));
    const Field *notes = schema.field(QStringLiteral("notes"));
    QVERIFY(notes && notes->isMultiline && !notes->isTableVisible);
    const Field *updatedAt = schema.field(QStringLiteral("updatedAt"));
    QVERIFY(updatedAt && updatedAt->autoFill == AutoFill::UpdatedAt && !updatedAt->isEditable);

    std::unique_ptr<RecordRepository> repo = createRecordRepository(StorageBackend::Sqlite);
    QVERIFY(repo != nullptr);
    QVERIFY2(repo->open(QStringLiteral(":memory:"), schema, &error), qPrintable(error));
    int inserted = 0;
    QVERIFY2(repo->seedFromJsonFile(config.seedFile, &inserted, &error), qPrintable(error));
    QCOMPARE(inserted, 10);
    QCOMPARE(repo->count(&error), 10);

    // 示例数据全部通过配置中的校验规则，并自动补齐主键与时间戳
    const QList<QJsonObject> all = repo->list(QString(), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(all.size(), 10);
    for (const QJsonObject &record : all) {
        QVERIFY(RecordValidator::validateRecord(schema, record).isEmpty());
        QVERIFY(RecordLifecycle::primaryKeyOf(schema, record) > 0);
        QVERIFY(QDateTime::fromString(record.value(QStringLiteral("createdAt")).toString(), Qt::ISODate).isValid());
        QVERIFY(record.value(QStringLiteral("gender")).isDouble());
        QVERIFY(!record.value(QStringLiteral("source")).toString().isEmpty());
    }
    QCOMPARE(all.at(0).value(QStringLiteral("gender")).toInt(), 2);
    QCOMPARE(all.at(0).value(QStringLiteral("source")).toString(), QStringLiteral("手动录入"));

    // 搜索：多关键词 AND、跨字段、ASCII 大小写不敏感、OptionStr 候选词可搜索
    QCOMPARE(repo->list(QStringLiteral("云杉"), &error).size(), 2);
    QCOMPARE(repo->list(QStringLiteral("云杉 后端"), &error).size(), 1);
    QCOMPARE(repo->list(QStringLiteral("星海"), &error).size(), 2);
    QCOMPARE(repo->list(QStringLiteral("LIN.XIAOWEN"), &error).size(), 1);
    QCOMPARE(repo->list(QStringLiteral("名片扫描"), &error).size(), 3);
    QCOMPARE(repo->list(QStringLiteral("接口同步"), &error).size(), 2);
    QCOMPARE(repo->list(QStringLiteral("名片扫描 星海"), &error).size(), 1);
    QVERIFY(repo->list(QStringLiteral("不存在的人"), &error).isEmpty());

    // 数字枚举校验：不在 options 中的值被拒绝
    {
        QJsonObject bad = all.first();
        RecordLifecycle::setPrimaryKey(schema, &bad, 0);
        bad.insert(QStringLiteral("gender"), 9);
        QVERIFY(!repo->insert(bad, &error).has_value());
        QVERIFY(error.contains(QStringLiteral("选项")));
        QCOMPARE(repo->count(&error), 10);
    }

    // 字符串枚举校验：不在候选词中的值被拒绝
    {
        QJsonObject bad = all.first();
        RecordLifecycle::setPrimaryKey(schema, &bad, 0);
        bad.insert(QStringLiteral("source"), QStringLiteral("陌生拜访"));
        QVERIFY(!repo->insert(bad, &error).has_value());
        QVERIFY(error.contains(QStringLiteral("选项")));
        QCOMPARE(repo->count(&error), 10);
    }

    // 重复 seed 不会写入重复数据
    int secondInserted = -1;
    QVERIFY2(repo->seedFromJsonFile(config.seedFile, &secondInserted, &error), qPrintable(error));
    QCOMPARE(secondInserted, 0);
    QCOMPARE(repo->count(&error), 10);
}

void TestAddressBook::formMapsAllFieldTypes()
{
    RecordConfig config;
    QString error;
    QVERIFY2(loadAddressConfig(&config, &error), qPrintable(error));
    const RecordSchema &schema = config.schema;

    RecordFormWidget form;
    form.setSchema(schema);
    form.show();
    QVERIFY(QTest::qWaitForWindowExposed(&form));

    auto *nameEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("name")));
    auto *genderCombo = qobject_cast<QComboBox *>(form.editor(QStringLiteral("gender")));
    auto *sourceCombo = qobject_cast<QComboBox *>(form.editor(QStringLiteral("source")));
    auto *emailEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("email")));
    auto *importanceSpin = qobject_cast<QSpinBox *>(form.editor(QStringLiteral("importance")));
    auto *ratingSpin = qobject_cast<QDoubleSpinBox *>(form.editor(QStringLiteral("rating")));
    auto *favoriteCheck = qobject_cast<QCheckBox *>(form.editor(QStringLiteral("favorite")));
    auto *birthdayEdit = qobject_cast<QDateEdit *>(form.editor(QStringLiteral("birthday")));
    auto *notesEdit = qobject_cast<QPlainTextEdit *>(form.editor(QStringLiteral("notes")));
    auto *idSpin = qobject_cast<QSpinBox *>(form.editor(QStringLiteral("id")));
    auto *createdEdit = qobject_cast<QDateTimeEdit *>(form.editor(QStringLiteral("createdAt")));
    auto *updatedEdit = qobject_cast<QDateTimeEdit *>(form.editor(QStringLiteral("updatedAt")));
    QVERIFY(nameEdit && genderCombo && sourceCombo && emailEdit && importanceSpin && ratingSpin && favoriteCheck
            && birthdayEdit && notesEdit && idSpin && createdEdit && updatedEdit);

    // 数字枚举（Enum）：下拉框显示 label，data 为 int；无占位项，默认选中 default（0=未知）
    QCOMPARE(genderCombo->count(), 4);
    QCOMPARE(genderCombo->itemText(0), QStringLiteral("未知"));
    QCOMPARE(genderCombo->itemText(1), QStringLiteral("男"));
    QCOMPARE(genderCombo->itemText(2), QStringLiteral("女"));
    QCOMPARE(genderCombo->itemText(3), QStringLiteral("其他"));
    QCOMPARE(genderCombo->itemData(0).toInt(), 0);
    QCOMPARE(genderCombo->itemData(1).toInt(), 1);
    QCOMPARE(genderCombo->itemData(2).toInt(), 2);
    QCOMPARE(genderCombo->itemData(3).toInt(), 3);
    QCOMPARE(genderCombo->currentIndex(), 0);
    QVERIFY(genderCombo->isEnabled());
    QCOMPARE(form.values().value(QStringLiteral("gender")).toInt(), 0);

    // 字符串枚举（OptionStr）：占位项（空串）+ 候选词，未选时为空串
    QCOMPARE(sourceCombo->count(), 5);
    QCOMPARE(sourceCombo->itemText(0), QStringLiteral("请选择来源"));
    QCOMPARE(sourceCombo->itemData(0).toString(), QString());
    QCOMPARE(sourceCombo->itemData(1).toString(), QStringLiteral("手动录入"));
    QCOMPARE(sourceCombo->itemData(2).toString(), QStringLiteral("名片扫描"));
    QCOMPARE(sourceCombo->itemData(3).toString(), QStringLiteral("批量导入"));
    QCOMPARE(sourceCombo->itemData(4).toString(), QStringLiteral("接口同步"));
    QCOMPARE(sourceCombo->currentIndex(), 0);
    QVERIFY(sourceCombo->isEnabled());
    QCOMPARE(form.values().value(QStringLiteral("source")).toString(), QString());

    // 只读字段不可编辑；可编辑字段可编辑
    QVERIFY(idSpin->isReadOnly());
    QVERIFY(createdEdit->isReadOnly());
    QVERIFY(updatedEdit->isReadOnly());
    QVERIFY(!createdEdit->calendarPopup());
    QVERIFY(!updatedEdit->calendarPopup());
    QCOMPARE(idSpin->specialValueText(), QStringLiteral("保存后自动生成"));
    QCOMPARE(createdEdit->specialValueText(), QStringLiteral("保存后自动生成"));
    QCOMPARE(updatedEdit->specialValueText(), QStringLiteral("保存后自动生成"));
    QVERIFY(!nameEdit->isReadOnly());
    QVERIFY(!emailEdit->isReadOnly());
    QVERIFY(!importanceSpin->isReadOnly());
    QVERIFY(!ratingSpin->isReadOnly());
    QVERIFY(favoriteCheck->isEnabled());
    QVERIFY(!birthdayEdit->isReadOnly());
    QVERIFY(birthdayEdit->calendarPopup());
    QVERIFY(!notesEdit->isReadOnly());

    // 类型相关的控件配置
    QCOMPARE(importanceSpin->minimum(), 1);
    QCOMPARE(importanceSpin->maximum(), 5);
    QCOMPARE(importanceSpin->suffix(), QStringLiteral(" 级"));
    QCOMPARE(ratingSpin->minimum(), 0.0);
    QCOMPARE(ratingSpin->maximum(), 5.0);
    QCOMPARE(ratingSpin->decimals(), 1);
    QCOMPARE(ratingSpin->singleStep(), 0.1);
    QCOMPARE(ratingSpin->suffix(), QStringLiteral(" 分"));
    QCOMPARE(favoriteCheck->text(), QStringLiteral("标记为常用联系人"));
    QCOMPARE(birthdayEdit->specialValueText(), QStringLiteral("未填写"));
    QCOMPARE(birthdayEdit->minimumDate(), QDate(1900, 1, 1));
    QCOMPARE(notesEdit->placeholderText(), QStringLiteral("补充说明、沟通偏好等"));

    QVERIFY(form.fieldLabel(QStringLiteral("name"))->text().contains(QStringLiteral("姓名")));
    QVERIFY(form.fieldLabel(QStringLiteral("name"))->text().contains(QStringLiteral("F04438")));
    QVERIFY(form.fieldLabel(QStringLiteral("createdAt"))->text().contains(QStringLiteral("只读")));

    const QJsonObject defaults = form.values();
    QCOMPARE(defaults.size(), schema.fields.size());
    QCOMPARE(defaults.value(QStringLiteral("id")).toInt(), 0);
    QVERIFY(defaults.value(QStringLiteral("name")).toString().isEmpty());
    QCOMPARE(defaults.value(QStringLiteral("gender")).toInt(), 0);
    QVERIFY(defaults.value(QStringLiteral("source")).toString().isEmpty());
    QCOMPARE(defaults.value(QStringLiteral("importance")).toInt(), 3);
    QCOMPARE(defaults.value(QStringLiteral("rating")).toDouble(), 0.0);
    QCOMPARE(defaults.value(QStringLiteral("favorite")).toBool(), false);
    QVERIFY(defaults.value(QStringLiteral("birthday")).toString().isEmpty());
    QVERIFY(defaults.value(QStringLiteral("createdAt")).toString().isEmpty());
    QVERIFY(defaults.value(QStringLiteral("updatedAt")).toString().isEmpty());

    // 空表单：必填的姓名、电话、来源报错；数字枚举始终有合法值、可选邮箱不报错
    QVERIFY(!form.validate());
    QVERIFY(!form.errorLabel(QStringLiteral("name"))->isHidden());
    QVERIFY(!form.errorLabel(QStringLiteral("phone"))->isHidden());
    QVERIFY(!form.errorLabel(QStringLiteral("source"))->isHidden());
    QVERIFY(form.errorLabel(QStringLiteral("source"))->text().contains(QStringLiteral("来源")));
    QVERIFY(form.errorLabel(QStringLiteral("gender"))->isHidden());
    QVERIFY(form.errorLabel(QStringLiteral("email"))->isHidden());
    QCOMPARE(form.firstInvalidFieldKey(), QStringLiteral("name"));

    // 选择来源后该字段错误立即清除
    sourceCombo->setCurrentIndex(sourceCombo->findData(QStringLiteral("名片扫描")));
    QVERIFY(form.errorLabel(QStringLiteral("source"))->isHidden());
    QCOMPARE(form.values().value(QStringLiteral("source")).toString(), QStringLiteral("名片扫描"));
    QVERIFY(!form.validate());
    QVERIFY(form.errorLabel(QStringLiteral("source"))->isHidden());
    QVERIFY(!form.errorLabel(QStringLiteral("name"))->isHidden());

    // 数字枚举选择：values() 收集到 int，label 只用于显示
    genderCombo->setCurrentIndex(genderCombo->findData(2));
    QCOMPARE(form.values().value(QStringLiteral("gender")).toInt(), 2);
    form.close();
}

void TestAddressBook::windowEndToEnd()
{
    RecordConfig config;
    QString error;
    QVERIFY2(loadAddressConfig(&config, &error), qPrintable(error));

    std::unique_ptr<RecordRepository> repo = createRecordRepository(StorageBackend::Sqlite);
    QVERIFY2(repo->open(QStringLiteral(":memory:"), config.schema, &error), qPrintable(error));
    int inserted = 0;
    QVERIFY2(repo->seedFromJsonFile(config.seedFile, &inserted, &error), qPrintable(error));
    QCOMPARE(inserted, 10);

    RecordViewModel vm(repo.get());
    RecordManagerWindow window(&vm);
    window.setConfirmationsEnabled(false);
    window.resize(1380, 860);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(80);

    auto *table = window.findChild<QTableView *>(QStringLiteral("recordTable"));
    auto *searchEdit = window.findChild<QLineEdit *>(QStringLiteral("searchEdit"));
    auto *newButton = window.findChild<QPushButton *>(QStringLiteral("newButton"));
    auto *deleteButton = window.findChild<QPushButton *>(QStringLiteral("deleteButton"));
    auto *statusLabel = window.findChild<QLabel *>(QStringLiteral("statusLabel"));
    auto *tableStack = window.findChild<QStackedWidget *>(QStringLiteral("tableStack"));
    auto *tableHint = window.findChild<QLabel *>(QStringLiteral("tableHint"));
    QVERIFY(table && searchEdit && newButton && deleteButton && statusLabel && tableStack && tableHint);

    // 表单不再常驻主窗口，而是按需出现在弹窗中
    QVERIFY(window.findChild<RecordFormWidget *>() == nullptr);

    // 1. 初始：表格 10 行 11 列，自动选中首条
    QCOMPARE(table->model()->rowCount(), 10);
    QCOMPARE(table->model()->columnCount(), 11);
    QCOMPARE(table->model()->headerData(1, Qt::Horizontal).toString(), QStringLiteral("姓名"));
    QCOMPARE(table->model()->headerData(2, Qt::Horizontal).toString(), QStringLiteral("性别"));
    QCOMPARE(table->model()->headerData(3, Qt::Horizontal).toString(), QStringLiteral("来源"));
    // 数字枚举在表格中显示 label（性别列第 0 行为 2=女）
    QCOMPARE(table->model()->data(table->model()->index(0, 2)).toString(), QStringLiteral("女"));
    QCOMPARE(table->model()->data(table->model()->index(0, 3)).toString(), QStringLiteral("手动录入"));
    QCOMPARE(vm.currentId(), qint64(1));
    QVERIFY(deleteButton->isEnabled());
    QVERIFY(tableHint->text().contains(QStringLiteral("双击")));
    QVERIFY(table->selectionModel()->selectedRows().size() == 1);
    QCOMPARE(table->selectionModel()->selectedRows().first().data(RecordTableModel::RecordIdRole).toLongLong(),
             qint64(1));
    QVERIFY(statusLabel->text().contains(QStringLiteral("共 10 条")));
    QCOMPARE(tableStack->currentIndex(), 0);

    // 2. 双击首行弹出编辑弹窗：回填、修改、保存
    bool editDialogSeen = false;
    onDialogOpened(&window, [&](RecordEditDialog *dialog) {
        editDialogSeen = true;
        auto *form = dialog->form();
        auto *nameEdit = qobject_cast<QLineEdit *>(form->editor(QStringLiteral("name")));
        auto *genderCombo = qobject_cast<QComboBox *>(form->editor(QStringLiteral("gender")));
        auto *sourceCombo = qobject_cast<QComboBox *>(form->editor(QStringLiteral("source")));
        auto *saveButton = dialog->findChild<QPushButton *>(QStringLiteral("saveButton"));
        auto *dirtyLabel = dialog->findChild<QLabel *>(QStringLiteral("dirtyLabel"));
        auto *modeChip = dialog->findChild<QLabel *>(QStringLiteral("modeChip"));
        auto *dialogDeleteButton = dialog->findChild<QPushButton *>(QStringLiteral("deleteButton"));
        if (!nameEdit || !genderCombo || !sourceCombo || !saveButton || !dirtyLabel || !modeChip
            || !dialogDeleteButton)
            return;
        QCOMPARE(dialog->mode(), RecordEditDialog::Mode::Edit);
        QCOMPARE(modeChip->text(), QStringLiteral("编辑"));
        QCOMPARE(nameEdit->text(), QStringLiteral("林晓雯"));
        QCOMPARE(genderCombo->currentData().toInt(), 2);
        QCOMPARE(genderCombo->currentText(), QStringLiteral("女"));
        QCOMPARE(sourceCombo->currentData().toString(), QStringLiteral("手动录入"));
        QVERIFY(!saveButton->isEnabled());
        QVERIFY(dirtyLabel->isHidden());
        QVERIFY(!dialogDeleteButton->isHidden());
        nameEdit->setText(QStringLiteral("林晓雯（测试）"));
        QTest::qWait(10);
        QVERIFY(saveButton->isEnabled());
        QVERIFY(!dirtyLabel->isHidden());
        saveButton->click();
    });
    const QRect firstRowRect = table->visualRect(table->model()->index(0, 1));
    // 离屏平台下先单击激活窗口，再双击触发行编辑
    QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, firstRowRect.center());
    QTest::qWait(20);
    QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, firstRowRect.center());
    QTest::qWait(80);
    QVERIFY(editDialogSeen);
    QVERIFY(repo->findById(1, &error).has_value());
    QCOMPARE(repo->findById(1, &error)->value(QStringLiteral("name")).toString(), QStringLiteral("林晓雯（测试）"));
    QVERIFY(window.lastToastMessage().contains(QStringLiteral("已更新")));
    QVERIFY(window.findChild<RecordEditDialog *>() == nullptr);
    QCOMPARE(vm.currentId(), qint64(1));

    // 3. 点击「新建」按钮弹出新建弹窗：必填拦截 → 邮箱格式拦截 → 填写保存
    bool createDialogSeen = false;
    onDialogOpened(&window, [&](RecordEditDialog *dialog) {
        createDialogSeen = true;
        auto *form = dialog->form();
        auto *nameEdit = qobject_cast<QLineEdit *>(form->editor(QStringLiteral("name")));
        auto *phoneEdit = qobject_cast<QLineEdit *>(form->editor(QStringLiteral("phone")));
        auto *genderCombo = qobject_cast<QComboBox *>(form->editor(QStringLiteral("gender")));
        auto *sourceCombo = qobject_cast<QComboBox *>(form->editor(QStringLiteral("source")));
        auto *emailEdit = qobject_cast<QLineEdit *>(form->editor(QStringLiteral("email")));
        auto *importanceSpin = qobject_cast<QSpinBox *>(form->editor(QStringLiteral("importance")));
        auto *ratingSpin = qobject_cast<QDoubleSpinBox *>(form->editor(QStringLiteral("rating")));
        auto *favoriteCheck = qobject_cast<QCheckBox *>(form->editor(QStringLiteral("favorite")));
        auto *birthdayEdit = qobject_cast<QDateEdit *>(form->editor(QStringLiteral("birthday")));
        auto *notesEdit = qobject_cast<QPlainTextEdit *>(form->editor(QStringLiteral("notes")));
        auto *idSpin = qobject_cast<QSpinBox *>(form->editor(QStringLiteral("id")));
        auto *saveButton = dialog->findChild<QPushButton *>(QStringLiteral("saveButton"));
        auto *modeChip = dialog->findChild<QLabel *>(QStringLiteral("modeChip"));
        auto *dialogDeleteButton = dialog->findChild<QPushButton *>(QStringLiteral("deleteButton"));
        auto *errorLabel = dialog->findChild<QLabel *>(QStringLiteral("dialogError"));
        if (!nameEdit || !phoneEdit || !genderCombo || !sourceCombo || !emailEdit || !importanceSpin || !ratingSpin
            || !favoriteCheck || !birthdayEdit || !notesEdit || !idSpin || !saveButton || !modeChip
            || !dialogDeleteButton || !errorLabel)
            return;
        QCOMPARE(dialog->mode(), RecordEditDialog::Mode::Create);
        QCOMPARE(modeChip->text(), QStringLiteral("新建"));
        QCOMPARE(idSpin->value(), 0);
        QVERIFY(nameEdit->text().isEmpty());
        QVERIFY(phoneEdit->text().isEmpty());
        QCOMPARE(genderCombo->currentIndex(), 0);
        QCOMPARE(genderCombo->currentData().toInt(), 0);
        QCOMPARE(sourceCombo->currentIndex(), 0);
        QVERIFY(saveButton->isEnabled());
        QVERIFY(dialogDeleteButton->isHidden());

        // 空表单保存：必填校验拦截，弹窗保持打开
        saveButton->click();
        QTest::qWait(20);
        QVERIFY(dialog->isVisible());
        QVERIFY(!form->errorLabel(QStringLiteral("name"))->isHidden());
        QVERIFY(!form->errorLabel(QStringLiteral("phone"))->isHidden());
        QVERIFY(!form->errorLabel(QStringLiteral("source"))->isHidden());
        QVERIFY(form->errorLabel(QStringLiteral("gender"))->isHidden());
        QVERIFY(!errorLabel->isHidden());
        QVERIFY(errorLabel->text().contains(QStringLiteral("请先修正")));
        QCOMPARE(repo->count(&error), 10);

        // 邮箱格式错误被拦截
        nameEdit->setText(QStringLiteral("测试新增"));
        phoneEdit->setText(QStringLiteral("13800009999"));
        genderCombo->setCurrentIndex(genderCombo->findData(1));
        sourceCombo->setCurrentIndex(sourceCombo->findData(QStringLiteral("名片扫描")));
        emailEdit->setText(QStringLiteral("bad-email"));
        QTest::qWait(20);
        saveButton->click();
        QTest::qWait(20);
        QVERIFY(!form->errorLabel(QStringLiteral("email"))->isHidden());
        QVERIFY(form->errorLabel(QStringLiteral("email"))->text().contains(QStringLiteral("邮箱格式")));
        QVERIFY(form->errorLabel(QStringLiteral("name"))->isHidden());
        QVERIFY(form->errorLabel(QStringLiteral("phone"))->isHidden());
        QVERIFY(form->errorLabel(QStringLiteral("source"))->isHidden());
        QVERIFY(form->errorLabel(QStringLiteral("gender"))->isHidden());
        QCOMPARE(repo->count(&error), 10);

        // 修正后保存
        emailEdit->setText(QStringLiteral("new.contact@example.com"));
        importanceSpin->setValue(5);
        ratingSpin->setValue(4.6);
        favoriteCheck->setChecked(true);
        birthdayEdit->setDate(QDate(1996, 6, 15));
        notesEdit->setPlainText(QStringLiteral("自测备注\n第二行"));
        QTest::qWait(20);
        saveButton->click();
    });
    newButton->click();
    QTest::qWait(100);
    QVERIFY(createDialogSeen);
    QVERIFY(window.findChild<RecordEditDialog *>() == nullptr);
    QCOMPARE(repo->count(&error), 11);
    const qint64 newId = vm.currentId();
    QVERIFY(newId > 10);
    QVERIFY(window.lastToastMessage().contains(QStringLiteral("已添加")));
    QVERIFY(table->selectionModel()->selectedRows().size() == 1);
    QCOMPARE(table->selectionModel()->selectedRows().first().data(RecordTableModel::RecordIdRole).toLongLong(),
             newId);

    const std::optional<QJsonObject> saved = repo->findById(newId, &error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->value(QStringLiteral("name")).toString(), QStringLiteral("测试新增"));
    QCOMPARE(saved->value(QStringLiteral("gender")).toInt(), 1);
    QCOMPARE(saved->value(QStringLiteral("source")).toString(), QStringLiteral("名片扫描"));
    QCOMPARE(saved->value(QStringLiteral("email")).toString(), QStringLiteral("new.contact@example.com"));
    QCOMPARE(saved->value(QStringLiteral("importance")).toInt(), 5);
    QCOMPARE(saved->value(QStringLiteral("rating")).toDouble(), 4.6);
    QCOMPARE(saved->value(QStringLiteral("favorite")).toBool(), true);
    QCOMPARE(saved->value(QStringLiteral("birthday")).toString(), QStringLiteral("1996-06-15"));
    QCOMPARE(saved->value(QStringLiteral("notes")).toString(), QStringLiteral("自测备注\n第二行"));
    QVERIFY(!saved->value(QStringLiteral("createdAt")).toString().isEmpty());
    QVERIFY(!saved->value(QStringLiteral("updatedAt")).toString().isEmpty());

    // 4. 搜索「云杉」：2 条结果，自动选中第一条
    searchEdit->setText(QStringLiteral("云杉"));
    QTest::qWait(340);
    QCOMPARE(table->model()->rowCount(), 2);
    QVERIFY(statusLabel->text().contains(QStringLiteral("找到 2")));
    QCOMPARE(vm.currentId(), qint64(2));

    // 字符串枚举（OptionStr）候选词可搜索：「名片扫描」命中 3 条示例 + 1 条新建
    searchEdit->setText(QStringLiteral("名片扫描"));
    QTest::qWait(340);
    QCOMPARE(table->model()->rowCount(), 4);

    // 5. 在搜索结果中连续删除：第一次选中同位置下一条，第二次进入空状态
    searchEdit->setText(QStringLiteral("云杉"));
    QTest::qWait(340);
    QCOMPARE(table->model()->rowCount(), 2);
    deleteButton->click();
    QTest::qWait(80);
    QCOMPARE(repo->count(&error), 10);
    QCOMPARE(table->model()->rowCount(), 1);
    QCOMPARE(vm.currentId(), qint64(8));
    QVERIFY(window.lastToastMessage().contains(QStringLiteral("已删除")));

    deleteButton->click();
    QTest::qWait(80);
    QCOMPARE(repo->count(&error), 9);
    QCOMPARE(table->model()->rowCount(), 0);
    QCOMPARE(tableStack->currentIndex(), 1);
    QCOMPARE(vm.currentId(), qint64(0));
    QVERIFY(!deleteButton->isEnabled());

    // 6. 清空搜索：恢复全部 9 条，自动选中第一条
    searchEdit->clear();
    QTest::qWait(340);
    QCOMPARE(table->model()->rowCount(), 9);
    QVERIFY(statusLabel->text().contains(QStringLiteral("共 9 条")));
    QCOMPARE(vm.currentId(), qint64(1));
    QVERIFY(deleteButton->isEnabled());

    // 7. 新建弹窗取消：放弃临时输入，不写入数据库
    onDialogOpened(&window, [&](RecordEditDialog *dialog) {
        auto *nameEdit = qobject_cast<QLineEdit *>(dialog->form()->editor(QStringLiteral("name")));
        auto *cancelButton = dialog->findChild<QPushButton *>(QStringLiteral("cancelButton"));
        auto *dirtyLabel = dialog->findChild<QLabel *>(QStringLiteral("dirtyLabel"));
        if (!nameEdit || !cancelButton || !dirtyLabel)
            return;
        nameEdit->setText(QStringLiteral("临时内容"));
        QTest::qWait(10);
        QVERIFY(!dirtyLabel->isHidden());
        cancelButton->click();
    });
    newButton->click();
    QTest::qWait(80);
    QVERIFY(window.findChild<RecordEditDialog *>() == nullptr);
    QCOMPARE(repo->count(&error), 9);
    QCOMPARE(vm.currentId(), qint64(1));

    // 8. 编辑弹窗内删除：确认后删除并自动关闭弹窗
    onDialogOpened(&window, [&](RecordEditDialog *dialog) {
        auto *dialogDeleteButton = dialog->findChild<QPushButton *>(QStringLiteral("deleteButton"));
        QVERIFY(dialogDeleteButton);
        dialogDeleteButton->click();
    });
    window.openEditDialog(newId);
    QTest::qWait(80);
    QVERIFY(window.findChild<RecordEditDialog *>() == nullptr);
    QCOMPARE(repo->count(&error), 8);
    QVERIFY(!repo->findById(newId, &error).has_value());
    QVERIFY(window.lastToastMessage().contains(QStringLiteral("已删除")));
    QVERIFY(vm.currentId() != newId);

    // 9. 编辑弹窗独立使用：修改后关闭不保存，数据保持原样
    {
        RecordEditDialog dialog(config.schema, RecordEditDialog::Mode::Edit, &window);
        dialog.setRecord(*repo->findById(1, &error));
        dialog.setConfirmationsEnabled(false);
        dialog.show();
        QTest::qWait(30);
        auto *nameEdit = qobject_cast<QLineEdit *>(dialog.form()->editor(QStringLiteral("name")));
        QVERIFY(nameEdit);
        nameEdit->setText(QStringLiteral("未保存内容"));
        QTest::qWait(10);
        QVERIFY(dialog.isDirty());
        dialog.reject();
        QVERIFY(!dialog.isVisible());
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        QCOMPARE(repo->findById(1, &error)->value(QStringLiteral("name")).toString(),
                 QStringLiteral("林晓雯（测试）"));
    }

    window.close();
    QTest::qWait(20);
}

void TestAddressBook::configDrivenNewField_data()
{
    QTest::addColumn<int>("backend");
    QTest::newRow("sqlite") << static_cast<int>(StorageBackend::Sqlite);
    QTest::newRow("json") << static_cast<int>(StorageBackend::Json);
    QTest::newRow("csv") << static_cast<int>(StorageBackend::Csv);
}

void TestAddressBook::configDrivenNewField()
{
    QFETCH(int, backend);
    const StorageBackend storage = static_cast<StorageBackend>(backend);

    RecordConfig config;
    QString error;
    QVERIFY2(loadAddressConfig(&config, &error), qPrintable(error));

    // 仅在配置文件 fields 中追加一个 wechat 字段
    QFile source(configPath());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QJsonObject root = QJsonDocument::fromJson(source.readAll()).object();
    source.close();

    QJsonObject wechat;
    wechat.insert(QStringLiteral("key"), QStringLiteral("wechat"));
    wechat.insert(QStringLiteral("name"), QStringLiteral("微信号"));
    wechat.insert(QStringLiteral("type"), QStringLiteral("string"));
    wechat.insert(QStringLiteral("default"), QString());
    wechat.insert(QStringLiteral("inTable"), true);
    wechat.insert(QStringLiteral("width"), 110);
    wechat.insert(QStringLiteral("placeholder"), QStringLiteral("微信号"));
    QJsonArray fields = root.value(QStringLiteral("fields")).toArray();
    fields.append(wechat);
    root.insert(QStringLiteral("fields"), fields);
    QJsonObject storageNode = root.value(QStringLiteral("storage")).toObject();
    storageNode.insert(QStringLiteral("seedFile"), QFileInfo(config.seedFile).absoluteFilePath());
    root.insert(QStringLiteral("storage"), storageNode);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString extendedConfigPath = dir.filePath(QStringLiteral("addressbook.ext.json"));
    QFile extendedFile(extendedConfigPath);
    QVERIFY(extendedFile.open(QIODevice::WriteOnly));
    extendedFile.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    extendedFile.close();

    RecordConfig extended;
    QVERIFY2(RecordConfig::loadFromFile(extendedConfigPath, &extended, &error), qPrintable(error));
    const RecordSchema &newSchema = extended.schema;
    QCOMPARE(newSchema.fields.size(), config.schema.fields.size() + 1);
    QVERIFY(newSchema.field(QStringLiteral("wechat")) != nullptr);
    QCOMPARE(newSchema.tableFields().size(), config.schema.tableFields().size() + 1);

    // 表单与表格模型自动识别新字段
    RecordFormWidget form;
    form.setSchema(newSchema);
    auto *wechatEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("wechat")));
    QVERIFY(wechatEdit != nullptr);
    QVERIFY(form.values().contains(QStringLiteral("wechat")));
    QVERIFY(form.values().value(QStringLiteral("wechat")).toString().isEmpty());
    RecordTableModel model;
    model.setSchema(newSchema);
    QVERIFY(model.columnByKey(QStringLiteral("wechat")) >= 0);

    const QString dataPath = dataFilePath(dir, storage);

    // 1. 用旧配置建库 / 文件并写入示例数据
    {
        std::unique_ptr<RecordRepository> oldRepo = createRecordRepository(storage);
        QVERIFY2(oldRepo->open(dataPath, config.schema, &error), qPrintable(error));
        int inserted = 0;
        QVERIFY2(oldRepo->seedFromJsonFile(config.seedFile, &inserted, &error), qPrintable(error));
        QCOMPARE(inserted, 10);
        oldRepo->close();
    }

    // 2. 用新配置重新打开：旧记录补默认值，新字段可写入
    {
        std::unique_ptr<RecordRepository> upgraded = createRecordRepository(storage);
        QVERIFY2(upgraded->open(dataPath, newSchema, &error), qPrintable(error));
        QCOMPARE(upgraded->count(&error), 10);

        const QList<QJsonObject> records = upgraded->list(QString(), &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(records.size(), 10);
        for (const QJsonObject &record : records) {
            QVERIFY(record.contains(QStringLiteral("wechat")));
            QVERIFY(record.value(QStringLiteral("wechat")).toString().isEmpty());
        }

        const std::optional<QJsonObject> first = upgraded->findById(1, &error);
        QVERIFY2(first.has_value(), qPrintable(error));
        QJsonObject edit = *first;
        edit.insert(QStringLiteral("wechat"), QStringLiteral("wx_linxiaowen"));
        const std::optional<QJsonObject> updated = upgraded->update(edit, &error);
        QVERIFY2(updated.has_value(), qPrintable(error));
        QCOMPARE(updated->value(QStringLiteral("wechat")).toString(), QStringLiteral("wx_linxiaowen"));

        QJsonObject newInput = *first;
        RecordLifecycle::setPrimaryKey(newSchema, &newInput, 0);
        newInput.insert(QStringLiteral("name"), QStringLiteral("新同事"));
        newInput.insert(QStringLiteral("phone"), QStringLiteral("13100131011"));
        newInput.insert(QStringLiteral("email"), QStringLiteral("new.colleague@example.com"));
        newInput.insert(QStringLiteral("wechat"), QStringLiteral("wx_new"));
        const std::optional<QJsonObject> added = upgraded->insert(newInput, &error);
        QVERIFY2(added.has_value(), qPrintable(error));
        QVERIFY(RecordLifecycle::primaryKeyOf(newSchema, *added) > 10);
        QCOMPARE(added->value(QStringLiteral("wechat")).toString(), QStringLiteral("wx_new"));
        QCOMPARE(upgraded->count(&error), 11);
        upgraded->close();
    }

    // 3. 再次打开新配置：新字段值已持久化
    {
        std::unique_ptr<RecordRepository> verify = createRecordRepository(storage);
        QVERIFY2(verify->open(dataPath, newSchema, &error), qPrintable(error));
        QCOMPARE(verify->count(&error), 11);
        const std::optional<QJsonObject> first = verify->findById(1, &error);
        QVERIFY(first.has_value());
        QCOMPARE(first->value(QStringLiteral("wechat")).toString(), QStringLiteral("wx_linxiaowen"));
        const QList<QJsonObject> hits = verify->list(QStringLiteral("新同事"), &error);
        QCOMPARE(hits.size(), 1);
        QCOMPARE(hits.first().value(QStringLiteral("wechat")).toString(), QStringLiteral("wx_new"));
        QCOMPARE(hits.first().value(QStringLiteral("name")).toString(), QStringLiteral("新同事"));
    }
}

QTEST_MAIN(TestAddressBook)
#include "tst_addressbook.moc"
