/**
* @file
* @brief RecordTableDelegate 实现
* @author wuxw
*/

#include "view/record_table_delegate.h"

#include "model/record_table_model.h"

#include <QApplication>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QStyleOptionViewItem>

#include <cmath>

namespace {

QPainterPath starPath(qreal cx, qreal cy, qreal outerRadius, qreal innerRadius)
{
    QPainterPath path;
    for (int i = 0; i < 10; ++i) {
        const qreal radius = (i % 2 == 0) ? outerRadius : innerRadius;
        const qreal angle = -M_PI / 2.0 + i * M_PI / 5.0;
        const QPointF point(cx + radius * std::cos(angle), cy + radius * std::sin(angle));
        if (i == 0)
            path.moveTo(point);
        else
            path.lineTo(point);
    }
    path.closeSubpath();
    return path;
}

} // namespace

RecordTableDelegate::RecordTableDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void RecordTableDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                                const QModelIndex &index) const
{
    const QString key = index.data(RecordTableModel::FieldKeyRole).toString();
    const Field *field = m_schema.field(key);
    if (!field) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }

    const FieldType type = static_cast<FieldType>(index.data(RecordTableModel::FieldTypeRole).toInt());
    const bool drawBadge = type == FieldType::Bool || field->tableStyle == TableStyle::Badge;
    const bool drawStars = type == FieldType::Double && field->tableStyle == TableStyle::Stars;
    const bool drawNumber = type == FieldType::Double
        && (field->tableStyle == TableStyle::Money || field->tableStyle == TableStyle::Pnl);
    if (!drawBadge && !drawStars && !drawNumber) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }

    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text.clear();
    const QWidget *widget = opt.widget;
    QStyle *style = widget ? widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    if (drawStars) {
        paintStars(painter, opt.rect, *field, index.data(RecordTableModel::RawValueRole).toDouble(), opt);
    } else if (drawNumber) {
        paintNumber(painter, opt.rect, index.data(Qt::DisplayRole).toString(),
                    index.data(RecordTableModel::RawValueRole).toDouble(),
                    field->tableStyle == TableStyle::Pnl, opt);
    } else if (type == FieldType::Bool) {
        paintBadge(painter, opt.rect, index.data(Qt::DisplayRole).toString(),
                   index.data(RecordTableModel::RawValueRole).toBool(), opt);
    } else {
        const QString text = index.data(Qt::DisplayRole).toString();
        const int optionIndex = type == FieldType::Enum
            ? field->enumIndex(index.data(RecordTableModel::RawValueRole).toInt())
            : field->options.indexOf(text);
        QString tone;
        if (type == FieldType::Enum && optionIndex >= 0)
            tone = field->enumOptions.at(optionIndex).tone;
        paintEnumBadge(painter, opt.rect, text, optionIndex, opt, tone);
    }
    painter->restore();
}

void RecordTableDelegate::paintBadge(QPainter *painter, const QRect &rect, const QString &text,
                                     bool active, const QStyleOptionViewItem &option) const
{
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    QFont font = option.font;
    font.setPointSizeF(11.0);
    font.setWeight(QFont::DemiBold);
    painter->setFont(font);

    const QFontMetricsF metrics(font);
    const qreal pillWidth = qMax<qreal>(46.0, metrics.horizontalAdvance(text) + 22.0);
    const qreal pillHeight = 22.0;
    const QRectF pill(rect.x() + (rect.width() - pillWidth) / 2.0,
                      rect.y() + (rect.height() - pillHeight) / 2.0,
                      pillWidth, pillHeight);

    QColor background;
    QColor foreground;
    if (active) {
        background = selected ? QColor(QStringLiteral("#FFD0B5")) : QColor(QStringLiteral("#FFF1E6"));
        foreground = selected ? QColor(QStringLiteral("#9A3412")) : QColor(QStringLiteral("#B84310"));
    } else {
        background = selected ? QColor(QStringLiteral("#E4E7EC")) : QColor(QStringLiteral("#F2F4F7"));
        foreground = selected ? QColor(QStringLiteral("#475467")) : QColor(QStringLiteral("#667085"));
    }

    painter->setPen(Qt::NoPen);
    painter->setBrush(background);
    painter->drawRoundedRect(pill, pillHeight / 2.0, pillHeight / 2.0);
    painter->setPen(foreground);
    painter->drawText(pill, Qt::AlignCenter, text);
}

