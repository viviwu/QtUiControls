/**
* @file
* @brief 带标题文字的开关 QUSwitchButton 实现：复用 QUSwitch 绘制开关，自绘标题并支持左右排版
* @author wuxw
*/

#include "qu_switch_button.h"

#include <QFontMetrics>
#include <QPainter>

QUSwitchButton::QUSwitchButton(QWidget *parent)
    : QUSwitch(parent)
{
    // 横向允许被布局拉宽（文字仍靠开关一侧对齐），纵向保持开关的自然高度
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

QUSwitchButton::QUSwitchButton(const QString &text, bool checked, QWidget *parent)
    : QUSwitch(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setText(text);
    if (checked)
        setCheckedImmediately(true);   // 构造期直接置位，不播放滑块动画
    resize(sizeHint());
}

QUSwitchButton::TextPosition QUSwitchButton::textPosition() const
{
    return m_textPosition;
}

void QUSwitchButton::setTextPosition(TextPosition pos)
{
    if (m_textPosition == pos)
        return;
    m_textPosition = pos;
    update();
}

int QUSwitchButton::textSpacing() const
{
    return m_textSpacing;
}

void QUSwitchButton::setTextSpacing(int spacing)
{
    spacing = qMax(0, spacing);
    if (m_textSpacing == spacing)
        return;
    m_textSpacing = spacing;
    updateGeometry();
    update();
}

QColor QUSwitchButton::textColor() const
{
    return m_textColor;
}

void QUSwitchButton::setTextColor(const QColor &color)
{
    if (m_textColor == color)
        return;
    m_textColor = color;
    update();
}

QSize QUSwitchButton::sizeHint() const
{
    const QSize sw = QUSwitch::sizeHint();
    if (text().isEmpty())
        return sw;

    const QFontMetrics fm = fontMetrics();
    return QSize(sw.width() + m_textSpacing + fm.horizontalAdvance(text()),
                 qMax(sw.height(), fm.height()));
}

void QUSwitchButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QRectF r(rect());

    // 开关区域固定为 QUSwitch 默认尺寸 52×30，垂直居中，靠左或靠右
    const QSize sw = QUSwitch::sizeHint();
    const qreal swW = qMin<qreal>(sw.width(), r.width());
    const qreal swH = sw.height();

    QRectF switchRect;
    QRectF textRect;
    if (m_textPosition == TextRight) {
        switchRect = QRectF(r.left(), r.center().y() - swH / 2.0, swW, swH);
        const qreal textLeft = switchRect.right() + m_textSpacing;
        textRect = QRectF(textLeft, r.top(), qMax<qreal>(0.0, r.right() - textLeft), r.height());
    } else {
        switchRect = QRectF(r.right() - swW, r.center().y() - swH / 2.0, swW, swH);
        const qreal textRight = switchRect.left() - m_textSpacing;
        textRect = QRectF(r.left(), r.top(), qMax<qreal>(0.0, textRight - r.left()), r.height());
    }

    paintSwitch(p, switchRect);

    if (text().isEmpty())
        return;

    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setPen(isEnabled() ? m_textColor : QColor(0xa1, 0xa1, 0xa6));

    // 宽度不够时右侧省略，避免文字压到开关或溢出控件；
    // 注意 elidedText 在「正好放得下」时仍可能判定为超出（中英文混排的自然宽度有零头），
    // 所以先用 horizontalAdvance 做精确判断，放得下就原样绘制
    const QFontMetrics fm = fontMetrics();
    const int textWidth = qRound(textRect.width());
    const QString shown = fm.horizontalAdvance(text()) <= textWidth
                              ? text()
                              : fm.elidedText(text(), Qt::ElideRight, textWidth);
    const Qt::Alignment align = (m_textPosition == TextRight ? Qt::AlignLeft : Qt::AlignRight)
                                | Qt::AlignVCenter;
    p.drawText(textRect, int(align), shown);
}
