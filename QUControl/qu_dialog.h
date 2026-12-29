/**
* @file
* @brief 无边框弹窗基类 QUDialog：圆角白卡、自绘标题栏、等距均分按钮、居中定位与拖动
* @author wuxw
*/

// QUControl / QUDialog —— 无边框弹窗基类（QUNoticeDialog / QUInputDialog 的公共外壳）
//
// 外观：纯无边框——窗口尺寸 == 圆角白色卡片尺寸（14px 圆角 + 1px 细边框），
//       没有投影、没有透明外边距，只有四个圆角外侧的极小区域是透明的；
//       自绘标题栏（默认无图标、标题可居中 / 左对齐、右上角关闭按钮）。
// 行为：
//   - 无边框（Qt::FramelessWindowHint + 透明背景），按住标题栏可拖动窗口；
//   - 右上角关闭按钮默认禁用，此时 Esc 也不会关闭弹窗（强制用户点击底部按钮）；
//     setCloseButtonEnabled(true) 后，点击关闭按钮或按 Esc 都会 reject()；
//   - 底部按钮等距均分排列（按钮之间的间距 == 按钮到卡片左右边缘的间距），
//     主按钮（蓝色）为默认按钮，Enter / Return 触发它；
//   - 显示时自动居中于父窗口；没有父窗口时居中于光标所在屏幕。
//
// 尺寸规范（长高比接近 2:1，绝不超过 3:1，宽度 < 480）：
//   - 卡片宽度固定 400（kCardWidth）；
//   - 最小高度 200（kCardMinHeight = kCardWidth / 2），所以短内容（Alert / Confirm）
//     正好是 400×200 = 2:1；内容文字换行变多时高度自适应增长。
//
// 用法：一般直接使用 QUNoticeDialog / QUInputDialog；自定义弹窗可继承本类，
//       往 contentLayout() 里加内容，用 createButton() + addButton() 加按钮。
//
// 注意：弹窗作为父窗口的子对象会继承父窗口的样式表；父窗口 QSS 请使用限定选择器
//       （如 #objectName { ... }），不要写无选择器的 background 规则，否则会级联进弹窗内部。

#pragma once

#include <QDialog>
#include <QIcon>
#include <QList>

class QAbstractButton;
class QHBoxLayout;
class QVBoxLayout;
class QUDialogFrame;
class QUDialogTitleBar;

class QUDialog : public QDialog
{
    Q_OBJECT
public:
    explicit QUDialog(QWidget *parent = nullptr);
    ~QUDialog() override;

    // 尺寸规范常量（子类内容宽度请用 kContentWidth，与卡片左右各 24 的边距保持一致）
    static constexpr int kCardWidth = 400;                        // 卡片宽度（< 480）
    static constexpr int kCardMinHeight = kCardWidth / 2;         // 最小高度 → 长高比 ≤ 2:1
    static constexpr int kContentWidth = kCardWidth - 24 * 2;     // 内容区可用宽度 = 352

    void setTitle(const QString &title);
    QString title() const;

    // Qt::AlignHCenter（默认，相对整个窗口居中）或 Qt::AlignLeft（左对齐，有图标时紧挨图标）
    void setTitleAlignment(Qt::Alignment alignment);
    Qt::Alignment titleAlignment() const;

    // 标题栏图标：默认无图标（不预置任何资源）。由使用方主动设置，例如
    //   setIcon(style()->standardIcon(QStyle::SP_MessageBoxInformation));
    // 设置后会同时写入 windowIcon()；传空 QIcon 可恢复无图标。
    void setIcon(const QIcon &icon);
    QIcon icon() const;
    void setIconVisible(bool visible);
    bool isIconVisible() const;

    // 右上角关闭按钮，默认禁用
    void setCloseButtonEnabled(bool enabled);
    bool isCloseButtonEnabled() const;
    QAbstractButton *closeButton() const;

    // 底部按钮区（等距均分排列：按钮间距 == 按钮到左右边缘的间距）
    void addButton(QAbstractButton *button, bool isDefault = false);
    void clearButtons();
    void setDefaultButton(QAbstractButton *button);
    QAbstractButton *defaultButton() const;

    // 创建弹窗风格按钮：primary=true 为蓝色主按钮，false 为浅灰次按钮
    QAbstractButton *createButton(const QString &text, bool primary, QWidget *parent = nullptr);

    // 居中到父窗口（无父窗口时居中到屏幕）；showEvent 里会自动调用一次
    void centerOnParent();

protected:
    QWidget *contentWidget() const;
    QVBoxLayout *contentLayout() const;
    QHBoxLayout *buttonLayout() const;

    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void rebuildButtonLayout();

    QUDialogFrame *m_frame = nullptr;
    QUDialogTitleBar *m_titleBar = nullptr;
    QWidget *m_content = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    QWidget *m_buttonBar = nullptr;
    QHBoxLayout *m_buttonLayout = nullptr;
    QList<QAbstractButton *> m_buttons;
    QAbstractButton *m_defaultButton = nullptr;
    bool m_closeEnabled = false;
    bool m_centered = false;
    bool m_dragging = false;
    QPoint m_dragOffset;
};
