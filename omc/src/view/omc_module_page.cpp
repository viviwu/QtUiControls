/**
* @file
* @brief OmcModulePage 实现
* @author wuxw
*/

#include "view/omc_module_page.h"

#include "app/omc_store.h"
#include "model/record_table_model.h"
#include "net/omc_remote_repository.h"
#include "qu_input_dialog.h"
#include "qu_notice_dialog.h"
#include "view/record_edit_dialog.h"
#include "view/record_table_delegate.h"
#include "view/role_permission_dialog.h"
#include "viewmodel/record_view_model.h"

#include <QClipboard>
#include <QComboBox>
#include <QDateEdit>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>

namespace {

/// 分页条可选的每页条数
const QList<int> kPageSizes = {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000};
constexpr int kDefaultPageSize = 100;
/// 日期范围查询默认起始日期（与旧客户端一致：覆盖全部历史数据）
const QDate kDefaultBeginDate(2023, 1, 1);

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
        return 64;
    if (!schema.displayField.isEmpty() && field.key == schema.displayField)
        return 110;
    switch (field.type) {
    case FieldType::String:
        return 120;
    case FieldType::Int:
        return 88;
    case FieldType::Double:
        return 104;
    case FieldType::Bool:
        return 80;
    case FieldType::Date:
        return 112;
    case FieldType::DateTime:
        return 180;
    case FieldType::Enum:
        return 92;
    case FieldType::OptionStr:
        return 120;
    }
    return 100;
}

QString csvEscape(const QString &text)
{
    QString value = text;
    value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (value.contains(QLatin1Char(',')) || value.contains(QLatin1Char('"'))
        || value.contains(QLatin1Char('\n')) || value.contains(QLatin1Char('\r'))) {
        return QStringLiteral("\"%1\"").arg(value);
    }
    return value;
}

} // namespace

OmcModulePage::OmcModulePage(const OmcModuleDef *def, const OmcConfig *config, OmcStore *store,
                             QWidget *parent)
    : QWidget(parent)
    , m_def(def)
    , m_config(config)
    , m_store(store)
{
    setObjectName(QStringLiteral("modulePage"));
    setAttribute(Qt::WA_StyledBackground, false);

    m_viewModel = store ? store->viewModel(def->key) : nullptr;
    buildUi();

    if (m_viewModel) {
        connect(m_viewModel, &RecordViewModel::modelReloaded, this, &OmcModulePage::onModelReloaded);
        connect(m_viewModel, &RecordViewModel::currentChanged, this, &OmcModulePage::onCurrentChanged);
        connect(m_viewModel, &RecordViewModel::operationSucceeded, this, &OmcModulePage::onOperationSucceeded);
        connect(m_viewModel, &RecordViewModel::operationFailed, this, &OmcModulePage::onOperationFailed);

        // 初始查询：默认每页 100 条；带日期范围的模块默认查询 2023-01-01 至今
        RecordQuery initial;
        initial.limit = kDefaultPageSize;
        initial.offset = 0;
        initial.dateField = m_def->api.dateField;
        if (m_def->api.dateRange && m_beginDateEdit && m_endDateEdit) {
            initial.beginDate = m_beginDateEdit->date().toString(QStringLiteral("yyyyMMdd"));
            initial.endDate = m_endDateEdit->date().toString(QStringLiteral("yyyyMMdd"));
        }
        m_viewModel->setQuery(initial);
        ensureSelectionIfNeeded();
        onModelReloaded();
    } else {
        showToast(store ? store->lastError() : QStringLiteral("模块数据加载失败"), true);
    }
}

