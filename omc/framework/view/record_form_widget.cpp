/**
* @file
* @brief RecordFormWidget 实现
* @author wuxw
*/

#include "view/record_form_widget.h"

#include "model/record_validator.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>

#include <utility>

namespace {

const QDate kMinDate(1900, 1, 1);
const QDate kMaxDate(2100, 12, 31);
const QTime kMinTime(0, 0, 0);
const QTime kMaxTime(23, 59, 59);
constexpr int kMinLabelWidth = 96;
constexpr int kMaxLabelWidth = 200;
constexpr int kMaxFieldWidth = 280;

/**
 * @brief 带自绘下拉箭头的 QComboBox
 *
 * 样式表定制了 QComboBox 的边框与圆角后，Fusion 默认箭头不再绘制，
 * 这里在默认绘制之上补一个 1.6px 的 V 形箭头，保持与整体风格一致且无需图片资源。
 */
class ChevronComboBox : public QComboBox {
public:
    using QComboBox::QComboBox;

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPen pen(isEnabled() ? QColor(QStringLiteral("#667085")) : QColor(QStringLiteral("#98A2B3")), 1.6);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const qreal centerX = width() - 17.0;
        const qreal centerY = height() / 2.0;
        QPainterPath chevron;
        chevron.moveTo(centerX - 4.0, centerY - 2.0);
        chevron.lineTo(centerX, centerY + 2.0);
        chevron.lineTo(centerX + 4.0, centerY - 2.0);
        painter.drawPath(chevron);
    }
};

} // namespace

RecordFormWidget::RecordFormWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("recordFormWidget"));
    m_layout = new QFormLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setHorizontalSpacing(12);
    m_layout->setVerticalSpacing(14);
    m_layout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_layout->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_layout->setRowWrapPolicy(QFormLayout::DontWrapRows);
}

void RecordFormWidget::setFields(const QList<Field> &fields)
{
    while (m_layout->count() > 0) {
        QLayoutItem *item = m_layout->takeAt(0);
        if (!item)
            break;
        if (QWidget *widget = item->widget())
            delete widget;
        delete item;
    }
    m_rows.clear();
    m_firstInvalidKey.clear();
    m_fields = fields;

    for (const Field &field : fields) {
        Row row;
        row.field = field;
        row.editor = createEditor(field);

        row.label = new QLabel(this);
        row.label->setObjectName(QStringLiteral("label_") + field.key);
        row.label->setProperty("role", QStringLiteral("fieldLabel"));
        row.label->setTextFormat(Qt::RichText);
        row.label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        QString labelHtml = field.name.toHtmlEscaped();
        if (field.isRequired && field.isEditable && field.type != FieldType::Enum) {
            labelHtml += QStringLiteral(" <span style=\"color:#F04438; font-weight:600;\">*</span>");
        }
        if (!field.isEditable) {
            const QColor muted = palette().color(QPalette::PlaceholderText);
            labelHtml += QStringLiteral(" <span style=\"color:%1; font-weight:400;\">· 只读</span>")
                             .arg(muted.name());
        }
        row.label->setText(labelHtml);
        row.label->setBuddy(row.editor);

        auto *container = new QWidget(this);
        container->setObjectName(QStringLiteral("row_") + field.key);
        container->setMaximumWidth(kMaxFieldWidth);
        auto *containerLayout = new QVBoxLayout(container);
        containerLayout->setContentsMargins(0, 0, 0, 0);
        containerLayout->setSpacing(4);
        containerLayout->addWidget(row.editor);

        row.error = new QLabel(container);
        row.error->setObjectName(QStringLiteral("error_") + field.key);
        row.error->setProperty("role", QStringLiteral("fieldError"));
        row.error->setWordWrap(true);
        row.error->hide();
        containerLayout->addWidget(row.error);

        m_layout->addRow(row.label, container);
        m_rows.append(row);
        connectEditor(m_rows.last());
    }

    // 标签列采用统一宽度：按当前字体/样式测量最长的字段名（含必填星号与“只读”后缀），
    // 避免固定 96px 导致“自动撤单排名阈值”等长标签被裁切；超长标签限制列宽后换行。
    ensurePolished();
    int labelWidth = kMinLabelWidth;
    for (const Row &row : std::as_const(m_rows)) {
        row.label->ensurePolished();
        labelWidth = qMax(labelWidth, row.label->sizeHint().width());
    }
    const bool wrapLabels = labelWidth > kMaxLabelWidth;
    labelWidth = qMin(labelWidth, kMaxLabelWidth);
    for (const Row &row : std::as_const(m_rows)) {
        row.label->setFixedWidth(labelWidth);
        row.label->setWordWrap(wrapLabels);
    }
}

