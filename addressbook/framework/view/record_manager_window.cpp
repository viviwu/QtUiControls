/**
* @file
* @brief RecordManagerWindow 实现
* @author wuxw
*/

#include "view/record_manager_window.h"

#include "model/record_table_model.h"
#include "storage/record_repository.h"
#include "view/record_edit_dialog.h"
#include "view/record_table_delegate.h"
#include "viewmodel/record_view_model.h"

#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QStackedWidget>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QIcon makeSearchIcon()
{
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);
    pixmap.setDevicePixelRatio(2.0);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor(QStringLiteral("#98A2B3")), 1.6);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QPointF(7.0, 7.0), 4.2, 4.2);
    painter.drawLine(QPointF(10.2, 10.2), QPointF(13.4, 13.4));
    return QIcon(pixmap);
}

int defaultColumnWidth(const RecordSchema &schema, const Field &field)
{
    if (field.tableWidth > 0)
        return field.tableWidth;
    if (field.autoFill == AutoFill::PrimaryKey)
        return 56;
    if (!schema.displayField.isEmpty() && field.key == schema.displayField)
        return 88;
    switch (field.type) {
    case FieldType::String:
        return 118;
    case FieldType::Int:
        return 84;
    case FieldType::Double:
        return 108;
    case FieldType::Bool:
        return 78;
    case FieldType::Date:
        return 104;
    case FieldType::DateTime:
        return 140;
    case FieldType::Enum:
        return 88;
    case FieldType::OptionStr:
        return 118;
    }
    return 100;
}

} // namespace

RecordManagerWindow::RecordManagerWindow(RecordViewModel *viewModel, QWidget *parent)
    : QMainWindow(parent)
    , m_viewModel(viewModel)
    , m_schema(viewModel ? viewModel->schema() : RecordSchema())
{
    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(m_schema.windowTitle.isEmpty() ? m_schema.titleOrName() : m_schema.windowTitle);
    resize(1380, 860);
    setMinimumSize(1100, 700);

    buildUi();

    connect(m_viewModel, &RecordViewModel::modelReloaded, this, &RecordManagerWindow::onModelReloaded);
    connect(m_viewModel, &RecordViewModel::currentChanged, this, &RecordManagerWindow::onCurrentChanged);
    connect(m_viewModel, &RecordViewModel::keywordChanged, this, &RecordManagerWindow::onKeywordChanged);
    connect(m_viewModel, &RecordViewModel::operationSucceeded, this, &RecordManagerWindow::onOperationSucceeded);
    connect(m_viewModel, &RecordViewModel::operationFailed, this, &RecordManagerWindow::onOperationFailed);

    m_viewModel->reload();
    ensureSelectionIfNeeded();
    updateActionState();
}

