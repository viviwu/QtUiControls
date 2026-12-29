/**
* @file
* @brief iOS 风格开关 QUSwitch 实现：自绘轨道与滑块，160ms 滑动动画，支持禁用态与颜色定制
* @author wuxw
*/

#include "qu_switch.h"

#include <QPainter>
#include <QPropertyAnimation>
#include <QSignalBlocker>

QUSwitch::QUSwitch(QWidget *parent)
    : QAbstractButton(parent)
{
    init(false);
}

QUSwitch::QUSwitch(bool checked, QWidget *parent)
    : QAbstractButton(parent)
{
    init(checked);
}

void QUSwitch::init(bool checked)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    m_knobPos = checked ? 1.0 : 0.0;
    QAbstractButton::setChecked(checked);

    m_anim = new QPropertyAnimation(this, "knobPosition", this);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_anim->setDuration(m_duration);

    connect(this, &QAbstractButton::toggled, this, [this](bool on) {
        if (m_duration <= 0) {
            setKnobPosition(on ? 1.0 : 0.0);
            return;
        }
        m_anim->stop();
        m_anim->setDuration(m_duration);
        m_anim->setStartValue(m_knobPos);
        m_anim->setEndValue(on ? 1.0 : 0.0);
        m_anim->start();
    });

    resize(sizeHint());
}

qreal QUSwitch::knobPosition() const
{
    return m_knobPos;
}

void QUSwitch::setKnobPosition(qreal pos)
{
    m_knobPos = pos;
    update();
}

void QUSwitch::setOnColor(const QColor &color)
{
    m_onColor = color;
    update();
}

void QUSwitch::setOffColor(const QColor &color)
{
    m_offColor = color;
    update();
}

void QUSwitch::setAnimationDuration(int ms)
{
    m_duration = ms;
}

QSize QUSwitch::sizeHint() const
{
    return QSize(52, 30);
}

void QUSwitch::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    paintSwitch(p, QRectF(rect()));
}

void QUSwitch::setCheckedImmediately(bool checked)
{
    m_anim->stop();
    m_knobPos = checked ? 1.0 : 0.0;
    {
        // 屏蔽 toggled，避免触发上面连接的滑块动画（构造期不需要过渡）
        const QSignalBlocker blocker(this);
        QAbstractButton::setChecked(checked);
    }
    update();
}

void QUSwitch::paintSwitch(QPainter &p, const QRectF &rect) const
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    if (!isEnabled())
        p.setOpacity(0.45);

    const qreal radius = rect.height() / 2.0;
    const qreal margin = rect.height() / 10.0;   // 30px 高时边距 3px，滑块直径 24px

    // 轨道颜色随滑块位置从 offColor 渐变到 onColor，避免「颜色瞬间跳变、滑块还在滑」
    const qreal t = m_knobPos;
    const QColor track(qRound(m_offColor.red() + (m_onColor.red() - m_offColor.red()) * t),
                       qRound(m_offColor.green() + (m_onColor.green() - m_offColor.green()) * t),
                       qRound(m_offColor.blue() + (m_onColor.blue() - m_offColor.blue()) * t));

    p.setPen(Qt::NoPen);
    p.setBrush(track);
    p.drawRoundedRect(rect, radius, radius);

    // 滑块：白色圆，按比例在轨道内左右移动
    const qreal d = rect.height() - 2 * margin;
    const qreal travel = rect.width() - 2 * margin - d;
    p.setBrush(Qt::white);
    p.drawEllipse(QRectF(rect.left() + margin + travel * t, rect.top() + margin, d, d));
    p.restore();
}