void OmcModulePage::buildUi()
{
    const RecordSchema &schema = m_def->schema;
    const QString label = schema.labelOrDefault();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 20);
    root->setSpacing(14);

    // ------------------------------------------------------------------ 页面标题
    auto *headerRow = new QHBoxLayout;
    headerRow->setContentsMargins(2, 0, 2, 0);
    headerRow->setSpacing(12);
    auto *titleColumn = new QVBoxLayout;
    titleColumn->setContentsMargins(0, 0, 0, 0);
    titleColumn->setSpacing(2);
    m_titleLabel = new QLabel(schema.titleOrName(), this);
    m_titleLabel->setObjectName(QStringLiteral("pageTitle"));
    m_subtitleLabel = new QLabel(schema.subtitle, this);
    m_subtitleLabel->setObjectName(QStringLiteral("pageSubtitle"));
    m_subtitleLabel->setVisible(!schema.subtitle.isEmpty());
    titleColumn->addWidget(m_titleLabel);
    titleColumn->addWidget(m_subtitleLabel);
    headerRow->addLayout(titleColumn);
    headerRow->addStretch(1);
    m_countChip = new QLabel(QStringLiteral("共 0 条%1").arg(label), this);
    m_countChip->setObjectName(QStringLiteral("pageCount"));
    headerRow->addWidget(m_countChip, 0, Qt::AlignVCenter);
    root->addLayout(headerRow);

    // ------------------------------------------------------------------ 查询条件区
    buildFilterCard(root);

    // ------------------------------------------------------------------ 表格卡片
    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("tableCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(12, 12, 12, 10);
    cardLayout->setSpacing(8);

    auto *cardHeader = new QHBoxLayout;
    cardHeader->setContentsMargins(8, 2, 8, 2);
    cardHeader->setSpacing(10);
    m_cardTitle = new QLabel(QStringLiteral("%1列表").arg(label), card);
    m_cardTitle->setObjectName(QStringLiteral("cardTitle"));
    const QString hint = m_def->canEdit
        ? QStringLiteral("双击任意行编辑详情")
        : (m_def->canDelete ? QStringLiteral("双击任意行查看 / 删除") : QStringLiteral("只读数据，不支持编辑"));
    m_tableHint = new QLabel(hint, card);
    m_tableHint->setObjectName(QStringLiteral("tableHint"));
    cardHeader->addWidget(m_cardTitle);
    cardHeader->addWidget(m_tableHint);
    cardHeader->addStretch(1);

    if (m_def->canDelete) {
        m_deleteButton = new QPushButton(QStringLiteral("删除"), card);
        m_deleteButton->setObjectName(QStringLiteral("deleteButton"));
        m_deleteButton->setFixedHeight(30);
        m_deleteButton->setMinimumWidth(58);
        m_deleteButton->setCursor(Qt::PointingHandCursor);
        connect(m_deleteButton, &QPushButton::clicked, this, &OmcModulePage::onDeleteClicked);
        cardHeader->addWidget(m_deleteButton);
    }

    for (const QString &actionId : m_def->actions) {
        if (actionId == QLatin1String("export"))
            continue;
        auto *button = new QPushButton(actionLabel(actionId), card);
        button->setObjectName(QStringLiteral("actionButton"));
        button->setFixedHeight(34);
        button->setCursor(Qt::PointingHandCursor);
        button->setEnabled(false);
        connect(button, &QPushButton::clicked, this, [this, actionId]() { runAction(actionId); });
        m_actionButtons.insert(actionId, button);
        cardHeader->addWidget(button);
    }

    m_exportButton = new QPushButton(QStringLiteral("导出"), card);
    m_exportButton->setObjectName(QStringLiteral("ghostButton"));
    m_exportButton->setFixedHeight(34);
    m_exportButton->setCursor(Qt::PointingHandCursor);
    m_exportButton->setToolTip(QStringLiteral("将当前页记录导出为 CSV 文件"));
    connect(m_exportButton, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("导出%1").arg(m_def->schema.labelOrDefault()),
            m_def->schema.title + QStringLiteral(".csv"), QStringLiteral("CSV 文件 (*.csv)"));
        if (path.isEmpty())
            return;
        if (exportCsv(path))
            showToast(QStringLiteral("已导出到 %1").arg(path));
        else
            showToast(QStringLiteral("导出失败，请检查目标路径是否可写"), true);
    });
    cardHeader->addWidget(m_exportButton);

    if (m_def->canCreate) {
        m_newButton = new QPushButton(QStringLiteral("＋ 新建%1").arg(label), card);
        m_newButton->setObjectName(QStringLiteral("newButton"));
        m_newButton->setFixedHeight(34);
        m_newButton->setMinimumWidth(120);
        m_newButton->setCursor(Qt::PointingHandCursor);
        connect(m_newButton, &QPushButton::clicked, this, &OmcModulePage::onNewClicked);
        cardHeader->addWidget(m_newButton);
    }
    cardLayout->addLayout(cardHeader);

    m_stack = new QStackedWidget(card);
    m_stack->setObjectName(QStringLiteral("tableStack"));
    m_proxy = new QSortFilterProxyModel(this);
    if (m_viewModel) {
        m_proxy->setSourceModel(m_viewModel->tableModel());
        m_proxy->setSortRole(RecordTableModel::SortRole);
        m_proxy->setDynamicSortFilter(true);
        m_proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    }

    m_table = new QTableView(m_stack);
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
    m_table->horizontalHeader()->setSortIndicatorShown(false);
    m_table->installEventFilter(this);

    // 默认保持后端返回顺序（接口通常按时间倒序、最新在前）；点击表头后再按列排序
    connect(m_table->horizontalHeader(), &QHeaderView::sortIndicatorChanged, this,
            [this](int, Qt::SortOrder) { m_table->horizontalHeader()->setSortIndicatorShown(true); });

    auto *delegate = new RecordTableDelegate(this);
    delegate->setSchema(schema);
    m_table->setItemDelegate(delegate);

    if (m_viewModel) {
        const QList<Field> columns = m_viewModel->tableModel()->columns();
        for (int i = 0; i < columns.size(); ++i)
            m_table->setColumnWidth(i, defaultColumnWidth(schema, columns.at(i)));
    }
    m_stack->addWidget(m_table);

    auto *emptyPage = new QWidget(m_stack);
    emptyPage->setObjectName(QStringLiteral("emptyState"));
    auto *emptyLayout = new QVBoxLayout(emptyPage);
    emptyLayout->setContentsMargins(24, 24, 24, 24);
    emptyLayout->setSpacing(8);
    emptyLayout->addStretch(1);
    m_emptyTitle = new QLabel(QStringLiteral("未找到%1").arg(label), emptyPage);
    m_emptyTitle->setObjectName(QStringLiteral("emptyTitle"));
    m_emptyTitle->setAlignment(Qt::AlignCenter);
    m_emptyHint = new QLabel(emptyPage);
    m_emptyHint->setObjectName(QStringLiteral("emptyHint"));
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setWordWrap(true);
    emptyLayout->addWidget(m_emptyTitle);
    emptyLayout->addWidget(m_emptyHint);
    emptyLayout->addStretch(1);
    m_stack->addWidget(emptyPage);
    m_stack->setCurrentIndex(0);
    cardLayout->addWidget(m_stack, 1);

    // ------------------------------------------------------------------ 分页条
    buildPaginationBar(cardLayout);
    root->addWidget(card, 1);

    // ------------------------------------------------------------------ Toast
    m_toast = new QLabel(this);
    m_toast->setObjectName(QStringLiteral("toast"));
    m_toast->hide();
    m_toast->raise();
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    m_toastTimer->setInterval(2600);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(180);
    connect(m_searchTimer, &QTimer::timeout, this, &OmcModulePage::applyQuery);

    if (m_searchEdit) {
        connect(m_searchEdit, &QLineEdit::textChanged, this, &OmcModulePage::onSearchTextChanged);
        connect(m_searchEdit, &QLineEdit::returnPressed, this, &OmcModulePage::applyQuery);
    }
    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
        const qint64 id = index.data(RecordTableModel::RecordIdRole).toLongLong();
        if (id > 0)
            openEditDialog(id);
    });
    if (m_table->selectionModel()) {
        connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
                &OmcModulePage::onTableSelectionChanged);
    }

    auto *newShortcut = new QShortcut(QKeySequence::New, this);
    newShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(newShortcut, &QShortcut::activated, this, &OmcModulePage::onNewClicked);
    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    findShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findShortcut, &QShortcut::activated, this, [this]() {
        if (m_searchEdit) {
            m_searchEdit->setFocus(Qt::ShortcutFocusReason);
            m_searchEdit->selectAll();
        }
    });
}

