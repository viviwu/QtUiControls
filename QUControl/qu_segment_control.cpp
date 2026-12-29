/**
* @file
* @brief iOS 风格分段控件 QUSegmentControl 实现：自绘分段、滑块动画、键盘与鼠标交互
* @author wuxw
*/

#include "qu_segment_control.h"

#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>

namespace {
QColor mixColor(const QColor &a, const QColor &b, qreal t)
{
    t = qBound(0.0, t, 1.0);
    return QColor(qRound(a.red() + (b.red() - a.red()) * t),
                  qRound(a.green() + (b.green() - a.green()) * t),
                  qRound(a.blue() + (b.blue() - a.blue()) * t));
}

// 轨道/滑块与边缘的留白，按高度等比（32px 高时为 2px）
qreal innerInset(const QRectF &track)
{
    return qMax(2.0, track.height() * 0.0625);
}
} // namespace

QUSegmentControl::QUSegmentControl(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);

    m_anim = new QPropertyAnimation(this, "thumbPosition", this);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_anim->setDuration(m_duration);
}

// ============================================================================
// 分段管理
// ============================================================================
void QUSegmentControl::addSegment(const QString &text)
{
    insertSegment(m_segments.size(), text);
}

void QUSegmentControl::insertSegment(int index, const QString &text)
{
    index = qBound(0, index, int(m_segments.size()));
    m_segments.insert(index, text);

    // 插在当前选中项之前（或当前位置），选中项右移一位，保持选中的还是原来那一段
    if (m_current >= index) {
        m_current += 1;
        if (m_thumbPos >= 0)
            m_thumbPos = m_current;
        emit currentChanged(m_current);
    }
    updateGeometry();
    update();
}

void QUSegmentControl::removeSegment(int index)
{
    if (index < 0 || index >= m_segments.size())
        return;
    m_segments.removeAt(index);

    if (index == m_current) {
        m_anim->stop();
        m_current = -1;
        m_thumbPos = -1.0;
        emit currentChanged(-1);
    } else if (index < m_current) {
        m_current -= 1;
        if (m_thumbPos >= 0)
            m_thumbPos = m_current;
        emit currentChanged(m_current);
    }
    updateGeometry();
    update();
}

void QUSegmentControl::clear()
{
    if (m_segments.isEmpty())
        return;
    m_anim->stop();
    m_segments.clear();
    const bool hadSelection = m_current != -1;
    m_current = -1;
    m_thumbPos = -1.0;
    if (hadSelection)
        emit currentChanged(-1);
    updateGeometry();
    update();
}

int QUSegmentControl::count() const
{
    return int(m_segments.size());
}

QString QUSegmentControl::segmentText(int index) const
{
    return (index >= 0 && index < m_segments.size()) ? m_segments.at(index) : QString();
}

void QUSegmentControl::setSegmentText(int index, const QString &text)
{
    if (index < 0 || index >= m_segments.size() || m_segments.at(index) == text)
        return;
    m_segments[index] = text;
    updateGeometry();
    update();
}

// ============================================================================
// 选中项
// ============================================================================
int QUSegmentControl::currentIndex() const
{
    return m_current;
}

QString QUSegmentControl::currentText() const
{
    return (m_current >= 0 && m_current < m_segments.size()) ? m_segments.at(m_current)
                                                             : QString();
}

void QUSegmentControl::setCurrentIndex(int index)
{
    if (index < -1 || index >= m_segments.size() || index == m_current)
        return;
    m_current = index;
    if (index < 0) {
        m_anim->stop();
        m_thumbPos = -1.0;
        update();
    } else {
        animateThumbTo(index);
    }
    emit currentChanged(index);
}

qreal QUSegmentControl::thumbPosition() const
{
    return m_thumbPos;
}

void QUSegmentControl::setThumbPosition(qreal pos)
{
    m_thumbPos = pos;
    update();
}

void QUSegmentControl::setAnimationDuration(int ms)
{
    m_duration = qMax(0, ms);
}

void QUSegmentControl::animateThumbTo(qreal target)
{
    // 之前没有选中项（滑块不可见）时直接出现，不做滑动
    if (m_duration <= 0 || m_thumbPos < 0) {
        m_anim->stop();
        m_thumbPos = target;
        update();
        return;
    }
    m_anim->stop();
    m_anim->setDuration(m_duration);
    m_anim->setStartValue(m_thumbPos);
    m_anim->setEndValue(target);
    m_anim->start();
}

// ============================================================================
// 几何
// ============================================================================
QSize QUSegmentControl::sizeHint() const
{
    const QFontMetrics fm(font());
    int maxTextWidth = 0;
    for (const QString &s : m_segments)
        maxTextWidth = qMax(maxTextWidth, fm.horizontalAdvance(s));
    const int segWidth = qMax(56, maxTextWidth + 28);
    const int width = m_segments.isEmpty() ? 120 : segWidth * int(m_segments.size()) + 2;
    return QSize(width, 32);
}

QRectF QUSegmentControl::trackRect() const
{
    // 留出 0.5px 给 1px 描边，避免边缘被裁掉一半
    return QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
}

QRectF QUSegmentControl::segmentRect(int index) const
{
    if (m_segments.isEmpty() || index < 0 || index >= m_segments.size())
        return QRectF();
    const QRectF track = trackRect();
    const qreal inset = innerInset(track);
    const qreal segW = (track.width() - 2 * inset) / m_segments.size();
    return QRectF(track.left() + inset + index * segW, track.top() + inset,
                  segW, track.height() - 2 * inset);
}

