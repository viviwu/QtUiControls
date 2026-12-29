/**
* @file
* @brief 输入弹窗 QUInputDialog 实现：普通输入 / 登录密码 / 确认密码，含校验、错误提示与明文切换小眼睛
* @author wuxw
*/

#include "qu_input_dialog.h"

#include <QAbstractButton>
#include <QAction>
#include <QHBoxLayout>
#include <QFontMetrics>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPair>
#include <QPixmap>
#include <QStyle>
#include <QVBoxLayout>

namespace {

constexpr int kContentWidth = QUDialog::kContentWidth;   // 352 = 卡片宽 400 - 左右各 24
constexpr int kPasswordFieldWidth = 260;                 // 密码框紧凑宽度（两侧各多留 46 空白）
constexpr int kFieldHeight = 36;

// 纯代码绘制的小眼睛图标（20×20 逻辑像素），不依赖任何外部资源文件。
// crossed=false：睁眼（点击显示密码）；crossed=true：带斜线（点击隐藏密码）。
QIcon makeEyeIcon(bool crossed)
{
    QIcon icon;
    for (int dpr : {1, 2, 3}) {
        QPixmap pm(20 * dpr, 20 * dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.scale(dpr, dpr);
        p.setPen(QPen(QColor("#8E8E93"), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);

        QPainterPath eye;
        eye.moveTo(2.2, 10.0);
        eye.cubicTo(4.4, 6.5, 7.1, 4.7, 10.0, 4.7);
        eye.cubicTo(12.9, 4.7, 15.6, 6.5, 17.8, 10.0);
        eye.cubicTo(15.6, 13.5, 12.9, 15.3, 10.0, 15.3);
        eye.cubicTo(7.1, 15.3, 4.4, 13.5, 2.2, 10.0);
        eye.closeSubpath();
        p.drawPath(eye);
        p.drawEllipse(QPointF(10.0, 10.0), 2.6, 2.6);
        if (crossed)
            p.drawLine(QPointF(3.6, 3.6), QPointF(16.4, 16.4));
        p.end();
        pm.setDevicePixelRatio(dpr);
        icon.addPixmap(pm);
    }
    return icon;
}

QString editStyleSheet()
{
    return QStringLiteral(
        "QLineEdit {"
        "  border: 1px solid #D6D6DB;"
        "  border-radius: 8px;"
        "  padding: 0 10px;"
        "  background: #FFFFFF;"
        "  color: #1D1D1F;"
        "  font-size: 13px;"
        "  selection-background-color: #0A84FF;"
        "  selection-color: #FFFFFF;"
        "}"
        "QLineEdit:focus { border: 1px solid #0A84FF; }"
        "QLineEdit[quError=\"true\"] { border: 1px solid #FF3B30; }"
        "QLineEdit:disabled { background: #F5F5F7; color: #A1A1A6; }");
}

// 换行 QLabel 的 sizeHint / heightForWidth 有缓存，setText 当帧不一定更新，
// 这里直接用 QFontMetrics 按内容宽度算出换行后的高度并固定，保证弹窗高度立即自适应。
void fitLabelHeight(QLabel *label)
{
    label->ensurePolished();   // 让样式表里的 font-size 生效后再取字体
    const QFontMetrics fm(label->font());
    const QMargins cm = label->contentsMargins();
    const int avail = qMax(1, kContentWidth - cm.left() - cm.right());
    int h = fm.height();
    if (!label->text().isEmpty()) {
        h = fm.boundingRect(QRect(0, 0, avail, 0),
                            Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop,
                            label->text()).height();
    }
    label->setFixedHeight(h);
    label->updateGeometry();   // setFixedHeight 不一定会通知布局，这里显式触发一次
}

} // namespace

QUInputDialog::QUInputDialog(QWidget *parent)
    : QUDialog(parent)
{
    m_label = new QLabel;
    m_label->setWordWrap(true);
    m_label->setFixedWidth(kContentWidth);
    m_label->setStyleSheet(QStringLiteral("color:#3a3a3c; font-size:13px;"));
    fitLabelHeight(m_label);

    m_edit = new QLineEdit;
    m_edit->setFixedHeight(kFieldHeight);
    m_edit->setStyleSheet(editStyleSheet());

    m_confirmEdit = new QLineEdit;
    m_confirmEdit->setFixedHeight(kFieldHeight);
    m_confirmEdit->setStyleSheet(editStyleSheet());
    m_confirmEdit->setVisible(false);

    m_errorLabel = new QLabel;
    m_errorLabel->setFixedHeight(16);
    m_errorLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_errorLabel->setStyleSheet(QStringLiteral("color:#ff3b30; font-size:12px;"));

    // 输入框 / 错误提示水平居中（密码模式自动收窄，两侧留白对称）
    contentLayout()->addWidget(m_label);
    contentLayout()->addWidget(m_edit, 0, Qt::AlignHCenter);
    contentLayout()->addWidget(m_confirmEdit, 0, Qt::AlignHCenter);
    contentLayout()->addWidget(m_errorLabel, 0, Qt::AlignHCenter);
    updateFieldWidth();

    // 密码框右侧的小眼睛（切换明文 / 密文）
    m_eyeAction = new QAction(this);
    connect(m_eyeAction, &QAction::triggered, this, [this]() { togglePassword(m_edit); });
    m_confirmEyeAction = new QAction(this);
    connect(m_confirmEyeAction, &QAction::triggered, this, [this]() { togglePassword(m_confirmEdit); });

    // 底部按钮：取消在左、确定在右
    m_cancelButton = createButton(QStringLiteral("取消"), false);
    connect(m_cancelButton, &QAbstractButton::clicked, this, [this]() { reject(); });
    addButton(m_cancelButton, false);

    m_acceptButton = createButton(QStringLiteral("确定"), true);
    connect(m_acceptButton, &QAbstractButton::clicked, this, [this]() { accept(); });
    addButton(m_acceptButton, true);

    // 输入框里按 Enter 等同点击“确定”
    connect(m_edit, &QLineEdit::returnPressed, this, [this]() { accept(); });
    connect(m_confirmEdit, &QLineEdit::returnPressed, this, [this]() { accept(); });

    // 用户重新输入时清掉错误提示
    connect(m_edit, &QLineEdit::textChanged, this, [this]() {
        if (!m_errorLabel->text().isEmpty())
            clearError();
    });
    connect(m_confirmEdit, &QLineEdit::textChanged, this, [this]() {
        if (!m_errorLabel->text().isEmpty())
            clearError();
    });

    updateFieldAppearance();
}

// ============================================================================
// 模式与属性
// ============================================================================
void QUInputDialog::setMode(Mode mode)
{
    if (m_mode == mode)
        return;
    m_mode = mode;
    applyMode();
    if (isVisible())
        adjustSize();
}

QUInputDialog::Mode QUInputDialog::mode() const
{
    return m_mode;
}

void QUInputDialog::applyMode()
{
    clearError();
    m_edit->clear();
    m_confirmEdit->clear();
    m_confirmEdit->setVisible(m_mode == Mode::ConfirmPassword);
    updateFieldWidth();
    updateFieldAppearance();
}

void QUInputDialog::updateFieldWidth()
{
    const int w = fieldWidth();
    for (QLineEdit *edit : {m_edit, m_confirmEdit})
        edit->setFixedWidth(w);
    m_errorLabel->setFixedWidth(w);   // 错误提示与输入框左边缘对齐
    // 输入框占满内容区时说明文字左对齐（与输入框左边缘齐平）；
    // 输入框收窄居中时说明文字也居中，视觉更均衡
    m_label->setAlignment(w < kContentWidth ? Qt::AlignHCenter : Qt::AlignLeft);
}

void QUInputDialog::setFieldWidth(int width)
{
    m_fieldWidth = width > 0 ? width : 0;
    updateFieldWidth();
    if (isVisible())
        centerOnParent();
}

int QUInputDialog::fieldWidth() const
{
    if (m_fieldWidth > 0)
        return qBound(120, m_fieldWidth, kContentWidth);
    // 密码长度有限，不必占满整行：收窄到 260，两侧留白更大
    return m_mode == Mode::Normal ? kContentWidth : kPasswordFieldWidth;
}

void QUInputDialog::updateFieldAppearance()
{
    const bool password = (m_mode != Mode::Normal);
    const QList<QPair<QLineEdit *, QAction *>> fields{
        {m_edit, m_eyeAction},
        {m_confirmEdit, m_confirmEyeAction},
    };
    for (const auto &field : fields) {
        QLineEdit *edit = field.first;
        QAction *action = field.second;
        if (password) {
            edit->setEchoMode(QLineEdit::Password);
            if (m_showToggle) {
                if (!edit->actions().contains(action))
                    edit->addAction(action, QLineEdit::TrailingPosition);
            } else {
                edit->removeAction(action);
            }
        } else {
            edit->setEchoMode(QLineEdit::Normal);
            edit->removeAction(action);
        }
        // 普通模式显示清除按钮；密码模式不加，避免和“小眼睛”挤在一起
        edit->setClearButtonEnabled(!password);
    }
    updateEyeIcons();
    updatePlaceholders();
}

void QUInputDialog::updatePlaceholders()
{
    QString first = m_placeholder;
    if (first.isEmpty() && m_mode != Mode::Normal)
        first = QStringLiteral("请输入密码");
    m_edit->setPlaceholderText(first);

    QString second = m_confirmPlaceholder;
    if (second.isEmpty())
        second = QStringLiteral("请再次输入密码");
    m_confirmEdit->setPlaceholderText(second);
}

void QUInputDialog::updateEyeIcons()
{
    // QLineEdit::setEchoMode(Password) 只负责把输入显示成圆点；
    // 小眼睛是额外的“显示 / 隐藏明文”开关，图标由代码自绘，无需资源文件。
    const QIcon eyeVisible = makeEyeIcon(false);   // 当前密文 → 睁眼（点击显示密码）
    const QIcon eyeHidden = makeEyeIcon(true);     // 当前明文 → 带斜线（点击隐藏密码）
    const auto update = [](QLineEdit *edit, QAction *action,
                           const QIcon &visibleIcon, const QIcon &hiddenIcon) {
        const bool hidden = (edit->echoMode() == QLineEdit::Password);
        action->setIcon(hidden ? visibleIcon : hiddenIcon);
        action->setToolTip(hidden ? QStringLiteral("显示密码") : QStringLiteral("隐藏密码"));
    };
    update(m_edit, m_eyeAction, eyeVisible, eyeHidden);
    update(m_confirmEdit, m_confirmEyeAction, eyeVisible, eyeHidden);
}

void QUInputDialog::togglePassword(QLineEdit *edit)
{
    edit->setEchoMode(edit->echoMode() == QLineEdit::Password ? QLineEdit::Normal
                                                              : QLineEdit::Password);
    updateEyeIcons();
}

void QUInputDialog::setLabelText(const QString &text)
{
    m_label->setText(text);
    fitLabelHeight(m_label);
    if (isVisible()) {
        // 说明文字换行行数变化 → 高度自适应，并保持居中（内部会 adjustSize）
        centerOnParent();
    }
}

QString QUInputDialog::labelText() const
{
    return m_label->text();
}

void QUInputDialog::setPlaceholderText(const QString &text)
{
    m_placeholder = text;
    updatePlaceholders();
}

void QUInputDialog::setConfirmPlaceholderText(const QString &text)
{
    m_confirmPlaceholder = text;
    updatePlaceholders();
}

QString QUInputDialog::placeholderText() const
{
    return m_placeholder;
}

QString QUInputDialog::confirmPlaceholderText() const
{
    return m_confirmPlaceholder;
}

void QUInputDialog::setText(const QString &text)
{
    m_edit->setText(text);
}

QString QUInputDialog::text() const
{
    return m_edit->text();
}

QString QUInputDialog::confirmPassword() const
{
    return m_confirmEdit->text();
}

void QUInputDialog::setMinimumLength(int length)
{
    m_minLength = qMax(0, length);
}

int QUInputDialog::minimumLength() const
{
    return m_minLength;
}

void QUInputDialog::setShowPasswordToggle(bool visible)
{
    if (m_showToggle == visible)
        return;
    m_showToggle = visible;
    updateFieldAppearance();
}

bool QUInputDialog::isShowPasswordToggle() const
{
    return m_showToggle;
}

void QUInputDialog::setAcceptText(const QString &text)
{
    const QString finalText = text.isEmpty() ? QStringLiteral("确定") : text;
    if (m_acceptButton) {
        m_acceptButton->setText(finalText);
        m_acceptButton->updateGeometry();
    }
}

void QUInputDialog::setCancelText(const QString &text)
{
    const QString finalText = text.isEmpty() ? QStringLiteral("取消") : text;
    if (m_cancelButton) {
        m_cancelButton->setText(finalText);
        m_cancelButton->updateGeometry();
    }
}

QString QUInputDialog::acceptText() const
{
    return m_acceptButton ? m_acceptButton->text() : QString();
}

QString QUInputDialog::cancelText() const
{
    return m_cancelButton ? m_cancelButton->text() : QString();
}

QAbstractButton *QUInputDialog::acceptButton() const
{
    return m_acceptButton;
}

QAbstractButton *QUInputDialog::cancelButton() const
{
    return m_cancelButton;
}

// ============================================================================
// 校验
// ============================================================================
void QUInputDialog::setError(QLineEdit *field, const QString &message)
{
    m_errorLabel->setText(message);
    for (QLineEdit *edit : {m_edit, m_confirmEdit}) {
        const bool bad = (edit == field);
        if (edit->property("quError").toBool() != bad) {
            edit->setProperty("quError", bad);
            edit->style()->unpolish(edit);
            edit->style()->polish(edit);
            edit->update();
        }
    }
    if (field) {
        field->setFocus(Qt::OtherFocusReason);
        field->selectAll();
    }
}

void QUInputDialog::clearError()
{
    if (!m_errorLabel)
        return;
    m_errorLabel->clear();
    for (QLineEdit *edit : {m_edit, m_confirmEdit}) {
        if (edit->property("quError").toBool()) {
            edit->setProperty("quError", false);
            edit->style()->unpolish(edit);
            edit->style()->polish(edit);
            edit->update();
        }
    }
}

bool QUInputDialog::validate()
{
    clearError();
    const QString first = m_edit->text();

    if (m_mode == Mode::Normal) {
        if (first.trimmed().isEmpty()) {
            setError(m_edit, QStringLiteral("请输入内容"));
            return false;
        }
        return true;
    }

    // 密码模式（Password / ConfirmPassword）
    if (first.isEmpty()) {
        setError(m_edit, m_mode == Mode::ConfirmPassword ? QStringLiteral("请设置密码")
                                                         : QStringLiteral("请输入密码"));
        return false;
    }
    if (m_minLength > 0 && first.length() < m_minLength) {
        setError(m_edit, QStringLiteral("密码长度不能少于 %1 位").arg(m_minLength));
        return false;
    }

    if (m_mode == Mode::ConfirmPassword) {
        const QString second = m_confirmEdit->text();
        if (second.isEmpty()) {
            setError(m_confirmEdit, QStringLiteral("请再次输入密码"));
            return false;
        }
        if (second != first) {
            setError(m_confirmEdit, QStringLiteral("两次输入的密码不一致"));
            return false;
        }
    }
    return true;
}

void QUInputDialog::accept()
{
    if (!validate())
        return;
    QDialog::accept();
}

void QUInputDialog::showEvent(QShowEvent *event)
{
    QUDialog::showEvent(event);
    // 输入类弹窗打开时焦点应落在第一个输入框，而不是底部按钮
    m_edit->setFocus(Qt::OtherFocusReason);
    if (m_mode == Mode::Normal && !m_edit->text().isEmpty())
        m_edit->selectAll();
}

// ============================================================================
// 静态便捷函数
// ============================================================================
QString QUInputDialog::getText(QWidget *parent, const QString &title, const QString &label,
                               const QString &placeholder, const QString &initial)
{
    QUInputDialog dlg(parent);
    dlg.setMode(Mode::Normal);
    dlg.setTitle(title);
    dlg.setLabelText(label);
    if (!placeholder.isEmpty())
        dlg.setPlaceholderText(placeholder);
    if (!initial.isEmpty())
        dlg.setText(initial);
    return dlg.exec() == QDialog::Accepted ? dlg.text() : QString();
}

QString QUInputDialog::getPassword(QWidget *parent, const QString &title, const QString &label,
                                   const QString &placeholder)
{
    QUInputDialog dlg(parent);
    dlg.setMode(Mode::Password);
    dlg.setTitle(title);
    dlg.setLabelText(label);
    if (!placeholder.isEmpty())
        dlg.setPlaceholderText(placeholder);
    return dlg.exec() == QDialog::Accepted ? dlg.text() : QString();
}