void RecordManagerWindow::buildUi()
{
    const QString label = m_schema.labelOrDefault();

    m_central = new QWidget(this);
    m_central->setObjectName(QStringLiteral("centralWidget"));
    setCentralWidget(m_central);

    auto *rootLayout = new QVBoxLayout(m_central);
    rootLayout->setContentsMargins(20, 20, 20, 20);
    rootLayout->setSpacing(16);

    // ------------------------------------------------------------------ 顶部栏
    auto *topBar = new QFrame(m_central);
    topBar->setObjectName(QStringLiteral("topBar"));
    topBar->setAttribute(Qt::WA_StyledBackground, true);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(18, 14, 18, 14);
    topLayout->setSpacing(12);

    m_appIcon = new QLabel(m_schema.titleOrName().left(1), topBar);
    m_appIcon->setObjectName(QStringLiteral("appIcon"));
    m_appIcon->setFixedSize(42, 42);
    m_appIcon->setAlignment(Qt::AlignCenter);
    topLayout->addWidget(m_appIcon);

    auto *titleColumn = new QVBoxLayout;
    titleColumn->setContentsMargins(0, 0, 0, 0);
    titleColumn->setSpacing(1);
    m_appTitle = new QLabel(m_schema.titleOrName(), topBar);
    m_appTitle->setObjectName(QStringLiteral("appTitle"));
    m_appSubtitle = new QLabel(m_schema.subtitle, topBar);
    m_appSubtitle->setObjectName(QStringLiteral("appSubtitle"));
    titleColumn->addWidget(m_appTitle);
    titleColumn->addWidget(m_appSubtitle);
    topLayout->addLayout(titleColumn);
    topLayout->addStretch(1);

    m_searchEdit = new QLineEdit(topBar);
    m_searchEdit->setObjectName(QStringLiteral("searchEdit"));
    m_searchEdit->setPlaceholderText(m_schema.searchPlaceholder.isEmpty()
                                         ? QStringLiteral("搜索%1…").arg(label)
                                         : m_schema.searchPlaceholder);
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(makeSearchIcon(), QLineEdit::LeadingPosition);
    m_searchEdit->setFixedSize(320, 38);
    topLayout->addWidget(m_searchEdit);

    m_newButton = new QPushButton(QStringLiteral("＋ 新建%1").arg(label), topBar);
    m_newButton->setObjectName(QStringLiteral("newButton"));
    m_newButton->setFixedHeight(38);
    m_newButton->setMinimumWidth(126);
    m_newButton->setCursor(Qt::PointingHandCursor);
    topLayout->addWidget(m_newButton);
    rootLayout->addWidget(topBar);

    // ------------------------------------------------------------------ 表格卡片（占满主区域）
    m_tableCard = new QFrame(m_central);
    m_tableCard->setObjectName(QStringLiteral("tableCard"));
    m_tableCard->setAttribute(Qt::WA_StyledBackground, true);
    auto *tableCardLayout = new QVBoxLayout(m_tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 10);
    tableCardLayout->setSpacing(8);

    auto *tableHeaderLayout = new QHBoxLayout;
    tableHeaderLayout->setContentsMargins(8, 2, 8, 2);
    tableHeaderLayout->setSpacing(10);
    m_cardTitle = new QLabel(QStringLiteral("%1列表").arg(label), m_tableCard);
    m_cardTitle->setObjectName(QStringLiteral("cardTitle"));
    m_tableHint = new QLabel(QStringLiteral("双击任意行编辑详情"), m_tableCard);
    m_tableHint->setObjectName(QStringLiteral("tableHint"));
    m_statusLabel = new QLabel(QStringLiteral("共 0 条%1").arg(label), m_tableCard);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));

    m_deleteButton = new QPushButton(QStringLiteral("删除"), m_tableCard);
    m_deleteButton->setObjectName(QStringLiteral("deleteButton"));
    m_deleteButton->setFixedHeight(30);
    m_deleteButton->setMinimumWidth(58);
    m_deleteButton->setCursor(Qt::PointingHandCursor);

    tableHeaderLayout->addWidget(m_cardTitle);
    tableHeaderLayout->addWidget(m_tableHint);
    tableHeaderLayout->addStretch(1);
    tableHeaderLayout->addWidget(m_statusLabel);
    tableHeaderLayout->addWidget(m_deleteButton);
    tableCardLayout->addLayout(tableHeaderLayout);

    m_tableStack = new QStackedWidget(m_tableCard);
    m_tableStack->setObjectName(QStringLiteral("tableStack"));

    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_viewModel->tableModel());
    m_proxy->setSortRole(RecordTableModel::SortRole);
    m_proxy->setDynamicSortFilter(true);
    m_proxy->setSortCaseSensitivity(Qt::CaseInsensitive);

    m_table = new QTableView(m_tableStack);
    m_table->setObjectName(QStringLiteral("recordTable"));
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setSortingEnabled(true);
    m_table->setWordWrap(false);
    m_table->setTextElideMode(Qt::ElideRight);
    m_table->setCornerButtonEnabled(false);
    m_table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(42);
    m_table->verticalHeader()->setMinimumSectionSize(36);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_table->horizontalHeader()->setSortIndicatorShown(true);
    m_table->installEventFilter(this);

    m_delegate = new RecordTableDelegate(this);
    m_delegate->setSchema(m_schema);
    m_table->setItemDelegate(m_delegate);
    m_table->sortByColumn(0, Qt::AscendingOrder);

    const QList<Field> columns = m_viewModel->tableModel()->columns();
    for (int i = 0; i < columns.size(); ++i)
        m_table->setColumnWidth(i, defaultColumnWidth(m_schema, columns.at(i)));

    m_tableStack->addWidget(m_table);

    m_emptyPage = new QWidget(m_tableStack);
    m_emptyPage->setObjectName(QStringLiteral("emptyState"));
    auto *emptyLayout = new QVBoxLayout(m_emptyPage);
    emptyLayout->setContentsMargins(24, 24, 24, 24);
    emptyLayout->setSpacing(8);
    emptyLayout->addStretch(1);
    m_emptyTitle = new QLabel(QStringLiteral("未找到%1").arg(label), m_emptyPage);
    m_emptyTitle->setObjectName(QStringLiteral("emptyTitle"));
    m_emptyTitle->setAlignment(Qt::AlignCenter);
    m_emptyHint = new QLabel(QStringLiteral("试试调整搜索关键词，或点击右上角「新建%1」录入新数据。").arg(label),
                             m_emptyPage);
    m_emptyHint->setObjectName(QStringLiteral("emptyHint"));
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setWordWrap(true);
    emptyLayout->addWidget(m_emptyTitle);
    emptyLayout->addWidget(m_emptyHint);
    emptyLayout->addStretch(1);
    m_tableStack->addWidget(m_emptyPage);
    m_tableStack->setCurrentIndex(0);

    tableCardLayout->addWidget(m_tableStack, 1);
    rootLayout->addWidget(m_tableCard, 1);

    // 轻提示 Toast
    m_toast = new QLabel(m_central);
    m_toast->setObjectName(QStringLiteral("toast"));
    m_toast->hide();
    m_toast->raise();
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    m_toastTimer->setInterval(2400);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(180);
    connect(m_searchTimer, &QTimer::timeout, this, &RecordManagerWindow::applySearch);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &RecordManagerWindow::onSearchTextChanged);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &RecordManagerWindow::applySearch);
    connect(m_newButton, &QPushButton::clicked, this, &RecordManagerWindow::onNewClicked);
    connect(m_deleteButton, &QPushButton::clicked, this, &RecordManagerWindow::onDeleteClicked);
    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
        const qint64 id = index.data(RecordTableModel::RecordIdRole).toLongLong();
        if (id > 0)
            openEditDialog(id);
    });
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &RecordManagerWindow::onTableSelectionChanged);

    auto *newShortcut = new QShortcut(QKeySequence::New, this);
    connect(newShortcut, &QShortcut::activated, this, &RecordManagerWindow::onNewClicked);
    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    connect(findShortcut, &QShortcut::activated, this, [this]() {
        m_searchEdit->setFocus(Qt::ShortcutFocusReason);
        m_searchEdit->selectAll();
    });

    updateActionState();
}

