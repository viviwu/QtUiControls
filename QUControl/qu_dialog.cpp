/**
* @file
* @brief 无边框弹窗基类 QUDialog 实现：圆角白卡、自绘标题栏、等距均分按钮、居中定位与标题栏拖动
* @author wuxw
*/

#include "qu_dialog.h"

#include <QAbstractButton>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QStyle>
#include <QVBoxLayout>

#include <utility>

namespace {

constexpr int kTitleBarHeight = 48;
constexpr qreal kFrameRadius = 14.0;

} // namespace

// 浅色保持原白色卡片基线；宿主应用切换到暗色调色板时自动改为深色卡片
static bool quDialogIsDark(const QWidget *widget)
{
    return widget->palette().color(QPalette::Base).lightness() < 128;
}

// ============================================================================
// 内部控件：圆角卡片（弹窗本体；窗口尺寸 == 卡片尺寸，无投影、无透明外边距，只有 1px 细边框）
// ============================================================================
class QUDialogFrame : public QWidget
{
public:
    explicit QUDialogFrame(QWidget *parent = nullptr)
        : QWidget(parent)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const bool dark = quDialogIsDark(this);
        const QColor bg = dark ? palette().color(QPalette::Base) : QColor("#FFFFFF");
        p.setPen(QPen(dark ? QColor(255, 255, 255, 30) : QColor(0, 0, 0, 34), 1));
        p.setBrush(bg);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5),
                          kFrameRadius, kFrameRadius);
    }
};

// ============================================================================
// 内部控件：标题栏右上角的关闭按钮（禁用时只画浅灰 ×，不响应悬停）
// ============================================================================
class QUDialogCloseButton : public QAbstractButton
{
public:
    explicit QUDialogCloseButton(QWidget *parent = nullptr)
        : QAbstractButton(parent)
    {
        setFixedSize(24, 24);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::PointingHandCursor);
        setToolTip(QStringLiteral("关闭"));
    }

protected:
    void enterEvent(QEnterEvent *) override
    {
        m_hover = true;
        update();
    }
    void leaveEvent(QEvent *) override
    {
        m_hover = false;
        update();
    }
    void changeEvent(QEvent *event) override
    {
        if (event->type() == QEvent::EnabledChange) {
            setCursor(isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
            if (!isEnabled())
                m_hover = false;
            update();
        }
        QAbstractButton::changeEvent(event);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QRectF r = rect();
        const bool dark = quDialogIsDark(this);
        if (!isEnabled()) {
            p.setPen(QPen(dark ? QColor("#5C6578") : QColor("#D1D1D6"), 1.6, Qt::SolidLine, Qt::RoundCap));
            drawCross(p, r);
            return;
        }
        const bool active = m_hover || isDown();
        if (active) {
            p.setPen(Qt::NoPen);
            p.setBrush(dark ? (isDown() ? QColor("#3C4352") : QColor("#2E3440"))
                            : (isDown() ? QColor("#DCDCE1") : QColor("#ECECEF")));
            p.drawEllipse(r.adjusted(0.5, 0.5, -0.5, -0.5));
        }
        p.setPen(QPen(dark ? (active ? QColor("#F2F4F8") : QColor("#909AAE"))
                           : (active ? QColor("#3A3A3C") : QColor("#8E8E93")),
                      1.6, Qt::SolidLine, Qt::RoundCap));
        drawCross(p, r);
    }

private:
    static void drawCross(QPainter &p, const QRectF &r)
    {
        const QPointF c = r.center();
        const qreal h = 4.0;
        p.drawLine(QPointF(c.x() - h, c.y() - h), QPointF(c.x() + h, c.y() + h));
        p.drawLine(QPointF(c.x() + h, c.y() - h), QPointF(c.x() - h, c.y() + h));
    }

    bool m_hover = false;
};

// ============================================================================
// 内部控件：标题栏（可选左侧图标 + 标题文字 + 右上角关闭按钮）
//   默认不显示图标（无任何内置资源）；用户通过 setIcon() 主动设置后才在左侧绘制。
//   标题相对整个窗口居中（左右预留等宽），或左对齐；过长时右侧省略。
// ============================================================================
class QUDialogTitleBar : public QWidget
{
public:
    explicit QUDialogTitleBar(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        m_closeButton = new QUDialogCloseButton(this);
    }

    QAbstractButton *closeButton() const { return m_closeButton; }

    void setTitle(const QString &title)
    {
        m_title = title;
        update();
    }
    QString title() const { return m_title; }