void OmcModulePage::buildFilterCard(QVBoxLayout *root)
{
    const RecordSchema &schema = m_def->schema;
    const QString label = schema.labelOrDefault();
    const OmcApiDef &api = m_def->api;
    const bool online = isOnline();

    auto *filterCard = new QFrame(this);
    filterCard->setObjectName(QStringLiteral("toolbarCard"));
    filterCard->setAttribute(Qt::WA_StyledBackground, true);
    auto *outer = new QVBoxLayout(filterCard);
    outer->setContentsMargins(14, 10, 14, 10);
    outer->setSpacing(8);
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    outer->addLayout(row);

    // 离线演示模式：关键词本地搜索
    if (!online) {
        m_searchEdit = new QLineEdit(filterCard);
        m_searchEdit->setObjectName(QStringLiteral("searchEdit"));
        m_searchEdit->setPlaceholderText(schema.searchPlaceholder.isEmpty()
                                             ? QStringLiteral("搜索%1…").arg(label)
                                             : schema.searchPlaceholder);
        m_searchEdit->setClearButtonEnabled(true);
        m_searchEdit->addAction(makeSearchIcon(), QLineEdit::LeadingPosition);
        m_searchEdit->setFixedHeight(36);
        m_searchEdit->setMinimumWidth(180);
        m_searchEdit->setMaximumWidth(240);
        m_searchEdit->setToolTip(QStringLiteral("离线演示模式下按关键词本地搜索"));
        row->addWidget(m_searchEdit);
    }

    // 日期范围：接口必填 begin_date / end_date 的模块
    if (api.dateRange) {
        const Field *dateField = api.dateField.isEmpty() ? nullptr : schema.field(api.dateField);
        auto *dateLabel = new QLabel(QStringLiteral("%1").arg(dateField ? dateField->name : QStringLiteral("日期")),
                                     filterCard);
        dateLabel->setObjectName(QStringLiteral("filterLabel"));
        row->addWidget(dateLabel);

        m_beginDateEdit = new QDateEdit(filterCard);
        m_beginDateEdit->setObjectName(QStringLiteral("filterDate"));
        m_beginDateEdit->setCalendarPopup(true);
        m_beginDateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        m_beginDateEdit->setFixedHeight(36);
        m_beginDateEdit->setMinimumWidth(118);
        m_beginDateEdit->setDate(kDefaultBeginDate);
        m_beginDateEdit->setToolTip(QStringLiteral("起始日期（begin_date）"));
        row->addWidget(m_beginDateEdit);

        auto *tilde = new QLabel(QStringLiteral("至"), filterCard);
        tilde->setObjectName(QStringLiteral("filterLabel"));
        row->addWidget(tilde);

        m_endDateEdit = new QDateEdit(filterCard);
        m_endDateEdit->setObjectName(QStringLiteral("filterDate"));
        m_endDateEdit->setCalendarPopup(true);
        m_endDateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        m_endDateEdit->setFixedHeight(36);
        m_endDateEdit->setMinimumWidth(118);
        m_endDateEdit->setDate(QDate::currentDate());
        m_endDateEdit->setToolTip(QStringLiteral("结束日期（end_date）"));
        row->addWidget(m_endDateEdit);
    }

    // 接口条件字段：在线模式作为查询参数提交，离线模式作为本地等值 / 包含过滤
    const QStringList comboKeys = online ? QStringList() : schema.filterFields;
    for (const QString &key : api.queryFields) {
        if (comboKeys.contains(key))
            continue;
        const Field *field = schema.field(key);
        const QString name = field ? field->name : key;
        auto *edit = new QLineEdit(filterCard);
        edit->setObjectName(QStringLiteral("filterEdit"));
        edit->setPlaceholderText(QStringLiteral("%1").arg(name));
        edit->setClearButtonEnabled(true);
        edit->setFixedHeight(36);
        edit->setMinimumWidth(112);
        edit->setMaximumWidth(150);
        edit->setToolTip(online ? QStringLiteral("按「%1」查询（接口参数 %2）").arg(name, key)
                                : QStringLiteral("按「%1」筛选").arg(name));
        connect(edit, &QLineEdit::returnPressed, this, &OmcModulePage::applyQuery);
        m_queryEdits.insert(key, edit);
        row->addWidget(edit);
    }

    // 离线演示模式：枚举 / 候选词下拉筛选（本地过滤），单独一行避免条件过多时挤压
    if (!online && !schema.filterFields.isEmpty()) {
        auto *comboRow = new QHBoxLayout;
        comboRow->setContentsMargins(0, 0, 0, 0);
        comboRow->setSpacing(8);
        for (const QString &key : schema.filterFields) {
            const Field *field = schema.field(key);
            if (!field)
                continue;
            auto *combo = new QComboBox(filterCard);
            combo->setObjectName(QStringLiteral("filterCombo"));
            combo->setFixedHeight(36);
            combo->setMinimumWidth(112);
            combo->setCursor(Qt::PointingHandCursor);
            combo->setToolTip(QStringLiteral("按「%1」筛选").arg(field->name));
            combo->addItem(QStringLiteral("全部%1").arg(field->name), QVariant());
            if (field->type == FieldType::Enum) {
                for (const EnumOption &option : field->enumOptions)
                    combo->addItem(option.label, option.value);
            } else if (field->type == FieldType::OptionStr) {
                for (const QString &option : field->options)
                    combo->addItem(option, option);
            }
            connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this](int) { applyQuery(); });
            m_filterCombos.insert(key, combo);
            comboRow->addWidget(combo);
        }
        comboRow->addStretch(1);
        outer->addLayout(comboRow);
    }

    row->addStretch(1);

    m_queryButton = new QPushButton(QStringLiteral("查询"), filterCard);
    m_queryButton->setObjectName(QStringLiteral("newButton"));
    m_queryButton->setFixedHeight(36);
    m_queryButton->setMinimumWidth(76);
    m_queryButton->setCursor(Qt::PointingHandCursor);
    m_queryButton->setToolTip(QStringLiteral("按当前条件重新查询（服务端分页，回到第 1 页）"));
    connect(m_queryButton, &QPushButton::clicked, this, &OmcModulePage::applyQuery);
    row->addWidget(m_queryButton);

    m_resetButton = new QPushButton(QStringLiteral("重置"), filterCard);
    m_resetButton->setObjectName(QStringLiteral("ghostButton"));
    m_resetButton->setFixedHeight(36);
    m_resetButton->setMinimumWidth(64);
    m_resetButton->setCursor(Qt::PointingHandCursor);
    m_resetButton->setToolTip(QStringLiteral("清空查询条件并恢复默认日期范围"));
    connect(m_resetButton, &QPushButton::clicked, this, &OmcModulePage::resetQuery);
    row->addWidget(m_resetButton);

    root->addWidget(filterCard);
}

