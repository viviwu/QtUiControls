/**
* @file
* @brief RelationPickerDialog：关联记录勾选弹窗（绑定 / 解除绑定资金账号、大V交易员等）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QDialog>
#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QStringList>

class QLabel;
class QPushButton;
class QTableWidget;

/**
 * @brief 可勾选的关联记录列表弹窗
 *
 * 用于原版 OMC 的「新增、解除绑定资金账号」「新增、解除绑定大V交易员」「解除绑定资金账户」等
 * 多对多关系维护：首列显示复选框，其余列取自关联模块 Schema 的指定字段（枚举显示为标签文案），
 * 已绑定行可预勾选 / 锁定；点击确认后由调用方读取 checkedIds() 提交绑定关系。
 */
class RelationPickerDialog : public QDialog {
    Q_OBJECT
public:
    RelationPickerDialog(const RecordSchema &schema, const QString &title,
                         const QString &subtitle, QWidget *parent = nullptr);

    /// 设置展示列（字段 key 列表；为空则使用 Schema 的表格列）
    void setColumns(const QStringList &fieldKeys);
    /// 设置候选记录；checkedIds 为预勾选编号，lockedIds 为不可取消勾选的编号
    void setRecords(const QList<QJsonObject> &records, const QString &idField,
                    const QList<qint64> &checkedIds, const QList<qint64> &lockedIds = {});
    /// 当前勾选的记录编号
    QList<qint64> checkedIds() const;
    void setPrimaryButtonText(const QString &text);
    void setSubtitle(const QString &text);
    int recordCount() const { return m_rowIds.size(); }

private slots:
    void onPrimaryClicked();
    void onRowDoubleClicked(int row, int column);

private:
    void updateActionState();

    RecordSchema m_schema;
    QStringList m_columns;
    QTableWidget *m_table = nullptr;
    QLabel *m_subtitle = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QPushButton *m_closeButton = nullptr;
    QPushButton *m_primaryButton = nullptr;
    QList<qint64> m_rowIds;
    QSet<qint64> m_lockedIds;
};
