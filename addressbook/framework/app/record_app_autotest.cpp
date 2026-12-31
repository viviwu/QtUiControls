/**
* @file
* @brief RecordApp 内置端到端自测（--autotest）：按配置驱动，不依赖具体业务字段名
* @author wuxw
*/

#include "app/record_app.h"

#include "app/record_config.h"
#include "model/record_table_model.h"
#include "storage/record_repository.h"
#include "view/record_edit_dialog.h"
#include "view/record_form_widget.h"
#include "view/record_manager_window.h"
#include "viewmodel/record_view_model.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableView>
#include <QTimer>

namespace {

int g_passed = 0;
int g_failed = 0;

void check(bool ok, const QString &name)
{
    if (ok) {
        ++g_passed;
        qInfo().noquote() << "  PASS" << name;
    } else {
        ++g_failed;
        qInfo().noquote() << "  FAIL" << name;
    }
}

void spin(int ms = 40)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

bool setEditorText(QWidget *editor, const QString &text)
{
    if (auto *edit = qobject_cast<QLineEdit *>(editor)) {
        edit->setText(text);
        return true;
    }
    if (auto *edit = qobject_cast<QPlainTextEdit *>(editor)) {
        edit->setPlainText(text);
        return true;
    }
    return false;
}

QString editorText(QWidget *editor)
{
    if (auto *edit = qobject_cast<QLineEdit *>(editor))
        return edit->text();
    if (auto *edit = qobject_cast<QPlainTextEdit *>(editor))
        return edit->toPlainText();
    return QString();
}

RecordEditDialog *findOpenDialog(QWidget *window)
{
    return window->findChild<RecordEditDialog *>();
}

} // namespace