void OmcModulePage::buildPaginationBar(QVBoxLayout *cardLayout)
{
    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(8, 2, 8, 2);
    bar->setSpacing(8);

    m_statusLabel = new QLabel(QStringLiteral("共 0 条"), this);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    bar->addWidget(m_statusLabel);
    bar->addStretch(1);

    auto *pageSizeLabel = new QLabel(QStringLiteral("每页"), this);
    pageSizeLabel->setObjectName(QStringLiteral("filterLabel"));
    bar->addWidget(pageSizeLabel);

    m_pageSizeCombo = new QComboBox(this);
    m_pageSizeCombo->setObjectName(QStringLiteral("filterCombo"));
    m_pageSizeCombo->setFixedHeight(32);
    m_pageSizeCombo->setMinimumWidth(84);
    m_pageSizeCombo->setCursor(Qt::PointingHandCursor);
    m_pageSizeCombo->setToolTip(QStringLiteral("每页显示的记录条数（接口 limit 参数）"));
    int defaultIndex = 0;
    for (int size : kPageSizes) {
        m_pageSizeCombo->addItem(QStringLiteral("%1 条").arg(size), size);
        if (size == kDefaultPageSize)
            defaultIndex = m_pageSizeCombo->count() - 1;
    }
    m_pageSizeCombo->setCurrentIndex(defaultIndex);
    connect(m_pageSizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onPageSizeChanged(); });
    bar->addWidget(m_pageSizeCombo);

    m_prevButton = new QPushButton(QStringLiteral("上一页"), this);
    m_prevButton->setObjectName(QStringLiteral("ghostButton"));
    m_prevButton->setFixedHeight(32);
    m_prevButton->setCursor(Qt::PointingHandCursor);
    connect(m_prevButton, &QPushButton::clicked, this, &OmcModulePage::onPrevPage);
    bar->addWidget(m_prevButton);

    auto *pageLabel = new QLabel(QStringLiteral("第"), this);
    pageLabel->setObjectName(QStringLiteral("filterLabel"));
    bar->addWidget(pageLabel);

    m_pageSpin = new QSpinBox(this);
    m_pageSpin->setObjectName(QStringLiteral("pageSpin"));
    m_pageSpin->setFixedHeight(32);
    m_pageSpin->setFixedWidth(64);
    m_pageSpin->setAlignment(Qt::AlignCenter);
    m_pageSpin->setRange(1, 1);
    m_pageSpin->setValue(1);
    m_pageSpin->setToolTip(QStringLiteral("跳转到指定页"));
    connect(m_pageSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &OmcModulePage::onPageSpinChanged);
    bar->addWidget(m_pageSpin);

    m_pageTotalLabel = new QLabel(QStringLiteral("/ 1 页"), this);
    m_pageTotalLabel->setObjectName(QStringLiteral("statusLabel"));
    bar->addWidget(m_pageTotalLabel);

    m_nextButton = new QPushButton(QStringLiteral("下一页"), this);
    m_nextButton->setObjectName(QStringLiteral("ghostButton"));
    m_nextButton->setFixedHeight(32);
    m_nextButton->setCursor(Qt::PointingHandCursor);
    connect(m_nextButton, &QPushButton::clicked, this, &OmcModulePage::onNextPage);
    bar->addWidget(m_nextButton);

    m_refreshButton = new QPushButton(QStringLiteral("刷新"), this);
    m_refreshButton->setObjectName(QStringLiteral("ghostButton"));
    m_refreshButton->setFixedHeight(32);
    m_refreshButton->setCursor(Qt::PointingHandCursor);
    m_refreshButton->setToolTip(QStringLiteral("按当前条件与页码重新加载数据"));
    connect(m_refreshButton, &QPushButton::clicked, this, [this]() {
        if (m_viewModel)
            m_viewModel->reload();
    });
    bar->addWidget(m_refreshButton);

    cardLayout->addLayout(bar);
}

bool OmcModulePage::isOnline() const
{
    return m_store && m_store->isOnline();
}

bool OmcModulePage::hasActiveConditions() const
{
    if (!m_viewModel)
        return false;
    if (!m_viewModel->keyword().isEmpty())
        return true;
    const QHash<QString, QString> filters = m_viewModel->filters();
    for (auto it = filters.constBegin(); it != filters.constEnd(); ++it) {
        if (!it.value().trimmed().isEmpty())
            return true;
    }
    if (m_beginDateEdit && m_endDateEdit) {
        if (m_beginDateEdit->date() != kDefaultBeginDate
            || m_endDateEdit->date() != QDate::currentDate()) {
            return true;
        }
    }
    return false;
}