void RecordFormWidget::setSchema(const RecordSchema &schema)
{
    setFields(schema.fields);
}

QWidget *RecordFormWidget::createEditor(const Field &field)
{
    const bool editable = field.isEditable;
    QWidget *editor = nullptr;

    switch (field.type) {
    case FieldType::String: {
        if (field.isMultiline) {
            auto *edit = new QPlainTextEdit;
            edit->setPlaceholderText(field.placeholderText);
            edit->setPlainText(field.defaultValue.isValid() ? field.defaultValue.toString() : QString());
            edit->setTabChangesFocus(true);
            edit->setReadOnly(!editable);
            editor = edit;
        } else {
            auto *edit = new QLineEdit;
            edit->setPlaceholderText(field.placeholderText);
            edit->setText(field.defaultValue.isValid() ? field.defaultValue.toString() : QString());
            if (field.tableStyle == TableStyle::Masked)
                edit->setEchoMode(QLineEdit::Password);
            edit->setClearButtonEnabled(editable);
            edit->setReadOnly(!editable);
            // 与原版 InfoEditor 一致：有正则约束的字段在输入阶段即启用校验器
            if (editable && !field.regexPattern.isEmpty()) {
                const QRegularExpression regex(field.regexPattern);
                if (regex.isValid())
                    edit->setValidator(new QRegularExpressionValidator(regex, edit));
            }
            editor = edit;
        }
        break;
    }
    case FieldType::Int: {
        auto *spin = new QSpinBox;
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spin->setRange(field.hasMinValue() ? field.minValue.toInt() : -999999999,
                       field.hasMaxValue() ? field.maxValue.toInt() : 999999999);
        spin->setValue(field.defaultValue.isValid() ? field.defaultValue.toInt()
                                                    : (field.hasMinValue() ? field.minValue.toInt() : 0));
        spin->setSuffix(field.suffixText);
        spin->setReadOnly(!editable);
        if (!editable && !field.placeholderText.isEmpty() && spin->value() == spin->minimum())
            spin->setSpecialValueText(field.placeholderText);
        editor = spin;
        break;
    }
    case FieldType::Double: {
        auto *spin = new QDoubleSpinBox;
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spin->setDecimals(qBound(0, field.decimalPlaces, 9));
        spin->setRange(field.hasMinValue() ? field.minValue.toDouble() : -1.0e12,
                       field.hasMaxValue() ? field.maxValue.toDouble() : 1.0e12);
        spin->setSingleStep(field.stepValue > 0.0 ? field.stepValue : 0.1);
        spin->setValue(field.defaultValue.isValid() ? field.defaultValue.toDouble() : 0.0);
        spin->setSuffix(field.suffixText);
        spin->setReadOnly(!editable);
        if (!editable && !field.placeholderText.isEmpty()
            && qFuzzyCompare(spin->value() + 1.0, spin->minimum() + 1.0)) {
            spin->setSpecialValueText(field.placeholderText);
        }
        editor = spin;
        break;
    }
    case FieldType::Bool: {
        auto *check = new QCheckBox;
        check->setText(field.placeholderText.isEmpty() ? QStringLiteral("是") : field.placeholderText);
        check->setChecked(field.defaultValue.isValid() && field.defaultValue.toBool());
        check->setEnabled(editable);
        check->setMinimumHeight(32);
        editor = check;
        break;
    }
    case FieldType::Date: {
        auto *edit = new QDateEdit;
        edit->setCalendarPopup(editable);
        edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        edit->setDateRange(kMinDate, kMaxDate);
        edit->setSpecialValueText(field.placeholderText.isEmpty() ? QStringLiteral("未填写")
                                                                  : field.placeholderText);
        QDate date = QDate::fromString(field.defaultValue.toString(), Qt::ISODate);
        edit->setDate(date.isValid() ? date : kMinDate);
        edit->setReadOnly(!editable);
        if (!editable) {
            edit->setCalendarPopup(false);
            edit->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
        editor = edit;
        break;
    }
    case FieldType::DateTime: {
        auto *edit = new QDateTimeEdit;
        edit->setCalendarPopup(editable);
        edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
        edit->setDateTimeRange(QDateTime(kMinDate, kMinTime), QDateTime(kMaxDate, kMaxTime));
        edit->setSpecialValueText(field.placeholderText.isEmpty() ? QStringLiteral("未填写")
                                                                  : field.placeholderText);
        const QDateTime dateTime = QDateTime::fromString(field.defaultValue.toString(), Qt::ISODate);
        edit->setDateTime(dateTime.isValid() ? dateTime : QDateTime(kMinDate, kMinTime));
        edit->setReadOnly(!editable);
        if (!editable) {
            edit->setCalendarPopup(false);
            edit->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
        editor = edit;
        break;
    }
    case FieldType::Enum: {
        // 数字枚举：界面显示 label，item data 为 int value；始终有值，无需占位项
        auto *combo = new ChevronComboBox;
        for (const EnumOption &option : field.enumOptions)
            combo->addItem(option.label, option.value);
        const int defaultIndex = combo->findData(field.enumFallbackValue());
        combo->setCurrentIndex(defaultIndex >= 0 ? defaultIndex : 0);
        combo->setEnabled(editable);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(8);
        editor = combo;
        break;
    }
    case FieldType::OptionStr: {
        // 字符串枚举：首项为占位项（空串表示未选择），其余为候选词
        auto *combo = new ChevronComboBox;
        const QString emptyLabel = field.placeholderText.isEmpty() ? QStringLiteral("请选择")
                                                                   : field.placeholderText;
        combo->addItem(emptyLabel, QString());
        for (const QString &option : field.options)
            combo->addItem(option, option);
        const int defaultIndex = combo->findData(field.optionFallback());
        combo->setCurrentIndex(defaultIndex >= 0 ? defaultIndex : 0);
        combo->setEnabled(editable);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(8);
        editor = combo;
        break;
    }
    }

    editor->setObjectName(QStringLiteral("editor_") + field.key);
    editor->setAccessibleName(field.name);
    editor->setProperty("fieldReadOnly", !editable);
    if (!editable)
        editor->setToolTip(QStringLiteral("该字段为只读，不可修改"));
    return editor;
}

void RecordFormWidget::connectEditor(const Row &row)
{
    const QString key = row.field.key;
    auto notify = [this, key]() {
        if (m_updating)
            return;
        clearErrorByKey(key);
        emit valueChanged(key);
    };

    QWidget *editor = row.editor;
    if (auto *edit = qobject_cast<QLineEdit *>(editor)) {
        connect(edit, &QLineEdit::textChanged, this, [notify](const QString &) { notify(); });
    } else if (auto *edit = qobject_cast<QPlainTextEdit *>(editor)) {
        connect(edit, &QPlainTextEdit::textChanged, this, notify);
    } else if (auto *spin = qobject_cast<QSpinBox *>(editor)) {
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [notify](int) { notify(); });
    } else if (auto *spin = qobject_cast<QDoubleSpinBox *>(editor)) {
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                [notify](double) { notify(); });
    } else if (auto *check = qobject_cast<QCheckBox *>(editor)) {
        connect(check, &QCheckBox::toggled, this, [notify](bool) { notify(); });
    } else if (auto *dateEdit = qobject_cast<QDateEdit *>(editor)) {
        connect(dateEdit, &QDateEdit::dateChanged, this, [notify](const QDate &) { notify(); });
    } else if (auto *dateTimeEdit = qobject_cast<QDateTimeEdit *>(editor)) {
        connect(dateTimeEdit, &QDateTimeEdit::dateTimeChanged, this,
                [notify](const QDateTime &) { notify(); });
    } else if (auto *combo = qobject_cast<QComboBox *>(editor)) {
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [notify](int) { notify(); });
    }
}

