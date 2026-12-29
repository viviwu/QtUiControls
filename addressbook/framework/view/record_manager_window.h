/**
* @file
* @brief RecordManagerWindow：配置驱动的通用「表格 + 搜索 + CRUD」主窗口（新建 / 编辑通过模态弹窗完成）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QMainWindow>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableView;
class QSortFilterProxyModel;
class QStackedWidget;
class QTimer;
class QFrame;
class QResizeEvent;

class RecordViewModel;
class RecordTableDelegate;

/**
 * @brief 通用记录管理主窗口
 *
 * 主窗口只负责列表展示、搜索与选中：所有业务文案与字段均来自 RecordSchema。
 * 点击「新建」弹出空白 RecordEditDialog；双击表格行弹出回填后的编辑弹窗；
 * 表头「删除」按钮或编辑弹窗内的「删除」按钮删除当前记录。
 * 数据读写与状态变化通过 RecordViewModel 完成。
 */
class RecordManagerWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit RecordManagerWindow(RecordViewModel *viewModel, QWidget *parent = nullptr);

    /// 删除 / 放弃修改确认弹窗（自动化测试 / 自测时设为 false，避免模态框阻塞）
    void setConfirmationsEnabled(bool enabled) { m_confirmationsEnabled = enabled; }
    bool confirmationsEnabled() const { return m_confirmationsEnabled; }
    QString lastToastMessage() const { return m_lastToastMessage; }

    /// 打开新建弹窗（点击「新建」按钮 / Ctrl+N 时调用）
    void openCreateDialog();
    /// 打开编辑弹窗（双击表格行时调用）
    void openEditDialog(qint64 id);

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onModelReloaded();
    void onCurrentChanged(qint64 id);
    void onKeywordChanged(const QString &keyword);
    void onTableSelectionChanged();
    void onSearchTextChanged(const QString &text);
    void applySearch();
    void onNewClicked();
    void onDeleteClicked();
    void onOperationSucceeded(const QString &message);
    void onOperationFailed(const QString &message);

private:
    void buildUi();
    void syncTableSelection();
    void updateActionState();
    void ensureSelectionIfNeeded();
    bool confirmDelete(const QJsonObject &record);
    int rowForId(qint64 id) const;
    void showToast(const QString &message, bool error = false);
    void positionToast();
    static void repolish(QWidget *widget);

    RecordViewModel *m_viewModel = nullptr;
    RecordSchema m_schema;

    QWidget *m_central = nullptr;
    QLabel *m_appIcon = nullptr;
    QLabel *m_appTitle = nullptr;
    QLabel *m_appSubtitle = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QPushButton *m_newButton = nullptr;

    QFrame *m_tableCard = nullptr;
    QLabel *m_cardTitle = nullptr;
    QLabel *m_tableHint = nullptr;
    QLabel *m_statusLabel = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QStackedWidget *m_tableStack = nullptr;
    QTableView *m_table = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;
    RecordTableDelegate *m_delegate = nullptr;
    QWidget *m_emptyPage = nullptr;
    QLabel *m_emptyTitle = nullptr;
    QLabel *m_emptyHint = nullptr;

    QLabel *m_toast = nullptr;
    QTimer *m_toastTimer = nullptr;
    QTimer *m_searchTimer = nullptr;

    bool m_syncingSelection = false;
    bool m_confirmationsEnabled = true;
    QString m_lastToastMessage;
};
