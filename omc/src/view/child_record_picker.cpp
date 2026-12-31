/**
* @file
* @brief ChildRecordPickerDialog 实现
* @author wuxw
*/

#include "view/child_record_picker.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

QString cellText(const Field &field, const QJsonValue &value)
{
    if (value.isUndefined() || value.isNull())
        return QString();
    switch (field.type) {
    case FieldType::Enum:
        return field.enumLabel(value.toVariant().toInt());
    case FieldType::Bool:
        return value.toVariant().toBool() ? field.trueText : field.falseText;
    case FieldType::Double:
        return QString::number(value.toVariant().toDouble(), 'f', field.decimalPlaces);
    default:
        return value.toVariant().toString();
    }
}

} // namespace

ChildRecordPickerDialog::ChildRecordPickerDialog(const RecordSchema &schema, const QString &title,
                                                 const QString &subtitle, QWidget *parent)
    : QDialog(parent)
    , m_schema(schema)
{
    setObjectName(QStringLiteral("childRecordPicker"));
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);
    setWindowModality(Qt::ApplicationModal);
    setFixedWidth(620);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("dialogCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    rootLayout->addWidget(card);

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 20, 24, 18);
    cardLayout->setSpacing(12);

    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName(QStringLiteral("formTitle"));
    cardLayout->addWidget(titleLabel);

    m_subtitle = new QLabel(subtitle, card);
    m_subtitle->setObjectName(QStringLiteral("formSubtitle"));
    m_subtitle->setWordWrap(true);
    cardLayout->addWidget(m_subtitle);

    m_table = new QTableWidget(card);
    m_table->setObjectName(QStringLiteral("recordTable"));
    m_table->setColumnCount(schema.tableFields().size());
    QStringList headers;
    for (const Field &field : schema.tableFields())
        headers.append(field.name);
    m_table->setHorizontalHeaderLabels(headers);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(38);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->setTextElideMode(Qt::ElideRight);
    m_table->setCornerButtonEnabled(false);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_table->setFixedHeight(240);
    cardLayout->addWidget(m_table);

    m_emptyLabel = new QLabel(QStringLiteral("暂无%1").arg(schema.labelOrDefault()), card);
    m_emptyLabel->setObjectName(QStringLiteral("formSubtitle"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->hide();
    cardLayout->addWidget(m_emptyLabel);

    auto *footerLayout = new QHBoxLayout;
    footerLayout->setContentsMargins(0, 4, 0, 0);
    footerLayout->setSpacing(8);
    footerLayout->addStretch(1);

    m_closeButton = new QPushButton(QStringLiteral("关闭"), card);
    m_closeButton->setObjectName(QStringLiteral("cancelButton"));
    m_closeButton->setMinimumWidth(78);
    m_closeButton->setCursor(Qt::PointingHandCursor);
    footerLayout->addWidget(m_closeButton);

    m_primaryButton = new QPushButton(QStringLiteral("修改"), card);
    m_primaryButton->setObjectName(QStringLiteral("saveButton"));
    m_primaryButton->setMinimumWidth(88);
    m_primaryButton->setCursor(Qt::PointingHandCursor);
    footerLayout->addWidget(m_primaryButton);
    cardLayout->addLayout(footerLayout);

    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_primaryButton, &QPushButton::clicked, this, &ChildRecordPickerDialog::onPrimaryClicked);
    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &ChildRecordPickerDialog::onSelectionChanged);
    connect(m_table, &QTableWidget::cellDoubleClicked, this,
            &ChildRecordPickerDialog::onRowDoubleClicked);

    updateActionState();
}

void ChildRecordPickerDialog::setRecords(const QList<QJsonObject> &records)
{
    m_rowIds.clear();
    m_table->clearContents();
    m_table->setRowCount(records.size());

    const QList<Field> columns = m_schema.tableFields();
    for (int row = 0; row < records.size(); ++row) {
        const QJsonObject &record = records.at(row);
        m_rowIds.append(record.value(QStringLiteral("id")).toVariant().toLongLong());
        for (int column = 0; column < columns.size(); ++column) {
            auto *item = new QTableWidgetItem(cellText(columns.at(column),
                                                       record.value(columns.at(column).key)));
            item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            m_table->setItem(row, column, item);
        }
    }
    for (int column = 0; column < columns.size(); ++column)
        m_table->setColumnWidth(column, columns.at(column).tableWidth > 0
                                            ? columns.at(column).tableWidth : 120);

    const bool empty = records.isEmpty();
    m_table->setVisible(!empty);
    m_emptyLabel->setVisible(empty);
    if (!empty)
        m_table->selectRow(0);
    updateActionState();
}

void ChildRecordPickerDialog::setPrimaryButtonText(const QString &text)
{
    m_primaryButton->setText(text);
}

void ChildRecordPickerDialog::setPrimaryButtonVisible(bool visible)
{
    m_primaryButton->setVisible(visible);
    updateActionState();
}

void ChildRecordPickerDialog::setSubtitle(const QString &text)
{
    m_subtitle->setText(text);
}

qint64 ChildRecordPickerDialog::selectedRecordId() const
{
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_rowIds.size())
        return 0;
    return m_rowIds.at(row);
}

void ChildRecordPickerDialog::onSelectionChanged()
{
    updateActionState();
}

void ChildRecordPickerDialog::onPrimaryClicked()
{
    const qint64 id = selectedRecordId();
    if (id > 0)
        emit primaryRequested(id);
}

void ChildRecordPickerDialog::onRowDoubleClicked(int row, int column)
{
    Q_UNUSED(column);
    if (row < 0 || row >= m_rowIds.size() || !m_primaryButton->isVisible())
        return;
    m_table->selectRow(row);
    onPrimaryClicked();
}

void ChildRecordPickerDialog::updateActionState()
{
    if (m_primaryButton)
        m_primaryButton->setEnabled(selectedRecordId() > 0);
}
