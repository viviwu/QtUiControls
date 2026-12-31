/**
* @file
* @brief RecordSchema：由 JSON 配置驱动的记录模型定义（表名、标题、展示字段、字段列表等）
* @author wuxw
*/

#pragma once

#include "model/field.h"

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

/**
 * @brief 记录模型定义
 *
 * 框架的表格列、表单控件、校验规则、存储列与搜索字段全部由此结构驱动。
 * 新增业务字段时只需修改配置文件，无需改动 C++ 代码。
 */
struct RecordSchema {
    QString name;                 ///< 存储表名 / 标识符，如 contacts
    QString title;                ///< 界面主标题，如 通讯录
    QString windowTitle;          ///< 窗口标题（缺省使用 title）
    QString subtitle;             ///< 标题下方说明文字
    QString recordLabel;          ///< 单条记录称呼，如 联系人
    QString displayField;         ///< 用于提示语、标题展示的字段 key
    QString searchPlaceholder;    ///< 搜索框占位提示
    QStringList searchFields;     ///< 参与关键词搜索的字段；缺省为全部 string 字段
    QStringList filterFields;     ///< 工具栏下拉筛选字段（enum / optionstr）
    QStringList tableOrder;       ///< 表格列顺序（与旧版 fields_for_table 对齐）；为空时按 fields 的 inTable 过滤
    QStringList formOrder;        ///< 新建/编辑表单字段顺序（与旧版 fields_for_new / fields_for_update 对齐）
    QMap<QString, QString> fieldLabels; ///< 字段显示名覆盖（key -> 名称），兼容旧版列名
    QList<Field> fields;

    static bool fromJson(const QJsonObject &json, RecordSchema *schema, QString *error = nullptr);
    bool validate(QString *error = nullptr) const;

    const Field *field(const QString &key) const;
    int fieldIndex(const QString &key) const;
    QList<Field> tableFields() const;
    /// 新建 / 编辑表单可见字段（按字段的 inCreate / inEdit 可见性过滤）
    QList<Field> formFields(bool create) const;
    QStringList searchFieldKeys() const;
    QString primaryKey() const;
    const Field *primaryKeyField() const;
    const Field *autoFillField(AutoFill autoFill) const;
    QJsonObject defaultRecord() const;
    QString displayValue(const QJsonObject &record) const;
    QString titleOrName() const { return title.isEmpty() ? name : title; }
    QString labelOrDefault() const { return recordLabel.isEmpty() ? QStringLiteral("记录") : recordLabel; }
};

bool isSafeIdentifier(const QString &identifier);