QRectF QUSegmentControl::thumbRect() const
{
    if (m_segments.isEmpty() || m_thumbPos < 0)
        return QRectF();
    const QRectF track = trackRect();
    const qreal inset = innerInset(track);
    const qreal segW = (track.width() - 2 * inset) / m_segments.size();
    return QRectF(track.left() + inset + m_thumbPos * segW, track.top() + inset,
                  segW, track.height() - 2 * inset);
}

// ============================================================================
// 绘制
// ============================================================================
void QUSegmentControl::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (!isEnabled())
        p.setOpacity(0.45);

    const QRectF track = trackRect();
    const qreal trackRadius = track.height() * 0.28;

    // 1. 轨道：iOS 的 rgba(118,118,128,0.12)，浅色背景下再补一圈很淡的描边
    p.setPen(QPen(QColor(0, 0, 0, 16), 1));
    p.setBrush(QColor(118, 118, 128, 31));
    p.drawRoundedRect(track, trackRadius, trackRadius);

    // 2. 分隔线：选中段两侧不画（与 iOS 一致），滑块动画中跟随 qRound(thumbPos)
    const int active = m_thumbPos < 0 ? -1 : qRound(m_thumbPos);
    p.setPen(QPen(QColor(60, 60, 67, 46), 1));
    for (int i = 1; i < m_segments.size(); ++i) {
        if (i == active || i - 1 == active)
            continue;
        const qreal x = segmentRect(i).left();
        const qreal pad = height() * 0.22;
        p.drawLine(QPointF(x, pad), QPointF(x, height() - pad));
    }

    // 3. 选中滑块：白色圆角矩形 + 两层半透明投影
    const QRectF thumb = thumbRect();
    if (!thumb.isEmpty()) {
        const qreal thumbRadius = thumb.height() * 0.28;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 14));
        p.drawRoundedRect(thumb.translated(0, 1.5).adjusted(-0.5, -0.5, 0.5, 0.5),
                          thumbRadius + 0.5, thumbRadius + 0.5);
        p.setBrush(QColor(0, 0, 0, 10));
        p.drawRoundedRect(thumb.translated(0, 2.5).adjusted(-0.5, -0.5, 0.5, 1.0),
                          thumbRadius + 1.0, thumbRadius + 1.0);
        p.setBrush(Qt::white);
        p.setPen(QPen(QColor(0, 0, 0, 10), 1));
        p.drawRoundedRect(thumb.adjusted(0.5, 0.5, -0.5, -0.5),
                          thumbRadius - 0.5, thumbRadius - 0.5);
    }

    // 4. 文字：离滑块越近颜色越深，滑动过程中有渐变过渡；选中项加粗
    for (int i = 0; i < m_segments.size(); ++i) {
        const QRectF seg = segmentRect(i);
        const qreal t = m_thumbPos < 0 ? 0.0 : qBound(0.0, 1.0 - qAbs(i - m_thumbPos), 1.0);
        QFont f = font();
        if (i == m_current)
            f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(mixColor(QColor("#6e6e73"), QColor("#1d1d1f"), t));
        const QFontMetrics fm(f);
        const QString elided = fm.elidedText(m_segments.at(i), Qt::ElideRight,
                                             qMax(0, int(seg.width()) - 8));
        p.drawText(seg, Qt::AlignCenter, elided);
    }

    // 5. 键盘焦点环：只在 Tab 键导航获得焦点时画（鼠标点击、窗口初始激活都不画）
    if (hasFocus() && m_showFocusRing) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(10, 132, 255, 170), 2));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), trackRadius, trackRadius);
    }
}

// ============================================================================
// 交互
// ============================================================================
void QUSegmentControl::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || m_segments.isEmpty()) {
        QWidget::mousePressEvent(event);
        return;
    }
    if (m_showFocusRing) {
        m_showFocusRing = false;
        update();
    }
    const QRectF track = trackRect();
    const qreal inset = innerInset(track);
    const qreal segW = (track.width() - 2 * inset) / m_segments.size();
    int index = int((event->position().x() - track.left() - inset) / segW);
    index = qBound(0, index, int(m_segments.size()) - 1);
    setCurrentIndex(index);
    event->accept();
}

void QUSegmentControl::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Left:
    case Qt::Key_Right: {
        if (m_segments.isEmpty())
            break;
        const int step = event->key() == Qt::Key_Left ? -1 : 1;
        // 没有选中项时：右键选第一段，左键选最后一段
        int next = m_current < 0 ? (step > 0 ? 0 : int(m_segments.size()) - 1)
                                 : m_current + step;
        if (next >= 0 && next < m_segments.size())
            setCurrentIndex(next);
        event->accept();
        return;
    }
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

void QUSegmentControl::focusInEvent(QFocusEvent *event)
{
    m_showFocusRing = (event->reason() == Qt::TabFocusReason
                       || event->reason() == Qt::BacktabFocusReason);
    QWidget::focusInEvent(event);
    update();
}

void QUSegmentControl::focusOutEvent(QFocusEvent *event)
{
    m_showFocusRing = false;
    QWidget::focusOutEvent(event);
    update();
}

void QUSegmentControl::changeEvent(QEvent *event)
{
    switch (event->type()) {
    case QEvent::EnabledChange:
    case QEvent::StyleChange:
        update();
        break;
    case QEvent::FontChange:
        updateGeometry();
        update();
        break;
    default:
        break;
    }
    QWidget::changeEvent(event);
}