int RecordManagerWindow::rowForId(qint64 id) const
{
    if (id <= 0 || !m_viewModel)
        return -1;
    return m_viewModel->tableModel()->rowById(id);
}

void RecordManagerWindow::repolish(QWidget *widget)
{
    if (!widget)
        return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

void RecordManagerWindow::updateActionState()
{
    const bool hasSelection = m_viewModel && m_viewModel->currentId() > 0;
    m_deleteButton->setEnabled(hasSelection);
}

void RecordManagerWindow::syncTableSelection()
{
    QItemSelectionModel *selection = m_table->selectionModel();
    if (!selection)
        return;

    m_syncingSelection = true;
    selection->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
    selection->clearSelection();
    const int row = rowForId(m_viewModel->currentId());
    if (row >= 0) {
        const QModelIndex proxyIndex = m_proxy->mapFromSource(m_viewModel->tableModel()->index(row, 0));
        if (proxyIndex.isValid()) {
            selection->setCurrentIndex(proxyIndex,
                                       QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            m_table->scrollTo(proxyIndex, QAbstractItemView::EnsureVisible);
        }
    }
    m_syncingSelection = false;
}

void RecordManagerWindow::onModelReloaded()
{
    const QString label = m_schema.labelOrDefault();
    const int visible = m_viewModel->visibleCount();
    const int total = m_viewModel->totalCount();
    if (m_viewModel->keyword().isEmpty()) {
        m_statusLabel->setText(QStringLiteral("共 %1 条%2").arg(total).arg(label));
    } else {
        m_statusLabel->setText(QStringLiteral("找到 %1 条（共 %2 条）").arg(visible).arg(total));
    }
    m_tableStack->setCurrentIndex(visible == 0 ? 1 : 0);
    ensureSelectionIfNeeded();
    syncTableSelection();
    updateActionState();
}

void RecordManagerWindow::onCurrentChanged(qint64 id)
{
    Q_UNUSED(id);
    syncTableSelection();
    updateActionState();
}

void RecordManagerWindow::onKeywordChanged(const QString &keyword)
{
    m_searchTimer->stop();
    QSignalBlocker blocker(m_searchEdit);
    m_searchEdit->setText(keyword);
    if (!keyword.isEmpty())
        m_searchEdit->setCursorPosition(keyword.size());
}

void RecordManagerWindow::onTableSelectionChanged()
{
    if (m_syncingSelection)
        return;

    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        updateActionState();
        return;
    }
    const qint64 id = rows.first().data(RecordTableModel::RecordIdRole).toLongLong();
    if (id != m_viewModel->currentId())
        m_viewModel->setCurrentRecord(id);
    updateActionState();
}

void RecordManagerWindow::onSearchTextChanged(const QString &text)
{
    Q_UNUSED(text);
    m_searchTimer->start();
}

void RecordManagerWindow::ensureSelectionIfNeeded()
{
    if (m_viewModel->currentId() == 0 && m_viewModel->visibleCount() > 0) {
        const qint64 id = m_viewModel->recordIdAtRow(0);
        if (id > 0)
            m_viewModel->setCurrentRecord(id);
    }
}

void RecordManagerWindow::applySearch()
{
    m_searchTimer->stop();
    const QString keyword = m_searchEdit->text().trimmed();
    if (keyword == m_viewModel->keyword())
        return;
    m_viewModel->setKeyword(keyword);
    ensureSelectionIfNeeded();
}

void RecordManagerWindow::onNewClicked()
{
    openCreateDialog();
}

void RecordManagerWindow::openCreateDialog()
{
    RecordEditDialog dialog(m_schema, RecordEditDialog::Mode::Create, this);
    dialog.setConfirmationsEnabled(m_confirmationsEnabled);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_viewModel->createRecord(dialog.values());
}

void RecordManagerWindow::openEditDialog(qint64 id)
{
    const std::optional<QJsonObject> record = m_viewModel->recordById(id);
    if (!record) {
        showToast(QStringLiteral("该%1不存在或已被删除").arg(m_schema.labelOrDefault()), true);
        return;
    }

    RecordEditDialog dialog(m_schema, RecordEditDialog::Mode::Edit, this);
    dialog.setConfirmationsEnabled(m_confirmationsEnabled);
    dialog.setRecord(*record);

    connect(&dialog, &RecordEditDialog::deleteRequested, this, [&]() {
        const std::optional<QJsonObject> latest = m_viewModel->recordById(id);
        if (!latest)
            return;
        if (!confirmDelete(*latest))
            return;
        if (m_viewModel->deleteRecord(id))
            dialog.done(QDialog::Rejected);
    });

    if (dialog.exec() != QDialog::Accepted)
        return;
    m_viewModel->updateRecord(id, dialog.values());
}

void RecordManagerWindow::onDeleteClicked()
{
    const qint64 id = m_viewModel->currentId();
    const std::optional<QJsonObject> record = m_viewModel->currentRecord();
    if (id <= 0 || !record)
        return;
    if (!confirmDelete(*record))
        return;
    m_viewModel->deleteRecord(id);
}

void RecordManagerWindow::onOperationSucceeded(const QString &message)
{
    showToast(message, false);
}

void RecordManagerWindow::onOperationFailed(const QString &message)
{
    showToast(message, true);
}

void RecordManagerWindow::showToast(const QString &message, bool error)
{
    m_lastToastMessage = message;
    m_toast->setText(message);
    m_toast->setProperty("kind", error ? QStringLiteral("error") : QStringLiteral("success"));
    repolish(m_toast);
    m_toast->adjustSize();
    positionToast();
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start();
}

void RecordManagerWindow::positionToast()
{
    if (!m_toast || !m_central)
        return;
    const int x = (m_central->width() - m_toast->width()) / 2;
    const int y = m_central->height() - m_toast->height() - 26;
    m_toast->move(qMax(12, x), qMax(12, y));
}

bool RecordManagerWindow::confirmDelete(const QJsonObject &record)
{
    if (!m_confirmationsEnabled)
        return true;

    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("删除%1").arg(m_schema.labelOrDefault()));
    box.setIcon(QMessageBox::Warning);
    box.setText(QStringLiteral("确定要删除「%1」吗？").arg(m_schema.displayValue(record)));
    box.setInformativeText(QStringLiteral("删除后无法恢复。"));
    QPushButton *cancelButton = box.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    QPushButton *deleteButton = box.addButton(QStringLiteral("删除"), QMessageBox::DestructiveRole);
    box.setDefaultButton(cancelButton);
    box.exec();
    return box.clickedButton() == deleteButton;
}

void RecordManagerWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    positionToast();
}

bool RecordManagerWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_table && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            if (m_viewModel->currentId() > 0) {
                openEditDialog(m_viewModel->currentId());
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}
