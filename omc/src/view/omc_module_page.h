/**
* @file
* @brief OmcModulePage：可嵌入标签页的模块管理页（条件查询 / 日期范围 / 服务端分页 / 表格 / 新建编辑 / 业务操作 / 导出）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"

#include <QDate>
#include <QHash>
#include <QJsonObject>
#include <QPoint>
#include <QVariant>
#include <QWidget>

class OmcStore;
class RecordViewModel;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QSortFilterProxyModel;
class QSpinBox;
class QStackedWidget;
class QTableView;
class QTimer;
class QVBoxLayout;

/**
 * @brief 单个 OMC 业务模块的管理页面
 *
 * 页面完全由 OmcModuleDef（RecordSchema + 接口映射 OmcApiDef + 能力开关 + 操作清单）驱动：
 *  - 顶部：标题、说明、记录总数；
 *  - 条件区：日期范围（api.dateRange，默认 2023-01-01 ~ 今天）、接口条件字段输入框
 *    （api.queryFields），离线演示模式额外提供关键词搜索与枚举下拉筛选；
 *  - 表格卡片：排序、行选中、双击编辑（只读模块为查看详情）、删除确认、空状态、Toast；
 *  - 分页条：每页条数（20 / 50 / 100 / 200 / 500 / 1000 / 2000 / 5000 / 10000）、
 *    上一页 / 下一页 / 跳至指定页、刷新，并显示「当前查询第 x-y 条，共 N 条（本页 M 条）」；
 *  - 查询语义与后端一致：字段条件非空时由后端一次返回全部匹配记录（不分页），
 *    否则按 offset/limit 分页；在线模式下过滤、分页与日期范围全部由 OMS 接口完成；
 *  - 业务操作：重置密码、作废账号、权限配置（在线模式走接口动作模板，离线模式本地等价实现），
 *    确认与提示使用 QUControl 的 QUNoticeDialog / QUInputDialog，权限配置使用 RolePermissionDialog。
 */
class OmcModulePage : public QWidget {
    Q_OBJECT
public:
    OmcModulePage(const OmcModuleDef *def, const OmcConfig *config, OmcStore *store,
                  QWidget *parent = nullptr);

    QString moduleKey() const { return m_def ? m_def->key : QString(); }
    const OmcModuleDef *moduleDef() const { return m_def; }
    RecordViewModel *viewModel() const { return m_viewModel; }
    QTableView *tableView() const { return m_table; }
    QString lastToastMessage() const { return m_lastToastMessage; }
    int visibleRowCount() const;
    /// 分页条状态文本（当前查询第 x-y 条，共 N 条（本页 M 条））
    QString statusText() const;
    int currentPage() const;
    int pageCount() const;

    /// 自动化测试 / 自测时关闭确认弹窗，避免模态框阻塞
    void setConfirmationsEnabled(bool enabled) { m_confirmationsEnabled = enabled; }
    bool confirmationsEnabled() const { return m_confirmationsEnabled; }

    /// 程序化设置搜索关键词（立即生效，不走防抖；离线演示模式使用）
    void setSearchText(const QString &text);
    /// 程序化设置某个筛选字段的值（QVariant() 表示「全部」）
    void setFilterValue(const QString &key, const QVariant &value);
    /// 程序化设置日期范围并立即查询（仅 api.dateRange 的模块生效）
    void setDateRange(const QDate &begin, const QDate &end);
    /// 程序化设置每页条数并回到第一页
    void setPageSize(int size);
    /// 跳转到指定页（从 1 开始）
    bool gotoPage(int page);
    /// 导出当前页（含当前条件）到 CSV（UTF-8 带 BOM）
    bool exportCsv(const QString &path);
    /// 构造表格右键菜单（修改信息 / 刷新表单 / 配置的上下文动作），由调用方负责释放
    QMenu *buildContextMenu(QWidget *parent);

public slots:
    void openCreateDialog();
    void openEditDialog(qint64 id);
    void runAction(const QString &actionId);
    void applyQuery();
    void resetQuery();

signals:
    void toastMessage(const QString &message, bool error);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onModelReloaded();
    void onCurrentChanged(qint64 id);
    void onTableSelectionChanged();
    void onSearchTextChanged(const QString &text);
    void onNewClicked();
    void onDeleteClicked();
    void onOperationSucceeded(const QString &message);
    void onOperationFailed(const QString &message);
    void onPrevPage();
    void onNextPage();
    void onPageSpinChanged(int page);
    void onPageSizeChanged();
    void onTableContextMenuRequested(const QPoint &pos);

private:
    void buildUi();
    void buildFilterCard(QVBoxLayout *root);
    void buildPaginationBar(QVBoxLayout *cardLayout);
    void ensureSelectionIfNeeded();
    void syncTableSelection();
    void updateActionState();
    void updateStatus();
    void updatePagination();
    void updateEmptyState();
    void showToast(const QString &message, bool error = false);
    void positionToast();
    bool confirmAction(const QString &title, const QString &content, const QString &acceptText);
    void alertMessage(const QString &title, const QString &content);
    QJsonObject selectedRecord() const;
    bool isOnline() const;
    bool hasActiveConditions() const;
    void reloadWithOffset(int offset, int limit);
    static QString actionLabel(const QString &actionId);
    static void repolish(QWidget *widget);
    QString actionDisplayLabel(const QString &actionId) const;
    bool actionVisible(const QString &actionId, const QJsonObject &record) const;
    bool hasChildModule() const;
    QList<QJsonObject> fetchChildRecords(qint64 parentId, QString *error = nullptr) const;
    const OmcLinkDef *linkForAction(const QString &actionId) const;
    const OmcLinkDef *linkForCountField(const QString &fieldKey) const;
    QList<QJsonObject> fetchLinkRecords(const OmcLinkDef &link, const QJsonObject &parent,
                                        QString *error = nullptr) const;
    void runLinkAction(const QString &actionId);
    void showLinkRecords(const OmcLinkDef &link, qint64 parentId);
    void refreshAfterLinkChange(const OmcLinkDef &link, qint64 parentId);
    void runChildAction(const QString &actionId);
    void showChildRecords(qint64 parentId);
    void refreshAfterChildChange(qint64 parentId);
    QString childLabel() const;

    const OmcModuleDef *m_def = nullptr;
    const OmcConfig *m_config = nullptr;
    OmcStore *m_store = nullptr;
    RecordViewModel *m_viewModel = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;

    QLabel *m_titleLabel = nullptr;
    QLabel *m_subtitleLabel = nullptr;
    QLabel *m_countChip = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QHash<QString, QLineEdit *> m_queryEdits;
    QHash<QString, QComboBox *> m_filterCombos;
    QDateEdit *m_beginDateEdit = nullptr;
    QDateEdit *m_endDateEdit = nullptr;
    QPushButton *m_queryButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_newButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QLabel *m_cardTitle = nullptr;
    QLabel *m_tableHint = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_pageInfoLabel = nullptr;
    QComboBox *m_pageSizeCombo = nullptr;
    QPushButton *m_prevButton = nullptr;
    QPushButton *m_nextButton = nullptr;
    QSpinBox *m_pageSpin = nullptr;
    QLabel *m_pageTotalLabel = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QStackedWidget *m_stack = nullptr;
    QTableView *m_table = nullptr;
    QLabel *m_emptyTitle = nullptr;
    QLabel *m_emptyHint = nullptr;
    QLabel *m_toast = nullptr;
    QTimer *m_toastTimer = nullptr;
    QTimer *m_searchTimer = nullptr;

    bool m_syncingSelection = false;
    bool m_confirmationsEnabled = true;
    QString m_lastToastMessage;
};
