/**
* @file
* @brief 通用框架单元测试：字段/模型配置、校验、生命周期、动态表单、三种存储后端、表格模型与 ViewModel
* @author wuxw
*/

#include "model/field.h"
#include "model/record_lifecycle.h"
#include "model/record_schema.h"
#include "model/record_table_model.h"
#include "model/record_validator.h"
#include "storage/record_repository.h"
#include "view/record_form_widget.h"
#include "viewmodel/record_view_model.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QtTest>

namespace {

RecordSchema taskSchema(bool withExtra = false)
{
    RecordSchema schema;
    schema.name = QStringLiteral("tasks");
    schema.title = QStringLiteral("任务");
    schema.recordLabel = QStringLiteral("任务");
    schema.displayField = QStringLiteral("title");
    schema.searchFields = QStringList{QStringLiteral("title"), QStringLiteral("note")};
    schema.fields
        << Field::integer(QStringLiteral("id"), QStringLiteral("编号"))
               .readOnly().autoFillWith(AutoFill::PrimaryKey).withDefault(0).inTable(true)
               .range(0, 999999).placeholder(QStringLiteral("保存后自动生成"))
        << Field::text(QStringLiteral("title"), QStringLiteral("标题")).required().placeholder(QStringLiteral("请输入标题"))
        << Field::text(QStringLiteral("phone"), QStringLiteral("电话"))
               .required().pattern(QStringLiteral("^[0-9+\\-\\s()]{5,20}$"), QStringLiteral("电话格式不正确"))
        << Field::optionString(QStringLiteral("status"), QStringLiteral("状态"),
                               QStringList{QStringLiteral("todo"), QStringLiteral("doing"),
                                           QStringLiteral("done")})
               .withDefault(QStringLiteral("todo")).tableStyleAs(TableStyle::Badge).inTable(true)
        << Field::enumeration(QStringLiteral("priority"), QStringLiteral("优先级"),
                              QList<EnumOption>{{0, QStringLiteral("低")},
                                                {1, QStringLiteral("中")},
                                                {2, QStringLiteral("高")}})
               .withDefault(1).tableStyleAs(TableStyle::Badge).inTable(true)
        << Field::decimal(QStringLiteral("score"), QStringLiteral("评分"))
               .range(0.0, 5.0).step(0.1).decimals(1).tableStyleAs(TableStyle::Stars).inTable(true)
        << Field::boolean(QStringLiteral("active"), QStringLiteral("启用"))
               .withDefault(true).tableStyleAs(TableStyle::Badge)
               .badgeText(QStringLiteral("启用"), QStringLiteral("停用"))
        << Field::date(QStringLiteral("due"), QStringLiteral("截止日期")).placeholder(QStringLiteral("未设置"))
        << Field::text(QStringLiteral("note"), QStringLiteral("备注")).multiline().inTable(false)
        << Field::dateTime(QStringLiteral("createdAt"), QStringLiteral("创建时间"))
               .readOnly().autoFillWith(AutoFill::CreatedAt).inTable(false).placeholder(QStringLiteral("自动生成"))
        << Field::dateTime(QStringLiteral("updatedAt"), QStringLiteral("更新时间"))
               .readOnly().autoFillWith(AutoFill::UpdatedAt).inTable(true).placeholder(QStringLiteral("自动生成"));
    if (withExtra)
        schema.fields.insert(4, Field::text(QStringLiteral("extra"), QStringLiteral("扩展字段"))
                                    .withDefault(QStringLiteral("默认值")).inTable(true));
    return schema;
}

QJsonObject taskRecord(const QString &title, const QString &phone = QStringLiteral("13800138000"))
{
    QJsonObject record;
    record.insert(QStringLiteral("title"), title);
    record.insert(QStringLiteral("phone"), phone);
    record.insert(QStringLiteral("status"), QStringLiteral("doing"));
    record.insert(QStringLiteral("priority"), 2);
    record.insert(QStringLiteral("score"), 4.56);
    record.insert(QStringLiteral("active"), QStringLiteral("yes"));
    record.insert(QStringLiteral("due"), QStringLiteral("2026-12-31"));
    record.insert(QStringLiteral("note"), QStringLiteral("第一行, 含逗号\n第二行 \"引号\""));
    return record;
}

QString backendFilePath(const QTemporaryDir &dir, StorageBackend backend)
{
    switch (backend) {
    case StorageBackend::Sqlite:
        return dir.filePath(QStringLiteral("tasks.db"));
    case StorageBackend::Json:
        return dir.filePath(QStringLiteral("tasks.json"));
    case StorageBackend::Csv:
        return dir.filePath(QStringLiteral("tasks.csv"));
    }
    return dir.filePath(QStringLiteral("tasks.db"));
}

} // namespace

class TestRecordFramework : public QObject {
    Q_OBJECT
private slots:
    void fieldJsonParsing();
    void schemaParsingAndValidation();
    void validatorRules();
    void lifecycleAutoFill();
    void formMappingAndRoundTrip();
    void formValidationAndRebuild();
    void repositoryCrud_data();
    void repositoryCrud();
    void repositorySchemaEvolution_data();
    void repositorySchemaEvolution();
    void tableModelRolesAndSorting();
    void viewModelCrud();
};

