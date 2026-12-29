/**
* @file
* @brief RecordTableDelegate：按字段类型 / tableStyle 绘制布尔胶囊与星级评分的通用 Delegate
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QStyledItemDelegate>

/**
 * @brief 通用表格单元格 Delegate
 *
 * bool 字段绘制为胶囊标签（trueText / falseText），tableStyle=stars 的 double 字段绘制为星级 + 数值，
 * tableStyle=badge 的 enum 字段按选项序号取色绘制胶囊；其他字段交回默认实现。
 * Delegate 仅依赖 RecordSchema，不含任何业务字段硬编码。
 */
class RecordTableDelegate : public QStyledItemDelegate {
public:
    explicit RecordTableDelegate(QObject *parent = nullptr);

    void setSchema(const RecordSchema &schema) { m_schema = schema; }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    void paintBadge(QPainter *painter, const QRect &rect, const QString &text, bool active,
                    const QStyleOptionViewItem &option) const;
    void paintEnumBadge(QPainter *painter, const QRect &rect, const QString &text, int optionIndex,
                        const QStyleOptionViewItem &option) const;
    void paintStars(QPainter *painter, const QRect &rect, const Field &field, double value,
                    const QStyleOptionViewItem &option) const;

    RecordSchema m_schema;
};
