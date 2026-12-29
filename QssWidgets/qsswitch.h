/**
* @file
* @brief QSS 版开关 QSSwitch：基于 QCheckBox 的样式表与 SVG 滑块，无动画
* @author wuxw
*/

// QUControl / QSSwitch —— 用 QSS 样式表实现的 iOS 风格开关（QUSwitch 的样式表版本）
//
// 原理：继承 QCheckBox，把 ::indicator 当作轨道（圆角背景色），再用 image 叠加 SVG 滑块。
//       两张滑块图位于 QssWidgets/assets/，由 qsswitch.qrc 打进 QUControl 静态库：
//         :/QUControl/qsswitch/switch_knob_off.svg（圆点在左，未选中）
//         :/QUControl/qsswitch/switch_knob_on.svg （圆点在右，选中）
//
// 用法：
//   auto *sw = new QSSwitch(this);          // 默认关闭，尺寸 46×26
//   auto *sw = new QSSwitch(true, this);    // 默认开启
//   connect(sw, &QCheckBox::toggled, this, [](bool on) { ... });
//   sw->setOnColor(QColor("#0a84ff"));      // 换主题色（内部重新生成样式表）
//
// 与 QUSwitch 的差异：
//   - 纯样式表实现，没有滑动动画；
//   - 轨道/滑块尺寸固定 46×26（QSS 的 image 不会缩放），需要其他尺寸得按同样画布规则另出 SVG；
//   - 控件自带 stylesheet，对 ::indicator 的设置会覆盖外部全局 QSS。

#pragma once

#include <QCheckBox>
#include <QColor>

class QSSwitch : public QCheckBox
{
    Q_OBJECT
public:
    explicit QSSwitch(QWidget *parent = nullptr);
    explicit QSSwitch(bool checked, QWidget *parent = nullptr);

    void setOnColor(const QColor &color);    // 选中时轨道颜色，默认 #34C759
    void setOffColor(const QColor &color);   // 未选中时轨道颜色，默认 #E5E5EA

    QSize sizeHint() const override;

private:
    void applyStyle();

    QColor m_onColor{0x34, 0xC7, 0x59};
    QColor m_offColor{0xE5, 0xE5, 0xEA};
};
