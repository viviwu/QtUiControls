/**
* @file
* @brief QSS 版开关 QSSwitch 实现：基于 QCheckBox 的样式表与 SVG 滑块，无动画
* @author wuxw
*/

#include "qsswitch.h"

namespace {
// 把颜色向白色混合，用于由主题色推导禁用态颜色
QColor mixWithWhite(const QColor &c, qreal ratio)
{
    return QColor(qRound(c.red() + (255 - c.red()) * ratio),
                  qRound(c.green() + (255 - c.green()) * ratio),
                  qRound(c.blue() + (255 - c.blue()) * ratio));
}
} // namespace

QSSwitch::QSSwitch(QWidget *parent)
    : QCheckBox(parent)
{
    Q_INIT_RESOURCE(qsswitch);   // 静态库里的 .qrc 资源需要显式初始化
    setCursor(Qt::PointingHandCursor);
    applyStyle();
}

QSSwitch::QSSwitch(bool checked, QWidget *parent)
    : QSSwitch(parent)
{
    setChecked(checked);
}

void QSSwitch::setOnColor(const QColor &color)
{
    if (m_onColor == color)
        return;
    m_onColor = color;
    applyStyle();
}

void QSSwitch::setOffColor(const QColor &color)
{
    if (m_offColor == color)
        return;
    m_offColor = color;
    applyStyle();
}

QSize QSSwitch::sizeHint() const
{
    // 轨道与滑块尺寸由 QSS + 资源固定为 46×26；带文字时交给 QCheckBox 自己算
    if (text().isEmpty())
        return QSize(46, 26);
    return QCheckBox::sizeHint();
}

void QSSwitch::applyStyle()
{
    // 禁用态：轨道颜色向白色混合，保留一点主题色相
    const QColor onDisabled = mixWithWhite(m_onColor, 0.6);
    const QColor offDisabled = mixWithWhite(m_offColor, 0.55);

    // 注意：QSS 的 image 不会缩放，indicator 尺寸必须与 SVG 画布（46×26）一致
    setStyleSheet(QStringLiteral(
                      "QCheckBox { spacing: 10px; color: #1d1d1f; }"
                      "QCheckBox::indicator { width: 46px; height: 26px; border-radius: 13px;"
                      "  background-color: %1; }"
                      "QCheckBox::indicator:checked { background-color: %2; }"
                      "QCheckBox::indicator:unchecked { image: url(:/QUControl/qsswitch/switch_knob_off.svg); }"
                      "QCheckBox::indicator:checked { image: url(:/QUControl/qsswitch/switch_knob_on.svg); }"
                      "QCheckBox::indicator:disabled { background-color: %3; }"
                      "QCheckBox::indicator:checked:disabled { background-color: %4; }"
                      "QCheckBox:disabled { color: #a1a1a6; }")
                      .arg(m_offColor.name(), m_onColor.name(),
                           offDisabled.name(), onDisabled.name()));
}