void TestRecordFramework::fieldJsonParsing()
{
    QJsonObject json;
    json.insert(QStringLiteral("key"), QStringLiteral("score"));
    json.insert(QStringLiteral("name"), QStringLiteral("评分"));
    json.insert(QStringLiteral("type"), QStringLiteral("double"));
    json.insert(QStringLiteral("default"), 3.5);
    json.insert(QStringLiteral("min"), 0.0);
    json.insert(QStringLiteral("max"), 5.0);
    json.insert(QStringLiteral("step"), 0.1);
    json.insert(QStringLiteral("decimals"), 1);
    json.insert(QStringLiteral("suffix"), QStringLiteral(" 分"));
    json.insert(QStringLiteral("tableStyle"), QStringLiteral("stars"));
    json.insert(QStringLiteral("width"), 108);
    json.insert(QStringLiteral("pattern"), QStringLiteral("^[0-9]+$"));
    json.insert(QStringLiteral("patternHint"), QStringLiteral("仅数字"));

    Field field;
    QString error;
    QVERIFY2(Field::fromJson(json, &field, &error), qPrintable(error));
    QCOMPARE(field.key, QStringLiteral("score"));
    QVERIFY(field.type == FieldType::Double);
    QVERIFY(field.tableStyle == TableStyle::Stars);
    QCOMPARE(field.defaultValue.toDouble(), 3.5);
    QCOMPARE(field.minValue.toDouble(), 0.0);
    QCOMPARE(field.maxValue.toDouble(), 5.0);
    QCOMPARE(field.stepValue, 0.1);
    QCOMPARE(field.decimalPlaces, 1);
    QCOMPARE(field.suffixText, QStringLiteral(" 分"));
    QCOMPARE(field.tableWidth, 108);
    QCOMPARE(field.regexPattern, QStringLiteral("^[0-9]+$"));
    QCOMPARE(field.patternHint, QStringLiteral("仅数字"));
    QVERIFY(field.isEditable);
    QVERIFY(field.isTableVisible);
    QVERIFY(!field.isRequired);

    // autoFill 字段强制只读
    QJsonObject autoJson;
    autoJson.insert(QStringLiteral("key"), QStringLiteral("createdAt"));
    autoJson.insert(QStringLiteral("name"), QStringLiteral("创建时间"));
    autoJson.insert(QStringLiteral("type"), QStringLiteral("datetime"));
    autoJson.insert(QStringLiteral("editable"), true);
    autoJson.insert(QStringLiteral("autoFill"), QStringLiteral("createdAt"));
    Field autoField;
    QVERIFY(Field::fromJson(autoJson, &autoField, &error));
    QVERIFY(!autoField.isEditable);
    QVERIFY(autoField.type == FieldType::DateTime);
    QVERIFY(autoField.autoFill == AutoFill::CreatedAt);
    QCOMPARE(autoFillName(autoField.autoFill), QStringLiteral("createdAt"));
    QVERIFY(autoField.isAutoGenerated());

    QJsonObject bad;
    bad.insert(QStringLiteral("name"), QStringLiteral("无 key"));
    QVERIFY(!Field::fromJson(bad, &field, &error));
    QVERIFY(error.contains(QStringLiteral("key")));

    // 数字枚举：options 为 {value, label} 数组
    const QJsonObject enumJson = QJsonDocument::fromJson(R"JSON({
        "key": "gender", "name": "性别", "type": "enum", "default": 1,
        "options": [
            {"value": 0, "label": "未知"},
            {"value": 1, "label": "男"},
            {"value": 2, "label": "女"}
        ]
    })JSON").object();
    Field enumField;
    QVERIFY2(Field::fromJson(enumJson, &enumField, &error), qPrintable(error));
    QVERIFY(enumField.type == FieldType::Enum);
    QCOMPARE(enumField.enumOptions.size(), 3);
    QCOMPARE(enumField.enumOptions.at(1).value, 1);
    QCOMPARE(enumField.enumOptions.at(1).label, QStringLiteral("男"));
    QCOMPARE(enumField.enumFallbackValue(), 1);
    QCOMPARE(enumField.enumLabel(2), QStringLiteral("女"));
    QCOMPARE(enumField.enumOptionsText(), QStringLiteral("0=未知 / 1=男 / 2=女"));
    QVERIFY(enumField.options.isEmpty());
    QCOMPARE(fieldTypeName(enumField.type), QStringLiteral("enum"));

    // 字符串枚举（OptionStr）：options 为字符串数组
    const QJsonObject optionJson = QJsonDocument::fromJson(R"JSON({
        "key": "counter", "name": "交易柜台类型", "type": "optionstr", "default": "KCBP",
        "options": ["KCBP", "KDVIP", "ATP"]
    })JSON").object();
    Field optionField;
    QVERIFY2(Field::fromJson(optionJson, &optionField, &error), qPrintable(error));
    QVERIFY(optionField.type == FieldType::OptionStr);
    QCOMPARE(optionField.options, (QStringList{QStringLiteral("KCBP"), QStringLiteral("KDVIP"), QStringLiteral("ATP")}));
    QVERIFY(optionField.enumOptions.isEmpty());
    QCOMPARE(optionField.optionFallback(), QStringLiteral("KCBP"));
    QCOMPARE(fieldTypeName(optionField.type), QStringLiteral("optionstr"));

    // 类型名大小写不敏感，并兼容 option_str / optionStr 等写法，解析结果统一为 OptionStr
    for (const QString &alias : {QStringLiteral("optionstr"), QStringLiteral("optionStr"),
                                 QStringLiteral("option_str"), QStringLiteral("OPTION_STR")}) {
        QJsonObject aliasJson = optionJson;
        aliasJson.insert(QStringLiteral("type"), alias);
        Field aliasField;
        QVERIFY2(Field::fromJson(aliasJson, &aliasField, &error), qPrintable(alias));
        QVERIFY(aliasField.type == FieldType::OptionStr);
    }

    // 类型与 options 结构不匹配时直接报错
    QJsonObject enumWithStrings = enumJson;
    enumWithStrings.insert(QStringLiteral("options"), QJsonArray{QStringLiteral("男"), QStringLiteral("女")});
    QVERIFY(!Field::fromJson(enumWithStrings, &field, &error));
    QVERIFY(error.contains(QStringLiteral("options")));
    QJsonObject optionWithObjects = optionJson;
    optionWithObjects.insert(QStringLiteral("options"),
                             QJsonArray{QJsonObject{{QStringLiteral("value"), 1}, {QStringLiteral("label"), QStringLiteral("男")}}});
    QVERIFY(!Field::fromJson(optionWithObjects, &field, &error));
    QVERIFY(error.contains(QStringLiteral("字符串数组")));
    QJsonObject stringWithOptions = json;
    stringWithOptions.insert(QStringLiteral("options"), QJsonArray{QStringLiteral("x")});
    QVERIFY(!Field::fromJson(stringWithOptions, &field, &error));
    QVERIFY(error.contains(QStringLiteral("options")));
}

