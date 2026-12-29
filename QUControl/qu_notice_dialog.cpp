/**
* @file
* @brief 通知弹窗 QUNoticeDialog 实现：Alert 单按钮 / Confirm 双按钮，支持自动换行、左对齐与 HTML 富文本
* @author wuxw
*/

#include "qu_notice_dialog.h"

#include <QAbstractButton>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QtMath>

namespace {
// 内容文字宽度 = 卡片宽 - 左右各 24 边距（352），保证和弹窗规范同步
constexpr int kContentWidth = QUDialog::kContentWidth;

// 判断内容是否按富文本（HTML）渲染，与 QLabel 的 AutoText 判定规则一致
bool labelIsRich(const QLabel *label)
{
    const Qt::TextFormat format = label->textFormat();
    if (format == Qt::RichText)
        return true;
    if (format == Qt::PlainText)
        return false;
    return Qt::mightBeRichText(label->text());
}

// 换行 QLabel 的 sizeHint / heightForWidth 有缓存，setText 当帧不一定更新，
// 这里按内容宽度直接算出所需高度并固定，保证弹窗高度立即自适应：
//   - 纯文本：QFontMetrics::boundingRect 按词换行计算；
//   - 富文本（HTML）：QTextDocument 按内容宽度排版后取高度。
void fitLabelHeight(QLabel *label)
{
    label->ensurePolished();   // 让样式表里的 font-size 生效后再取字体
    const QMargins cm = label->contentsMargins();
    const int avail = qMax(1, kContentWidth - cm.left() - cm.right());

    int h = 0;
    if (label->text().isEmpty()) {
        h = QFontMetrics(label->font()).height();
    } else if (labelIsRich(label)) {
        QTextDocument doc;
        doc.setDefaultFont(label->font());
        doc.setDocumentMargin(0);
        doc.setHtml(label->text());
        doc.setTextWidth(avail);
        h = qCeil(doc.size().height());
    } else {
        const QFontMetrics fm(label->font());
        h = fm.boundingRect(QRect(0, 0, avail, 0),
                            Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop,
                            label->text()).height();
    }
    label->setFixedHeight(h);
    label->updateGeometry();   // setFixedHeight 不一定会通知布局，这里显式触发一次
}
}

QUNoticeDialog::QUNoticeDialog(QWidget *parent)
    : QUDialog(parent)
{
    m_acceptText = QStringLiteral("确定");
    m_cancelText = QStringLiteral("取消");

    m_contentLabel = new QLabel;
    m_contentLabel->setWordWrap(true);
    m_contentLabel->setAlignment(Qt::AlignCenter);
    m_contentLabel->setFixedWidth(kContentWidth);
    m_contentLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_contentLabel->setStyleSheet(QStringLiteral("color:#3a3a3c; font-size:13px;"));
    // 上下各放一个 stretch：短文本在标题与按钮之间垂直居中，长文本自动换行并把弹窗撑高
    contentLayout()->addStretch(1);
    contentLayout()->addWidget(m_contentLabel);
    contentLayout()->addStretch(1);
    fitLabelHeight(m_contentLabel);

    rebuildButtons();
}

void QUNoticeDialog::setMode(Mode mode)
{
    if (m_mode == mode)
        return;
    m_mode = mode;
    rebuildButtons();
    if (isVisible())
        centerOnParent();
}

QUNoticeDialog::Mode QUNoticeDialog::mode() const
{
    return m_mode;
}

void QUNoticeDialog::setContent(const QString &text)
{
    m_contentLabel->setText(text);
    fitLabelHeight(m_contentLabel);
    if (isVisible()) {
        // 文本换行行数变化 → 高度自适应，并保持居中（内部会 adjustSize）
        centerOnParent();
    }
}

QString QUNoticeDialog::content() const
{
    return m_contentLabel->text();
}

void QUNoticeDialog::setContentAlignment(Qt::Alignment alignment)
{
    // 只区分水平方向：左对齐或居中（整块文字始终垂直居中于标题与按钮之间）
    const Qt::Alignment horizontal = (alignment & Qt::AlignLeft) ? Qt::AlignLeft
                                                                  : Qt::AlignHCenter;
    m_contentAlignment = horizontal;
    m_contentLabel->setAlignment(horizontal | Qt::AlignVCenter);
}

Qt::Alignment QUNoticeDialog::contentAlignment() const
{
    return m_contentAlignment;
}

void QUNoticeDialog::setContentFormat(Qt::TextFormat format)
{
    if (m_contentFormat == format)
        return;
    m_contentFormat = format;
    m_contentLabel->setTextFormat(format);
    fitLabelHeight(m_contentLabel);
    if (isVisible())
        centerOnParent();
}

Qt::TextFormat QUNoticeDialog::contentFormat() const
{
    return m_contentFormat;
}

void QUNoticeDialog::setAcceptText(const QString &text)
{
    m_acceptText = text.isEmpty() ? QStringLiteral("确定") : text;
    if (m_acceptButton) {
        m_acceptButton->setText(m_acceptText);
        m_acceptButton->updateGeometry();
    }
}

void QUNoticeDialog::setCancelText(const QString &text)
{
    m_cancelText = text.isEmpty() ? QStringLiteral("取消") : text;
    if (m_cancelButton) {
        m_cancelButton->setText(m_cancelText);
        m_cancelButton->updateGeometry();
    }
}

QString QUNoticeDialog::acceptText() const
{
    return m_acceptText;
}

QString QUNoticeDialog::cancelText() const
{
    return m_cancelText;
}

QAbstractButton *QUNoticeDialog::acceptButton() const
{
    return m_acceptButton;
}

QAbstractButton *QUNoticeDialog::cancelButton() const
{
    return m_cancelButton;
}

void QUNoticeDialog::rebuildButtons()
{
    clearButtons();
    m_acceptButton = nullptr;
    m_cancelButton = nullptr;

    // Confirm：取消在左、主按钮在右；Alert：只有主按钮
    if (m_mode == Mode::Confirm) {
        m_cancelButton = createButton(m_cancelText, false);
        connect(m_cancelButton, &QAbstractButton::clicked, this, [this]() { reject(); });
        addButton(m_cancelButton, false);
    }

    m_acceptButton = createButton(m_acceptText, true);
    connect(m_acceptButton, &QAbstractButton::clicked, this, [this]() { accept(); });
    addButton(m_acceptButton, true);
}

void QUNoticeDialog::alert(QWidget *parent, const QString &title, const QString &content,
                           const QString &acceptText)
{
    QUNoticeDialog dlg(parent);
    dlg.setMode(Mode::Alert);
    dlg.setTitle(title);
    dlg.setContent(content);
    if (!acceptText.isEmpty())
        dlg.setAcceptText(acceptText);
    dlg.exec();
}

bool QUNoticeDialog::confirm(QWidget *parent, const QString &title, const QString &content,
                             const QString &acceptText, const QString &cancelText)
{
    QUNoticeDialog dlg(parent);
    dlg.setMode(Mode::Confirm);
    dlg.setTitle(title);
    dlg.setContent(content);
    if (!acceptText.isEmpty())
        dlg.setAcceptText(acceptText);
    if (!cancelText.isEmpty())
        dlg.setCancelText(cancelText);
    return dlg.exec() == QDialog::Accepted;
}
