/**
* @file
* @brief RecordEditDialog：新建 / 编辑记录共用的模态弹窗（内嵌动态表单、校验、删除入口与未保存确认）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QDialog>
#include <QJsonObject>
#include <QPoint>

class QCloseEvent;
class QFrame;
class QLabel;
class QPushButton;
class QScrollArea;
class QShowEvent;
class RecordFormWidget;

/**
 * @brief 配置驱动的记录编辑弹窗
 *
 * - Mode::Create：空白表单（带字段默认值），保存按钮始终可用；保存前用 RecordFormWidget::validate()
 *   校验，失败时标红出错字段并在底部显示汇总提示，不关闭弹窗。
 * - Mode::Edit：用 setRecord() 回填记录，仅当表单被修改后才允许保存；左下角提供「删除」入口，
 *   点击后发出 deleteRequested()，由调用方确认并执行删除，再关闭弹窗。
 * - 关闭（Esc / 取消 / 窗口关闭）时若表单有未保存修改，会弹出确认框（可由
 *   setConfirmationsEnabled(false) 关闭，供自动化测试使用）。
 * - 弹窗为无边框圆角卡片，标题栏区域可拖动；accept() 后调用方通过 values() 取表单结果。
 */
class RecordEditDialog : public QDialog {
    Q_OBJECT
public:
    enum class Mode { Create, Edit };

    RecordEditDialog(const RecordSchema &schema, Mode mode, QWidget *parent = nullptr);

    Mode mode() const { return m_mode; }
    RecordSchema schema() const { return m_schema; }

    /// 编辑模式回填记录（程序化回填不触发未保存标记）
    void setRecord(const QJsonObject &record);
    /// 收集当前表单值（扁平 JSON）
    QJsonObject values() const;
    bool isDirty() const { return m_dirty; }
    QString firstInvalidFieldKey() const;
    QWidget *editor(const QString &key) const;
    RecordFormWidget *form() const { return m_form; }
    /// 最近一次校验失败时的汇总提示（空表示当前无错误提示）
    QString lastErrorMessage() const { return m_errorMessage; }

    /// 未保存关闭确认（自动化测试 / 自测时设为 false，避免模态框阻塞）
    void setConfirmationsEnabled(bool enabled) { m_confirmationsEnabled = enabled; }
    bool confirmationsEnabled() const { return m_confirmationsEnabled; }

    /// 是否在编辑模式下显示「删除」入口（只读模块 / 无删除权限时设为 false）
    void setDeleteVisible(bool visible);
    /// 只读查看模式：标题显示「查看xx」，不显示删除按钮
    void setReadOnlyView(bool readOnly);

public slots:
    void accept() override;
    void reject() override;

signals:
    /// 编辑模式下点击「删除」时发出，由调用方确认并执行删除后关闭弹窗
    void deleteRequested();

protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onFormValueChanged(const QString &key);

private:
    void buildUi();
    void updateHeader();
    void updateActionState();
    void showError(const QString &message);
    void clearError();
    bool confirmDiscard();
    QString recordMetaText(const QJsonObject &record) const;
    void focusFirstEditor();
    static void repolish(QWidget *widget);

    RecordSchema m_schema;
    Mode m_mode = Mode::Create;
    QJsonObject m_record;

    QFrame *m_card = nullptr;
    QWidget *m_header = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_modeChip = nullptr;
    QLabel *m_dirtyLabel = nullptr;
    QLabel *m_subtitle = nullptr;
    QScrollArea *m_scroll = nullptr;
    RecordFormWidget *m_form = nullptr;
    QLabel *m_errorLabel = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    QPushButton *m_saveButton = nullptr;

    bool m_dirty = false;
    bool m_loading = false;
    bool m_confirmationsEnabled = true;
    bool m_deleteVisible = true;
    bool m_readOnlyView = false;
    bool m_positioned = false;
    bool m_dragging = false;
    QPoint m_dragOffset;
    QString m_errorMessage;
};