    void setTitleAlignment(Qt::Alignment alignment)
    {
        m_align = (alignment & Qt::AlignLeft) ? Qt::AlignLeft : Qt::AlignHCenter;
        update();
    }
    Qt::Alignment titleAlignment() const { return m_align; }

    void setIcon(const QIcon &icon)
    {
        m_icon = icon;
        update();
    }
    QIcon icon() const { return m_icon; }

    void setIconVisible(bool visible)
    {
        m_iconVisible = visible;
        update();
    }
    bool isIconVisible() const { return m_iconVisible; }

protected:
    void resizeEvent(QResizeEvent *) override
    {
        m_closeButton->move(width() - 12 - m_closeButton->width(),
                            (height() - m_closeButton->height()) / 2);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);

        const qreal iconSize = 20.0;
        const bool hasIcon = m_iconVisible && !m_icon.isNull();
        const qreal leftInset = hasIcon ? (16.0 + iconSize + 10.0) : 16.0;
        const qreal rightInset = 12.0 + m_closeButton->width() + 10.0;

        if (hasIcon) {
            const QPixmap pm = m_icon.pixmap(QSize(20, 20), devicePixelRatioF());
            p.drawPixmap(QPointF(16.0, (height() - iconSize) / 2.0), pm);
        }

        QFont f = font();
        f.setPixelSize(15);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(QColor("#1D1D1F"));

        const QFontMetrics fm(f);
        if (m_align == Qt::AlignLeft) {
            const qreal avail = qMax(0.0, width() - leftInset - rightInset);
            const QString elided = fm.elidedText(m_title, Qt::ElideRight, int(avail));
            p.drawText(QRectF(leftInset, 0, avail, height()),
                       Qt::AlignLeft | Qt::AlignVCenter, elided);
        } else {
            // 居中：左右预留等宽（有图标时让出图标位置），保证标题相对整个窗口居中
            const qreal side = qMax(leftInset, rightInset);
            const qreal avail = qMax(0.0, width() - side * 2.0);
            const QString elided = fm.elidedText(m_title, Qt::ElideRight, int(avail));
            p.drawText(QRectF(side, 0, avail, height()),
                       Qt::AlignHCenter | Qt::AlignVCenter, elided);
        }
    }

private:
    QUDialogCloseButton *m_closeButton = nullptr;
    QString m_title;
    QIcon m_icon;
    Qt::Alignment m_align = Qt::AlignHCenter;
    bool m_iconVisible = true;
};

// ============================================================================
// 内部控件：弹窗按钮（Primary 蓝色主按钮 / Secondary 浅灰次按钮）
// ============================================================================
class QUDialogButton : public QAbstractButton
{
public:
    enum class Role { Primary, Secondary };

    QUDialogButton(const QString &text, Role role, QWidget *parent = nullptr)
        : QAbstractButton(parent)
        , m_role(role)
    {
        setText(text);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override
    {
        const QFontMetrics fm(buttonFont());
        return QSize(qMax(96, fm.horizontalAdvance(text()) + 44), 34);
    }

protected:
    QFont buttonFont() const
    {
        QFont f = font();
        f.setPixelSize(13);
        f.setWeight(QFont::Medium);
        return f;
    }

    void enterEvent(QEnterEvent *) override
    {
        m_hover = true;
        update();
    }
    void leaveEvent(QEvent *) override
    {
        m_hover = false;
        update();
    }
    void focusInEvent(QFocusEvent *event) override
    {
        m_showFocusRing = (event->reason() == Qt::TabFocusReason
                           || event->reason() == Qt::BacktabFocusReason);
        QAbstractButton::focusInEvent(event);
        update();
    }
    void focusOutEvent(QFocusEvent *event) override
    {
        m_showFocusRing = false;
        QAbstractButton::focusOutEvent(event);
        update();
    }
    void changeEvent(QEvent *event) override
    {
        if (event->type() == QEvent::EnabledChange || event->type() == QEvent::FontChange)
            updateGeometry();
        QAbstractButton::changeEvent(event);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

        QColor bg;
        QColor fg;
        if (m_role == Role::Primary) {
            bg = isDown() ? QColor("#006FE0") : m_hover ? QColor("#2B95FF") : QColor("#0A84FF");
            fg = QColor("#FFFFFF");
        } else if (quDialogIsDark(this)) {
            bg = isDown() ? QColor("#343B49") : m_hover ? QColor("#2F3542") : QColor("#262B36");
            fg = QColor("#D5DAE3");
        } else {
            bg = isDown() ? QColor("#DCDCE1") : m_hover ? QColor("#E9E9ED") : QColor("#F2F2F4");
            fg = QColor("#1D1D1F");
        }
        if (!isEnabled())
            p.setOpacity(0.45);

        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(r, 8.0, 8.0);

        p.setFont(buttonFont());
        p.setPen(fg);
        p.drawText(rect(), Qt::AlignCenter, text());

        // 键盘焦点环：仅在 Tab 导航时显示
        if (hasFocus() && m_showFocusRing) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(m_role == Role::Primary ? QColor(255, 255, 255, 190)
                                                  : QColor(10, 132, 255, 150),
                          2));
            p.drawRoundedRect(r.adjusted(2, 2, -2, -2), 6.0, 6.0);
        }
    }

