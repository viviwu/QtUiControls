/**
* @file
* @brief QUControl 弹窗系列（QUNoticeDialog / QUInputDialog）示例程序，支持离屏截图与程序化自测
* @author wuxw
*/

// QUControl 弹窗组件 Demo：QUNoticeDialog / QUInputDialog
// 构建：cmake --build build --target DialogDemo
// 运行：./build/DialogDemo
// 截图：./build/DialogDemo --dialog <name> --shot <path>
//        name: alert | alert-closable | alert-left | alert-icon | alert-long |
//              alert-multiline-left | alert-rich | confirm | input | password |
//              password-closable | password-error | confirm-password
// 自测：./build/DialogDemo --autotest

#include <QAbstractButton>
#include <QApplication>
#include <QCursor>
#include <QDebug>
#include <QDialog>
#include <QEventLoop>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QStyle>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <memory>

#include "qu_input_dialog.h"
#include "qu_notice_dialog.h"

namespace {

// ============================================================================
// 弹窗工厂：按钮和截图模式共用同一套配置
// ============================================================================
QUNoticeDialog *makeAlert(QWidget *parent, bool closable = false, bool leftTitle = false)
{
    auto *dlg = new QUNoticeDialog(parent);
    dlg->setMode(QUNoticeDialog::Mode::Alert);
    dlg->setTitle(QStringLiteral("保存成功"));
    dlg->setContent(QStringLiteral("你的更改已保存到本地。"));
    dlg->setAcceptText(QStringLiteral("知道了"));
    dlg->setCloseButtonEnabled(closable);
    if (leftTitle)
        dlg->setTitleAlignment(Qt::AlignLeft);
    return dlg;
}

QUNoticeDialog *makeConfirm(QWidget *parent, bool closable = false)
{
    auto *dlg = new QUNoticeDialog(parent);
    dlg->setMode(QUNoticeDialog::Mode::Confirm);
    dlg->setTitle(QStringLiteral("删除项目"));
    dlg->setContent(QStringLiteral("删除后无法恢复，确定要删除「项目周报」吗？"));
    dlg->setCancelText(QStringLiteral("取消"));
    dlg->setAcceptText(QStringLiteral("删除"));
    dlg->setCloseButtonEnabled(closable);
    return dlg;
}

// 带标题图标的 Alert：演示 setIcon() 入口（图标由使用方提供，组件本身不预置资源）
QUNoticeDialog *makeIconAlert(QWidget *parent)
{
    auto *dlg = makeAlert(parent);
    dlg->setTitle(QStringLiteral("提示"));
    dlg->setContent(QStringLiteral("标题栏图标由使用方通过 setIcon() 设置，组件默认不带图标。"));
    dlg->setIcon(dlg->style()->standardIcon(QStyle::SP_MessageBoxInformation));
    return dlg;
}

// 长文本 Alert：演示内容自动换行 + 弹窗高度自适应
QUNoticeDialog *makeLongAlert(QWidget *parent)
{
    auto *dlg = new QUNoticeDialog(parent);
    dlg->setMode(QUNoticeDialog::Mode::Alert);
    dlg->setTitle(QStringLiteral("同步完成"));
    dlg->setContent(QStringLiteral(
        "本次共同步 128 个文件，其中 3 个文件因网络中断未能上传，已加入待重试队列。\n"
        "你可以在「设置 → 同步记录」中查看详细日志，或稍后点击「立即重试」继续上传。\n"
        "如果多次重试仍然失败，请检查网络连接是否正常，或联系管理员协助处理。"));
    dlg->setAcceptText(QStringLiteral("知道了"));
    return dlg;
}

// 多行左对齐 Alert：演示长文本从左到右排版（非居中）
QUNoticeDialog *makeLeftContentAlert(QWidget *parent)
{
    auto *dlg = new QUNoticeDialog(parent);
    dlg->setMode(QUNoticeDialog::Mode::Alert);
    dlg->setTitle(QStringLiteral("同步报告"));
    dlg->setContentAlignment(Qt::AlignLeft);
    dlg->setContent(QStringLiteral(
        "本次同步共发现 3 个问题：\n"
        "1. 有 3 个文件因网络中断未能上传；\n"
        "2. 2 个文件名包含非法字符，已被跳过；\n"
        "3. 1 个文件夹没有写入权限。\n"
        "你可以在「设置 → 同步记录」中查看详细日志。"));
    dlg->setAcceptText(QStringLiteral("知道了"));
    return dlg;
}

// HTML 富文本 Alert：演示加粗、彩色、列表、小字号说明的渲染效果
QUNoticeDialog *makeRichAlert(QWidget *parent)
{
    auto *dlg = new QUNoticeDialog(parent);
    dlg->setMode(QUNoticeDialog::Mode::Alert);
    dlg->setTitle(QStringLiteral("同步完成"));
    dlg->setContentAlignment(Qt::AlignLeft);   // 富文本 / 列表通常左对齐更自然
    dlg->setContent(QStringLiteral(
        "<p style=\"margin:0 0 6px 0;\"><b>同步完成</b>，本次共处理 "
        "<span style=\"color:#0A84FF; font-weight:600;\">128</span> 个文件。</p>"
        "<p style=\"margin:0 0 4px 0;\">以下 <b style=\"color:#FF9500;\">3 个文件</b> "
        "因网络中断未能上传：</p>"
        "<ul style=\"margin-top:0; margin-bottom:6px;\">"
        "<li>项目周报.docx</li>"
        "<li>设计稿-v3.sketch</li>"
        "<li>预算表.xlsx</li>"
        "</ul>"
        "<p style=\"margin:0; color:#8E8E93; font-size:12px;\">"
        "已加入待重试队列，可在「设置 → 同步记录」中查看详细日志。</p>"));
    dlg->setAcceptText(QStringLiteral("知道了"));
    return dlg;
}

QUInputDialog *makeNormalInput(QWidget *parent)
{
    auto *dlg = new QUInputDialog(parent);
    dlg->setMode(QUInputDialog::Mode::Normal);
    dlg->setTitle(QStringLiteral("重命名"));
    dlg->setLabelText(QStringLiteral("请输入新的名称"));
    dlg->setPlaceholderText(QStringLiteral("例如：项目周报"));
    dlg->setText(QStringLiteral("项目周报"));
    return dlg;
}

QUInputDialog *makePasswordInput(QWidget *parent, bool closable = false)
{
    auto *dlg = new QUInputDialog(parent);
    dlg->setMode(QUInputDialog::Mode::Password);
    dlg->setTitle(QStringLiteral("登录验证"));
    dlg->setLabelText(QStringLiteral("请输入登录密码"));
    dlg->setPlaceholderText(QStringLiteral("请输入密码"));
    dlg->setMinimumLength(6);
    dlg->setCloseButtonEnabled(closable);
    return dlg;
}

QUInputDialog *makeConfirmPasswordInput(QWidget *parent)
{
    auto *dlg = new QUInputDialog(parent);
    dlg->setMode(QUInputDialog::Mode::ConfirmPassword);
    dlg->setTitle(QStringLiteral("设置密码"));
    dlg->setLabelText(QStringLiteral("请设置新密码，长度不少于 6 位"));
    dlg->setPlaceholderText(QStringLiteral("请输入密码"));
    dlg->setConfirmPlaceholderText(QStringLiteral("请再次输入密码"));
    dlg->setMinimumLength(6);
    return dlg;
}

QDialog *createDialogByName(const QString &name, QWidget *parent)
{
    if (name == QLatin1String("alert"))
        return makeAlert(parent);
    if (name == QLatin1String("alert-closable"))
        return makeAlert(parent, true);
    if (name == QLatin1String("alert-left"))
        return makeAlert(parent, false, true);
    if (name == QLatin1String("alert-icon"))
        return makeIconAlert(parent);
    if (name == QLatin1String("confirm"))
        return makeConfirm(parent);
    if (name == QLatin1String("alert-long"))
        return makeLongAlert(parent);
    if (name == QLatin1String("alert-multiline-left"))
        return makeLeftContentAlert(parent);
    if (name == QLatin1String("alert-rich"))
        return makeRichAlert(parent);
    if (name == QLatin1String("input"))
        return makeNormalInput(parent);
    if (name == QLatin1String("password") || name == QLatin1String("password-error"))
        return makePasswordInput(parent);
    if (name == QLatin1String("password-closable"))
        return makePasswordInput(parent, true);
    if (name == QLatin1String("confirm-password"))
        return makeConfirmPasswordInput(parent);
    return nullptr;
}

// ============================================================================
// 自测辅助
// ============================================================================
int g_passed = 0;
int g_failed = 0;

void check(bool ok, const QString &name)
{
    if (ok) {
        ++g_passed;
        qInfo().noquote() << "  PASS" << name;
    } else {
        ++g_failed;
        qInfo().noquote() << "  FAIL" << name;
    }
}

void spin(int ms = 30)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

int runAutoTest(QWidget *host)
{
    qInfo().noquote() << "===== QUControl 弹窗 autotest =====";
    g_passed = 0;
    g_failed = 0;

    // 1. 基础属性
    {
        QUNoticeDialog dlg(host);
        check(dlg.windowFlags().testFlag(Qt::FramelessWindowHint), "无边框窗口");
        check(dlg.testAttribute(Qt::WA_TranslucentBackground), "透明背景（仅圆角外侧透明）");
        check(dlg.mode() == QUNoticeDialog::Mode::Alert, "默认 Alert 模式");
        check(!dlg.isCloseButtonEnabled() && !dlg.closeButton()->isEnabled(), "关闭按钮默认禁用");
        check(dlg.titleAlignment() == Qt::AlignHCenter, "标题默认居中");
        check(dlg.icon().isNull() && dlg.isIconVisible(), "默认无标题图标（不预置图标资源）");
        dlg.setIcon(dlg.style()->standardIcon(QStyle::SP_MessageBoxInformation));
        check(!dlg.icon().isNull() && !dlg.windowIcon().isNull(),
              "setIcon() 设置标题图标并同步 windowIcon");
        dlg.setIcon(QIcon());
        check(dlg.icon().isNull(), "setIcon(QIcon()) 恢复无图标");
        dlg.setTitleAlignment(Qt::AlignLeft);
        check(dlg.titleAlignment() == Qt::AlignLeft, "标题可设置左对齐");
        check(dlg.acceptButton() != nullptr && dlg.cancelButton() == nullptr, "Alert 只有确定按钮");
    }

    // 2. Alert：Esc 无效、Enter 触发默认按钮
    {
        QUNoticeDialog dlg(host);
        dlg.setTitle(QStringLiteral("提示"));
        dlg.setContent(QStringLiteral("内容"));
        dlg.show();
        spin();
        check(dlg.isVisible(), "Alert 正常显示");
        check(dlg.defaultButton() == dlg.acceptButton(), "Alert 默认按钮为确定按钮");

        QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(&dlg, &esc);
        spin();
        check(dlg.isVisible(), "关闭按钮禁用时 Esc 不关闭");

        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(&dlg, &enter);
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Accepted,
              "Enter 触发默认按钮 → Accepted");
    }

