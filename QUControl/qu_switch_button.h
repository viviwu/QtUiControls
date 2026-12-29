/**
* @file
* @brief 带标题文字的开关 QUSwitchButton：复用 QUSwitch 开关并自绘标题，支持左右排版
* @author wuxw
*/

// QUControl / QUSwitchButton —— 带标题文字的开关（QUSwitch 的派生类）
//
// 在 QUSwitch 的「轨道 + 滑块」旁直接绘制标题文字，整块区域都可点击切换，
// 省去自己摆 QLabel + QHBoxLayout 的麻烦。
//
// 用法：
//   auto *sb = new QUSwitchButton(QStringLiteral("开启通知"), this);        // 默认关闭，文字在右
//   auto *on = new QUSwitchButton(QStringLiteral("深色模式"), true, this);  // 默认开启
//   connect(sb, &QAbstractButton::toggled, this, [](bool on) { ... });
//   sb->setTextPosition(QUSwitchButton::TextLeft);   // 文字在开关左侧（设置列表常见排版）
//   sb->setTextSpacing(8);                           // 开关与文字间距，默认 10px
//   sb->setTextColor(QColor("#1d1d1f"));             // 文字颜色，默认 #1d1d1f
//
// 行为与外观：
//   - 继承 QUSwitch，点击 / 空格键切换、isChecked()、toggled(bool)、滑块滑动动画、
//     setOnColor() / setOffColor() / setAnimationDuration() 全部沿用；
//   - 标题就是 QAbstractButton::text()（setText() 会触发重新布局与重绘）；
//   - 开关尺寸固定为 52×30（与 QUSwitch 默认尺寸一致），垂直居中；
//   - 文字在剩余空间内垂直居中，宽度不够时按 Qt::ElideRight 显示省略号；
//   - 禁用态：开关 45% 透明，文字自动变为灰色 #a1a1a6。
//
// 局限：
//   - 只支持纯文本标题（不支持图标 / 富文本）；
//   - 开关本身不随控件高度缩放（需要缩放开关时请直接用 QUSwitch + setFixedSize）。

#pragma once

#include "qu_switch.h"

class QColor;
class QPainter;

class QUSwitchButton : public QUSwitch
{
    Q_OBJECT
    Q_PROPERTY(TextPosition textPosition READ textPosition WRITE setTextPosition)
    Q_PROPERTY(int textSpacing READ textSpacing WRITE setTextSpacing)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor)
public:
    enum TextPosition {
        TextRight,   // 文字在开关右侧（默认，类似 QCheckBox）
        TextLeft     // 文字在开关左侧（类似 iOS 设置列表「标题 —— 开关」）
    };
    Q_ENUM(TextPosition)

    explicit QUSwitchButton(QWidget *parent = nullptr);
    explicit QUSwitchButton(const QString &text, bool checked = false, QWidget *parent = nullptr);

    TextPosition textPosition() const;
    void setTextPosition(TextPosition pos);

    int textSpacing() const;
    void setTextSpacing(int spacing);          // 开关与文字间距（像素），默认 10，负数按 0 处理

    QColor textColor() const;
    void setTextColor(const QColor &color);    // 正常态文字颜色，默认 #1d1d1f

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    TextPosition m_textPosition = TextRight;
    int m_textSpacing = 10;
    QColor m_textColor{0x1d, 0x1d, 0x1f};
};