QJsonValue RecordFormWidget::editorValue(const Row &row) const
{
    QWidget *editor = row.editor;
    switch (row.field.type) {
    case FieldType::String:
        if (auto *edit = qobject_cast<QLineEdit *>(editor))
            return edit->text();
        if (auto *edit = qobject_cast<QPlainTextEdit *>(editor))
            return edit->toPlainText();
        break;
    case FieldType::Int:
        if (auto *spin = qobject_cast<QSpinBox *>(editor))
            return spin->value();
        break;
    case FieldType::Double:
        if (auto *spin = qobject_cast<QDoubleSpinBox *>(editor))
            return spin->value();
        break;
    case FieldType::Bool:
        if (auto *check = qobject_cast<QCheckBox *>(editor))
            return check->isChecked();
        break;
    case FieldType::Date:
        if (auto *edit = qobject_cast<QDateEdit *>(editor)) {
            if (edit->date() == edit->minimumDate())
                return QString();
            return edit->date().toString(Qt::ISODate);
        }
        break;
    case FieldType::DateTime:
        if (auto *edit = qobject_cast<QDateTimeEdit *>(editor)) {
            if (edit->dateTime() == edit->minimumDateTime())
                return QString();
            return edit->dateTime().toString(Qt::ISODate);
        }
        break;
    case FieldType::Enum:
        if (auto *combo = qobject_cast<QComboBox *>(editor))
            return combo->currentData().toInt();
        break;
    case FieldType::OptionStr:
        if (auto *combo = qobject_cast<QComboBox *>(editor))
            return combo->currentData().toString();
        break;
    }
    return QJsonValue();
}