int RecordApp::runAutoTest(const RecordConfig &config)
{
    qInfo().noquote() << QStringLiteral("===== %1 内置自测 =====").arg(config.schema.titleOrName());
    g_passed = 0;
    g_failed = 0;

    const RecordSchema &schema = config.schema;
    const QString label = schema.labelOrDefault();

    const std::unique_ptr<RecordRepository> repository = createRecordRepository(StorageBackend::Sqlite);
    QString error;
    if (!repository || !repository->open(QStringLiteral(":memory:"), schema, &error)) {
        check(false, QStringLiteral("打开内存 SQLite：%1").arg(error));
        return 1;
    }
    if (config.seedFile.isEmpty() || !QFileInfo::exists(config.seedFile)) {
        check(false, QStringLiteral("缺少示例数据文件：%1").arg(config.seedFile));
        return 1;
    }
    int seeded = 0;
    if (!repository->seedFromJsonFile(config.seedFile, &seeded, &error)) {
        check(false, QStringLiteral("写入示例数据：%1").arg(error));
        return 1;
    }
    check(seeded > 0, QStringLiteral("写入示例数据 %1 条").arg(seeded));

    RecordViewModel viewModel(repository.get());
    RecordManagerWindow window(&viewModel);
    window.setConfirmationsEnabled(false);
    window.resize(1380, 860);
    window.show();
    spin(80);

    auto *table = window.findChild<QTableView *>(QStringLiteral("recordTable"));
    auto *searchEdit = window.findChild<QLineEdit *>(QStringLiteral("searchEdit"));
    auto *newButton = window.findChild<QPushButton *>(QStringLiteral("newButton"));
    auto *deleteButton = window.findChild<QPushButton *>(QStringLiteral("deleteButton"));
    auto *statusLabel = window.findChild<QLabel *>(QStringLiteral("statusLabel"));
    auto *tableStack = window.findChild<QStackedWidget *>(QStringLiteral("tableStack"));
    auto *tableHint = window.findChild<QLabel *>(QStringLiteral("tableHint"));

    const bool widgetsReady = table && searchEdit && newButton && deleteButton && statusLabel && tableStack
        && tableHint;
    check(widgetsReady, QStringLiteral("主窗口控件就绪"));
    if (!widgetsReady)
        return 1;
    check(!tableHint->text().isEmpty(), QStringLiteral("表头操作提示：%1").arg(tableHint->text()));

    const QString displayKey = schema.displayField;
    const Field *displayField = schema.field(displayKey);
    check(displayField && displayField->type == FieldType::String,
          QStringLiteral("displayField 指向 string 字段：%1").arg(displayKey));
    if (!displayField || displayField->type != FieldType::String)
        return 1;

    // 1. 初始状态：表格有数据、自动选中首条、删除按钮可用
    check(table->model()->rowCount() == seeded,
          QStringLiteral("初始表格 %1 行").arg(table->model()->rowCount()));
    check(viewModel.currentId() > 0, QStringLiteral("初始自动选中第一条%1").arg(label));
    check(deleteButton->isEnabled(), QStringLiteral("有选中行时表头删除按钮可用"));
    check(statusLabel->text().contains(QStringLiteral("共 %1 条").arg(seeded)),
          QStringLiteral("状态栏：%1").arg(statusLabel->text()));

    const qint64 firstId = viewModel.currentId();
    const QString originalDisplay = schema.displayValue(*repository->findById(firstId));

    // 2. 双击编辑（openEditDialog）：回填表单、修改后保存
    const QString editedDisplay = originalDisplay + QStringLiteral("（自测）");
    bool editDialogChecked = false;
    QTimer::singleShot(0, &window, [&]() {
        RecordEditDialog *dialog = findOpenDialog(&window);
        if (!dialog)
            return;
        RecordFormWidget *form = dialog->form();
        auto *saveButton = dialog->findChild<QPushButton *>(QStringLiteral("saveButton"));
        auto *dirtyLabel = dialog->findChild<QLabel *>(QStringLiteral("dirtyLabel"));
        auto *modeChip = dialog->findChild<QLabel *>(QStringLiteral("modeChip"));
        auto *dialogDeleteButton = dialog->findChild<QPushButton *>(QStringLiteral("deleteButton"));
        QWidget *displayEditor = form->editor(displayKey);
        check(dialog->mode() == RecordEditDialog::Mode::Edit && modeChip
                  && modeChip->text() == QStringLiteral("编辑"),
              QStringLiteral("双击编辑打开编辑弹窗（编辑态）"));
        check(editorText(displayEditor) == originalDisplay,
              QStringLiteral("编辑弹窗回填当前记录：%1").arg(editorText(displayEditor)));
        check(saveButton && !saveButton->isEnabled() && dirtyLabel && dirtyLabel->isHidden(),
              QStringLiteral("编辑弹窗初始为干净状态：保存禁用 / 无未保存标记"));
        check(dialogDeleteButton && !dialogDeleteButton->isHidden(),
              QStringLiteral("编辑弹窗提供删除入口"));
        setEditorText(displayEditor, editedDisplay);
        spin(10);
        check(saveButton->isEnabled() && dirtyLabel->isVisible(),
              QStringLiteral("修改后出现未保存标记且保存可用"));
        saveButton->click();
        editDialogChecked = true;
    });
    window.openEditDialog(firstId);
    spin(60);
    check(editDialogChecked, QStringLiteral("编辑弹窗按预期交互"));
    const std::optional<QJsonObject> firstAfterEdit = repository->findById(firstId);
    check(firstAfterEdit && schema.displayValue(*firstAfterEdit) == editedDisplay,
          QStringLiteral("编辑保存后数据库记录已更新"));
    check(window.lastToastMessage().contains(QStringLiteral("已更新")),
          QStringLiteral("更新提示：%1").arg(window.lastToastMessage()));

    // 3. 点击「新建」弹出新建弹窗：必填校验拦截空表单，随后用克隆数据保存
    const std::optional<QJsonObject> baseRecord = repository->findById(firstId);
    if (!baseRecord) {
        check(false, QStringLiteral("读取基础记录失败"));
        return 1;
    }
    QJsonObject clone = schema.defaultRecord();
    for (const Field &field : schema.fields) {
        if (field.autoFill == AutoFill::None)
            clone.insert(field.key, baseRecord->value(field.key));
    }
    const QString createdDisplay = QStringLiteral("自测")
        + QDateTime::currentDateTime().toString(QStringLiteral("HHmmss"));
    clone.insert(displayKey, createdDisplay);

    const Field *firstRequired = nullptr;
    for (const Field &field : schema.fields) {
        if (field.isEditable && field.isRequired) {
            firstRequired = &field;
            break;
        }
    }

    bool createDialogChecked = false;
    QTimer::singleShot(0, &window, [&]() {
        RecordEditDialog *dialog = findOpenDialog(&window);
        if (!dialog)
            return;
        RecordFormWidget *form = dialog->form();
        auto *saveButton = dialog->findChild<QPushButton *>(QStringLiteral("saveButton"));
        auto *dialogDeleteButton = dialog->findChild<QPushButton *>(QStringLiteral("deleteButton"));
        auto *modeChip = dialog->findChild<QLabel *>(QStringLiteral("modeChip"));
        auto *errorLabel = dialog->findChild<QLabel *>(QStringLiteral("dialogError"));
        check(dialog->mode() == RecordEditDialog::Mode::Create && modeChip
                  && modeChip->text() == QStringLiteral("新建"),
              QStringLiteral("点击新建按钮弹出新建弹窗"));
        check(dialog->values().value(schema.primaryKey()).toInt() == 0,
              QStringLiteral("新建弹窗主键归零"));
        check(saveButton && saveButton->isEnabled(), QStringLiteral("新建弹窗保存按钮默认可用"));
        check(dialogDeleteButton && dialogDeleteButton->isHidden(), QStringLiteral("新建弹窗不显示删除按钮"));

        if (firstRequired) {
            saveButton->click();
            spin(20);
            QLabel *fieldError = form->errorLabel(firstRequired->key);
            check(dialog->isVisible() && repository->count() == seeded,
                  QStringLiteral("必填校验拦截空表单：弹窗未关闭且未写入数据库"));
            check(fieldError && !fieldError->isHidden() && !fieldError->text().isEmpty(),
                  QStringLiteral("必填字段「%1」标红提示：%2")
                      .arg(firstRequired->name, fieldError ? fieldError->text() : QString()));
            check(errorLabel && !errorLabel->isHidden() && !errorLabel->text().isEmpty(),
                  QStringLiteral("弹窗底部汇总提示：%1").arg(errorLabel ? errorLabel->text() : QString()));
        }

        form->setValues(clone);
        spin(10);
        check(editorText(form->editor(displayKey)) == createdDisplay,
              QStringLiteral("表单 setValues 回填克隆记录"));
        saveButton->click();
        createDialogChecked = true;
    });
    newButton->click();
    spin(80);
    check(createDialogChecked, QStringLiteral("新建弹窗按预期交互"));
    check(repository->count() == seeded + 1,
          QStringLiteral("新建保存成功，记录数 %1 → %2").arg(seeded).arg(repository->count()));
    const qint64 newId = viewModel.currentId();
    check(newId > 0 && table->selectionModel()->selectedRows().size() == 1
              && table->selectionModel()->selectedRows().first().data(RecordTableModel::RecordIdRole).toLongLong()
                  == newId,
          QStringLiteral("新建保存后自动选中新记录"));
    check(window.lastToastMessage().contains(QStringLiteral("已添加")),
          QStringLiteral("新增提示：%1").arg(window.lastToastMessage()));

    // 4. 搜索命中
    searchEdit->setText(createdDisplay);
    spin(340);
    check(table->model()->rowCount() == 1,
          QStringLiteral("按展示字段搜索命中 1 条（实际 %1）").arg(table->model()->rowCount()));
    check(statusLabel->text().contains(QStringLiteral("找到 1")),
          QStringLiteral("状态栏：%1").arg(statusLabel->text()));
    check(viewModel.currentId() == newId, QStringLiteral("搜索后自动选中命中记录"));

    // 5. 表头删除按钮：删除搜索命中的新记录 → 进入空状态
    deleteButton->click();
    spin(80);
    check(repository->count() == seeded,
          QStringLiteral("删除后数据库记录数恢复为 %1").arg(repository->count()));
    check(table->model()->rowCount() == 0, QStringLiteral("删除后当前搜索结果为空"));
    check(tableStack->currentIndex() == 1, QStringLiteral("空结果显示空状态页"));
    check(viewModel.currentId() == 0 && !deleteButton->isEnabled(),
          QStringLiteral("无记录时删除按钮禁用"));
    check(window.lastToastMessage().contains(QStringLiteral("已删除")),
          QStringLiteral("删除提示：%1").arg(window.lastToastMessage()));

    // 6. 清空搜索恢复
    searchEdit->clear();
    spin(340);
    check(table->model()->rowCount() == seeded,
          QStringLiteral("清空搜索后恢复全部记录（%1）").arg(table->model()->rowCount()));
    check(viewModel.currentId() > 0, QStringLiteral("清空搜索后自动选中第一条"));

    // 7. 枚举字段：数字枚举（显示 label / 存储 int）与字符串枚举（OptionStr，存储候选词）均为下拉框
    const Field *enumField = nullptr;
    const Field *optionField = nullptr;
    for (const Field &field : schema.fields) {
        if (!field.isEditable)
            continue;
        if (field.type == FieldType::Enum && !enumField)
            enumField = &field;
        if (field.type == FieldType::OptionStr && !optionField)
            optionField = &field;
    }
    if (enumField || optionField) {
        const QString enumKey = enumField ? enumField->key : QString();
        const QString optionKey = optionField ? optionField->key : QString();
        int chosenEnum = 0;
        int initialEnum = 0;
        QString chosenOption;
        QString initialOption;
        bool enumDialogChecked = false;
        QTimer::singleShot(0, &window, [&]() {
            RecordEditDialog *dialog = findOpenDialog(&window);
            if (!dialog)
                return;
            RecordFormWidget *form = dialog->form();
            auto *saveButton = dialog->findChild<QPushButton *>(QStringLiteral("saveButton"));
            if (enumField) {
                auto *combo = qobject_cast<QComboBox *>(form->editor(enumKey));
                check(combo != nullptr, QStringLiteral("数字枚举字段「%1」映射为下拉框").arg(enumField->name));
                if (combo) {
                    check(combo->count() == enumField->enumOptions.size(),
                          QStringLiteral("数字枚举下拉框含 %1 个选项（无占位项）").arg(enumField->enumOptions.size()));
                    check(enumField->hasEnumValue(combo->currentData().toInt()),
                          QStringLiteral("数字枚举回填为合法枚举值 %1").arg(combo->currentData().toInt()));
                    initialEnum = combo->currentData().toInt();
                    int next = combo->currentIndex() + 1;
                    if (next >= combo->count())
                        next = 0;
                    combo->setCurrentIndex(next);
                    chosenEnum = combo->currentData().toInt();
                }
            }
            if (optionField) {
                auto *combo = qobject_cast<QComboBox *>(form->editor(optionKey));
                check(combo != nullptr, QStringLiteral("字符串枚举字段「%1」映射为下拉框").arg(optionField->name));
                if (combo) {
                    check(combo->count() == optionField->options.size() + 1,
                          QStringLiteral("字符串枚举下拉框含占位项 + %1 个候选词").arg(optionField->options.size()));
                    initialOption = combo->currentData().toString();
                    int next = combo->currentIndex() + 1;
                    if (next <= 0 || next >= combo->count())
                        next = 1;
                    combo->setCurrentIndex(next);
                    chosenOption = combo->currentData().toString();
                }
            }
            spin(10);
            const bool changed = (enumField && chosenEnum != initialEnum)
                || (optionField && chosenOption != initialOption);
            check(saveButton && saveButton->isEnabled() && changed,
                  QStringLiteral("修改枚举选项后保存可用（enum=%1, optionstr=%2）")
                      .arg(QString::number(chosenEnum), chosenOption));
            if (saveButton)
                saveButton->click();
            enumDialogChecked = true;
        });
        window.openEditDialog(firstId);
        spin(60);
        check(enumDialogChecked, QStringLiteral("枚举字段弹窗交互完成"));
        const std::optional<QJsonObject> afterEnum = repository->findById(firstId);
        if (enumField) {
            check(afterEnum && afterEnum->value(enumKey).toInt() == chosenEnum,
                  QStringLiteral("数字枚举持久化为整数：%1").arg(afterEnum ? afterEnum->value(enumKey).toInt() : -1));
        }
        if (optionField) {
            check(afterEnum && afterEnum->value(optionKey).toString() == chosenOption,
                  QStringLiteral("字符串枚举持久化为候选词：%1")
                      .arg(afterEnum ? afterEnum->value(optionKey).toString() : QString()));
        }
    } else {
        check(true, QStringLiteral("配置中无枚举字段，跳过枚举用例"));
    }

    // 8. 在编辑弹窗中点击删除：确认后删除记录并关闭弹窗
    const qint64 deleteTargetId = firstId;
    bool deleteDialogChecked = false;
    QTimer::singleShot(0, &window, [&]() {
        RecordEditDialog *dialog = findOpenDialog(&window);
        if (!dialog)
            return;
        auto *dialogDeleteButton = dialog->findChild<QPushButton *>(QStringLiteral("deleteButton"));
        check(dialogDeleteButton != nullptr && !dialogDeleteButton->isHidden(),
              QStringLiteral("编辑弹窗内删除按钮可见"));
        if (dialogDeleteButton)
            dialogDeleteButton->click();
        deleteDialogChecked = true;
    });
    window.openEditDialog(deleteTargetId);
    spin(80);
    check(deleteDialogChecked, QStringLiteral("编辑弹窗删除入口可点击"));
    check(repository->count() == seeded - 1 && !repository->findById(deleteTargetId).has_value(),
          QStringLiteral("弹窗内删除后数据库记录数 %1 → %2").arg(seeded).arg(repository->count()));
    check(findOpenDialog(&window) == nullptr, QStringLiteral("删除后编辑弹窗自动关闭"));
    check(window.lastToastMessage().contains(QStringLiteral("已删除")),
          QStringLiteral("删除提示：%1").arg(window.lastToastMessage()));

    // 9. 新建弹窗取消：放弃临时输入，不写入数据库
    const int beforeCancel = repository->count();
    bool cancelDialogChecked = false;
    QTimer::singleShot(0, &window, [&]() {
        RecordEditDialog *dialog = findOpenDialog(&window);
        if (!dialog)
            return;
        auto *cancelButton = dialog->findChild<QPushButton *>(QStringLiteral("cancelButton"));
        auto *dirtyLabel = dialog->findChild<QLabel *>(QStringLiteral("dirtyLabel"));
        setEditorText(dialog->form()->editor(displayKey), QStringLiteral("临时内容"));
        spin(10);
        check(dirtyLabel && dirtyLabel->isVisible(), QStringLiteral("新建弹窗输入后出现未保存标记"));
        cancelButton->click();
        cancelDialogChecked = true;
    });
    newButton->click();
    spin(60);
    check(cancelDialogChecked, QStringLiteral("新建弹窗取消按钮可点击"));
    check(findOpenDialog(&window) == nullptr && repository->count() == beforeCancel,
          QStringLiteral("取消新建不写入数据库（保持 %1 条）").arg(repository->count()));

    window.close();
    spin(20);
    qInfo().noquote() << QStringLiteral("===== 自测完成：%1 通过，%2 失败 =====").arg(g_passed).arg(g_failed);
    return g_failed == 0 ? 0 : 1;
}