void TestRecordFramework::schemaParsingAndValidation()
{
    QJsonObject root = QJsonDocument::fromJson(R"JSON({
        "name": "items",
        "title": "事项",
        "fields": [
            {"key": "id", "name": "编号", "type": "int", "editable": false, "autoFill": "primaryKey", "inTable": true},
            {"key": "title", "name": "标题", "type": "string", "required": true},
            {"key": "note", "name": "备注", "type": "string", "multiline": true, "inTable": false},
            {"key": "createdAt", "name": "创建时间", "type": "datetime", "autoFill": "createdAt", "inTable": false}
        ]
    })JSON").object();

    RecordSchema schema;
    QString error;
    QVERIFY2(RecordSchema::fromJson(root, &schema, &error), qPrintable(error));
    QCOMPARE(schema.title, QStringLiteral("事项"));
    QCOMPARE(schema.windowTitle, QStringLiteral("事项"));
    QCOMPARE(schema.recordLabel, QStringLiteral("记录"));
    QCOMPARE(schema.displayField, QStringLiteral("title"));
    QCOMPARE(schema.primaryKey(), QStringLiteral("id"));
    QVERIFY(schema.primaryKeyField() != nullptr);
    QCOMPARE(schema.searchFieldKeys(), (QStringList{QStringLiteral("title"), QStringLiteral("note")}));
    QCOMPARE(schema.tableFields().size(), 2);
    QVERIFY(schema.field(QStringLiteral("note")) != nullptr);
    QVERIFY(schema.field(QStringLiteral("missing")) == nullptr);

    const QJsonObject defaults = schema.defaultRecord();
    QCOMPARE(defaults.value(QStringLiteral("id")).toInt(), 0);
    QVERIFY(defaults.value(QStringLiteral("title")).toString().isEmpty());
    QVERIFY(defaults.value(QStringLiteral("createdAt")).toString().isEmpty());

    // 缺少主键
    QJsonObject noPk = root;
    QJsonArray noPkFields = root.value(QStringLiteral("fields")).toArray();
    QJsonObject idField = noPkFields.at(0).toObject();
    idField.remove(QStringLiteral("autoFill"));
    noPkFields.replace(0, idField);
    noPk.insert(QStringLiteral("fields"), noPkFields);
    RecordSchema badSchema;
    QVERIFY(!RecordSchema::fromJson(noPk, &badSchema, &error));
    QVERIFY(error.contains(QStringLiteral("主键")));

    // 重复 key
    QJsonObject dup = root;
    QJsonArray dupFields = root.value(QStringLiteral("fields")).toArray();
    dupFields.append(dupFields.at(1));
    dup.insert(QStringLiteral("fields"), dupFields);
    QVERIFY(!RecordSchema::fromJson(dup, &badSchema, &error));
    QVERIFY(error.contains(QStringLiteral("重复")));

    // displayField 必须指向 string 字段
    QJsonObject badDisplay = root;
    badDisplay.insert(QStringLiteral("displayField"), QStringLiteral("id"));
    QVERIFY(!RecordSchema::fromJson(badDisplay, &badSchema, &error));
    QVERIFY(error.contains(QStringLiteral("displayField")));

    // 非法标识符
    QJsonObject badName = root;
    badName.insert(QStringLiteral("name"), QStringLiteral("bad-name"));
    QVERIFY(!RecordSchema::fromJson(badName, &badSchema, &error));
    QVERIFY(error.contains(QStringLiteral("标识符")));

    // 数字枚举（Enum）：缺 options / 结构错误 / 重复 value 或 label / 默认值不在选项内
    auto schemaWithField = [&](const QJsonObject &extraField, QString *failure) {
        QJsonObject extended = root;
        QJsonArray fields = root.value(QStringLiteral("fields")).toArray();
        fields.append(extraField);
        extended.insert(QStringLiteral("fields"), fields);
        RecordSchema parsed;
        if (!RecordSchema::fromJson(extended, &parsed, failure))
            return false;
        return true;
    };
    QJsonObject noOptions;
    noOptions.insert(QStringLiteral("key"), QStringLiteral("level"));
    noOptions.insert(QStringLiteral("type"), QStringLiteral("enum"));
    QVERIFY(!schemaWithField(noOptions, &error));
    QVERIFY(error.contains(QStringLiteral("options")));

    QJsonObject stringOptionsForEnum;
    stringOptionsForEnum.insert(QStringLiteral("key"), QStringLiteral("level"));
    stringOptionsForEnum.insert(QStringLiteral("type"), QStringLiteral("enum"));
    stringOptionsForEnum.insert(QStringLiteral("options"), QJsonArray{QStringLiteral("高"), QStringLiteral("低")});
    QVERIFY(!schemaWithField(stringOptionsForEnum, &error));
    QVERIFY(error.contains(QStringLiteral("options")));

    QJsonObject duplicateEnumValue;
    duplicateEnumValue.insert(QStringLiteral("key"), QStringLiteral("level"));
    duplicateEnumValue.insert(QStringLiteral("type"), QStringLiteral("enum"));
    duplicateEnumValue.insert(QStringLiteral("options"), QJsonDocument::fromJson(R"JSON([
        {"value": 0, "label": "高"}, {"value": 0, "label": "低"}
    ])JSON").array());
    QVERIFY(!schemaWithField(duplicateEnumValue, &error));
    QVERIFY(error.contains(QStringLiteral("重复")));

    QJsonObject duplicateEnumLabel;
    duplicateEnumLabel.insert(QStringLiteral("key"), QStringLiteral("level"));
    duplicateEnumLabel.insert(QStringLiteral("type"), QStringLiteral("enum"));
    duplicateEnumLabel.insert(QStringLiteral("options"), QJsonDocument::fromJson(R"JSON([
        {"value": 0, "label": "高"}, {"value": 1, "label": "高"}
    ])JSON").array());
    QVERIFY(!schemaWithField(duplicateEnumLabel, &error));
    QVERIFY(error.contains(QStringLiteral("重复")));

    QJsonObject badEnumDefault;
    badEnumDefault.insert(QStringLiteral("key"), QStringLiteral("level"));
    badEnumDefault.insert(QStringLiteral("type"), QStringLiteral("enum"));
    badEnumDefault.insert(QStringLiteral("options"), QJsonDocument::fromJson(R"JSON([
        {"value": 0, "label": "高"}, {"value": 1, "label": "低"}
    ])JSON").array());
    badEnumDefault.insert(QStringLiteral("default"), 9);
    QVERIFY(!schemaWithField(badEnumDefault, &error));
    QVERIFY(error.contains(QStringLiteral("默认值")));

    QJsonObject goodEnum;
    goodEnum.insert(QStringLiteral("key"), QStringLiteral("level"));
    goodEnum.insert(QStringLiteral("name"), QStringLiteral("级别"));
    goodEnum.insert(QStringLiteral("type"), QStringLiteral("enum"));
    goodEnum.insert(QStringLiteral("options"), QJsonDocument::fromJson(R"JSON([
        {"value": 0, "label": "高"}, {"value": 1, "label": "低"}
    ])JSON").array());
    goodEnum.insert(QStringLiteral("default"), 1);
    QVERIFY2(schemaWithField(goodEnum, &error), qPrintable(error));

    // 字符串枚举（OptionStr）：缺 options / 重复候选词 / 默认值不在候选词内
    QJsonObject noOptionStrOptions;
    noOptionStrOptions.insert(QStringLiteral("key"), QStringLiteral("level"));
    noOptionStrOptions.insert(QStringLiteral("type"), QStringLiteral("optionstr"));
    QVERIFY(!schemaWithField(noOptionStrOptions, &error));
    QVERIFY(error.contains(QStringLiteral("options")));

    QJsonObject duplicateOptions;
    duplicateOptions.insert(QStringLiteral("key"), QStringLiteral("level"));
    duplicateOptions.insert(QStringLiteral("type"), QStringLiteral("optionstr"));
    duplicateOptions.insert(QStringLiteral("options"), QJsonArray{QStringLiteral("高"), QStringLiteral("高")});
    QVERIFY(!schemaWithField(duplicateOptions, &error));
    QVERIFY(error.contains(QStringLiteral("重复")));

    QJsonObject badDefault;
    badDefault.insert(QStringLiteral("key"), QStringLiteral("level"));
    badDefault.insert(QStringLiteral("type"), QStringLiteral("optionstr"));
    badDefault.insert(QStringLiteral("options"), QJsonArray{QStringLiteral("高"), QStringLiteral("低")});
    badDefault.insert(QStringLiteral("default"), QStringLiteral("中"));
    QVERIFY(!schemaWithField(badDefault, &error));
    QVERIFY(error.contains(QStringLiteral("默认值")));

    QJsonObject goodOptionStr;
    goodOptionStr.insert(QStringLiteral("key"), QStringLiteral("level"));
    goodOptionStr.insert(QStringLiteral("name"), QStringLiteral("级别"));
    goodOptionStr.insert(QStringLiteral("type"), QStringLiteral("optionstr"));
    goodOptionStr.insert(QStringLiteral("options"), QJsonArray{QStringLiteral("高"), QStringLiteral("低")});
    goodOptionStr.insert(QStringLiteral("default"), QStringLiteral("低"));
    QVERIFY2(schemaWithField(goodOptionStr, &error), qPrintable(error));
}

void TestRecordFramework::validatorRules()
{
    const RecordSchema schema = taskSchema(true);
    const Field *title = schema.field(QStringLiteral("title"));
    const Field *phone = schema.field(QStringLiteral("phone"));
    const Field *score = schema.field(QStringLiteral("score"));
    const Field *active = schema.field(QStringLiteral("active"));
    const Field *due = schema.field(QStringLiteral("due"));
    QVERIFY(title && phone && score && active && due);

    QString message;
    QVERIFY(!RecordValidator::validateField(*title, QStringLiteral("   "), &message));
    QVERIFY(message.contains(QStringLiteral("标题")));
    QVERIFY(RecordValidator::validateField(*title, QStringLiteral(" 合法标题 "), &message));

    QVERIFY(!RecordValidator::validateField(*phone, QStringLiteral("abc"), &message));
    QVERIFY(message.contains(QStringLiteral("电话格式")));
    QVERIFY(RecordValidator::validateField(*phone, QStringLiteral("13800138000"), &message));

    // 数值：字符串 / 取整 / 四舍五入 / 裁剪范围
    QCOMPARE(RecordValidator::normalizeValue(*score, 4.56).toDouble(), 4.6);
    QCOMPARE(RecordValidator::normalizeValue(*score, QStringLiteral("3.44")).toDouble(), 3.4);
    QCOMPARE(RecordValidator::normalizeValue(*score, 99.0).toDouble(), 5.0);
    QCOMPARE(RecordValidator::normalizeValue(*score, -2.0).toDouble(), 0.0);
    QCOMPARE(RecordValidator::normalizeValue(*schema.field(QStringLiteral("extra")), QJsonValue()).toString(),
             QStringLiteral("默认值"));

    // 布尔：兼容 true/false、1/0、yes/no 等文本
    QCOMPARE(RecordValidator::normalizeValue(*active, QStringLiteral("yes")).toBool(), true);
    QCOMPARE(RecordValidator::normalizeValue(*active, QStringLiteral("0")).toBool(), false);
    QCOMPARE(RecordValidator::normalizeValue(*active, QStringLiteral("false")).toBool(), false);
    QCOMPARE(RecordValidator::normalizeValue(*active, true).toBool(), true);

    // 日期 / 日期时间
    QCOMPARE(RecordValidator::normalizeValue(*due, QStringLiteral("2026-12-31")).toString(), QStringLiteral("2026-12-31"));
    QVERIFY(RecordValidator::normalizeValue(*due, QStringLiteral("not-a-date")).toString().isEmpty());
    const Field *created = schema.field(QStringLiteral("createdAt"));
    QCOMPARE(RecordValidator::normalizeValue(*created, QStringLiteral("2026-12-29T10:20:30")).toString(),
             QStringLiteral("2026-12-29T10:20:30"));
    QVERIFY(RecordValidator::normalizeValue(*created, QStringLiteral("bad")).toString().isEmpty());

    // 字符串枚举（OptionStr）：合法候选词保留，空值回退默认值，未知值保留并由校验报错
    const Field *status = schema.field(QStringLiteral("status"));
    QVERIFY(status && status->type == FieldType::OptionStr);
    QCOMPARE(RecordValidator::normalizeValue(*status, QStringLiteral("doing")).toString(), QStringLiteral("doing"));
    QCOMPARE(RecordValidator::normalizeValue(*status, QString()).toString(), QStringLiteral("todo"));
    QCOMPARE(RecordValidator::normalizeValue(*status, QStringLiteral("bogus")).toString(), QStringLiteral("bogus"));
    QVERIFY(RecordValidator::validateField(*status, QStringLiteral("done"), &message));
    QVERIFY(!RecordValidator::validateField(*status, QStringLiteral("bogus"), &message));
    QVERIFY(message.contains(QStringLiteral("选项")));

    // 数字枚举（Enum）：数字 / 数字字符串 / label 均映射为 int；空值回退默认值；非法值校验报错
    const Field *priority = schema.field(QStringLiteral("priority"));
    QVERIFY(priority && priority->type == FieldType::Enum);
    QCOMPARE(RecordValidator::normalizeValue(*priority, 2).toInt(), 2);
    QCOMPARE(RecordValidator::normalizeValue(*priority, QStringLiteral("0")).toInt(), 0);
    QCOMPARE(RecordValidator::normalizeValue(*priority, QStringLiteral("高")).toInt(), 2);
    QCOMPARE(RecordValidator::normalizeValue(*priority, QJsonValue()).toInt(), 1);
    QCOMPARE(RecordValidator::normalizeValue(*priority, QString()).toInt(), 1);
    QVERIFY(RecordValidator::validateField(*priority, 2, &message));
    QVERIFY(RecordValidator::validateField(*priority, QStringLiteral("高"), &message));
    QVERIFY(!RecordValidator::validateField(*priority, 9, &message));
    QVERIFY(message.contains(QStringLiteral("选项")));
    QVERIFY(message.contains(QStringLiteral("0=低")));
    QVERIFY(!RecordValidator::validateField(*priority, QStringLiteral("bogus"), &message));
    QVERIFY(message.contains(QStringLiteral("选项")));

    QJsonObject normalized = RecordValidator::normalizeRecord(schema, taskRecord(QStringLiteral(" 写文档 ")));
    QCOMPARE(normalized.value(QStringLiteral("title")).toString(), QStringLiteral("写文档"));
    QCOMPARE(normalized.value(QStringLiteral("status")).toString(), QStringLiteral("doing"));
    QCOMPARE(normalized.value(QStringLiteral("priority")).toInt(), 2);
    QCOMPARE(normalized.value(QStringLiteral("score")).toDouble(), 4.6);
    QCOMPARE(normalized.value(QStringLiteral("active")).toBool(), true);
    QCOMPARE(normalized.value(QStringLiteral("extra")).toString(), QStringLiteral("默认值"));
    QVERIFY(RecordValidator::validateRecord(schema, normalized).isEmpty());

    normalized.insert(QStringLiteral("title"), QString());
    normalized.insert(QStringLiteral("phone"), QStringLiteral("bad"));
    const QStringList errors = RecordValidator::validateRecord(schema, normalized);
    QCOMPARE(errors.size(), 2);
    QVERIFY(errors.join(QStringLiteral("|")).contains(QStringLiteral("标题")));
    QVERIFY(errors.join(QStringLiteral("|")).contains(QStringLiteral("电话格式")));
}