void RecordFormWidget::setEditorValue(const Row &row, const QJsonValue &value)
{
    const QJsonValue normalized = RecordValidator::normalizeValue(row.field, value);
    QWidget *editor = row.editor;
    switch (row.field.type) {
    case FieldType::String:
        if (auto *edit = qobject_cast<QLineEdit *>(editor))
            edit->setText(normalized.toString());
        else if (auto *edit = qobject_cast<QPlainTextEdit *>(editor))
            edit->setPlainText(normalized.toString());
        break;
    case FieldType::Int:
        if (auto *spin = qobject_cast<QSpinBox *>(editor))
            spin->setValue(normalized.toInt());
        break;
    case FieldType::Double:
        if (auto *spin = qobject_cast<QDoubleSpinBox *>(editor))
            spin->setValue(normalized.toDouble());
        break;
    case FieldType::Bool:
        if (auto *check = qobject_cast<QCheckBox *>(editor))
            check->setChecked(normalized.toBool());
        break;
    case FieldType::Date:
        if (auto *edit = qobject_cast<QDateEdit *>(editor)) {
            const QDate date = QDate::fromString(normalized.toString(), Qt::ISODate);
            edit->setDate(date.isValid() ? date : kMinDate);
        }
        break;
    case FieldType::DateTime:
        if (auto *edit = qobject_cast<QDateTimeEdit *>(editor)) {
            const QDateTime dateTime = QDateTime::fromString(normalized.toString(), Qt::ISODate);
            edit->setDateTime(dateTime.isValid() ? dateTime : QDateTime(kMinDate, kMinTime));
        }
        break;
    case FieldType::Enum:
        if (auto *combo = qobject_cast<QComboBox *>(editor)) {
            const int index = combo->findData(normalized.toInt());
            combo->setCurrentIndex(index >= 0 ? index : 0);
        }
        break;
    case FieldType::OptionStr:
        if (auto *combo = qobject_cast<QComboBox *>(editor)) {
            const int index = combo->findData(normalized.toString());
            combo->setCurrentIndex(index >= 0 ? index : 0);
        }
        break;
    }
}

