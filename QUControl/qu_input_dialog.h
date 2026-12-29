/**
* @file
* @brief 输入弹窗 QUInputDialog：普通输入 / 登录密码 / 确认密码，含校验与明文切换小眼睛
* @author wuxw
*/

// QUControl / QUInputDialog —— 输入类弹窗（普通输入 / 登录密码 / 确认密码二次确认）
//
// 用法：
//   QUInputDialog dlg(parent);
//   dlg.setMode(QUInputDialog::Mode::ConfirmPassword);
//   dlg.setTitle("设置密码");
//   dlg.setLabelText("请设置新密码，长度不少于 6 位");
//   dlg.setMinimumLength(6);
//   if (dlg.exec() == QDialog::Accepted) {
//       const QString pwd = dlg.text();   // 密码原文（密码模式下等价于 password()）
//   }
//
//   // 静态便捷函数（阻塞式）
//   const QString name = QUInputDialog::getText(parent, "新建文件夹", "文件夹名称", "未命名文件夹");
//   const QString pwd  = QUInputDialog::getPassword(parent, "登录验证", "请输入登录密码");
//
// 模式：
//   - Normal          ：一个普通输入框（带清除按钮）
//   - Password        ：一个密码输入框（圆点回显，右侧小眼睛可切换明文）
//   - ConfirmPassword ：密码框 + “请再次输入密码”确认框，两者必须一致
//
// 校验（点击确定 / 按 Enter 时执行，失败则在输入框下方显示红色提示并聚焦出错字段，不关闭弹窗）：
//   - Normal：内容不能为空（纯空白视为空）；
//   - Password：不能为空；setMinimumLength(n) 后长度不得小于 n（默认 0，只校验非空）；
//   - ConfirmPassword：两次都不能为空、长度满足、且两次输入完全一致。
//
// 宽度：普通输入模式的输入框占满内容区（352，说明文字左对齐）；
//       密码模式（Password / ConfirmPassword）的输入框收窄为 260 并水平居中
//       （密码长度有限，两侧留白更大，说明文字同步居中），可用 setFieldWidth() 自定义。
//
// 其余行为（无边框、标题栏、关闭按钮默认禁用、居中父窗口等）继承自 QUDialog。

#pragma once

#include "qu_dialog.h"

class QAction;
class QLabel;
class QLineEdit;

class QUInputDialog : public QUDialog
{
    Q_OBJECT
public:
    enum class Mode { Normal, Password, ConfirmPassword };
    Q_ENUM(Mode)

    explicit QUInputDialog(QWidget *parent = nullptr);

    // 切换模式会清空已输入内容并清除错误提示
    void setMode(Mode mode);
    Mode mode() const;

    void setLabelText(const QString &text);        // 输入框上方的说明文字
    QString labelText() const;

    void setPlaceholderText(const QString &text);  // 第一个输入框占位符
    void setConfirmPlaceholderText(const QString &text);
    QString placeholderText() const;
    QString confirmPlaceholderText() const;

    void setText(const QString &text);             // 预填第一个输入框
    QString text() const;                          // 第一个输入框内容（密码模式下为密码原文）
    QString confirmPassword() const;               // 二次确认框内容

    void setMinimumLength(int length);             // 密码最短长度，默认 0（只校验非空）
    int minimumLength() const;

    // 密码框右侧小眼睛（切换明文），默认 true；图标由代码自绘，不依赖资源文件
    void setShowPasswordToggle(bool visible);
    bool isShowPasswordToggle() const;

    // 输入框宽度（水平居中，两侧留白对称）。
    // 默认自动：普通输入模式占满内容区 352；密码模式（Password / ConfirmPassword）
    // 用紧凑宽度 260（密码长度有限，不必那么长，两侧留白更大）。
    // 传入 > 0 的像素值可强制所有模式使用指定宽度；传 0 恢复自动。
    void setFieldWidth(int width);
    int fieldWidth() const;

    void setAcceptText(const QString &text);
    void setCancelText(const QString &text);
    QString acceptText() const;
    QString cancelText() const;

    QAbstractButton *acceptButton() const;
    QAbstractButton *cancelButton() const;

    // 校验通过才 accept()；失败则显示错误提示并聚焦对应输入框
    void accept() override;

    // 静态便捷函数（阻塞式）
    static QString getText(QWidget *parent, const QString &title, const QString &label,
                           const QString &placeholder = QString(),
                           const QString &initial = QString());
    static QString getPassword(QWidget *parent, const QString &title, const QString &label,
                               const QString &placeholder = QString());

protected:
    void showEvent(QShowEvent *event) override;   // 显示时聚焦第一个输入框

private:
    void applyMode();               // 切换模式时：清空输入、清除错误、刷新外观
    void updateFieldAppearance();   // 回显方式、小眼睛、清除按钮、占位符
    void updateFieldWidth();        // 输入框 / 错误提示宽度与居中
    void updatePlaceholders();
    void updateEyeIcons();
    void togglePassword(QLineEdit *edit);
    void setError(QLineEdit *field, const QString &message);
    void clearError();
    bool validate();

    Mode m_mode = Mode::Normal;
    QString m_placeholder;
    QString m_confirmPlaceholder;
    int m_minLength = 0;
    bool m_showToggle = true;
    int m_fieldWidth = 0;   // 0 = 自动（Normal 352 / 密码 260），>0 = 强制指定宽度

    QLabel *m_label = nullptr;
    QLineEdit *m_edit = nullptr;
    QLineEdit *m_confirmEdit = nullptr;
    QAction *m_eyeAction = nullptr;
    QAction *m_confirmEyeAction = nullptr;
    QLabel *m_errorLabel = nullptr;
    QAbstractButton *m_acceptButton = nullptr;
    QAbstractButton *m_cancelButton = nullptr;
};
