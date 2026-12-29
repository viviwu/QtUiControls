/**
* @file
* @brief iOS 风格分段控件 QUSegmentControl：自绘分段、滑块动画、键盘与鼠标交互
* @author wuxw
*/

// QUControl / QUSegmentControl —— iOS 风格分段控件（类似 UISegmentedControl）
//
// 用法：
//   auto *seg = new QUSegmentControl(this);
//   seg->addSegment("全部");
//   seg->addSegment("进行中");
//   seg->addSegment("已完成");
//   seg->setCurrentIndex(0);                 // 默认 -1（不选中），与 UISegmentedControl 一致
//   connect(seg, &QUSegmentControl::currentChanged, this, [](int index) { ... });
//
// 交互：鼠标点击、键盘 ←/→ 切换（到两端不循环）；选中项由白色滑块指示，切换时带滑动动画。
// 尺寸：默认高 32，宽度按各段文字等分；可用 setFixedWidth / setFixedHeight 覆盖，
//       分段始终等分可用宽度，圆角与滑块按高度等比缩放。
// 局限：仅支持纯文本分段（不支持图标）；不支持单独禁用某一段；分段数变化时选中项索引会随之偏移
//       （偏移时也会发出 currentChanged）。

#pragma once

#include <QRectF>
#include <QStringList>
#include <QWidget>

class QPropertyAnimation;

class QUSegmentControl : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal thumbPosition READ thumbPosition WRITE setThumbPosition)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentChanged)
public:
    explicit QUSegmentControl(QWidget *parent = nullptr);

    // ---- 分段管理 ----
    void addSegment(const QString &text);
    void insertSegment(int index, const QString &text);
    void removeSegment(int index);
    void clear();
    int count() const;
    QString segmentText(int index) const;
    void setSegmentText(int index, const QString &text);

    // ---- 当前选中项：-1 表示不选中，越界值忽略 ----
    int currentIndex() const;
    void setCurrentIndex(int index);
    QString currentText() const;

    // 滑块位置（单位为段索引，动画过程中为小数），一般无需手动调用
    qreal thumbPosition() const;
    void setThumbPosition(qreal pos);

    void setAnimationDuration(int ms);   // 0 表示无动画，默认 180ms

    QSize sizeHint() const override;

signals:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    QRectF trackRect() const;
    QRectF segmentRect(int index) const;
    QRectF thumbRect() const;
    void animateThumbTo(qreal target);

    QStringList m_segments;
    int m_current = -1;
    qreal m_thumbPos = -1.0;
    int m_duration = 180;
    bool m_showFocusRing = false;
    QPropertyAnimation *m_anim = nullptr;
};
