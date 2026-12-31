/**
* @file
* @brief RelationPickerDialog 实现
* @author wuxw
*/

#include "view/relation_picker.h"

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

RelationPickerDialog::RelationPickerDialog(const RecordSchema &schema, const QString &title,
                                           const QString &subtitle, QWidget *parent)
    : QDialog(parent)
    , m_schema(schema)
{
    setObjectName(QStringLiteral("relationPicker"));
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);
    setWindowModality(Qt::ApplicationModal);
    setFixedWidth(680);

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
    m_table->setFixedHeight(260);
    cardLayout->addWidget(m_table);

    m_emptyLabel = new QLabel(QStringLiteral("暂无可选%1").arg(schema.labelOrDefault()), card);
    m_emptyLabel->setObjectName(QStringLiteral("formSubtitle"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->hide();
    cardLayout->addWidget(m_emptyLabel);

    auto *footerLayout = new QHBoxLayout;
    footerLayout->setContentsMargins(0, 4, 0, 0);
    footerLayout->setSpacing(8);
    footerLayout->addStretch(1);

    m_closeButton = new QPushButton(QStringLiteral("取消"), card);
    m_closeButton->setObjectName(QStringLiteral("cancelButton"));
    m_closeButton->setMinimumWidth(78);
    m_closeButton->setCursor(Qt::PointingHandCursor);
    footerLayout->addWidget(m_closeButton);

    m_primaryButton = new QPushButton(QStringLiteral("确认"), card);
    m_primaryButton->setObjectName(QStringLiteral("saveButton"));
    m_primaryButton->setMinimumWidth(88);
    m_primaryButton->setCursor(Qt::PointingHandCursor);
    footerLayout->addWidget(m_primaryButton);
    cardLayout->addLayout(footerLayout);

    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_primaryButton, &QPushButton::clicked, this, &RelationPickerDialog::onPrimaryClicked);
    connect(m_table, &QTableWidget::cellDoubleClicked, this,
            &RelationPickerDialog::onRowDoubleClicked);

    updateActionState();
}

void RelationPickerDialog::setColumns(const QStringList &fieldKeys)
{
    m_columns = fieldKeys;
}

void RelationPickerDialog::setRecords(const QList<QJsonObject> &records, const QString &idField,
                                      const QList<qint64> &checkedIds, const QList<qint64> &lockedIds)
{
    m_rowIds.clear();
    m_lockedIds.clear();
    for (const qint64 id : lockedIds)
        m_lockedIds.insert(id);
    const QSet<qint64> checkedSet(checkedIds.cbegin(), checkedIds.cend());

    // 展示列：优先使用显式配置的字段，否则取模块表格列
    QList<Field> columns;
    if (!m_columns.isEmpty()) {
        for (const QString &key : m_columns) {
            if (const Field *field = m_schema.field(key))
                columns.append(*field);
        }
    }
    if (columns.isEmpty())
        columns = m_schema.tableFields();

    m_table->clearContents();
    m_table->setColumnCount(columns.size() + 1);
    QStringList headers{QStringLiteral("选择")};
    for (const Field &field : columns)
        headers.append(field.name);
    m_table->setHorizontalHeaderLabels(headers);
    m_table->setRowCount(records.size());

    for (int row = 0; row < records.size(); ++row) {
        const QJsonObject &record = records.at(row);
        const qint64 id = record.value(idField.isEmpty() ? QStringLiteral("id") : idField)
                              .toVariant().toLongLong();
        m_rowIds.append(id);
        auto *checkItem = new QTableWidgetItem;
        Qt::ItemFlags flags = Qt::ItemIsSelectable | Qt::ItemIsEnabled;
        if (!m_lockedIds.contains(id))
            flags |= Qt::ItemIsUserCheckable;
        checkItem->setFlags(flags);
        checkItem->setCheckState(checkedSet.contains(id) ? Qt::Checked : Qt::Unchecked);
        m_table->setItem(row, 0, checkItem);
        for (int column = 0; column < columns.size(); ++column) {
            auto *item = new QTableWidgetItem(cellText(columns.at(column),
                                                       record.value(columns.at(column).key)));
            item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            m_table->setItem(row, column + 1, item);
        }
    }
    m_table->setColumnWidth(0, 56);
    for (int column = 0; column < columns.size(); ++column) {
        m_table->setColumnWidth(column + 1, columns.at(column).tableWidth > 0
                                                 ? columns.at(column).tableWidth : 120);
    }

    const bool empty = records.isEmpty();
    m_table->setVisible(!empty);
    m_emptyLabel->setVisible(empty);
    updateActionState();
}

QList<qint64> RelationPickerDialog::checkedIds() const
{
    QList<qint64> ids;
    for (int row = 0; row < m_rowIds.size(); ++row) {
        const QTableWidgetItem *item = m_table->item(row, 0);
        if (item && item->checkState() == Qt::Checked)
            ids.append(m_rowIds.at(row));
    }
    return ids;
}

void RelationPickerDialog::setPrimaryButtonText(const QString &text)
{
    if (m_primaryButton)
        m_primaryButton->setText(text);
}

void RelationPickerDialog::setSubtitle(const QString &text)
{
    if (m_subtitle)
        m_subtitle->setText(text);
}

void RelationPickerDialog::onPrimaryClicked()
{
    accept();
}

void RelationPickerDialog::onRowDoubleClicked(int row, int column)
{
    if (column != 0 || row < 0)
        return;
    QTableWidgetItem *item = m_table->item(row, 0);
    if (!item || !(item->flags() & Qt::ItemIsUserCheckable))
        return;
    item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
}

void RelationPickerDialog::updateActionState()
{
    if (m_primaryButton)
        m_primaryButton->setEnabled(!m_rowIds.isEmpty());
}
