/**
* @file
* @brief ChildRecordPickerDialog：一对多子记录选择弹窗（如产品下的资金账号列表，支持查看 / 修改 / 删除入口）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QDialog>
#include <QJsonObject>
#include <QList>

class QLabel;
class QPushButton;
class QTableWidget;

/**
 * @brief 关联子记录列表弹窗
 *
 * 以只读表格列出子模块记录（列取自子模块 Schema 的 inTable 字段，枚举显示为标签文案），
 * 选中一行后可触发主按钮（修改 / 删除），具体业务动作由调用方响应 primaryRequested 信号；
 * 仅查看时隐藏主按钮，只保留「关闭」。
 */
class ChildRecordPickerDialog : public QDialog {
    Q_OBJECT
public:
    ChildRecordPickerDialog(const RecordSchema &schema, const QString &title,
                            const QString &subtitle, QWidget *parent = nullptr);

    void setRecords(const QList<QJsonObject> &records);
    void setPrimaryButtonText(const QString &text);
    void setPrimaryButtonVisible(bool visible);
    void setSubtitle(const QString &text);
    qint64 selectedRecordId() const;
    int recordCount() const { return m_rowIds.size(); }

signals:
    void primaryRequested(qint64 id);

private slots:
    void onSelectionChanged();
    void onPrimaryClicked();
    void onRowDoubleClicked(int row, int column);

private:
    void updateActionState();

    RecordSchema m_schema;
    QTableWidget *m_table = nullptr;
    QLabel *m_subtitle = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QPushButton *m_closeButton = nullptr;
    QPushButton *m_primaryButton = nullptr;
    QList<qint64> m_rowIds;
};