void TestRecordFramework::lifecycleAutoFill()
{
    const RecordSchema schema = taskSchema(false);
    const QDateTime createdAt(QDate(2026, 1, 2), QTime(3, 4, 5));
    const QDateTime updatedAt(QDate(2026, 2, 3), QTime(6, 7, 8));
    const QJsonObject input = RecordValidator::normalizeRecord(schema, taskRecord(QStringLiteral("写文档")));

    const QJsonObject inserted = RecordLifecycle::prepareInsert(schema, input, 0, createdAt);
    QCOMPARE(inserted.value(QStringLiteral("id")).toInt(), 0);
    QCOMPARE(inserted.value(QStringLiteral("createdAt")).toString(), QStringLiteral("2026-01-02T03:04:05"));
    QCOMPARE(inserted.value(QStringLiteral("updatedAt")).toString(), QStringLiteral("2026-01-02T03:04:05"));

    QJsonObject existing = inserted;
    RecordLifecycle::setPrimaryKey(schema, &existing, 7);
    existing.insert(QStringLiteral("createdAt"), QStringLiteral("2026-01-02T03:04:05"));
    existing.insert(QStringLiteral("updatedAt"), QStringLiteral("2026-01-02T03:04:05"));
    QJsonObject edit = input;
    edit.insert(QStringLiteral("title"), QStringLiteral("写文档（修订）"));
    edit.insert(QStringLiteral("id"), 999);
    edit.insert(QStringLiteral("createdAt"), QStringLiteral("1999-01-01T00:00:00"));

    const QJsonObject updated = RecordLifecycle::prepareUpdate(schema, existing, edit, updatedAt);
    QCOMPARE(updated.value(QStringLiteral("id")).toInt(), 7);
    QCOMPARE(updated.value(QStringLiteral("title")).toString(), QStringLiteral("写文档（修订）"));
    QCOMPARE(updated.value(QStringLiteral("createdAt")).toString(), QStringLiteral("2026-01-02T03:04:05"));
    QCOMPARE(updated.value(QStringLiteral("updatedAt")).toString(), QStringLiteral("2026-02-03T06:07:08"));
}

