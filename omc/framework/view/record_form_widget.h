/**
* @file
* @brief RecordFormWidget：根据 Field 元数据自动生成输入控件并收集 / 校验 JSON 数据的通用表单
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QJsonObject>
#include <QList>
#include <QStringList>
#include <QWidget>

class QFormLayout;
class QLabel;

/**
 * @brief 配置驱动的动态表单
 *
 * 字段类型到控件的映射：
 *   string            -> QLineEdit（multiline=true 时为 QPlainTextEdit）
 *   int               -> QSpinBox
 *   double            -> QDoubleSpinBox
 *   bool              -> QCheckBox
 *   date              -> QDateEdit（最小日期显示 placeholder，表示未填写）
 *   datetime          -> QDateTimeEdit（最小时间显示 placeholder，表示未填写）
 *   enum              -> QComboBox（数字枚举：显示 label，data 为 int value；无占位项，始终有值）
 *   optionstr         -> QComboBox（字符串枚举：首项为占位项、值为空串；其余项为候选词；只读时禁用）
 * editable=false 的字段保持可读但不可编辑（灰底样式）。values() 输出扁平 QJsonObject，
 * setValues() 回填，validate() 使用 RecordValidator 的统一规则并标红出错字段。
 */
class RecordFormWidget : public QWidget {
    Q_OBJECT
public:
    explicit RecordFormWidget(QWidget *parent = nullptr);

    void setFields(const QList<Field> &fields);
    void setSchema(const RecordSchema &schema);
    QList<Field> fields() const { return m_fields; }

    QJsonObject values() const;
    bool setValues(const QJsonObject &values);
    void resetToDefaults();

    bool validate();
    void clearErrors();
    QString firstInvalidFieldKey() const { return m_firstInvalidKey; }

    QWidget *editor(const QString &key) const;
    QLabel *errorLabel(const QString &key) const;
    QLabel *fieldLabel(const QString &key) const;

signals:
    void valueChanged(const QString &key);
    void validationFailed(const QStringList &messages);

private:
    struct Row {
        Field field;
        QWidget *editor = nullptr;
        QLabel *label = nullptr;
        QLabel *error = nullptr;
    };

    QWidget *createEditor(const Field &field);
    void connectEditor(const Row &row);
    QJsonValue editorValue(const Row &row) const;
    void setEditorValue(const Row &row, const QJsonValue &value);
    int rowIndex(const QString &key) const;
    void setRowError(const Row &row, const QString &message);
    void clearRowError(const Row &row);
    void clearErrorByKey(const QString &key);
    static void setInvalid(QWidget *editor, bool invalid);
    static void repolish(QWidget *widget);

    QFormLayout *m_layout = nullptr;
    QList<Row> m_rows;
    QList<Field> m_fields;
    QString m_firstInvalidKey;
    bool m_updating = false;
};