QJsonObject RecordFormWidget::values() const
{
    QJsonObject result;
    for (const Row &row : m_rows)
        result.insert(row.field.key, editorValue(row));
    return result;
}

bool RecordFormWidget::setValues(const QJsonObject &values)
{
    m_updating = true;
    bool complete = true;
    for (const Row &row : m_rows) {
        if (!values.contains(row.field.key)) {
            complete = false;
            continue;
        }
        setEditorValue(row, values.value(row.field.key));
    }
    m_updating = false;
    clearErrors();
    return complete;
}

void RecordFormWidget::resetToDefaults()
{
    m_updating = true;
    for (const Row &row : m_rows)
        setEditorValue(row, QJsonValue());
    m_updating = false;
    clearErrors();
}

int RecordFormWidget::rowIndex(const QString &key) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).field.key == key)
            return i;
    }
    return -1;
}

QWidget *RecordFormWidget::editor(const QString &key) const
{
    const int index = rowIndex(key);
    return index >= 0 ? m_rows.at(index).editor : nullptr;
}

QLabel *RecordFormWidget::errorLabel(const QString &key) const
{
    const int index = rowIndex(key);
    return index >= 0 ? m_rows.at(index).error : nullptr;
}

QLabel *RecordFormWidget::fieldLabel(const QString &key) const
{
    const int index = rowIndex(key);
    return index >= 0 ? m_rows.at(index).label : nullptr;
}

void RecordFormWidget::repolish(QWidget *widget)
{
    if (!widget)
        return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

void RecordFormWidget::setInvalid(QWidget *editor, bool invalid)
{
    if (!editor)
        return;
    if (editor->property("invalid").toBool() == invalid)
        return;
    editor->setProperty("invalid", invalid);
    repolish(editor);
}

void RecordFormWidget::setRowError(const Row &row, const QString &message)
{
    row.error->setText(message);
    row.error->show();
    setInvalid(row.editor, true);
}

void RecordFormWidget::clearRowError(const Row &row)
{
    if (!row.error->isHidden() || !row.error->text().isEmpty()) {
        row.error->clear();
        row.error->hide();
    }
    setInvalid(row.editor, false);
}

void RecordFormWidget::clearErrorByKey(const QString &key)
{
    const int index = rowIndex(key);
    if (index < 0)
        return;
    const Row &row = m_rows.at(index);
    if (!row.error->isHidden())
        clearRowError(row);
}

void RecordFormWidget::clearErrors()
{
    for (const Row &row : m_rows)
        clearRowError(row);
    m_firstInvalidKey.clear();
}

bool RecordFormWidget::validate()
{
    clearErrors();
    QStringList messages;
    int firstInvalidIndex = -1;

    for (int i = 0; i < m_rows.size(); ++i) {
        const Row &row = m_rows.at(i);
        QString message;
        if (!RecordValidator::validateField(row.field, editorValue(row), &message)) {
            setRowError(row, message);
            messages.append(message);
            if (firstInvalidIndex < 0) {
                firstInvalidIndex = i;
                m_firstInvalidKey = row.field.key;
            }
        }
    }

    if (!messages.isEmpty()) {
        if (firstInvalidIndex >= 0 && m_rows.at(firstInvalidIndex).editor)
            m_rows.at(firstInvalidIndex).editor->setFocus(Qt::OtherFocusReason);
        emit validationFailed(messages);
        return false;
    }
    return true;
}