void TestRecordFramework::formMappingAndRoundTrip()
{
    const RecordSchema schema = taskSchema(true);
    RecordFormWidget form;
    form.setSchema(schema);

    auto *idSpin = qobject_cast<QSpinBox *>(form.editor(QStringLiteral("id")));
    auto *titleEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("title")));
    auto *phoneEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("phone")));
    auto *extraEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("extra")));
    auto *scoreSpin = qobject_cast<QDoubleSpinBox *>(form.editor(QStringLiteral("score")));
    auto *statusCombo = qobject_cast<QComboBox *>(form.editor(QStringLiteral("status")));
    auto *priorityCombo = qobject_cast<QComboBox *>(form.editor(QStringLiteral("priority")));
    auto *activeCheck = qobject_cast<QCheckBox *>(form.editor(QStringLiteral("active")));
    auto *dueEdit = qobject_cast<QDateEdit *>(form.editor(QStringLiteral("due")));
    auto *noteEdit = qobject_cast<QPlainTextEdit *>(form.editor(QStringLiteral("note")));
    auto *createdEdit = qobject_cast<QDateTimeEdit *>(form.editor(QStringLiteral("createdAt")));
    auto *updatedEdit = qobject_cast<QDateTimeEdit *>(form.editor(QStringLiteral("updatedAt")));
    QVERIFY(idSpin && titleEdit && phoneEdit && extraEdit && scoreSpin && statusCombo && priorityCombo
            && activeCheck && dueEdit && noteEdit && createdEdit && updatedEdit);

    // 字符串枚举（OptionStr）：占位项 + 三个候选词，默认选中 default
    QCOMPARE(statusCombo->count(), 4);
    QCOMPARE(statusCombo->itemData(0).toString(), QString());
    QCOMPARE(statusCombo->itemData(1).toString(), QStringLiteral("todo"));
    QCOMPARE(statusCombo->itemData(2).toString(), QStringLiteral("doing"));
    QCOMPARE(statusCombo->itemData(3).toString(), QStringLiteral("done"));
    QCOMPARE(statusCombo->currentData().toString(), QStringLiteral("todo"));
    QVERIFY(statusCombo->isEnabled());

    // 数字枚举（Enum）：只含选项（无占位项），显示 label、data 为 int，默认选中 default 对应项
    QCOMPARE(priorityCombo->count(), 3);
    QCOMPARE(priorityCombo->itemText(0), QStringLiteral("低"));
    QCOMPARE(priorityCombo->itemText(1), QStringLiteral("中"));
    QCOMPARE(priorityCombo->itemText(2), QStringLiteral("高"));
    QCOMPARE(priorityCombo->itemData(0).toInt(), 0);
    QCOMPARE(priorityCombo->itemData(1).toInt(), 1);
    QCOMPARE(priorityCombo->itemData(2).toInt(), 2);
    QCOMPARE(priorityCombo->currentIndex(), 1);
    QCOMPARE(priorityCombo->currentData().toInt(), 1);
    QVERIFY(priorityCombo->isEnabled());

    // 可编辑 / 只读状态
    QVERIFY(idSpin->isReadOnly());
    QVERIFY(createdEdit->isReadOnly());
    QVERIFY(updatedEdit->isReadOnly());
    QVERIFY(!createdEdit->calendarPopup());
    QVERIFY(!titleEdit->isReadOnly());
    QVERIFY(titleEdit->isClearButtonEnabled());
    QVERIFY(!noteEdit->isReadOnly());
    QVERIFY(activeCheck->isEnabled());
    QCOMPARE(scoreSpin->minimum(), 0.0);
    QCOMPARE(scoreSpin->maximum(), 5.0);
    QCOMPARE(scoreSpin->decimals(), 1);
    QCOMPARE(idSpin->specialValueText(), QStringLiteral("保存后自动生成"));
    QCOMPARE(createdEdit->specialValueText(), QStringLiteral("自动生成"));
    QVERIFY(form.fieldLabel(QStringLiteral("title"))->text().contains(QStringLiteral("标题")));
    QVERIFY(form.fieldLabel(QStringLiteral("title"))->text().contains(QStringLiteral("F04438")));
    QVERIFY(form.fieldLabel(QStringLiteral("createdAt"))->text().contains(QStringLiteral("只读")));

    // 默认值
    const QJsonObject defaults = form.values();
    QCOMPARE(defaults.size(), schema.fields.size());
    QCOMPARE(defaults.value(QStringLiteral("id")).toInt(), 0);
    QVERIFY(defaults.value(QStringLiteral("title")).toString().isEmpty());
    QCOMPARE(defaults.value(QStringLiteral("score")).toDouble(), 0.0);
    QCOMPARE(defaults.value(QStringLiteral("status")).toString(), QStringLiteral("todo"));
    QCOMPARE(defaults.value(QStringLiteral("priority")).toInt(), 1);
    QCOMPARE(defaults.value(QStringLiteral("active")).toBool(), true);
    QVERIFY(defaults.value(QStringLiteral("due")).toString().isEmpty());
    QVERIFY(defaults.value(QStringLiteral("createdAt")).toString().isEmpty());
    QCOMPARE(defaults.value(QStringLiteral("extra")).toString(), QStringLiteral("默认值"));

    // 程序化回填不触发 valueChanged
    QJsonObject record = RecordValidator::normalizeRecord(schema, taskRecord(QStringLiteral("写文档")));
    record.insert(QStringLiteral("id"), 7);
    record.insert(QStringLiteral("extra"), QStringLiteral("扩展内容"));
    record.insert(QStringLiteral("createdAt"), QStringLiteral("2026-12-29T10:00:00"));
    record.insert(QStringLiteral("updatedAt"), QStringLiteral("2026-12-29T11:30:00"));
    QSignalSpy changedSpy(&form, &RecordFormWidget::valueChanged);
    QVERIFY(form.setValues(record));
    QCOMPARE(changedSpy.count(), 0);

    const QJsonObject out = form.values();
    QCOMPARE(out.value(QStringLiteral("id")).toInt(), 7);
    QCOMPARE(out.value(QStringLiteral("title")).toString(), QStringLiteral("写文档"));
    QCOMPARE(out.value(QStringLiteral("phone")).toString(), QStringLiteral("13800138000"));
    QCOMPARE(out.value(QStringLiteral("extra")).toString(), QStringLiteral("扩展内容"));
    QCOMPARE(out.value(QStringLiteral("score")).toDouble(), 4.6);
    QCOMPARE(out.value(QStringLiteral("status")).toString(), QStringLiteral("doing"));
    QCOMPARE(out.value(QStringLiteral("priority")).toInt(), 2);
    QCOMPARE(out.value(QStringLiteral("active")).toBool(), true);
    QCOMPARE(out.value(QStringLiteral("due")).toString(), QStringLiteral("2026-12-31"));
    QCOMPARE(out.value(QStringLiteral("note")).toString(), QStringLiteral("第一行, 含逗号\n第二行 \"引号\""));
    QCOMPARE(out.value(QStringLiteral("createdAt")).toString(), QStringLiteral("2026-12-29T10:00:00"));
    QCOMPARE(out.value(QStringLiteral("updatedAt")).toString(), QStringLiteral("2026-12-29T11:30:00"));
    QCOMPARE(statusCombo->currentData().toString(), QStringLiteral("doing"));
    QCOMPARE(priorityCombo->currentData().toInt(), 2);

    // 用户编辑触发 valueChanged 并带出字段 key
    titleEdit->setText(QStringLiteral("新标题"));
    QCOMPARE(changedSpy.count(), 1);
    QCOMPARE(changedSpy.last().at(0).toString(), QStringLiteral("title"));
    scoreSpin->setValue(3.2);
    QCOMPARE(changedSpy.count(), 2);
    QCOMPARE(changedSpy.last().at(0).toString(), QStringLiteral("score"));
    activeCheck->setChecked(false);
    QCOMPARE(changedSpy.count(), 3);
    dueEdit->setDate(QDate(2027, 1, 15));
    QCOMPARE(changedSpy.count(), 4);
    statusCombo->setCurrentIndex(3);
    QCOMPARE(changedSpy.count(), 5);
    QCOMPARE(changedSpy.last().at(0).toString(), QStringLiteral("status"));
    QCOMPARE(form.values().value(QStringLiteral("status")).toString(), QStringLiteral("done"));
    priorityCombo->setCurrentIndex(0);
    QCOMPARE(changedSpy.count(), 6);
    QCOMPARE(changedSpy.last().at(0).toString(), QStringLiteral("priority"));
    QCOMPARE(form.values().value(QStringLiteral("priority")).toInt(), 0);

    form.resetToDefaults();
    const QJsonObject reset = form.values();
    QCOMPARE(reset.value(QStringLiteral("id")).toInt(), 0);
    QVERIFY(reset.value(QStringLiteral("title")).toString().isEmpty());
    QCOMPARE(reset.value(QStringLiteral("score")).toDouble(), 0.0);
    QCOMPARE(reset.value(QStringLiteral("status")).toString(), QStringLiteral("todo"));
    QCOMPARE(statusCombo->currentIndex(), 1);
    QCOMPARE(reset.value(QStringLiteral("priority")).toInt(), 1);
    QCOMPARE(priorityCombo->currentIndex(), 1);
    QCOMPARE(reset.value(QStringLiteral("active")).toBool(), true);
    QVERIFY(reset.value(QStringLiteral("due")).toString().isEmpty());
    QVERIFY(reset.value(QStringLiteral("createdAt")).toString().isEmpty());
    QCOMPARE(reset.value(QStringLiteral("extra")).toString(), QStringLiteral("默认值"));
}

void TestRecordFramework::formValidationAndRebuild()
{
    const RecordSchema schema = taskSchema(true);
    RecordFormWidget form;
    form.setSchema(schema);
    form.show();
    QVERIFY(QTest::qWaitForWindowExposed(&form));

    auto *titleEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("title")));
    auto *phoneEdit = qobject_cast<QLineEdit *>(form.editor(QStringLiteral("phone")));
    QVERIFY(titleEdit && phoneEdit);

    QSignalSpy failedSpy(&form, &RecordFormWidget::validationFailed);
    QVERIFY(!form.validate());
    QCOMPARE(failedSpy.count(), 1);
    QCOMPARE(form.firstInvalidFieldKey(), QStringLiteral("title"));
    QVERIFY(!form.errorLabel(QStringLiteral("title"))->isHidden());
    QVERIFY(form.errorLabel(QStringLiteral("title"))->text().contains(QStringLiteral("标题")));
    QVERIFY(!form.errorLabel(QStringLiteral("phone"))->isHidden());
    QVERIFY(form.errorLabel(QStringLiteral("title"))->property("role").toString() == QStringLiteral("fieldError"));

    // 编辑字段即清除该字段错误
    titleEdit->setText(QStringLiteral("合法标题"));
    QVERIFY(form.errorLabel(QStringLiteral("title"))->isHidden());
    QVERIFY(!form.errorLabel(QStringLiteral("phone"))->isHidden());

    phoneEdit->setText(QStringLiteral("abc"));
    QVERIFY(!form.validate());
    QVERIFY(form.errorLabel(QStringLiteral("title"))->isHidden());
    QVERIFY(!form.errorLabel(QStringLiteral("phone"))->isHidden());
    QVERIFY(form.errorLabel(QStringLiteral("phone"))->text().contains(QStringLiteral("电话格式")));

    phoneEdit->setText(QStringLiteral("13800138000"));
    QVERIFY(form.validate());
    QVERIFY(form.errorLabel(QStringLiteral("phone"))->isHidden());
    QVERIFY(form.firstInvalidFieldKey().isEmpty());

    // 动态重建字段：移除 extra 后对应编辑器与标签应消失
    QVERIFY(form.editor(QStringLiteral("extra")) != nullptr);
    form.setFields(taskSchema(false).fields);
    QVERIFY(form.editor(QStringLiteral("extra")) == nullptr);
    QVERIFY(form.errorLabel(QStringLiteral("extra")) == nullptr);
    QVERIFY(form.editor(QStringLiteral("title")) != nullptr);
    QCOMPARE(form.fields().size(), taskSchema(false).fields.size());
    form.close();
}