private:
    Role m_role;
    bool m_hover = false;
    bool m_showFocusRing = false;
};

// ============================================================================
// QUDialog
// ============================================================================
QUDialog::QUDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);

    // 尺寸规范：宽度固定 400（< 480），最小高度 200 → 长高比 ≤ 2:1（接近 2:1）；
    // 内容文字换行变多时，高度由布局自适应增长（adjustSize / showEvent 中生效）。
    setFixedWidth(kCardWidth);
    setMinimumHeight(kCardMinHeight);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);   // 窗口尺寸 = 卡片尺寸，没有任何透明外边距
    outer->setSpacing(0);

    m_frame = new QUDialogFrame(this);
    outer->addWidget(m_frame);

    auto *frameLayout = new QVBoxLayout(m_frame);
    frameLayout->setContentsMargins(0, 0, 0, 0);
    frameLayout->setSpacing(0);

    m_titleBar = new QUDialogTitleBar(m_frame);
    m_titleBar->setFixedHeight(kTitleBarHeight);
    m_titleBar->installEventFilter(this);
    frameLayout->addWidget(m_titleBar);

    m_content = new QWidget(m_frame);
    m_contentLayout = new QVBoxLayout(m_content);
    m_contentLayout->setContentsMargins(24, 8, 24, 0);
    m_contentLayout->setSpacing(10);
    frameLayout->addWidget(m_content, 1);   // 多余高度给内容区（短文本垂直居中，长文本自适应）

    m_buttonBar = new QWidget(m_frame);
    m_buttonLayout = new QHBoxLayout(m_buttonBar);
    // 左右边距归零、间距归零：由 [stretch, btn, stretch, btn, ..., stretch] 等分，
    // 按钮之间的间距 == 按钮到卡片左右边缘的间距（视觉上完全均分）。
    m_buttonLayout->setContentsMargins(0, 18, 0, 22);
    m_buttonLayout->setSpacing(0);
    m_buttonLayout->addStretch(1);
    frameLayout->addWidget(m_buttonBar);

    // 默认无标题图标（不预置任何图标资源，由使用方通过 setIcon() 主动设置）；
    // 标题居中 / 关闭按钮禁用
    m_titleBar->setTitleAlignment(Qt::AlignHCenter);
    connect(m_titleBar->closeButton(), &QAbstractButton::clicked, this, [this]() { reject(); });
    setCloseButtonEnabled(false);
}

QUDialog::~QUDialog() = default;

void QUDialog::setTitle(const QString &title)
{
    m_titleBar->setTitle(title);
    setWindowTitle(title);
}

QString QUDialog::title() const
{
    return m_titleBar->title();
}

void QUDialog::setTitleAlignment(Qt::Alignment alignment)
{
    m_titleBar->setTitleAlignment(alignment);
}

Qt::Alignment QUDialog::titleAlignment() const
{
    return m_titleBar->titleAlignment();
}

void QUDialog::setIcon(const QIcon &icon)
{
    m_titleBar->setIcon(icon);
    setWindowIcon(icon);
}

QIcon QUDialog::icon() const
{
    return m_titleBar->icon();
}

void QUDialog::setIconVisible(bool visible)
{
    m_titleBar->setIconVisible(visible);
}

bool QUDialog::isIconVisible() const
{
    return m_titleBar->isIconVisible();
}

void QUDialog::setCloseButtonEnabled(bool enabled)
{
    m_closeEnabled = enabled;
    m_titleBar->closeButton()->setEnabled(enabled);
}

bool QUDialog::isCloseButtonEnabled() const
{
    return m_closeEnabled;
}

QAbstractButton *QUDialog::closeButton() const
{
    return m_titleBar->closeButton();
}

void QUDialog::addButton(QAbstractButton *button, bool isDefault)
{
    if (!button)
        return;
    // 布局结构固定为 [stretch, btn, stretch, btn, ..., stretch]，各 stretch 等权重，
    // 保证所有按钮等距分布，且按钮间距 == 两侧间距。
    m_buttons.append(button);
    rebuildButtonLayout();
    if (isDefault)
        setDefaultButton(button);
}

