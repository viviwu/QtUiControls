/**
* @file
* @brief iOS 风格开关 QUSwitch：自绘轨道与滑块，160ms 滑动动画，支持禁用态与颜色定制
* @author wuxw
*/

// QUControl / QUSwitch —— iOS 风格开关（类似 UISwitch）
//
// 用法：
//   auto *sw = new QUSwitch(this);          // 默认关闭，默认尺寸 52×30
//   auto *sw = new QUSwitch(true, this);    // 默认开启
//   connect(sw, &QAbstractButton::toggled, this, [](bool on) { ... });
//   sw->setFixedSize(68, 38);               // 任意尺寸按比例重绘
//
// 继承自 QAbstractButton：点击 / 空格键切换、isChecked()、toggled(bool)、setEnabled()
// 等全部沿用 Qt 原生行为，只需自绘「轨道 + 滑块」。

#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QRectF>

class QPainter;
class QPropertyAnimation;

class QUSwitch : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal knobPosition READ knobPosition WRITE setKnobPosition)
public:
    explicit QUSwitch(QWidget *parent = nullptr);
    explicit QUSwitch(bool checked, QWidget *parent = nullptr);

    // 滑块位置：0.0 = 未选中（最左），1.0 = 选中（最右）。动画过程中为中间值。
    qreal knobPosition() const;
    void setKnobPosition(qreal pos);

    void setOnColor(const QColor &color);      // 选中时轨道颜色，默认 #34C759
    void setOffColor(const QColor &color);     // 未选中时轨道颜色，默认 #E5E5EA
    void setAnimationDuration(int ms);         // 滑块滑动时长，0 表示无动画，默认 160ms

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

    // 在指定矩形内绘制「轨道 + 滑块」，供 QUSwitchButton 等派生类复用
    void paintSwitch(QPainter &painter, const QRectF &rect) const;
    // 直接置位选中状态并让滑块瞬间到位（不播放动画、不发 toggled），供构造期初始化使用
    void setCheckedImmediately(bool checked);

private:
    void init(bool checked);

    qreal m_knobPos = 0.0;
    QColor m_onColor{0x34, 0xC7, 0x59};
    QColor m_offColor{0xE5, 0xE5, 0xEA};
    int m_duration = 160;
    QPropertyAnimation *m_anim = nullptr;
};