    // 3. Alert：点击确定
    {
        QUNoticeDialog dlg(host);
        dlg.show();
        spin();
        dlg.acceptButton()->click();
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Accepted, "点击确定按钮 → Accepted");
    }

    // 4. Confirm：取消 / 确定（同一个实例可重复弹出）
    {
        QUNoticeDialog dlg(host);
        dlg.setMode(QUNoticeDialog::Mode::Confirm);
        dlg.setTitle(QStringLiteral("删除"));
        dlg.setContent(QStringLiteral("确定删除吗？"));
        dlg.show();
        spin();
        check(dlg.cancelButton() != nullptr && dlg.acceptButton() != nullptr,
              "Confirm 有取消 / 确定两个按钮");
        check(dlg.defaultButton() == dlg.acceptButton(), "Confirm 默认按钮为确定按钮");

        dlg.cancelButton()->click();
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Rejected, "点击取消 → Rejected");

        dlg.show();
        spin();
        dlg.acceptButton()->click();
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Accepted, "点击确定 → Accepted");
    }

    // 5. 关闭按钮启用：Esc / 点击关闭按钮
    {
        QUNoticeDialog dlg(host);
        dlg.setCloseButtonEnabled(true);
        dlg.show();
        spin();
        check(dlg.closeButton()->isEnabled(), "setCloseButtonEnabled(true) 后关闭按钮可点击");

        QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(&dlg, &esc);
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Rejected,
              "启用关闭后 Esc → Rejected");

        dlg.show();
        spin();
        dlg.closeButton()->click();
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Rejected,
              "点击关闭按钮 → Rejected");
    }

    // 6. 普通输入校验
    {
        QUInputDialog dlg(host);
        dlg.setMode(QUInputDialog::Mode::Normal);
        dlg.setTitle(QStringLiteral("重命名"));
        dlg.setLabelText(QStringLiteral("请输入名称"));
        dlg.show();
        spin();
        const QList<QLineEdit *> edits = dlg.findChildren<QLineEdit *>();
        check(!edits.isEmpty() && dlg.focusWidget() == edits.at(0), "输入弹窗显示时焦点在第一个输入框");
        dlg.accept();
        spin();
        check(dlg.isVisible(), "普通模式：空内容不通过校验");
        dlg.setText(QStringLiteral("   "));
        dlg.accept();
        spin();
        check(dlg.isVisible(), "普通模式：纯空白不通过校验");
        dlg.setText(QStringLiteral("新名称"));
        dlg.accept();
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Accepted && dlg.text() == QStringLiteral("新名称"),
              "普通模式：有内容 → Accepted 且 text() 正确");
    }

    // 7. 密码模式校验
    {
        QUInputDialog dlg(host);
        dlg.setMode(QUInputDialog::Mode::Password);
        dlg.setMinimumLength(6);
        dlg.setTitle(QStringLiteral("登录验证"));
        dlg.setLabelText(QStringLiteral("请输入登录密码"));
        dlg.show();
        spin();
        dlg.accept();
        spin();
        check(dlg.isVisible(), "密码模式：空密码不通过校验");
        dlg.setText(QStringLiteral("12345"));
        dlg.accept();
        spin();
        check(dlg.isVisible(), "密码模式：长度不足 6 位不通过校验");
        dlg.setText(QStringLiteral("123456"));
        dlg.accept();
        spin();
        check(!dlg.isVisible() && dlg.result() == QDialog::Accepted
                  && dlg.text() == QStringLiteral("123456"),
              "密码模式：长度满足 → Accepted");
    }

    // 7b. 密码模式输入框宽度：紧凑 260 居中，两侧留白对称
    {
        QUInputDialog dlg(host);
        dlg.setMode(QUInputDialog::Mode::Normal);
        dlg.show();
        spin();
        QLineEdit *first = dlg.findChildren<QLineEdit *>().value(0);
        check(dlg.fieldWidth() == QUDialog::kContentWidth && first
                  && first->width() == QUDialog::kContentWidth,
              QStringLiteral("普通输入：输入框占满内容区 352（%1）").arg(first ? first->width() : -1));
        dlg.close();
        spin();

        dlg.setMode(QUInputDialog::Mode::Password);
        dlg.show();
        spin();
        first = dlg.findChildren<QLineEdit *>().value(0);
        const int x = first ? first->mapTo(&dlg, QPoint(0, 0)).x() : -1;
        check(dlg.fieldWidth() == 260 && first && first->width() == 260,
              QStringLiteral("密码模式：输入框收窄为 260（%1）").arg(first ? first->width() : -1));
        check(x == (dlg.width() - 260) / 2 && (dlg.width() - x - 260) == x,
              QStringLiteral("密码框水平居中，两侧留白对称（左 %1 / 右 %2）")
                  .arg(x).arg(dlg.width() - x - 260));

        dlg.setFieldWidth(200);
        spin();
        first = dlg.findChildren<QLineEdit *>().value(0);
        check(dlg.fieldWidth() == 200 && first && first->width() == 200, "setFieldWidth(200) 生效");
        dlg.setFieldWidth(0);
        spin();
        check(dlg.fieldWidth() == 260, "setFieldWidth(0) 恢复密码模式自动宽度 260");
        dlg.close();
        spin();

        dlg.setMode(QUInputDialog::Mode::ConfirmPassword);
        dlg.show();
        spin();
        const QList<QLineEdit *> both = dlg.findChildren<QLineEdit *>();
        check(both.size() == 2 && both.at(0)->width() == 260 && both.at(1)->width() == 260,
              "确认密码模式：两个输入框同样为 260 宽");
        dlg.close();
        spin();
    }

    // 8. 确认密码模式
    {
        QUInputDialog dlg(host);
        dlg.setMode(QUInputDialog::Mode::ConfirmPassword);
        dlg.setMinimumLength(6);
        dlg.setTitle(QStringLiteral("设置密码"));
        dlg.setLabelText(QStringLiteral("请设置新密码"));
        dlg.show();
        spin();
        const QList<QLineEdit *> edits = dlg.findChildren<QLineEdit *>();
        check(edits.size() == 2, "确认密码模式有 2 个输入框");
        QLineEdit *confirmEdit = edits.size() >= 2 ? edits.at(1) : nullptr;

        dlg.setText(QStringLiteral("123456"));
        dlg.accept();
        spin();
        check(dlg.isVisible(), "确认密码为空不通过校验");

        if (confirmEdit) {
            confirmEdit->setText(QStringLiteral("123457"));
            dlg.accept();
            spin();
            check(dlg.isVisible(), "两次密码不一致不通过校验");

            confirmEdit->setText(QStringLiteral("123456"));
            dlg.accept();
            spin();
            check(!dlg.isVisible() && dlg.result() == QDialog::Accepted
                      && dlg.text() == QStringLiteral("123456")
                      && dlg.confirmPassword() == QStringLiteral("123456"),
                  "两次密码一致 → Accepted");
        }
    }

    // 9. 居中：父窗口 / 屏幕
    {
        QUNoticeDialog dlg(host);
        dlg.show();
        spin();
        const QPoint pCenter = host->frameGeometry().center();
        const QPoint dCenter = dlg.frameGeometry().center();
        check(qAbs(pCenter.x() - dCenter.x()) <= 1 && qAbs(pCenter.y() - dCenter.y()) <= 1,
              QStringLiteral("有父窗口时居中于父窗口（父 %1,%2 / 弹窗 %3,%4）")
                  .arg(pCenter.x()).arg(pCenter.y()).arg(dCenter.x()).arg(dCenter.y()));
        dlg.close();
        spin();
    }
    {
        QUNoticeDialog dlg(nullptr);
        dlg.show();
        spin();
        QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        const QPoint sCenter = screen->availableGeometry().center();
        const QPoint dCenter = dlg.frameGeometry().center();
        check(qAbs(sCenter.x() - dCenter.x()) <= 1 && qAbs(sCenter.y() - dCenter.y()) <= 1,
              QStringLiteral("无父窗口时居中于屏幕（屏幕 %1,%2 / 弹窗 %3,%4）")
                  .arg(sCenter.x()).arg(sCenter.y()).arg(dCenter.x()).arg(dCenter.y()));
        dlg.close();
        spin();
    }

    // 10. 尺寸规范：宽 400（< 480），长高比接近 2:1 且不超过 3:1；按钮等距均分
    {
        QUNoticeDialog dlg(host);
        dlg.setMode(QUNoticeDialog::Mode::Confirm);
        dlg.setTitle(QStringLiteral("删除项目"));
        dlg.setContent(QStringLiteral("删除后无法恢复，确定要删除「项目周报」吗？"));
        dlg.show();
        spin();
        check(dlg.width() == QUDialog::kCardWidth && dlg.width() < 480,
              QStringLiteral("弹窗宽度固定 400（< 480）：%1").arg(dlg.width()));
        check(dlg.height() == QUDialog::kCardMinHeight && dlg.width() == 2 * dlg.height(),
              QStringLiteral("短文本弹窗 %1×%2，长高比正好 2:1")
                  .arg(dlg.width()).arg(dlg.height()));

        QAbstractButton *cancel = dlg.cancelButton();
        QAbstractButton *accept = dlg.acceptButton();
        const QRect cg(cancel->mapTo(&dlg, QPoint(0, 0)), cancel->size());
        const QRect ag(accept->mapTo(&dlg, QPoint(0, 0)), accept->size());
        const int leftGap = cg.left();
        const int midGap = ag.left() - cg.right() - 1;
        const int rightGap = dlg.width() - ag.right() - 1;
        check(qAbs(leftGap - midGap) <= 1 && qAbs(rightGap - midGap) <= 1 && midGap >= 60,
              QStringLiteral("按钮等距均分：左 %1 / 中 %2 / 右 %3")
                  .arg(leftGap).arg(midGap).arg(rightGap));
        dlg.close();
        spin();
    }
    {
        // 输入类弹窗内容更高，宽度仍为 400，长高比同样 ≤ 3:1
        QUInputDialog dlg(host);
        dlg.setMode(QUInputDialog::Mode::ConfirmPassword);
        dlg.setLabelText(QStringLiteral("请设置新密码，长度不少于 6 位"));
        dlg.show();
        spin();
        const double ratio = double(dlg.width()) / double(dlg.height());
        check(dlg.width() == QUDialog::kCardWidth && ratio <= 3.0 && dlg.height() >= QUDialog::kCardMinHeight,
              QStringLiteral("输入弹窗 %1×%2，长高比 %3 ≤ 3:1")
                  .arg(dlg.width()).arg(dlg.height()).arg(ratio, 0, 'f', 2));
        dlg.close();
        spin();
    }

    // 11. 内容文字自动换行 + 弹窗高度自适应
    {
        QUNoticeDialog dlg(host);
        dlg.setTitle(QStringLiteral("同步完成"));
        dlg.setContent(QStringLiteral("你的更改已保存到本地。"));
        dlg.show();
        spin();
        const int shortHeight = dlg.height();
        QLabel *label = dlg.findChild<QLabel *>();
        const int singleLineLabelHeight = label ? label->height() : 0;

        dlg.setContent(QStringLiteral(
            "本次共同步 128 个文件，其中 3 个文件因网络中断未能上传，已加入待重试队列。\n"
            "你可以在「设置 → 同步记录」中查看详细日志，或稍后点击「立即重试」继续上传。"));
        spin();
        check(dlg.width() == QUDialog::kCardWidth, "长文本不撑宽弹窗（宽度仍为 400）");
        check(label && label->wordWrap() && label->height() > singleLineLabelHeight,
              QStringLiteral("长文本自动换行（标签高度 %1 → %2）")
                  .arg(singleLineLabelHeight).arg(label ? label->height() : -1));
        check(dlg.height() > shortHeight && dlg.height() > QUDialog::kCardMinHeight,
              QStringLiteral("弹窗高度自适应文本（%1 → %2）").arg(shortHeight).arg(dlg.height()));
        const double ratio = double(dlg.width()) / double(dlg.height());
        check(ratio <= 3.0, QStringLiteral("长文本弹窗长高比 %1 仍 ≤ 3:1").arg(ratio, 0, 'f', 2));

        dlg.setContent(QStringLiteral("你的更改已保存到本地。"));
        spin();
        check(dlg.height() == QUDialog::kCardMinHeight,
              QStringLiteral("文本变回一行后高度回落为 200（%1）").arg(dlg.height()));
        dlg.close();
        spin();
    }

    // 12. 内容对齐（默认居中 / 可设左对齐）与 HTML 富文本
    {
        QUNoticeDialog dlg(host);
        QLabel *label = dlg.findChild<QLabel *>();
        check(dlg.contentAlignment() == Qt::AlignHCenter, "内容默认居中对齐");
        dlg.setContentAlignment(Qt::AlignLeft);
        check(dlg.contentAlignment() == Qt::AlignLeft && label && (label->alignment() & Qt::AlignLeft),
              "setContentAlignment(AlignLeft) → 多行左对齐");

        auto *leftDlg = makeLeftContentAlert(host);
        leftDlg->show();
        spin();
        check(leftDlg->width() == QUDialog::kCardWidth && leftDlg->height() > QUDialog::kCardMinHeight,
              QStringLiteral("多行左对齐弹窗尺寸 %1×%2，高度自适应")
                  .arg(leftDlg->width()).arg(leftDlg->height()));
        leftDlg->close();
        delete leftDlg;
        spin();
    }
    {
        QUNoticeDialog dlg(host);
        check(dlg.contentFormat() == Qt::AutoText, "内容格式默认 AutoText");
        QLabel *label = dlg.findChild<QLabel *>();

        dlg.setTitle(QStringLiteral("同步完成"));
        dlg.setContent(QStringLiteral(
            "<p style=\"margin:0 0 6px 0;\"><b>同步完成</b>，共处理 "
            "<span style=\"color:#0A84FF;\">128</span> 个文件。</p>"
            "<ul style=\"margin-top:0; margin-bottom:6px;\">"
            "<li>项目周报.docx</li><li>设计稿-v3.sketch</li><li>预算表.xlsx</li></ul>"
            "<p style=\"margin:0; color:#8E8E93; font-size:12px;\">已加入待重试队列。</p>"));
        dlg.show();
        spin();
        check(label && Qt::mightBeRichText(label->text()) && label->textFormat() == Qt::AutoText,
              "含 HTML 标签的内容按富文本渲染（AutoText 自动识别）");
        check(dlg.width() == QUDialog::kCardWidth, "富文本不撑宽弹窗（宽度仍为 400）");
        check(dlg.height() > QUDialog::kCardMinHeight,
              QStringLiteral("富文本弹窗高度随内容自适应：%1×%2").arg(dlg.width()).arg(dlg.height()));
        check(double(dlg.width()) / double(dlg.height()) <= 3.0, "富文本弹窗长高比仍 ≤ 3:1");
        if (label) {
            QTextDocument doc;
            doc.setDefaultFont(label->font());
            doc.setDocumentMargin(0);
            doc.setHtml(label->text());
            doc.setTextWidth(QUDialog::kContentWidth);
            const int need = qCeil(doc.size().height());
            check(label->height() >= need,
                  QStringLiteral("富文本标签高度 %1 ≥ 排版高度 %2（不裁切）").arg(label->height()).arg(need));
        }

        dlg.setContentFormat(Qt::PlainText);
        spin();
        check(dlg.contentFormat() == Qt::PlainText && label && label->textFormat() == Qt::PlainText,
              "setContentFormat(PlainText) 生效");
        dlg.setContent(QStringLiteral("纯文本 <b>不解析</b>"));
        spin();
        check(dlg.height() == QUDialog::kCardMinHeight,
              QStringLiteral("切回纯文本单行后高度回落为 200（%1）").arg(dlg.height()));
        dlg.close();
        spin();
    }

    // 13. 输入模式切换会清空内容
    {
        QUInputDialog dlg(host);
        dlg.setText(QStringLiteral("abc"));
        dlg.setMode(QUInputDialog::Mode::Password);
        check(dlg.text().isEmpty(), "切换模式会清空输入");
        dlg.setText(QStringLiteral("secret"));
        dlg.setMode(QUInputDialog::Mode::Normal);
        check(dlg.text().isEmpty(), "再次切换模式同样清空输入");
    }

    qInfo().noquote() << QStringLiteral("===== 结果：%1 passed, %2 failed =====")
                             .arg(g_passed).arg(g_failed);
    return g_failed;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    const QStringList args = app.arguments();

    // ---------- 截图模式：--dialog <name> --shot <path> ----------
    const int shotIdx = args.indexOf(QStringLiteral("--shot"));
    const int dialogIdx = args.indexOf(QStringLiteral("--dialog"));
    if (shotIdx > 0 && shotIdx + 1 < args.size() && dialogIdx > 0 && dialogIdx + 1 < args.size()) {
        const QString path = args.at(shotIdx + 1);
        const QString name = args.at(dialogIdx + 1);

        QWidget host;
        host.resize(760, 520);
        host.setObjectName(QStringLiteral("shotHost"));
        host.setStyleSheet(QStringLiteral("#shotHost { background:#dfe3ea; }"));
        host.show();

        QDialog *dlg = createDialogByName(name, &host);
        if (!dlg) {
            qWarning().noquote() << "unknown dialog:" << name;
            return 2;
        }
        dlg->show();
        if (name == QLatin1String("password-error")) {
            if (auto *input = qobject_cast<QUInputDialog *>(dlg)) {
                input->setText(QStringLiteral("12345"));
                input->accept();   // 触发校验失败：红色提示 + 红框 + 聚焦
            }
        }

        QTimer::singleShot(400, &app, [&]() {
            const QPixmap shot = dlg->grab();
            QPixmap canvas(shot.size());
            canvas.fill(QColor("#F2F2F7"));   // 浅灰底，便于观察圆角与细边框
            QPainter p(&canvas);
            p.drawPixmap(0, 0, shot);
            p.end();
            canvas.save(path);
            qInfo().noquote() << "saved screenshot:" << path << canvas.width() << "x" << canvas.height()
                              << "| dialog size:" << dlg->size()
                              << "| parent center:" << host.frameGeometry().center()
                              << "| dialog center:" << dlg->frameGeometry().center();
            app.quit();
        });
        return app.exec();
    }

    // ---------- 演示主窗口 ----------
    QWidget window;
    window.setWindowTitle(QStringLiteral("QUControl 弹窗组件 Demo"));
    window.setFixedWidth(640);

    auto *root = new QVBoxLayout(&window);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(14);

    auto *result = new QLabel(QStringLiteral("最近结果：—"));
    result->setWordWrap(true);
    result->setStyleSheet(QStringLiteral("color:#8e8e93; font-size:12px;"));
    auto setResult = [result](const QString &text) {
        result->setText(QStringLiteral("最近结果：") + text);
        qInfo().noquote() << "result:" << text;
    };

    // 1. 通知弹窗
    auto *g1 = new QGroupBox(QStringLiteral("通知弹窗 QUNoticeDialog"));
    auto *grid1 = new QGridLayout(g1);
    grid1->setHorizontalSpacing(10);
    grid1->setVerticalSpacing(8);

    auto *btnAlert = new QPushButton(QStringLiteral("Alert（单按钮）"));
    auto *btnConfirm = new QPushButton(QStringLiteral("Confirm（双按钮）"));
    auto *btnClosable = new QPushButton(QStringLiteral("启用关闭按钮"));
    auto *btnLeft = new QPushButton(QStringLiteral("标题左对齐"));
    auto *btnStatic = new QPushButton(QStringLiteral("静态 confirm()"));
    auto *btnLong = new QPushButton(QStringLiteral("长文本（自动换行）"));
    auto *btnLeftContent = new QPushButton(QStringLiteral("多行左对齐"));
    auto *btnRich = new QPushButton(QStringLiteral("HTML 富文本"));
    auto *btnIcon = new QPushButton(QStringLiteral("带标题图标（setIcon）"));

    grid1->addWidget(btnAlert, 0, 0);
    grid1->addWidget(btnConfirm, 0, 1);
    grid1->addWidget(btnClosable, 1, 0);
    grid1->addWidget(btnLeft, 1, 1);
    grid1->addWidget(btnStatic, 2, 0);
    grid1->addWidget(btnLong, 2, 1);
    grid1->addWidget(btnLeftContent, 3, 0);
    grid1->addWidget(btnRich, 3, 1);
    grid1->addWidget(btnIcon, 4, 0);
    root->addWidget(g1);

    QObject::connect(btnAlert, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeAlert(&window));
        const int r = dlg->exec();
        setResult(QStringLiteral("Alert → %1")
                      .arg(r == QDialog::Accepted ? QStringLiteral("知道了（Accepted）")
                                                  : QStringLiteral("被关闭（Rejected）")));
    });
    QObject::connect(btnConfirm, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeConfirm(&window));
        const int r = dlg->exec();
        setResult(QStringLiteral("Confirm → %1")
                      .arg(r == QDialog::Accepted ? QStringLiteral("删除（Accepted）")
                                                  : QStringLiteral("取消（Rejected）")));
    });
    QObject::connect(btnClosable, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeAlert(&window, true));
        dlg->setTitle(QStringLiteral("启用关闭按钮"));
        dlg->setContent(QStringLiteral("右上角关闭按钮可用：点击它或按 Esc 都会以 Rejected 关闭。"));
        const int r = dlg->exec();
        setResult(QStringLiteral("启用关闭按钮 → %1")
                      .arg(r == QDialog::Accepted ? QStringLiteral("知道了（Accepted）")
                                                  : QStringLiteral("关闭（Rejected）")));
    });
    QObject::connect(btnLeft, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeAlert(&window, false, true));
        dlg->setTitle(QStringLiteral("标题左对齐"));
        dlg->setContent(QStringLiteral("setTitleAlignment(Qt::AlignLeft)：标题靠左显示。"));
        const int r = dlg->exec();
        setResult(QStringLiteral("标题左对齐 → %1")
                      .arg(r == QDialog::Accepted ? QStringLiteral("知道了（Accepted）")
                                                  : QStringLiteral("被关闭（Rejected）")));
    });
    QObject::connect(btnIcon, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeIconAlert(&window));
        const int r = dlg->exec();
        setResult(QStringLiteral("带标题图标 → %1")
                      .arg(r == QDialog::Accepted ? QStringLiteral("知道了（Accepted）")
                                                  : QStringLiteral("被关闭（Rejected）")));
    });
    QObject::connect(btnStatic, &QPushButton::clicked, &window, [&]() {
        const bool ok = QUNoticeDialog::confirm(
            &window, QStringLiteral("删除项目"),
            QStringLiteral("删除后无法恢复，确定要删除「项目周报」吗？"),
            QStringLiteral("删除"), QStringLiteral("取消"));
        setResult(QStringLiteral("静态 confirm() → %1")
                      .arg(ok ? QStringLiteral("确定（true）") : QStringLiteral("取消（false）")));
    });
    QObject::connect(btnLong, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeLongAlert(&window));
        const int r = dlg->exec();
        setResult(QStringLiteral("长文本 Alert → %1（尺寸 %2×%3）")
                      .arg(r == QDialog::Accepted ? QStringLiteral("知道了")
                                                  : QStringLiteral("被关闭"))
                      .arg(dlg->width()).arg(dlg->height()));
    });
    QObject::connect(btnLeftContent, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeLeftContentAlert(&window));
        const int r = dlg->exec();
        setResult(QStringLiteral("多行左对齐 → %1（尺寸 %2×%3）")
                      .arg(r == QDialog::Accepted ? QStringLiteral("知道了")
                                                  : QStringLiteral("被关闭"))
                      .arg(dlg->width()).arg(dlg->height()));
    });
    QObject::connect(btnRich, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUNoticeDialog>(makeRichAlert(&window));
        const int r = dlg->exec();
        setResult(QStringLiteral("HTML 富文本 → %1（尺寸 %2×%3）")
                      .arg(r == QDialog::Accepted ? QStringLiteral("知道了")
                                                  : QStringLiteral("被关闭"))
                      .arg(dlg->width()).arg(dlg->height()));
    });

    // 2. 输入弹窗
    auto *g2 = new QGroupBox(QStringLiteral("输入弹窗 QUInputDialog"));
    auto *grid2 = new QGridLayout(g2);
    grid2->setHorizontalSpacing(10);
    grid2->setVerticalSpacing(8);

    auto *btnNormal = new QPushButton(QStringLiteral("普通输入"));
    auto *btnPassword = new QPushButton(QStringLiteral("登录密码"));
    auto *btnConfirmPwd = new QPushButton(QStringLiteral("确认密码（二次确认）"));
    auto *btnGetText = new QPushButton(QStringLiteral("静态 getText()"));

    grid2->addWidget(btnNormal, 0, 0);
    grid2->addWidget(btnPassword, 0, 1);
    grid2->addWidget(btnConfirmPwd, 1, 0);
    grid2->addWidget(btnGetText, 1, 1);
    root->addWidget(g2);

    QObject::connect(btnNormal, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUInputDialog>(makeNormalInput(&window));
        if (dlg->exec() == QDialog::Accepted)
            setResult(QStringLiteral("普通输入 → ") + dlg->text());
        else
            setResult(QStringLiteral("普通输入 → 已取消"));
    });
    QObject::connect(btnPassword, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUInputDialog>(makePasswordInput(&window));
        if (dlg->exec() == QDialog::Accepted)
            setResult(QStringLiteral("登录密码 → 通过，长度 %1 位（不打印明文）").arg(dlg->text().length()));
        else
            setResult(QStringLiteral("登录密码 → 已取消"));
    });
    QObject::connect(btnConfirmPwd, &QPushButton::clicked, &window, [&]() {
        auto dlg = std::unique_ptr<QUInputDialog>(makeConfirmPasswordInput(&window));
        if (dlg->exec() == QDialog::Accepted)
            setResult(QStringLiteral("确认密码 → 设置成功，长度 %1 位").arg(dlg->text().length()));
        else
            setResult(QStringLiteral("确认密码 → 已取消"));
    });
    QObject::connect(btnGetText, &QPushButton::clicked, &window, [&]() {
        const QString s = QUInputDialog::getText(&window, QStringLiteral("新建文件夹"),
                                                 QStringLiteral("文件夹名称"),
                                                 QStringLiteral("未命名文件夹"));
        setResult(QStringLiteral("静态 getText() → %1")
                      .arg(s.isEmpty() ? QStringLiteral("已取消") : s));
    });

    root->addStretch();
    root->addWidget(result);

    window.resize(window.width(), window.sizeHint().height());
    window.show();

    // 只给 --dialog 不给 --shot：直接打开该弹窗（用于真机观察 / 调试）
    if (dialogIdx > 0 && dialogIdx + 1 < args.size() && shotIdx < 0) {
        const QString name = args.at(dialogIdx + 1);
        QTimer::singleShot(300, &window, [&]() {
            QDialog *dlg = createDialogByName(name, &window);
            if (!dlg) {
                qWarning().noquote() << "unknown dialog:" << name;
                return;
            }
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->show();
            qInfo().noquote() << "opened:" << name
                              << "| host:" << window.frameGeometry()
                              << "| dialog:" << dlg->frameGeometry();
        });
    }

    // 只给 --shot 不给 --dialog：截演示主窗口
    if (shotIdx > 0 && shotIdx + 1 < args.size() && dialogIdx < 0) {
        const QString shotPath = args.at(shotIdx + 1);
        QTimer::singleShot(400, &window, [&]() {
            const QPixmap pixmap = window.grab();
            pixmap.save(shotPath);
            qInfo().noquote() << "saved screenshot:" << shotPath
                              << pixmap.width() << "x" << pixmap.height();
            app.quit();
        });
    }

    if (args.contains(QStringLiteral("--autotest"))) {
        QTimer::singleShot(120, &window, [&]() {
            const int failed = runAutoTest(&window);
            app.exit(failed ? 1 : 0);
        });
    }

    return app.exec();
}