void TestRecordFramework::repositoryCrud_data()
{
    QTest::addColumn<int>("backend");
    QTest::newRow("sqlite") << static_cast<int>(StorageBackend::Sqlite);
    QTest::newRow("json") << static_cast<int>(StorageBackend::Json);
    QTest::newRow("csv") << static_cast<int>(StorageBackend::Csv);
}

void TestRecordFramework::repositoryCrud()
{
    QFETCH(int, backend);
    const StorageBackend storage = static_cast<StorageBackend>(backend);
    const RecordSchema schema = taskSchema(true);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = backendFilePath(dir, storage);

    QString error;
    std::unique_ptr<RecordRepository> repo = createRecordRepository(storage);
    QVERIFY(repo != nullptr);
    QVERIFY2(repo->open(path, schema, &error), qPrintable(error));
    QVERIFY(repo->isOpen());
    QCOMPARE(repo->count(&error), 0);
    QVERIFY(repo->list(QString(), &error).isEmpty());

    // 新增：归一化、自动填充
    const std::optional<QJsonObject> first = repo->insert(taskRecord(QStringLiteral(" 写文档 ")), &error);
    QVERIFY2(first.has_value(), qPrintable(error));
    QCOMPARE(RecordLifecycle::primaryKeyOf(schema, *first), qint64(1));
    QCOMPARE(first->value(QStringLiteral("title")).toString(), QStringLiteral("写文档"));
    QCOMPARE(first->value(QStringLiteral("score")).toDouble(), 4.6);
    QCOMPARE(first->value(QStringLiteral("active")).toBool(), true);
    QCOMPARE(first->value(QStringLiteral("due")).toString(), QStringLiteral("2026-12-31"));
    QCOMPARE(first->value(QStringLiteral("status")).toString(), QStringLiteral("doing"));
    QCOMPARE(first->value(QStringLiteral("priority")).toInt(), 2);
    QCOMPARE(first->value(QStringLiteral("extra")).toString(), QStringLiteral("默认值"));
    const QString createdText = first->value(QStringLiteral("createdAt")).toString();
    QVERIFY(QDateTime::fromString(createdText, Qt::ISODate).isValid());
    QCOMPARE(first->value(QStringLiteral("updatedAt")).toString(), createdText);

    QJsonObject secondInput = taskRecord(QStringLiteral("整理会议纪要"), QStringLiteral("13900139000"));
    secondInput.insert(QStringLiteral("note"), QStringLiteral("alpha beta 特殊备注"));
    secondInput.insert(QStringLiteral("active"), false);
    secondInput.insert(QStringLiteral("due"), QString());
    secondInput.insert(QStringLiteral("score"), 5.0);
    secondInput.insert(QStringLiteral("extra"), QStringLiteral("额外"));
    const std::optional<QJsonObject> second = repo->insert(secondInput, &error);
    QVERIFY2(second.has_value(), qPrintable(error));
    QCOMPARE(RecordLifecycle::primaryKeyOf(schema, *second), qint64(2));
    QCOMPARE(second->value(QStringLiteral("active")).toBool(), false);
    QVERIFY(second->value(QStringLiteral("due")).toString().isEmpty());
    QCOMPARE(second->value(QStringLiteral("extra")).toString(), QStringLiteral("额外"));
    QCOMPARE(repo->count(&error), 2);

    // 列表与搜索（多关键词 AND、ASCII 大小写不敏感）
    const QList<QJsonObject> all = repo->list(QString(), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(all.size(), 2);
    QCOMPARE(RecordLifecycle::primaryKeyOf(schema, all.at(0)), qint64(1));
    QCOMPARE(RecordLifecycle::primaryKeyOf(schema, all.at(1)), qint64(2));
    QCOMPARE(repo->list(QStringLiteral("文档"), &error).size(), 1);
    const QList<QJsonObject> beta = repo->list(QStringLiteral("ALPHA beta"), &error);
    QCOMPARE(beta.size(), 1);
    QCOMPARE(RecordLifecycle::primaryKeyOf(schema, beta.first()), qint64(2));
    QVERIFY(repo->list(QStringLiteral("不存在的关键词"), &error).isEmpty());

    // 必填校验
    QVERIFY(!repo->insert(taskRecord(QStringLiteral("   ")), &error).has_value());
    QVERIFY(error.contains(QStringLiteral("标题")));
    QCOMPARE(repo->count(&error), 2);

    // 字符串枚举校验：不在候选词内的值被拒绝
    QJsonObject badOptionStr = taskRecord(QStringLiteral("枚举非法"));
    badOptionStr.insert(QStringLiteral("status"), QStringLiteral("archived"));
    QVERIFY(!repo->insert(badOptionStr, &error).has_value());
    QVERIFY(error.contains(QStringLiteral("选项")));
    QCOMPARE(repo->count(&error), 2);

    // 数字枚举校验：不在 options 内的数字被拒绝（不会被静默改写为默认值）
    QJsonObject badEnum = taskRecord(QStringLiteral("数字枚举非法"));
    badEnum.insert(QStringLiteral("priority"), 99);
    QVERIFY(!repo->insert(badEnum, &error).has_value());
    QVERIFY(error.contains(QStringLiteral("选项")));
    QCOMPARE(repo->count(&error), 2);

    // 更新：主键与创建时间保留，更新时间自动维护
    QJsonObject edit = *first;
    edit.insert(QStringLiteral("title"), QStringLiteral("写文档（修订）"));
    edit.insert(QStringLiteral("score"), 5.0);
    edit.insert(QStringLiteral("extra"), QStringLiteral("已更新"));
    edit.insert(QStringLiteral("createdAt"), QStringLiteral("1999-01-01T00:00:00"));
    edit.insert(QStringLiteral("updatedAt"), QStringLiteral("1999-01-01T00:00:00"));
    const std::optional<QJsonObject> updated = repo->update(edit, &error);
    QVERIFY2(updated.has_value(), qPrintable(error));
    QCOMPARE(RecordLifecycle::primaryKeyOf(schema, *updated), qint64(1));
    QCOMPARE(updated->value(QStringLiteral("title")).toString(), QStringLiteral("写文档（修订）"));
    QCOMPARE(updated->value(QStringLiteral("score")).toDouble(), 5.0);
    QCOMPARE(updated->value(QStringLiteral("extra")).toString(), QStringLiteral("已更新"));
    QCOMPARE(updated->value(QStringLiteral("createdAt")).toString(), createdText);
    QVERIFY(QDateTime::fromString(updated->value(QStringLiteral("updatedAt")).toString(), Qt::ISODate).isValid());

    QJsonObject ghost = *first;
    RecordLifecycle::setPrimaryKey(schema, &ghost, 9999);
    QVERIFY(!repo->update(ghost, &error).has_value());
    QVERIFY(error.contains(QStringLiteral("9999")));
    QVERIFY(!repo->findById(9999, &error).has_value());
    QVERIFY(!error.isEmpty());

    // 关闭后重新打开：数据已持久化（含 CSV 中的逗号、引号、换行）
    repo->close();
    QVERIFY(!repo->isOpen());
    repo.reset();

    std::unique_ptr<RecordRepository> reopened = createRecordRepository(storage);
    QVERIFY2(reopened->open(path, schema, &error), qPrintable(error));
    QCOMPARE(reopened->count(&error), 2);
    const std::optional<QJsonObject> reloaded = reopened->findById(1, &error);
    QVERIFY2(reloaded.has_value(), qPrintable(error));
    QCOMPARE(reloaded->value(QStringLiteral("title")).toString(), QStringLiteral("写文档（修订）"));
    QCOMPARE(reloaded->value(QStringLiteral("extra")).toString(), QStringLiteral("已更新"));
    QCOMPARE(reloaded->value(QStringLiteral("status")).toString(), QStringLiteral("doing"));
    QCOMPARE(reloaded->value(QStringLiteral("priority")).toInt(), 2);
    QCOMPARE(reloaded->value(QStringLiteral("note")).toString(), first->value(QStringLiteral("note")).toString());
    QCOMPARE(reloaded->value(QStringLiteral("createdAt")).toString(), createdText);

    // 删除
    QVERIFY2(reopened->remove(1, &error), qPrintable(error));
    QCOMPARE(reopened->count(&error), 1);
    QVERIFY(!reopened->findById(1, &error).has_value());
    QVERIFY(!reopened->remove(1, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY2(reopened->remove(2, &error), qPrintable(error));
    QCOMPARE(reopened->count(&error), 0);
    QVERIFY(reopened->list(QString(), &error).isEmpty());
}

void TestRecordFramework::repositorySchemaEvolution_data()
{
    repositoryCrud_data();
}

void TestRecordFramework::repositorySchemaEvolution()
{
    QFETCH(int, backend);
    const StorageBackend storage = static_cast<StorageBackend>(backend);
    const RecordSchema oldSchema = taskSchema(false);
    const RecordSchema newSchema = taskSchema(true);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = backendFilePath(dir, storage);
    QString error;

    {
        std::unique_ptr<RecordRepository> repo = createRecordRepository(storage);
        QVERIFY2(repo->open(path, oldSchema, &error), qPrintable(error));
        QVERIFY(repo->insert(taskRecord(QStringLiteral("旧记录")), &error).has_value());
        repo->close();
    }

    {
        std::unique_ptr<RecordRepository> upgraded = createRecordRepository(storage);
        QVERIFY2(upgraded->open(path, newSchema, &error), qPrintable(error));

        const QList<QJsonObject> records = upgraded->list(QString(), &error);
        QCOMPARE(records.size(), 1);
        QCOMPARE(records.first().value(QStringLiteral("extra")).toString(), QStringLiteral("默认值"));

        QJsonObject edit = records.first();
        edit.insert(QStringLiteral("extra"), QStringLiteral("迁移后的值"));
        const std::optional<QJsonObject> updated = upgraded->update(edit, &error);
        QVERIFY2(updated.has_value(), qPrintable(error));
        QCOMPARE(updated->value(QStringLiteral("extra")).toString(), QStringLiteral("迁移后的值"));

        QJsonObject input = taskRecord(QStringLiteral("新增记录"), QStringLiteral("13700137000"));
        input.insert(QStringLiteral("extra"), QStringLiteral("新值"));
        const std::optional<QJsonObject> added = upgraded->insert(input, &error);
        QVERIFY2(added.has_value(), qPrintable(error));
        QCOMPARE(added->value(QStringLiteral("extra")).toString(), QStringLiteral("新值"));
        QCOMPARE(upgraded->count(&error), 2);
        upgraded->close();
    }

    {
        std::unique_ptr<RecordRepository> verify = createRecordRepository(storage);
        QVERIFY2(verify->open(path, newSchema, &error), qPrintable(error));
        QCOMPARE(verify->count(&error), 2);
        QVERIFY(verify->findById(1, &error)->value(QStringLiteral("extra")).toString() == QStringLiteral("迁移后的值"));
        QVERIFY(verify->findById(2, &error)->value(QStringLiteral("extra")).toString() == QStringLiteral("新值"));
    }
}

void TestRecordFramework::tableModelRolesAndSorting()
{
    const RecordSchema schema = taskSchema(true);
    const QDateTime now(QDate(2026, 12, 29), QTime(10, 0, 0));

    QJsonObject first = RecordLifecycle::prepareInsert(
        schema, RecordValidator::normalizeRecord(schema, taskRecord(QStringLiteral("写文档"))), 1, now);
    QJsonObject secondInput = taskRecord(QStringLiteral("整理会议纪要"), QStringLiteral("13900139000"));
    secondInput.insert(QStringLiteral("score"), 5.0);
    secondInput.insert(QStringLiteral("priority"), 0);
    secondInput.insert(QStringLiteral("active"), false);
    secondInput.insert(QStringLiteral("due"), QString());
    QJsonObject second = RecordLifecycle::prepareInsert(
        schema, RecordValidator::normalizeRecord(schema, secondInput), 2, now);

    RecordTableModel model;
    model.setSchema(schema);
    model.setRecords(QList<QJsonObject>{first, second});
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.columnCount(), schema.tableFields().size());
    QCOMPARE(model.columns().size(), schema.tableFields().size());

    const int idCol = model.columnByKey(QStringLiteral("id"));
    const int titleCol = model.columnByKey(QStringLiteral("title"));
    const int scoreCol = model.columnByKey(QStringLiteral("score"));
    const int activeCol = model.columnByKey(QStringLiteral("active"));
    const int statusCol = model.columnByKey(QStringLiteral("status"));
    const int priorityCol = model.columnByKey(QStringLiteral("priority"));
    const int dueCol = model.columnByKey(QStringLiteral("due"));
    const int updatedCol = model.columnByKey(QStringLiteral("updatedAt"));
    const int noteCol = model.columnByKey(QStringLiteral("note"));
    QVERIFY(idCol >= 0 && titleCol >= 0 && scoreCol >= 0 && activeCol >= 0 && statusCol >= 0
            && priorityCol >= 0 && dueCol >= 0 && updatedCol >= 0);
    QCOMPARE(noteCol, -1); // 非表格字段

    QCOMPARE(model.headerData(idCol, Qt::Horizontal).toString(), QStringLiteral("编号"));
    QCOMPARE(model.headerData(titleCol, Qt::Horizontal).toString(), QStringLiteral("标题"));
    QCOMPARE(model.headerData(0, Qt::Vertical).toString(), QStringLiteral("1"));

    const QModelIndex titleIndex = model.index(0, titleCol);
    QCOMPARE(model.data(titleIndex).toString(), QStringLiteral("写文档"));
    QCOMPARE(model.data(titleIndex, RecordTableModel::FieldKeyRole).toString(), QStringLiteral("title"));
    QCOMPARE(model.data(titleIndex, RecordTableModel::RecordIdRole).toLongLong(), qint64(1));
    QCOMPARE(model.data(titleIndex, RecordTableModel::RawValueRole).toString(), QStringLiteral("写文档"));
    QVERIFY(model.data(titleIndex, Qt::FontRole).value<QFont>().bold());
    QCOMPARE(model.data(titleIndex, Qt::ToolTipRole).toString(), QStringLiteral("写文档"));
    QVERIFY(model.data(titleIndex, Qt::TextAlignmentRole).toInt() & Qt::AlignLeft);
    QVERIFY(model.flags(titleIndex).testFlag(Qt::ItemIsSelectable));

    const QModelIndex scoreIndex = model.index(0, scoreCol);
    QCOMPARE(model.data(scoreIndex).toString(), QStringLiteral("4.6"));
    QCOMPARE(model.data(scoreIndex, RecordTableModel::SortRole).toDouble(), 4.6);
    QCOMPARE(model.data(scoreIndex, RecordTableModel::RawValueRole).toDouble(), 4.6);
    QVERIFY(model.data(scoreIndex, Qt::TextAlignmentRole).toInt() & Qt::AlignHCenter);

    const QModelIndex activeIndex = model.index(0, activeCol);
    QCOMPARE(model.data(activeIndex).toString(), QStringLiteral("启用"));
    QCOMPARE(model.data(activeIndex, RecordTableModel::SortRole).toInt(), 1);
    QCOMPARE(model.data(model.index(1, activeCol)).toString(), QStringLiteral("停用"));

    const QModelIndex statusIndex = model.index(0, statusCol);
    QCOMPARE(model.data(statusIndex).toString(), QStringLiteral("doing"));
    QCOMPARE(model.data(statusIndex, RecordTableModel::RawValueRole).toString(), QStringLiteral("doing"));
    QCOMPARE(model.data(statusIndex, RecordTableModel::SortRole).toString(), QStringLiteral("doing"));
    QCOMPARE(model.data(statusIndex, RecordTableModel::FieldTypeRole).toInt(),
             static_cast<int>(FieldType::OptionStr));
    QVERIFY(model.data(statusIndex, Qt::TextAlignmentRole).toInt() & Qt::AlignHCenter);

    // 数字枚举：DisplayRole 为 label，RawValueRole / SortRole 为存储的 int
    const QModelIndex priorityIndex = model.index(0, priorityCol);
    QCOMPARE(model.data(priorityIndex).toString(), QStringLiteral("高"));
    QCOMPARE(model.data(priorityIndex, RecordTableModel::RawValueRole).toInt(), 2);
    QCOMPARE(model.data(priorityIndex, RecordTableModel::SortRole).toInt(), 2);
    QCOMPARE(model.data(priorityIndex, RecordTableModel::FieldTypeRole).toInt(),
             static_cast<int>(FieldType::Enum));
    QVERIFY(model.data(priorityIndex, Qt::TextAlignmentRole).toInt() & Qt::AlignHCenter);
    QCOMPARE(model.data(model.index(1, priorityCol)).toString(), QStringLiteral("低"));

    QCOMPARE(model.data(model.index(0, dueCol)).toString(), QStringLiteral("2026-12-31"));
    QCOMPARE(model.data(model.index(0, dueCol), RecordTableModel::SortRole).toString(), QStringLiteral("2026-12-31"));
    QVERIFY(model.data(model.index(1, dueCol)).toString().isEmpty());
    QCOMPARE(model.data(model.index(0, updatedCol)).toString(), QStringLiteral("2026-12-29 10:00"));
    QCOMPARE(model.rowById(2), 1);
    QCOMPARE(model.rowById(99), -1);
    QVERIFY(model.recordAt(5) == nullptr);

    // 代理按 SortRole 排序（double 按数值、bool 按 1/0，而非字符串）
    QSortFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    proxy.setSortRole(RecordTableModel::SortRole);
    proxy.sort(scoreCol, Qt::DescendingOrder);
    QCOMPARE(proxy.data(proxy.index(0, scoreCol), RecordTableModel::RawValueRole).toDouble(), 5.0);
    QCOMPARE(proxy.data(proxy.index(1, scoreCol), RecordTableModel::RawValueRole).toDouble(), 4.6);
    proxy.sort(activeCol, Qt::DescendingOrder);
    QCOMPARE(proxy.data(proxy.index(0, activeCol), RecordTableModel::RawValueRole).toBool(), true);
    QCOMPARE(proxy.data(proxy.index(1, activeCol), RecordTableModel::RawValueRole).toBool(), false);
    proxy.sort(priorityCol, Qt::DescendingOrder);
    QCOMPARE(proxy.data(proxy.index(0, priorityCol), RecordTableModel::RawValueRole).toInt(), 2);
    QCOMPARE(proxy.data(proxy.index(1, priorityCol), RecordTableModel::RawValueRole).toInt(), 0);
}

void TestRecordFramework::viewModelCrud()
{
    const RecordSchema schema = taskSchema(false);
    std::unique_ptr<RecordRepository> repo = createRecordRepository(StorageBackend::Sqlite);
    QString error;
    QVERIFY2(repo->open(QStringLiteral(":memory:"), schema, &error), qPrintable(error));

    QJsonObject secondInput = taskRecord(QStringLiteral("任务B"), QStringLiteral("13900139000"));
    secondInput.insert(QStringLiteral("note"), QStringLiteral("alpha"));
    QVERIFY(repo->insert(taskRecord(QStringLiteral("任务A")), &error).has_value());
    QVERIFY(repo->insert(secondInput, &error).has_value());

    RecordViewModel vm(repo.get());
    QSignalSpy reloadSpy(&vm, &RecordViewModel::modelReloaded);
    QSignalSpy currentSpy(&vm, &RecordViewModel::currentChanged);
    QSignalSpy keywordSpy(&vm, &RecordViewModel::keywordChanged);
    QSignalSpy successSpy(&vm, &RecordViewModel::operationSucceeded);
    QSignalSpy failureSpy(&vm, &RecordViewModel::operationFailed);

    QVERIFY(vm.reload());
    QCOMPARE(vm.visibleCount(), 2);
    QCOMPARE(vm.totalCount(), 2);
    QCOMPARE(vm.currentId(), qint64(0));
    QCOMPARE(reloadSpy.count(), 1);

    vm.setCurrentRecord(1);
    QCOMPARE(vm.currentId(), qint64(1));
    QCOMPARE(currentSpy.count(), 1);
    QVERIFY(vm.currentRecord().has_value());
    QCOMPARE(vm.currentRecord()->value(QStringLiteral("title")).toString(), QStringLiteral("任务A"));
    vm.setCurrentRecord(999);
    QCOMPARE(vm.currentId(), qint64(1));

    // 搜索过滤掉当前记录：current 归零并发出信号
    QVERIFY(vm.setKeyword(QStringLiteral("任务B")));
    QCOMPARE(vm.keyword(), QStringLiteral("任务B"));
    QCOMPARE(vm.visibleCount(), 1);
    QCOMPARE(vm.totalCount(), 2);
    QCOMPARE(vm.currentId(), qint64(0));
    QCOMPARE(keywordSpy.count(), 1);
    QCOMPARE(currentSpy.last().at(0).toLongLong(), qint64(0));
    QVERIFY(vm.currentRecord() == std::nullopt);
    vm.setCurrentRecord(vm.recordIdAtRow(0));
    QCOMPARE(vm.currentId(), qint64(2));

    // 搜索状态下新建：自动清空关键词并选中新记录
    qint64 newId = 0;
    QVERIFY(vm.createRecord(taskRecord(QStringLiteral("任务C"), QStringLiteral("13700137000")), &newId));
    QVERIFY(newId > 2);
    QCOMPARE(vm.keyword(), QString());
    QCOMPARE(keywordSpy.last().at(0).toString(), QString());
    QCOMPARE(vm.visibleCount(), 3);
    QCOMPARE(vm.currentId(), newId);
    QCOMPARE(currentSpy.last().at(0).toLongLong(), newId);
    QVERIFY(successSpy.last().at(0).toString().contains(QStringLiteral("已添加")));
    QCOMPARE(vm.currentRecord()->value(QStringLiteral("title")).toString(), QStringLiteral("任务C"));

    // 更新
    QJsonObject edit = *vm.currentRecord();
    edit.insert(QStringLiteral("title"), QStringLiteral("任务C（改）"));
    QVERIFY(vm.updateRecord(newId, edit));
    QCOMPARE(vm.recordById(newId)->value(QStringLiteral("title")).toString(), QStringLiteral("任务C（改）"));
    QVERIFY(successSpy.last().at(0).toString().contains(QStringLiteral("已更新")));
    QCOMPARE(currentSpy.last().at(0).toLongLong(), newId);

    // 更新不存在 / 非法数据
    QJsonObject ghost = edit;
    RecordLifecycle::setPrimaryKey(schema, &ghost, 9999);
    QVERIFY(!vm.updateRecord(9999, ghost));
    QVERIFY(failureSpy.last().at(0).toString().contains(QStringLiteral("9999")));
    QJsonObject invalid = edit;
    invalid.insert(QStringLiteral("title"), QString());
    QVERIFY(!vm.updateRecord(newId, invalid));
    QVERIFY(failureSpy.last().at(0).toString().contains(QStringLiteral("标题")));

    // 删除中间记录：自动选中原位置的下一条
    vm.setCurrentRecord(1);
    QVERIFY(vm.deleteRecord(1));
    QCOMPARE(vm.visibleCount(), 2);
    QCOMPARE(vm.currentId(), qint64(2));
    QVERIFY(successSpy.last().at(0).toString().contains(QStringLiteral("已删除")));
    QVERIFY(!vm.recordById(1).has_value());

    QVERIFY(vm.deleteRecord(2));
    QCOMPARE(vm.currentId(), newId);
    QVERIFY(vm.deleteRecord(newId));
    QCOMPARE(vm.visibleCount(), 0);
    QCOMPARE(vm.totalCount(), 0);
    QCOMPARE(vm.currentId(), qint64(0));
    QCOMPARE(currentSpy.last().at(0).toLongLong(), qint64(0));
    QVERIFY(!vm.deleteRecord(123));
    QVERIFY(failureSpy.count() >= 3);
}

QTEST_MAIN(TestRecordFramework)
#include "tst_recordframework.moc"
