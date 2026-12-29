/**
* @file
* @brief 通知弹窗 QUNoticeDialog：Alert 单按钮 / Confirm 双按钮，支持自动换行、左对齐与 HTML 富文本
* @author wuxw
*/

// QUControl / QUNoticeDialog —— 通知类弹窗（Alert 单按钮 / Confirm 双按钮）
//
// 用法：
//   QUNoticeDialog dlg(parent);
//   dlg.setMode(QUNoticeDialog::Mode::Confirm);
//   dlg.setTitle("删除项目");
//   dlg.setContent("删除后无法恢复，确定要删除吗？");
//   dlg.setAcceptText("删除");
//   if (dlg.exec() == QDialog::Accepted) { ... }
//
//   // 也可以直接用静态便捷函数（阻塞式）：
//   QUNoticeDialog::alert(parent, "保存成功", "你的更改已保存到本地。");
//   if (QUNoticeDialog::confirm(parent, "删除项目", "删除后无法恢复，确定要删除吗？", "删除"))
//       ...
//
// 行为：
//   - Alert：底部只有一个主按钮（默认“确定”），点击或 Enter 后 accept()；
//   - Confirm：底部等距均分排列 [取消]  [确定]（按钮间距 == 两侧间距），
//     “取消”或 Esc（仅在启用关闭按钮时）→ reject()；
//   - 关闭按钮默认禁用，可 setCloseButtonEnabled(true) 打开；
//   - 标题默认居中，可 setTitleAlignment(Qt::AlignLeft) 改为左对齐；
//   - 内容文字支持 \n 和自动换行：弹窗宽度固定 400，高度随文本行数自适应
//     （短文本 400×200，长高比 2:1；行数变多时向下增高，比例不会超过 3:1）；
//   - 内容对齐 setContentAlignment()：默认 Qt::AlignHCenter（居中），
//     多行长文本可用 Qt::AlignLeft 改为左对齐（整块文字仍垂直居中于标题与按钮之间）；
//   - 内容格式 setContentFormat()：默认 Qt::AutoText，内容含 HTML 标签时自动按富文本渲染
//     （如 <b>加粗</b>、<span style="color:#0A84FF">彩色</span>、<ul><li>列表</li></ul> 等），
//     也可显式指定 Qt::RichText 或 Qt::PlainText（原样显示尖括号）。

#pragma once

#include "qu_dialog.h"

class QLabel;

class QUNoticeDialog : public QUDialog
{
    Q_OBJECT
public:
    enum class Mode { Alert, Confirm };
    Q_ENUM(Mode)

    explicit QUNoticeDialog(QWidget *parent = nullptr);

    void setMode(Mode mode);
    Mode mode() const;

    void setContent(const QString &text);
    QString content() const;

    // 内容文字水平对齐：Qt::AlignHCenter（默认）或 Qt::AlignLeft（多行左对齐）
    void setContentAlignment(Qt::Alignment alignment);
    Qt::Alignment contentAlignment() const;

    // 内容文字格式：Qt::AutoText（默认，自动识别 HTML）/ Qt::RichText / Qt::PlainText
    void setContentFormat(Qt::TextFormat format);
    Qt::TextFormat contentFormat() const;

    void setAcceptText(const QString &text);
    void setCancelText(const QString &text);
    QString acceptText() const;
    QString cancelText() const;

    QAbstractButton *acceptButton() const;   // Alert / Confirm 都非空
    QAbstractButton *cancelButton() const;   // 仅 Confirm 模式非空

    // 静态便捷函数（阻塞式，关闭按钮保持默认禁用）
    static void alert(QWidget *parent, const QString &title, const QString &content,
                      const QString &acceptText = QString());
    static bool confirm(QWidget *parent, const QString &title, const QString &content,
                        const QString &acceptText = QString(),
                        const QString &cancelText = QString());

private:
    void rebuildButtons();

    Mode m_mode = Mode::Alert;
    Qt::Alignment m_contentAlignment = Qt::AlignHCenter;
    Qt::TextFormat m_contentFormat = Qt::AutoText;
    QString m_acceptText;
    QString m_cancelText;
    QLabel *m_contentLabel = nullptr;
    QAbstractButton *m_acceptButton = nullptr;
    QAbstractButton *m_cancelButton = nullptr;
};