bool OmcModulePage::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_table && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->matches(QKeySequence::Copy)) {
            const QModelIndexList rows = m_table->selectionModel()
                                             ? m_table->selectionModel()->selectedRows()
                                             : QModelIndexList();
            if (!rows.isEmpty()) {
                QStringList values;
                for (int column = 0; column < m_proxy->columnCount(); ++column)
                    values.append(rows.first().sibling(rows.first().row(), column).data().toString());
                QGuiApplication::clipboard()->setText(values.join(QLatin1Char('\t')));
            }
            return true;
        }
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            const qint64 id = m_viewModel ? m_viewModel->currentId() : 0;
            if (id > 0)
                openEditDialog(id);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

QString OmcModulePage::actionLabel(const QString &actionId)
{
    if (actionId == QLatin1String("reset_password"))
        return QStringLiteral("重置密码");
    if (actionId == QLatin1String("nullify"))
        return QStringLiteral("作废账号");
    if (actionId == QLatin1String("permissions"))
        return QStringLiteral("权限配置");
    if (actionId == QLatin1String("export"))
        return QStringLiteral("导出");
    return actionId;
}

void OmcModulePage::repolish(QWidget *widget)
{
    if (!widget)
        return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

int OmcModulePage::visibleRowCount() const
{
    return m_proxy ? m_proxy->rowCount() : 0;
}

int OmcModulePage::currentPage() const
{
    if (!m_viewModel)
        return 1;
    if (m_viewModel->isFiltered())
        return 1;
    const int limit = m_viewModel->pageSize() > 0 ? m_viewModel->pageSize() : kDefaultPageSize;
    return m_viewModel->offset() / limit + 1;
}

int OmcModulePage::pageCount() const
{
    if (!m_viewModel)
        return 1;
    if (m_viewModel->isFiltered())
        return 1;
    const int limit = m_viewModel->pageSize() > 0 ? m_viewModel->pageSize() : kDefaultPageSize;
    return qMax(1, (m_viewModel->totalCount() + limit - 1) / limit);
}

QString OmcModulePage::statusText() const
{
    if (!m_viewModel)
        return QStringLiteral("共 0 条");
    const int rows = m_proxy ? m_proxy->rowCount() : 0;
    if (rows <= 0)
        return QStringLiteral("当前查询第 0-0 条，共 0 条（本页 0 条）");
    const bool filtered = m_viewModel->isFiltered();
    const int start = filtered ? 1 : m_viewModel->offset() + 1;
    const int end = filtered ? rows : m_viewModel->offset() + rows;
    // 第 3 项是接口 all_cnt 总条数（用于计算总页数），第 4 项才是本次请求实际返回并渲染的行数
    return QStringLiteral("当前查询第 %1-%2 条，共 %3 条（本页 %4 条）")
        .arg(start)
        .arg(end)
        .arg(m_viewModel->totalCount())
        .arg(rows);
}

void OmcModulePage::setSearchText(const QString &text)
{
    if (!m_searchEdit) {
        // 在线模式不支持关键词本地搜索：退化为按首个条件字段查询
        if (!m_queryEdits.isEmpty()) {
            QLineEdit *edit = m_queryEdits.begin().value();
            edit->setText(text);
            applyQuery();
        }
        return;
    }
    m_searchTimer->stop();
    {
        QSignalBlocker blocker(m_searchEdit);
        m_searchEdit->setText(text);
    }
    applyQuery();
}

void OmcModulePage::setFilterValue(const QString &key, const QVariant &value)
{
    if (QLineEdit *edit = m_queryEdits.value(key, nullptr)) {
        edit->setText(value.isValid() && !value.isNull() ? value.toString() : QString());
        applyQuery();
        return;
    }
    QComboBox *combo = m_filterCombos.value(key, nullptr);
    if (!combo)
        return;
    int target = 0;
    for (int i = 0; i < combo->count(); ++i) {
        const QVariant data = combo->itemData(i);
        if (!value.isValid() || value.isNull()) {
            target = 0;
            break;
        }
        if (data.isValid() && data.toString() == value.toString()) {
            target = i;
            break;
        }
    }
    {
        const QSignalBlocker blocker(combo);
        combo->setCurrentIndex(target);
    }
    applyQuery();
}

void OmcModulePage::setDateRange(const QDate &begin, const QDate &end)
{
    if (!m_beginDateEdit || !m_endDateEdit)
        return;
    {
        const QSignalBlocker b1(m_beginDateEdit);
        const QSignalBlocker b2(m_endDateEdit);
        if (begin.isValid())
            m_beginDateEdit->setDate(begin);
        if (end.isValid())
            m_endDateEdit->setDate(end);
    }
    applyQuery();
}

void OmcModulePage::setPageSize(int size)
{
    if (!m_pageSizeCombo)
        return;
    int target = -1;
    for (int i = 0; i < m_pageSizeCombo->count(); ++i) {
        if (m_pageSizeCombo->itemData(i).toInt() == size) {
            target = i;
            break;
        }
    }
    if (target < 0)
        return;
    if (m_pageSizeCombo->currentIndex() != target) {
        const QSignalBlocker blocker(m_pageSizeCombo);
        m_pageSizeCombo->setCurrentIndex(target);
    }
    applyQuery();
}

bool OmcModulePage::gotoPage(int page)
{
    if (!m_viewModel)
        return false;
    const int pages = pageCount();
    const int target = qBound(1, page, pages);
    if (target == currentPage())
        return true;
    const int limit = m_viewModel->pageSize() > 0 ? m_viewModel->pageSize() : kDefaultPageSize;
    reloadWithOffset((target - 1) * limit, limit);
    return true;
}

void OmcModulePage::reloadWithOffset(int offset, int limit)
{
    if (!m_viewModel)
        return;
    RecordQuery query = m_viewModel->query();
    query.offset = qMax(0, offset);
    query.limit = limit > 0 ? limit : kDefaultPageSize;
    m_viewModel->setQuery(query);
    ensureSelectionIfNeeded();
}

void OmcModulePage::applyQuery()
{
    if (!m_viewModel)
        return;
    if (m_searchTimer)
        m_searchTimer->stop();

    RecordQuery query;
    query.offset = 0;
    query.limit = m_pageSizeCombo ? m_pageSizeCombo->currentData().toInt() : kDefaultPageSize;
    if (query.limit <= 0)
        query.limit = kDefaultPageSize;
    query.dateField = m_def->api.dateField;
    if (m_searchEdit)
        query.keyword = m_searchEdit->text().trimmed();
    if (m_beginDateEdit && m_endDateEdit) {
        query.beginDate = m_beginDateEdit->date().toString(QStringLiteral("yyyyMMdd"));
        query.endDate = m_endDateEdit->date().toString(QStringLiteral("yyyyMMdd"));
    }
    for (auto it = m_queryEdits.constBegin(); it != m_queryEdits.constEnd(); ++it) {
        const QString value = it.value()->text().trimmed();
        if (!value.isEmpty())
            query.filters.insert(it.key(), value);
    }
    for (auto it = m_filterCombos.constBegin(); it != m_filterCombos.constEnd(); ++it) {
        if (it.value()->currentIndex() <= 0)
            continue;
        const QVariant data = it.value()->currentData();
        if (data.isValid() && !data.toString().isEmpty())
            query.filters.insert(it.key(), data.toString());
    }
    m_viewModel->setQuery(query);
    ensureSelectionIfNeeded();
}

void OmcModulePage::resetQuery()
{
    if (m_searchTimer)
        m_searchTimer->stop();
    if (m_searchEdit) {
        const QSignalBlocker blocker(m_searchEdit);
        m_searchEdit->clear();
    }
    for (auto it = m_queryEdits.constBegin(); it != m_queryEdits.constEnd(); ++it)
        it.value()->clear();
    for (auto it = m_filterCombos.constBegin(); it != m_filterCombos.constEnd(); ++it) {
        const QSignalBlocker blocker(it.value());
        it.value()->setCurrentIndex(0);
    }
    if (m_beginDateEdit && m_endDateEdit) {
        const QSignalBlocker b1(m_beginDateEdit);
        const QSignalBlocker b2(m_endDateEdit);
        m_beginDateEdit->setDate(kDefaultBeginDate);
        m_endDateEdit->setDate(QDate::currentDate());
    }
    applyQuery();
}

bool OmcModulePage::exportCsv(const QString &path)
{
    if (!m_proxy || path.isEmpty())
        return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    QByteArray bytes("\xEF\xBB\xBF");
    QStringList headers;
    const int columns = m_proxy->columnCount();
    for (int column = 0; column < columns; ++column)
        headers.append(csvEscape(m_proxy->headerData(column, Qt::Horizontal).toString()));
    bytes.append(headers.join(QLatin1Char(',')).toUtf8());
    bytes.append("\r\n");
    for (int row = 0; row < m_proxy->rowCount(); ++row) {
        QStringList cells;
        for (int column = 0; column < columns; ++column)
            cells.append(csvEscape(m_proxy->index(row, column).data(Qt::DisplayRole).toString()));
        bytes.append(cells.join(QLatin1Char(',')).toUtf8());
        bytes.append("\r\n");
    }
    file.write(bytes);
    return file.commit();
}

void OmcModulePage::ensureSelectionIfNeeded()
{
    if (!m_viewModel)
        return;
    if (m_viewModel->currentId() == 0 && m_viewModel->tableModel()->rowCount() > 0) {
        const qint64 id = m_viewModel->recordIdAtRow(0);
        if (id > 0)
            m_viewModel->setCurrentRecord(id);
    }
}

void OmcModulePage::syncTableSelection()
{
    if (!m_table->selectionModel() || !m_viewModel)
        return;
    m_syncingSelection = true;
    QItemSelectionModel *selection = m_table->selectionModel();
    selection->clearSelection();
    selection->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
    const int sourceRow = m_viewModel->tableModel()->rowById(m_viewModel->currentId());
    if (sourceRow >= 0) {
        const QModelIndex proxyIndex = m_proxy->mapFromSource(m_viewModel->tableModel()->index(sourceRow, 0));
        if (proxyIndex.isValid()) {
            selection->setCurrentIndex(proxyIndex,
                                       QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            m_table->scrollTo(proxyIndex, QAbstractItemView::EnsureVisible);
        }
    }
    m_syncingSelection = false;
}

void OmcModulePage::updateActionState()
{
    const bool hasSelection = m_viewModel && m_viewModel->currentId() > 0;
    if (m_deleteButton)
        m_deleteButton->setEnabled(hasSelection);
    for (QPushButton *button : std::as_const(m_actionButtons))
        button->setEnabled(hasSelection);
}

void OmcModulePage::updateStatus()
{
    if (!m_viewModel)
        return;
    const QString label = m_def->schema.labelOrDefault();
    const int total = m_viewModel->totalCount();
    m_countChip->setText(QStringLiteral("共 %1 条%2").arg(total).arg(label));
    m_countChip->setToolTip(QStringLiteral("满足条件的总条数（接口 all_cnt），用于计算总页数；每页仅返回当前页数据"));
    m_statusLabel->setText(statusText());
    m_statusLabel->setToolTip(QStringLiteral("共 %1 条为接口返回的总条数，本页只请求并显示了 %2 条")
                                  .arg(total)
                                  .arg(m_proxy ? m_proxy->rowCount() : 0));
}

void OmcModulePage::updatePagination()
{
    if (!m_viewModel || !m_pageSpin)
        return;
    const bool filtered = m_viewModel->isFiltered();
    const int pages = pageCount();
    const int page = qBound(1, currentPage(), pages);

    {
        const QSignalBlocker blocker(m_pageSpin);
        m_pageSpin->setRange(1, pages);
        m_pageSpin->setValue(page);
    }
    m_pageTotalLabel->setText(QStringLiteral("/ %1 页").arg(pages));

    const bool pagingAllowed = !filtered && pages > 1;
    m_prevButton->setEnabled(pagingAllowed && page > 1);
    m_nextButton->setEnabled(pagingAllowed && page < pages);
    m_pageSpin->setEnabled(pagingAllowed);
    m_prevButton->setToolTip(filtered ? QStringLiteral("带条件查询时一次返回全部匹配记录")
                                      : QStringLiteral("查看上一页"));
    m_nextButton->setToolTip(filtered ? QStringLiteral("带条件查询时一次返回全部匹配记录")
                                      : QStringLiteral("查看下一页"));
}

void OmcModulePage::updateEmptyState()
{
    if (!m_viewModel || !m_proxy)
        return;
    const int visible = m_proxy->rowCount();
    m_stack->setCurrentIndex(visible == 0 ? 1 : 0);
    if (visible > 0)
        return;
    const QString label = m_def->schema.labelOrDefault();
    m_emptyTitle->setText(QStringLiteral("未找到%1").arg(label));
    if (isOnline() && m_def->api.requireFilter && !m_viewModel->isFiltered()) {
        const QStringList names = [this]() {
            QStringList list;
            for (const QString &key : m_def->api.queryFields) {
                const Field *field = m_def->schema.field(key);
                list.append(field ? field->name : key);
            }
            return list;
        }();
        m_emptyHint->setText(QStringLiteral("该模块需先填写%1后点击「查询」（接口要求必须携带查询条件）。")
                                 .arg(names.join(QStringLiteral(" / "))));
    } else if (hasActiveConditions())
        m_emptyHint->setText(QStringLiteral("试试调整查询条件或日期范围后重新查询。"));
    else if (m_def->canCreate)
        m_emptyHint->setText(QStringLiteral("当前暂无数据，点击右上角「新建%1」录入第一条记录。").arg(label));
    else
        m_emptyHint->setText(QStringLiteral("当前暂无数据。"));
}

void OmcModulePage::onModelReloaded()
{
    ensureSelectionIfNeeded();
    syncTableSelection();
    updateActionState();
    updateStatus();
    updatePagination();
    updateEmptyState();
}

void OmcModulePage::onCurrentChanged(qint64 id)
{
    Q_UNUSED(id);
    syncTableSelection();
    updateActionState();
}

void OmcModulePage::onTableSelectionChanged()
{
    if (m_syncingSelection || !m_viewModel)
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

void OmcModulePage::onSearchTextChanged(const QString &text)
{
    Q_UNUSED(text);
    if (m_searchTimer)
        m_searchTimer->start();
}

void OmcModulePage::onNewClicked()
{
    openCreateDialog();
}

void OmcModulePage::openCreateDialog()
{
    if (!m_viewModel || !m_def->canCreate)
        return;
    RecordEditDialog dialog(m_def->schema, RecordEditDialog::Mode::Create, this);
    dialog.setConfirmationsEnabled(m_confirmationsEnabled);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_viewModel->createRecord(dialog.values());
}

void OmcModulePage::openEditDialog(qint64 id)
{
    if (!m_viewModel || id <= 0)
        return;
    // 只读模块（交易数据、日志、证券信息、网关等）不弹出任何编辑表单
    if (!m_def->canEdit && !m_def->canDelete)
        return;
    const std::optional<QJsonObject> record = m_viewModel->recordById(id);
    if (!record) {
        showToast(QStringLiteral("该%1不存在或已被删除").arg(m_def->schema.labelOrDefault()), true);
        return;
    }
    const bool editable = m_def->canEdit;
    RecordEditDialog dialog(m_def->schema, RecordEditDialog::Mode::Edit, this);
    dialog.setConfirmationsEnabled(m_confirmationsEnabled);
    dialog.setDeleteVisible(m_def->canDelete);
    dialog.setReadOnlyView(!editable);
    dialog.setRecord(*record);

    connect(&dialog, &RecordEditDialog::deleteRequested, this, [&]() {
        if (!m_def->canDelete)
            return;
        const std::optional<QJsonObject> latest = m_viewModel->recordById(id);
        if (!latest)
            return;
        if (!confirmAction(QStringLiteral("删除%1").arg(m_def->schema.labelOrDefault()),
                           QStringLiteral("确定要删除「%1」吗？删除后无法恢复。")
                               .arg(m_def->schema.displayValue(*latest)),
                           QStringLiteral("删除"))) {
            return;
        }
        if (m_viewModel->deleteRecord(id))
            dialog.done(QDialog::Rejected);
    });

    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!editable) {
        showToast(QStringLiteral("当前模块仅支持查看，未保存任何修改"), false);
        return;
    }
    m_viewModel->updateRecord(id, dialog.values());
}

void OmcModulePage::onDeleteClicked()
{
    if (!m_viewModel || !m_def->canDelete)
        return;
    const qint64 id = m_viewModel->currentId();
    const std::optional<QJsonObject> record = m_viewModel->currentRecord();
    if (id <= 0 || !record)
        return;
    if (!confirmAction(QStringLiteral("删除%1").arg(m_def->schema.labelOrDefault()),
                       QStringLiteral("确定要删除「%1」吗？删除后无法恢复。")
                           .arg(m_def->schema.displayValue(*record)),
                       QStringLiteral("删除"))) {
        return;
    }
    m_viewModel->deleteRecord(id);
}

QJsonObject OmcModulePage::selectedRecord() const
{
    if (!m_viewModel)
        return {};
    const std::optional<QJsonObject> record = m_viewModel->currentRecord();
    return record ? *record : QJsonObject();
}

bool OmcModulePage::confirmAction(const QString &title, const QString &content, const QString &acceptText)
{
    if (!m_confirmationsEnabled)
        return true;
    return QUNoticeDialog::confirm(this, title, content, acceptText, QStringLiteral("取消"));
}

void OmcModulePage::alertMessage(const QString &title, const QString &content)
{
    if (!m_confirmationsEnabled)
        return;
    QUNoticeDialog::alert(this, title, content, QStringLiteral("知道了"));
}

void OmcModulePage::runAction(const QString &actionId)
{
    if (!m_viewModel)
        return;
    const QJsonObject record = selectedRecord();
    if (record.isEmpty()) {
        showToast(QStringLiteral("请先选择一条%1").arg(m_def->schema.labelOrDefault()), true);
        return;
    }
    const qint64 id = record.value(QStringLiteral("id")).toVariant().toLongLong();
    const QString display = m_def->schema.displayValue(record);
    OmcRemoteRepository *remote = nullptr;
    if (isOnline() && m_store) {
        if (RecordRepository *repo = m_store->repository(m_def->key))
            remote = dynamic_cast<OmcRemoteRepository *>(repo);
    }

    if (actionId == QLatin1String("reset_password")) {
        QUInputDialog dialog(this);
        dialog.setMode(QUInputDialog::Mode::Password);
        dialog.setTitle(QStringLiteral("重置登录密码"));
        dialog.setLabelText(QStringLiteral("为「%1」设置新的登录密码，长度不少于 6 位。").arg(display));
        dialog.setMinimumLength(6);
        if (dialog.exec() != QDialog::Accepted)
            return;
        const QString password = dialog.text();
        if (remote) {
            QJsonObject context;
            context.insert(QStringLiteral("password"), password);
            QString error;
            if (!remote->executeAction(actionId, record, context, &error)) {
                showToast(QStringLiteral("重置密码失败：%1").arg(error), true);
                return;
            }
            m_viewModel->reload();
            showToast(QStringLiteral("已重置「%1」的登录密码").arg(display));
            return;
        }
        QJsonObject updated = record;
        updated.insert(QStringLiteral("password"), password);
        if (m_def->schema.field(QStringLiteral("is_init_pass")))
            updated.insert(QStringLiteral("is_init_pass"), 0);
        m_viewModel->updateRecord(id, updated);
        return;
    }

    if (actionId == QLatin1String("nullify")) {
        if (!confirmAction(QStringLiteral("作废资金账号"),
                           QStringLiteral("作废后「%1」将无法继续交易，确定要作废该账号吗？").arg(display),
                           QStringLiteral("确认作废"))) {
            return;
        }
        if (remote) {
            QString error;
            if (!remote->executeAction(actionId, record, QJsonObject(), &error)) {
                showToast(QStringLiteral("作废失败：%1").arg(error), true);
                return;
            }
            m_viewModel->reload();
            showToast(QStringLiteral("已作废「%1」").arg(display));
            return;
        }
        QJsonObject updated = record;
        updated.insert(QStringLiteral("state"), 0);
        if (updated.value(QStringLiteral("info")).toString().isEmpty())
            updated.insert(QStringLiteral("info"), QStringLiteral("已作废"));
        m_viewModel->updateRecord(id, updated);
        return;
    }

    if (actionId == QLatin1String("permissions")) {
        const QList<OmcPermission> permissions = m_config ? m_config->permissions.value(m_def->key)
                                                           : QList<OmcPermission>();
        if (permissions.isEmpty()) {
            showToast(QStringLiteral("该角色类型暂无可配置的权限项"), true);
            return;
        }
        QList<int> currentIds;
        if (remote) {
            QString error;
            currentIds = remote->fetchRolePermissionIds(id, &error);
            if (!error.isEmpty()) {
                showToast(QStringLiteral("读取角色权限失败：%1").arg(error), true);
                return;
            }
        } else {
            currentIds = RolePermissionDialog::parseIds(record.value(QStringLiteral("permission_ids")).toString());
        }
        RolePermissionDialog dialog(display, permissions, currentIds, this);
        if (dialog.exec() != QDialog::Accepted)
            return;
        if (remote) {
            QJsonArray ids;
            for (int permissionId : dialog.selectedIds())
                ids.append(permissionId);
            QJsonObject context;
            context.insert(QStringLiteral("permission_id_list"), ids);
            QString error;
            if (!remote->executeAction(actionId, record, context, &error)) {
                showToast(QStringLiteral("保存权限配置失败：%1").arg(error), true);
                return;
            }
            m_viewModel->reload();
            showToast(QStringLiteral("已更新「%1」的权限配置").arg(display));
            return;
        }
        QJsonObject updated = record;
        updated.insert(QStringLiteral("permission_ids"), RolePermissionDialog::joinIds(dialog.selectedIds()));
        m_viewModel->updateRecord(id, updated);
        return;
    }

    showToast(QStringLiteral("暂不支持的操作：%1").arg(actionId), true);
}

void OmcModulePage::onOperationSucceeded(const QString &message)
{
    showToast(message, false);
}

void OmcModulePage::onOperationFailed(const QString &message)
{
    showToast(message, true);
}

void OmcModulePage::onPrevPage()
{
    gotoPage(currentPage() - 1);
}

void OmcModulePage::onNextPage()
{
    gotoPage(currentPage() + 1);
}

void OmcModulePage::onPageSpinChanged(int page)
{
    if (m_viewModel && page != currentPage())
        gotoPage(page);
}

void OmcModulePage::onPageSizeChanged()
{
    applyQuery();
}

void OmcModulePage::showToast(const QString &message, bool error)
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
    emit toastMessage(message, error);
}

void OmcModulePage::positionToast()
{
    if (!m_toast)
        return;
    const int x = (width() - m_toast->width()) / 2;
    const int y = height() - m_toast->height() - 24;
    m_toast->move(qMax(12, x), qMax(12, y));
}