void RecordTableDelegate::paintEnumBadge(QPainter *painter, const QRect &rect, const QString &text,
                                         int optionIndex, const QStyleOptionViewItem &option,
                                         const QString &tone) const
{
    struct Palette {
        const char *background;
        const char *selectedBackground;
        const char *foreground;
    };
    static const Palette kPalettes[] = {
        {"#E8F1FF", "#CFE0FF", "#1D4ED8"},   // blue
        {"#FDF2FA", "#FCE7F6", "#C11574"},   // pink
        {"#E8F8EF", "#D1FADF", "#087443"},   // green
        {"#FFF4E5", "#FEDF89", "#B54708"},   // amber
        {"#F2F4F7", "#E4E7EC", "#475467"},   // gray
        {"#F4F3FF", "#EBE9FE", "#5925DC"},   // purple
        {"#FEF3F2", "#FEE4E2", "#B42318"},   // red
    };
    constexpr int paletteCount = int(sizeof(kPalettes) / sizeof(kPalettes[0]));

    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool empty = text.isEmpty();
    int paletteIndex = (empty || optionIndex < 0) ? 4 : (optionIndex % 5);
    if (tone == QLatin1String("green"))
        paletteIndex = 2;
    else if (tone == QLatin1String("amber"))
        paletteIndex = 3;
    else if (tone == QLatin1String("gray"))
        paletteIndex = 4;
    else if (tone == QLatin1String("blue"))
        paletteIndex = 0;
    else if (tone == QLatin1String("purple"))
        paletteIndex = 5;
    else if (tone == QLatin1String("red"))
        paletteIndex = 6;
    else if (tone == QLatin1String("pink"))
        paletteIndex = 1;
    Q_ASSERT(paletteIndex < paletteCount);
    const Palette &palette = kPalettes[paletteIndex];

    const QString label = empty ? QStringLiteral("—") : text;
    QFont font = option.font;
    font.setPointSizeF(11.0);
    font.setWeight(QFont::DemiBold);
    painter->setFont(font);

    const QFontMetricsF metrics(font);
    const qreal pillWidth = qMax<qreal>(46.0, metrics.horizontalAdvance(label) + 22.0);
    const qreal pillHeight = 22.0;
    const QRectF pill(rect.x() + (rect.width() - pillWidth) / 2.0,
                      rect.y() + (rect.height() - pillHeight) / 2.0,
                      pillWidth, pillHeight);

    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(QString::fromLatin1(selected ? palette.selectedBackground : palette.background)));
    painter->drawRoundedRect(pill, pillHeight / 2.0, pillHeight / 2.0);
    painter->setPen(QColor(QString::fromLatin1(palette.foreground)));
    painter->drawText(pill, Qt::AlignCenter, label);
}

void RecordTableDelegate::paintStars(QPainter *painter, const QRect &rect, const Field &field,
                                     double value, const QStyleOptionViewItem &option) const
{
    const double minimum = field.hasMinValue() ? field.minValue.toDouble() : 0.0;
    const double maximum = field.hasMaxValue() ? field.maxValue.toDouble() : 5.0;
    const double range = maximum - minimum;
    const double fraction = range > 0.0 ? qBound(0.0, (value - minimum) / range, 1.0) : 0.0;

    const int starCount = field.hasMaxValue() && minimum == 0.0
        ? qBound(1, qRound(maximum), 8)
        : 5;
    const qreal starRadius = 4.3;
    const qreal starStep = 11.0;
    const qreal starSpan = (starCount - 1) * starStep + 2.0 * starRadius;

    const QString text = QString::number(value, 'f', qBound(0, field.decimalPlaces, 9));
    QFont font = option.font;
    font.setPointSizeF(11.5);
    font.setWeight(QFont::DemiBold);
    painter->setFont(font);
    const QFontMetricsF metrics(font);
    const qreal textGap = 6.0;
    const qreal textWidth = metrics.horizontalAdvance(text);
    const qreal totalWidth = starSpan + textGap + textWidth;
    const qreal startX = rect.x() + (rect.width() - totalWidth) / 2.0;
    const qreal centerY = rect.y() + rect.height() / 2.0 + 0.5;

    const QColor baseColor = option.palette.color(QPalette::Button);
    const QColor fillColor(QStringLiteral("#F5A524"));

    auto drawAllStars = [&](const QColor &color) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        for (int i = 0; i < starCount; ++i) {
            const qreal cx = startX + starRadius + i * starStep;
            painter->drawPath(starPath(cx, centerY, starRadius, starRadius * 0.46));
        }
    };

    drawAllStars(baseColor);
    if (fraction > 0.0) {
        painter->save();
        painter->setClipRect(QRectF(startX, rect.y(), starSpan * fraction, rect.height()));
        drawAllStars(fillColor);
        painter->restore();
    }

    const bool selected = option.state.testFlag(QStyle::State_Selected);
    painter->setPen(selected ? option.palette.color(QPalette::HighlightedText)
                             : option.palette.color(QPalette::Text));
    const QRectF textRect(startX + starSpan + textGap, rect.y(), textWidth + 2.0, rect.height());
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);
}

void RecordTableDelegate::paintNumber(QPainter *painter, const QRect &rect, const QString &text,
                                      double value, bool signedValue,
                                      const QStyleOptionViewItem &option) const
{
    QFont font = option.font;
    font.setPointSizeF(11.5);
    font.setWeight(QFont::DemiBold);
    painter->setFont(font);

    const bool selected = option.state.testFlag(QStyle::State_Selected);
    QColor color = selected ? option.palette.color(QPalette::HighlightedText)
                            : option.palette.color(QPalette::Text);
    if (signedValue) {
        if (value > 0.0)
            color = QColor(QStringLiteral("#D92D20"));   // 红涨
        else if (value < 0.0)
            color = QColor(QStringLiteral("#067647"));   // 绿跌
    }
    painter->setPen(color);
    const QRect textRect = rect.adjusted(10, 0, -10, 0);
    painter->drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, text);
}

QSize RecordTableDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.setHeight(qMax(size.height(), 42));
    size.setWidth(qMax(size.width(), 72));
    return size;
}