void QUDialog::clearButtons()
{
    while (QLayoutItem *item = m_buttonLayout->takeAt(0))
        delete item;   // 只移除布局项，按钮在下面统一销毁
    const QList<QAbstractButton *> old = m_buttons;
    m_buttons.clear();
    m_defaultButton = nullptr;
    for (QAbstractButton *button : old) {
        button->hide();
        button->deleteLater();
    }
    m_buttonLayout->addStretch(1);
}

void QUDialog::rebuildButtonLayout()
{
    // 只重排布局项，不销毁按钮（按钮归本弹窗所有）
    while (QLayoutItem *item = m_buttonLayout->takeAt(0))
        delete item;
    m_buttonLayout->addStretch(1);
    for (QAbstractButton *button : std::as_const(m_buttons)) {
        m_buttonLayout->addWidget(button);
        m_buttonLayout->addStretch(1);
    }
}

void QUDialog::setDefaultButton(QAbstractButton *button)
{
    m_defaultButton = button;
    if (button)
        button->setFocus(Qt::OtherFocusReason);
}

QAbstractButton *QUDialog::defaultButton() const
{
    return m_defaultButton;
}

QAbstractButton *QUDialog::createButton(const QString &text, bool primary, QWidget *parent)
{
    return new QUDialogButton(text, primary ? QUDialogButton::Role::Primary
                                            : QUDialogButton::Role::Secondary,
                              parent);
}

QWidget *QUDialog::contentWidget() const
{
    return m_content;
}

QVBoxLayout *QUDialog::contentLayout() const
{
    return m_contentLayout;
}

QHBoxLayout *QUDialog::buttonLayout() const
{
    return m_buttonLayout;
}

void QUDialog::centerOnParent()
{
    // 宽度固定 400；高度按内容自适应，但不低于 kCardMinHeight（保证长高比 ≤ 2:1）。
    // 换行 QLabel 的高度变化是通过异步 LayoutRequest 生效的（QWidgetItemV2 有缓存），
    // 这里手动把内容控件的变化通知到外框布局并同步派发 LayoutRequest，确保下面拿到最新高度。
    if (m_content) {
        m_content->updateGeometry();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        m_content->updateGeometry();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    }
    int targetHeight = sizeHint().height();
    if (QLayout *l = layout()) {
        l->invalidate();
        const int hfw = l->totalHeightForWidth(kCardWidth);
        if (hfw > 0)
            targetHeight = hfw;
    }
    targetHeight = qMax(targetHeight, kCardMinHeight);
    if (size() != QSize(kCardWidth, targetHeight))
        resize(kCardWidth, targetHeight);
    const QSize s = size();

    QRect area;
    QWidget *anchor = parentWidget() ? parentWidget()->window() : nullptr;
    if (anchor && anchor->isVisible()) {
        area = anchor->frameGeometry();
    } else {
        QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        if (screen)
            area = screen->availableGeometry();
    }
    if (!area.isValid())
        return;
    move(area.center().x() - s.width() / 2, area.center().y() - s.height() / 2);
}

void QUDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    if (!m_centered) {
        m_centered = true;
        centerOnParent();
    }
}

void QUDialog::hideEvent(QHideEvent *event)
{
    // 下次再显示时重新居中
    m_centered = false;
    m_dragging = false;
    QDialog::hideEvent(event);
}

void QUDialog::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        // 关闭按钮禁用时 Esc 也不关闭，必须点底部按钮
        if (m_closeEnabled)
            reject();
        event->accept();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (m_defaultButton && m_defaultButton->isEnabled()) {
            m_defaultButton->click();
            event->accept();
            return;
        }
        break;
    default:
        break;
    }
    QDialog::keyPressEvent(event);
}

bool QUDialog::eventFilter(QObject *watched, QEvent *event)
{
    // 按住标题栏拖动无边框窗口
    if (watched == m_titleBar) {
        switch (event->type()) {
        case QEvent::MouseButtonPress: {
            auto *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton) {
                m_dragging = true;
                m_dragOffset = me->globalPosition().toPoint() - frameGeometry().topLeft();
                return true;
            }
            break;
        }
        case QEvent::MouseMove: {
            auto *me = static_cast<QMouseEvent *>(event);
            if (m_dragging && (me->buttons() & Qt::LeftButton)) {
                move(me->globalPosition().toPoint() - m_dragOffset);
                return true;
            }
            break;
        }
        case QEvent::MouseButtonRelease:
            m_dragging = false;
            break;
        default:
            break;
        }
    }
    return QDialog::eventFilter(watched, event);
}
