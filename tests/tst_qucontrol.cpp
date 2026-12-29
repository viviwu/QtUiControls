/**
* @file
* @brief QtUiControls 单元测试（Qt Test）：开关、带标题开关、分段控件与弹窗系列
* @author wuxw
*/

// QtUiControls 单元测试（Qt Test）
// 运行：ctest --test-dir build --output-on-failure
//      或 QT_QPA_PLATFORM=offscreen ./build/tests/tst_qucontrol

#include <QtTest>

#include <QAbstractButton>
#include <QAction>
#include <QCursor>
#include <QFile>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QScreen>
#include <QSignalSpy>
#include <QStyle>
#include <QTextDocument>
#include <QtMath>

#include "qu_dialog.h"
#include "qu_input_dialog.h"
#include "qu_notice_dialog.h"
#include "qu_segment_control.h"
#include "qu_switch.h"
#include "qu_switch_button.h"
#include "qsswitch.h"

class TestQtUiControls : public QObject
{
    Q_OBJECT

private slots:
    // ---------------- QUSwitch ----------------
    void switchDefaults();
    void switchClickToggles();
    void switchKeyboardToggles();
    void switchDisabledIgnoresClick();
    void switchKnobAnimation();
    void switchColorsAndProperties();

    // ---------------- QUSwitchButton ----------------
    void switchButtonDefaults();
    void switchButtonSizeHint();
    void switchButtonInteraction();
    void switchButtonTextOptions();
    void switchButtonPaint();

    // ---------------- QSSwitch ----------------
    void qssSwitchDefaults();
    void qssSwitchTogglesAndSignals();
    void qssSwitchStyleAndResources();

    // ---------------- QUSegmentControl ----------------
    void segmentDefaults();
    void segmentManagement();
    void segmentCurrentIndexAndSignals();
    void segmentThumbPosition();
    void segmentAnimation();
    void segmentMouseClick();
    void segmentKeyboardNavigation();
    void segmentDynamicInsertRemove();
    void segmentSizeHint();

    // ---------------- QUDialog / QUNoticeDialog / QUInputDialog ----------------
    void dialogDefaults();
    void dialogButtonLayoutAndAspect();
    void dialogEscEnterAndClose();
    void dialogCentering();
    void noticeContentWrapAlignAndRichText();
    void inputValidationNormalAndPassword();
    void inputConfirmPasswordValidation();
    void inputFieldWidthAndCentering();
    void inputPasswordVisibilityToggle();
    void inputModeSwitchClearsInput();
};

// ============================================================================
// QUSwitch
// ============================================================================
void TestQtUiControls::switchDefaults()
{
    QUSwitch sw;
    QVERIFY(!sw.isChecked());
    QVERIFY(sw.isCheckable());
    QCOMPARE(sw.knobPosition(), 0.0);
    QCOMPARE(sw.sizeHint(), QSize(52, 30));

    QUSwitch on(true);
    QVERIFY(on.isChecked());
    QCOMPARE(on.knobPosition(), 1.0);
}

void TestQtUiControls::switchClickToggles()
{
    QUSwitch sw;
    sw.setAnimationDuration(0);   // 关闭动画，立即到位
    QSignalSpy spy(&sw, &QAbstractButton::toggled);

    sw.click();
    QVERIFY(sw.isChecked());
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toBool(), true);
    QCOMPARE(sw.knobPosition(), 1.0);

    sw.click();
    QVERIFY(!sw.isChecked());
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.at(1).at(0).toBool(), false);
    QCOMPARE(sw.knobPosition(), 0.0);
}

void TestQtUiControls::switchKeyboardToggles()
{
    QUSwitch sw;
    sw.setAnimationDuration(0);

    QTest::keyClick(&sw, Qt::Key_Space);
    QVERIFY(sw.isChecked());
    QTest::keyClick(&sw, Qt::Key_Space);
    QVERIFY(!sw.isChecked());
}

void TestQtUiControls::switchDisabledIgnoresClick()
{
    QUSwitch sw(true);
    sw.setAnimationDuration(0);
    sw.setEnabled(false);

    sw.click();
    QVERIFY(sw.isChecked());
    QCOMPARE(sw.knobPosition(), 1.0);
}

void TestQtUiControls::switchKnobAnimation()
{
    QUSwitch sw;
    sw.setAnimationDuration(80);

    sw.click();
    QVERIFY(sw.isChecked());
    // 动画结束前滑块处于 [0, 1] 区间，结束后精确停在 1.0
    QVERIFY(sw.knobPosition() >= 0.0 && sw.knobPosition() <= 1.0);
    QTRY_COMPARE_WITH_TIMEOUT(sw.knobPosition(), 1.0, 1000);

    sw.click();
    QTRY_COMPARE_WITH_TIMEOUT(sw.knobPosition(), 0.0, 1000);
}

void TestQtUiControls::switchColorsAndProperties()
{
    QUSwitch sw;
    sw.setOnColor(QColor("#0a84ff"));
    sw.setOffColor(QColor("#3a3a3c"));
    sw.setKnobPosition(0.5);
    QCOMPARE(sw.knobPosition(), 0.5);

    // 自定义尺寸下按比例重绘，不应崩溃或改变尺寸
    sw.setFixedSize(68, 38);
    QCOMPARE(sw.size(), QSize(68, 38));
    sw.grab();   // 触发 paintEvent
}

// ============================================================================
// QUSwitchButton
// ============================================================================
void TestQtUiControls::switchButtonDefaults()
{
    QUSwitchButton sb;
    QVERIFY(!sb.isChecked());
    QVERIFY(sb.isCheckable());
    QVERIFY(sb.text().isEmpty());
    QCOMPARE(sb.textPosition(), QUSwitchButton::TextRight);
    QCOMPARE(sb.textSpacing(), 10);
    QCOMPARE(sb.textColor(), QColor("#1d1d1f"));
    QCOMPARE(sb.knobPosition(), 0.0);
    QCOMPARE(sb.sizeHint(), QSize(52, 30));

    // 带标题构造：文字写入 text()，默认开启时滑块直接到位（不播放初始化动画）
    QUSwitchButton on(QStringLiteral("深色模式"), true);
    QVERIFY(on.isChecked());
    QCOMPARE(on.text(), QStringLiteral("深色模式"));
    QCOMPARE(on.knobPosition(), 1.0);
}

void TestQtUiControls::switchButtonSizeHint()
{
    QUSwitchButton sb;
    sb.setText(QStringLiteral("开启通知"));

    const QFontMetrics fm(sb.font());
    const int textWidth = fm.horizontalAdvance(QStringLiteral("开启通知"));
    QCOMPARE(sb.sizeHint().width(), 52 + 10 + textWidth);
    QCOMPARE(sb.sizeHint().height(), qMax(30, fm.height()));

    // 间距参与宽度计算；负数按 0 处理
    sb.setTextSpacing(20);
    QCOMPARE(sb.sizeHint().width(), 52 + 20 + textWidth);
    sb.setTextSpacing(-5);
    QCOMPARE(sb.textSpacing(), 0);
    QCOMPARE(sb.sizeHint().width(), 52 + textWidth);

    // 清空文字后回到纯开关尺寸
    sb.setText(QString());
    QCOMPARE(sb.sizeHint(), QSize(52, 30));
}

void TestQtUiControls::switchButtonInteraction()
{
    QUSwitchButton sb(QStringLiteral("通知"));
    sb.setAnimationDuration(0);
    QSignalSpy spy(&sb, &QAbstractButton::toggled);

    sb.click();
    QVERIFY(sb.isChecked());
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toBool(), true);
    QCOMPARE(sb.knobPosition(), 1.0);

    QTest::keyClick(&sb, Qt::Key_Space);
    QVERIFY(!sb.isChecked());
    QCOMPARE(spy.count(), 2);
    QCOMPARE(sb.knobPosition(), 0.0);

    sb.setEnabled(false);
    sb.click();
    QVERIFY(!sb.isChecked());
    QCOMPARE(spy.count(), 2);
}

void TestQtUiControls::switchButtonTextOptions()
{
    QUSwitchButton sb(QStringLiteral("标题"));
    const int textWidth = sb.fontMetrics().horizontalAdvance(QStringLiteral("标题"));

    // 文字在左 / 在右不影响 sizeHint
    sb.setTextPosition(QUSwitchButton::TextLeft);
    QCOMPARE(sb.textPosition(), QUSwitchButton::TextLeft);
    QCOMPARE(sb.sizeHint().width(), 52 + 10 + textWidth);
    sb.setTextPosition(QUSwitchButton::TextRight);
    QCOMPARE(sb.textPosition(), QUSwitchButton::TextRight);

    sb.setTextColor(QColor("#ff3b30"));
    QCOMPARE(sb.textColor(), QColor("#ff3b30"));

    // Q_PROPERTY 写入走 setter
    sb.setProperty("textSpacing", 6);
    QCOMPARE(sb.textSpacing(), 6);
    QCOMPARE(sb.sizeHint().width(), 52 + 6 + textWidth);

    // 极窄宽度（触发省略号裁剪）+ 禁用态重绘不应崩溃
    sb.setFixedWidth(70);
    sb.setEnabled(false);
    sb.grab();
}

void TestQtUiControls::switchButtonPaint()
{
    QUSwitchButton sb(QStringLiteral("通知"), true);
    sb.setAnimationDuration(0);
    sb.setOnColor(QColor("#ff0000"));
    sb.setOffColor(QColor("#00ff00"));

    const QSize sz = sb.sizeHint();
    QImage img(sz, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    sb.render(&img);

    // 默认文字在右：轨道靠左（滑块在右端，左侧中点应为纯 onColor）
    const QColor track = img.pixelColor(6, sz.height() / 2);
    QVERIFY2(track.red() > 200 && track.green() < 60 && track.blue() < 60,
             qPrintable(track.name()));

    // 文字区域（开关右侧 spacing 之后）应有实际绘制内容
    int painted = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 52 + sb.textSpacing(); x < img.width(); ++x)
            if (qAlpha(img.pixel(x, y)) > 0)
                ++painted;
    QVERIFY(painted > 0);

    // 文字在左时开关移到右侧
    QUSwitchButton left(QStringLiteral("通知"), true);
    left.setTextPosition(QUSwitchButton::TextLeft);
    left.setOnColor(QColor("#ff0000"));
    const QSize lsz = left.sizeHint();
    QImage limg(lsz, QImage::Format_ARGB32_Premultiplied);
    limg.fill(Qt::transparent);
    left.render(&limg);
    const QColor rightTrack = limg.pixelColor(lsz.width() - 52 + 6, lsz.height() / 2);
    QVERIFY2(rightTrack.red() > 200 && rightTrack.green() < 60 && rightTrack.blue() < 60,
             qPrintable(rightTrack.name()));
}

// ============================================================================
// QSSwitch
// ============================================================================
void TestQtUiControls::qssSwitchDefaults()
{
    QSSwitch sw;
    QVERIFY(!sw.isChecked());
    QVERIFY(sw.isCheckable());
    QCOMPARE(sw.sizeHint(), QSize(46, 26));

    QSSwitch on(true);
    QVERIFY(on.isChecked());
}

void TestQtUiControls::qssSwitchTogglesAndSignals()
{
    QSSwitch sw;
    QSignalSpy spy(&sw, &QCheckBox::toggled);

    sw.click();
    QVERIFY(sw.isChecked());
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toBool(), true);

    sw.click();
    QVERIFY(!sw.isChecked());
    QCOMPARE(spy.count(), 2);

    sw.setEnabled(false);
    sw.click();
    QVERIFY(!sw.isChecked());
}

void TestQtUiControls::qssSwitchStyleAndResources()
{
    QSSwitch sw;
    // 静态库里的 .qrc 由构造函数 Q_INIT_RESOURCE(qsswitch) 初始化
    QVERIFY(QFile::exists(QStringLiteral(":/QUControl/qsswitch/switch_knob_on.svg")));
    QVERIFY(QFile::exists(QStringLiteral(":/QUControl/qsswitch/switch_knob_off.svg")));

    sw.setOnColor(QColor("#0a84ff"));
    QVERIFY(sw.styleSheet().contains(QStringLiteral("#0a84ff"), Qt::CaseInsensitive));

    sw.setOffColor(QColor("#3a3a3c"));
    QVERIFY(sw.styleSheet().contains(QStringLiteral("#3a3a3c"), Qt::CaseInsensitive));
}

// ============================================================================
// QUSegmentControl
// ============================================================================
void TestQtUiControls::segmentDefaults()
{
    QUSegmentControl seg;
    QCOMPARE(seg.count(), 0);
    QCOMPARE(seg.currentIndex(), -1);
    QVERIFY(seg.currentText().isEmpty());
    QCOMPARE(seg.thumbPosition(), -1.0);
    QCOMPARE(seg.sizeHint().height(), 32);
    QCOMPARE(seg.sizeHint().width(), 120);
}

void TestQtUiControls::segmentManagement()
{
    QUSegmentControl seg;
    seg.addSegment(QStringLiteral("A"));
    seg.addSegment(QStringLiteral("B"));
    seg.addSegment(QStringLiteral("C"));
    QCOMPARE(seg.count(), 3);
    QCOMPARE(seg.segmentText(0), QStringLiteral("A"));
    QCOMPARE(seg.segmentText(2), QStringLiteral("C"));
    QVERIFY(seg.segmentText(3).isEmpty());
    QVERIFY(seg.segmentText(-1).isEmpty());

    seg.insertSegment(1, QStringLiteral("X"));
    QCOMPARE(seg.count(), 4);
    QCOMPARE(seg.segmentText(1), QStringLiteral("X"));
    QCOMPARE(seg.segmentText(2), QStringLiteral("B"));

    seg.setSegmentText(1, QStringLiteral("Y"));
    QCOMPARE(seg.segmentText(1), QStringLiteral("Y"));

    seg.removeSegment(1);
    QCOMPARE(seg.count(), 3);
    QCOMPARE(seg.segmentText(1), QStringLiteral("B"));

    // 越界删除应被忽略
    seg.removeSegment(-1);
    seg.removeSegment(99);
    QCOMPARE(seg.count(), 3);

    seg.clear();
    QCOMPARE(seg.count(), 0);
    QCOMPARE(seg.currentIndex(), -1);
}

void TestQtUiControls::segmentCurrentIndexAndSignals()
{
    QUSegmentControl seg;
    seg.setAnimationDuration(0);
    seg.addSegment(QStringLiteral("全部"));
    seg.addSegment(QStringLiteral("进行中"));
    seg.addSegment(QStringLiteral("已完成"));
    QSignalSpy spy(&seg, &QUSegmentControl::currentChanged);

    seg.setCurrentIndex(1);
    QCOMPARE(seg.currentIndex(), 1);
    QCOMPARE(seg.currentText(), QStringLiteral("进行中"));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toInt(), 1);

    // 相同索引不重复发信号
    seg.setCurrentIndex(1);
    QCOMPARE(spy.count(), 1);

    // 越界值忽略
    seg.setCurrentIndex(3);
    seg.setCurrentIndex(-2);
    QCOMPARE(seg.currentIndex(), 1);
    QCOMPARE(spy.count(), 1);

    // -1 取消选中
    seg.setCurrentIndex(-1);
    QCOMPARE(seg.currentIndex(), -1);
    QVERIFY(seg.currentText().isEmpty());
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.at(1).at(0).toInt(), -1);
}

void TestQtUiControls::segmentThumbPosition()
{
    QUSegmentControl seg;
    seg.setAnimationDuration(0);
    seg.addSegment(QStringLiteral("A"));
    seg.addSegment(QStringLiteral("B"));
    seg.addSegment(QStringLiteral("C"));

    // 从未选中到选中：滑块直接出现，不做滑动
    seg.setCurrentIndex(0);
    QCOMPARE(seg.thumbPosition(), 0.0);

    seg.setCurrentIndex(2);
    QCOMPARE(seg.thumbPosition(), 2.0);

    seg.setCurrentIndex(-1);
    QCOMPARE(seg.thumbPosition(), -1.0);
}

void TestQtUiControls::segmentAnimation()
{
    QUSegmentControl seg;
    seg.addSegment(QStringLiteral("A"));
    seg.addSegment(QStringLiteral("B"));
    seg.addSegment(QStringLiteral("C"));
    seg.setAnimationDuration(80);

    seg.setCurrentIndex(0);
    QCOMPARE(seg.thumbPosition(), 0.0);

    seg.setCurrentIndex(2);
    QVERIFY(seg.thumbPosition() >= 0.0 && seg.thumbPosition() <= 2.0);
    QTRY_COMPARE_WITH_TIMEOUT(seg.thumbPosition(), 2.0, 1000);
}

void TestQtUiControls::segmentMouseClick()
{
    QUSegmentControl seg;
    seg.setAnimationDuration(0);
    seg.addSegment(QStringLiteral("左"));
    seg.addSegment(QStringLiteral("中"));
    seg.addSegment(QStringLiteral("右"));
    seg.resize(300, 32);

    // 点击最右一段（第 3 段）
    const QPointF local(seg.width() * 5.0 / 6.0, seg.height() / 2.0);
    QMouseEvent press(QEvent::MouseButtonPress, local,
                      QPointF(seg.mapToGlobal(local.toPoint())),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&seg, &press);
    QCOMPARE(seg.currentIndex(), 2);
    QCOMPARE(seg.currentText(), QStringLiteral("右"));

    // 点击最左一段
    const QPointF localLeft(seg.width() / 10.0, seg.height() / 2.0);
    QMouseEvent pressLeft(QEvent::MouseButtonPress, localLeft,
                          QPointF(seg.mapToGlobal(localLeft.toPoint())),
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&seg, &pressLeft);
    QCOMPARE(seg.currentIndex(), 0);
}

void TestQtUiControls::segmentKeyboardNavigation()
{
    QUSegmentControl seg;
    seg.setAnimationDuration(0);
    seg.addSegment(QStringLiteral("A"));
    seg.addSegment(QStringLiteral("B"));
    seg.addSegment(QStringLiteral("C"));

    // 未选中时：→ 选第一段，← 选最后一段
    QTest::keyClick(&seg, Qt::Key_Right);
    QCOMPARE(seg.currentIndex(), 0);
    QTest::keyClick(&seg, Qt::Key_Right);
    QCOMPARE(seg.currentIndex(), 1);
    QTest::keyClick(&seg, Qt::Key_Right);
    QCOMPARE(seg.currentIndex(), 2);
    // 到右端不循环
    QTest::keyClick(&seg, Qt::Key_Right);
    QCOMPARE(seg.currentIndex(), 2);
    QTest::keyClick(&seg, Qt::Key_Left);
    QCOMPARE(seg.currentIndex(), 1);
    QTest::keyClick(&seg, Qt::Key_Left);
    QTest::keyClick(&seg, Qt::Key_Left);
    QCOMPARE(seg.currentIndex(), 0);
    // 到左端不循环
    QTest::keyClick(&seg, Qt::Key_Left);
    QCOMPARE(seg.currentIndex(), 0);

    // 清空选中后按 ← 选最后一段
    seg.setCurrentIndex(-1);
    QTest::keyClick(&seg, Qt::Key_Left);
    QCOMPARE(seg.currentIndex(), 2);
}

void TestQtUiControls::segmentDynamicInsertRemove()
{
    QUSegmentControl seg;
    seg.setAnimationDuration(0);
    seg.addSegment(QStringLiteral("A"));
    seg.addSegment(QStringLiteral("B"));
    seg.addSegment(QStringLiteral("C"));
    seg.setCurrentIndex(2);   // 选中 "C"

    QSignalSpy spy(&seg, &QUSegmentControl::currentChanged);

    // 在选中项之前插入：选中项右移，保持选中的还是 "C"
    seg.insertSegment(0, QStringLiteral("插入"));
    QCOMPARE(seg.count(), 4);
    QCOMPARE(seg.currentIndex(), 3);
    QCOMPARE(seg.currentText(), QStringLiteral("C"));
    QCOMPARE(seg.thumbPosition(), 3.0);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toInt(), 3);

    // 删除选中项之前的段：选中项左移
    seg.removeSegment(0);
    QCOMPARE(seg.currentIndex(), 2);
    QCOMPARE(seg.currentText(), QStringLiteral("C"));
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.at(1).at(0).toInt(), 2);

    // 删除选中项本身：回到未选中
    seg.removeSegment(2);
    QCOMPARE(seg.count(), 2);
    QCOMPARE(seg.currentIndex(), -1);
    QVERIFY(seg.currentText().isEmpty());
    QCOMPARE(seg.thumbPosition(), -1.0);
    QCOMPARE(spy.count(), 3);
    QCOMPARE(spy.at(2).at(0).toInt(), -1);

    // clear 时若原本有选中项，发一次 -1
    seg.setCurrentIndex(0);
    spy.clear();
    seg.clear();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toInt(), -1);

    // clear 空控件不发信号
    spy.clear();
    seg.clear();
    QCOMPARE(spy.count(), 0);
}

void TestQtUiControls::segmentSizeHint()
{
    QUSegmentControl seg;
    seg.addSegment(QStringLiteral("全部"));
    seg.addSegment(QStringLiteral("进行中"));
    seg.addSegment(QStringLiteral("已完成"));
    const QSize hint = seg.sizeHint();
    QCOMPARE(hint.height(), 32);
    QVERIFY(hint.width() >= 56 * 3 + 2);

    seg.addSegment(QStringLiteral("归档"));
    QVERIFY(seg.sizeHint().width() > hint.width());
}

// ============================================================================
// QUDialog / QUNoticeDialog / QUInputDialog
// ============================================================================
void TestQtUiControls::dialogDefaults()
{
    QUNoticeDialog dlg;
    QVERIFY(dlg.windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY(dlg.testAttribute(Qt::WA_TranslucentBackground));
    QCOMPARE(dlg.titleAlignment(), Qt::AlignHCenter);
    QVERIFY(dlg.icon().isNull());   // 默认不预置标题图标（无任何内置资源）
    QVERIFY(dlg.isIconVisible());
    dlg.setIcon(dlg.style()->standardIcon(QStyle::SP_MessageBoxInformation));
    QVERIFY(!dlg.icon().isNull());
    QVERIFY(!dlg.windowIcon().isNull());
    dlg.setIcon(QIcon());
    QVERIFY(dlg.icon().isNull());
    QVERIFY(!dlg.isCloseButtonEnabled());
    QVERIFY(!dlg.closeButton()->isEnabled());

    dlg.setTitle(QStringLiteral("标题"));
    QCOMPARE(dlg.title(), QStringLiteral("标题"));
    dlg.setTitleAlignment(Qt::AlignLeft);
    QCOMPARE(dlg.titleAlignment(), Qt::AlignLeft);
    dlg.setCloseButtonEnabled(true);
    QVERIFY(dlg.closeButton()->isEnabled());

    QCOMPARE(dlg.mode(), QUNoticeDialog::Mode::Alert);
    QVERIFY(dlg.acceptButton() != nullptr);
    QVERIFY(dlg.cancelButton() == nullptr);
}

void TestQtUiControls::dialogButtonLayoutAndAspect()
{
    QWidget host;
    host.resize(640, 400);
    host.show();
    QTest::qWait(30);

    QUNoticeDialog dlg(&host);
    dlg.setMode(QUNoticeDialog::Mode::Confirm);
    dlg.setTitle(QStringLiteral("删除项目"));
    dlg.setContent(QStringLiteral("删除后无法恢复，确定要删除「项目周报」吗？"));
    dlg.show();
    QTest::qWait(30);

    // 尺寸规范：宽 400（< 480），短文本正好 400×200 = 2:1
    QCOMPARE(dlg.width(), QUDialog::kCardWidth);
    QVERIFY(dlg.width() < 480);
    QCOMPARE(dlg.height(), QUDialog::kCardMinHeight);
    QCOMPARE(dlg.width(), 2 * dlg.height());

    // 双按钮等距均分：左间距 ≈ 按钮间距 ≈ 右间距
    QAbstractButton *cancel = dlg.cancelButton();
    QAbstractButton *accept = dlg.acceptButton();
    QVERIFY(cancel && accept);
    QCOMPARE(dlg.defaultButton(), accept);
    const QRect cg(cancel->mapTo(&dlg, QPoint(0, 0)), cancel->size());
    const QRect ag(accept->mapTo(&dlg, QPoint(0, 0)), accept->size());
    const int leftGap = cg.left();
    const int midGap = ag.left() - cg.right() - 1;
    const int rightGap = dlg.width() - ag.right() - 1;
    QVERIFY(qAbs(leftGap - midGap) <= 1);
    QVERIFY(qAbs(rightGap - midGap) <= 1);
    QVERIFY(midGap >= 60);

    // Alert 单按钮居中
    dlg.setMode(QUNoticeDialog::Mode::Alert);
    QTest::qWait(20);
    QVERIFY(dlg.cancelButton() == nullptr);
    accept = dlg.acceptButton();
    QVERIFY(accept);
    const QRect ag2(accept->mapTo(&dlg, QPoint(0, 0)), accept->size());
    QVERIFY(qAbs(ag2.left() - (dlg.width() - ag2.right() - 1)) <= 1);
    dlg.close();
}

void TestQtUiControls::dialogEscEnterAndClose()
{
    QWidget host;
    host.resize(500, 300);
    host.show();
    QTest::qWait(30);

    QUNoticeDialog dlg(&host);
    dlg.show();
    QTest::qWait(30);
    QVERIFY(dlg.isVisible());

    // 关闭按钮禁用时 Esc 不关闭；Enter 触发默认按钮 → Accepted
    QTest::keyClick(&dlg, Qt::Key_Escape);
    QTest::qWait(20);
    QVERIFY(dlg.isVisible());
    QTest::keyClick(&dlg, Qt::Key_Return);
    QTest::qWait(20);
    QVERIFY(!dlg.isVisible());
    QCOMPARE(dlg.result(), int(QDialog::Accepted));

    // 启用关闭按钮后：Esc → Rejected
    dlg.setCloseButtonEnabled(true);
    dlg.show();
    QTest::qWait(30);
    QTest::keyClick(&dlg, Qt::Key_Escape);
    QTest::qWait(20);
    QVERIFY(!dlg.isVisible());
    QCOMPARE(dlg.result(), int(QDialog::Rejected));

    // 点击关闭按钮 → Rejected
    dlg.show();
    QTest::qWait(30);
    dlg.closeButton()->click();
    QTest::qWait(20);
    QVERIFY(!dlg.isVisible());
    QCOMPARE(dlg.result(), int(QDialog::Rejected));
}

void TestQtUiControls::dialogCentering()
{
    QWidget host;
    host.resize(600, 400);
    host.move(80, 80);
    host.show();
    QTest::qWait(30);

    QUNoticeDialog dlg(&host);
    dlg.show();
    QTest::qWait(30);
    const QPoint parentCenter = host.frameGeometry().center();
    const QPoint dialogCenter = dlg.frameGeometry().center();
    QVERIFY(qAbs(parentCenter.x() - dialogCenter.x()) <= 1);
    QVERIFY(qAbs(parentCenter.y() - dialogCenter.y()) <= 1);
    dlg.close();

    // 无父窗口时居中于屏幕
    QUNoticeDialog screenDlg(nullptr);
    screenDlg.show();
    QTest::qWait(30);
    QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    QVERIFY(screen);
    const QPoint screenCenter = screen->availableGeometry().center();
    const QPoint dialogCenter2 = screenDlg.frameGeometry().center();
    QVERIFY(qAbs(screenCenter.x() - dialogCenter2.x()) <= 1);
    QVERIFY(qAbs(screenCenter.y() - dialogCenter2.y()) <= 1);
    screenDlg.close();
}

void TestQtUiControls::noticeContentWrapAlignAndRichText()
{
    QWidget host;
    host.resize(640, 400);
    host.show();
    QTest::qWait(30);

    QUNoticeDialog dlg(&host);
    QCOMPARE(dlg.contentAlignment(), Qt::AlignHCenter);
    QCOMPARE(dlg.contentFormat(), Qt::AutoText);
    dlg.setTitle(QStringLiteral("同步完成"));
    dlg.setContent(QStringLiteral("你的更改已保存到本地。"));
    dlg.show();
    QTest::qWait(30);

    QLabel *label = dlg.findChild<QLabel *>();
    QVERIFY(label);
    const int shortHeight = dlg.height();
    const int singleLineHeight = label->height();
    QCOMPARE(shortHeight, QUDialog::kCardMinHeight);

    // 长文本自动换行，高度自适应增长，宽度保持 400，长高比 ≤ 3:1
    dlg.setContent(QStringLiteral(
        "本次共同步 128 个文件，其中 3 个文件因网络中断未能上传，已加入待重试队列。\n"
        "你可以在「设置 → 同步记录」中查看详细日志，或稍后点击「立即重试」继续上传。\n"
        "如果多次重试仍然失败，请检查网络连接是否正常，或联系管理员协助处理。"));
    QTest::qWait(20);
    QCOMPARE(dlg.width(), QUDialog::kCardWidth);
    QVERIFY(label->height() > singleLineHeight);
    QVERIFY(dlg.height() > shortHeight);
    QVERIFY(double(dlg.width()) / double(dlg.height()) <= 3.0);

    // 文本变回一行后高度回落
    dlg.setContent(QStringLiteral("你的更改已保存到本地。"));
    QTest::qWait(20);
    QCOMPARE(dlg.height(), QUDialog::kCardMinHeight);

    // 左对齐
    dlg.setContentAlignment(Qt::AlignLeft);
    QCOMPARE(dlg.contentAlignment(), Qt::AlignLeft);
    QVERIFY(label->alignment() & Qt::AlignLeft);

    // HTML 富文本：AutoText 自动识别，高度按 QTextDocument 排版且不裁切
    dlg.setContent(QStringLiteral(
        "<p><b>同步完成</b>，共处理 <span style=\"color:#0A84FF;\">128</span> 个文件。</p>"
        "<ul><li>项目周报.docx</li><li>设计稿-v3.sketch</li></ul>"
        "<p style=\"color:#8E8E93; font-size:12px;\">已加入待重试队列。</p>"));
    QTest::qWait(20);
    QVERIFY(Qt::mightBeRichText(label->text()));
    QCOMPARE(dlg.width(), QUDialog::kCardWidth);
    QVERIFY(dlg.height() > QUDialog::kCardMinHeight);
    QTextDocument doc;
    doc.setDefaultFont(label->font());
    doc.setDocumentMargin(0);
    doc.setHtml(label->text());
    doc.setTextWidth(QUDialog::kContentWidth);
    QVERIFY(label->height() >= qCeil(doc.size().height()));

    // 显式纯文本：尖括号原样显示，单行高度回落到 200
    dlg.setContentFormat(Qt::PlainText);
    dlg.setContent(QStringLiteral("纯文本 <b>不解析</b>"));
    QTest::qWait(20);
    QCOMPARE(dlg.contentFormat(), Qt::PlainText);
    QCOMPARE(label->textFormat(), Qt::PlainText);
    QCOMPARE(dlg.height(), QUDialog::kCardMinHeight);
    dlg.close();
}

void TestQtUiControls::inputValidationNormalAndPassword()
{
    QWidget host;
    host.resize(640, 400);
    host.show();
    QTest::qWait(30);

    {
        QUInputDialog dlg(&host);
        dlg.setMode(QUInputDialog::Mode::Normal);
        dlg.setTitle(QStringLiteral("重命名"));
        dlg.setLabelText(QStringLiteral("请输入名称"));
        dlg.show();
        QTest::qWait(30);
        const QList<QLineEdit *> edits = dlg.findChildren<QLineEdit *>();
        QVERIFY(!edits.isEmpty());
        QCOMPARE(dlg.focusWidget(), edits.at(0));

        dlg.accept();
        QTest::qWait(10);
        QVERIFY(dlg.isVisible());   // 空内容不通过
        dlg.setText(QStringLiteral("   "));
        dlg.accept();
        QTest::qWait(10);
        QVERIFY(dlg.isVisible());   // 纯空白不通过
        dlg.setText(QStringLiteral("新名称"));
        dlg.accept();
        QTest::qWait(10);
        QVERIFY(!dlg.isVisible());
        QCOMPARE(dlg.result(), int(QDialog::Accepted));
        QCOMPARE(dlg.text(), QStringLiteral("新名称"));
    }
    {
        QUInputDialog dlg(&host);
        dlg.setMode(QUInputDialog::Mode::Password);
        dlg.setMinimumLength(6);
        dlg.show();
        QTest::qWait(30);
        dlg.accept();
        QTest::qWait(10);
        QVERIFY(dlg.isVisible());   // 空密码不通过
        dlg.setText(QStringLiteral("12345"));
        dlg.accept();
        QTest::qWait(10);
        QVERIFY(dlg.isVisible());   // 长度不足 6 位不通过
        dlg.setText(QStringLiteral("123456"));
        dlg.accept();
        QTest::qWait(10);
        QVERIFY(!dlg.isVisible());
        QCOMPARE(dlg.result(), int(QDialog::Accepted));
        QCOMPARE(dlg.text(), QStringLiteral("123456"));
    }
}

void TestQtUiControls::inputConfirmPasswordValidation()
{
    QWidget host;
    host.resize(640, 400);
    host.show();
    QTest::qWait(30);

    QUInputDialog dlg(&host);
    dlg.setMode(QUInputDialog::Mode::ConfirmPassword);
    dlg.setMinimumLength(6);
    dlg.show();
    QTest::qWait(30);
    const QList<QLineEdit *> edits = dlg.findChildren<QLineEdit *>();
    QCOMPARE(edits.size(), 2);
    QLineEdit *confirmEdit = edits.at(1);

    dlg.setText(QStringLiteral("123456"));
    dlg.accept();
    QTest::qWait(10);
    QVERIFY(dlg.isVisible());   // 确认密码为空

    confirmEdit->setText(QStringLiteral("123457"));
    dlg.accept();
    QTest::qWait(10);
    QVERIFY(dlg.isVisible());   // 两次不一致

    confirmEdit->setText(QStringLiteral("123456"));
    dlg.accept();
    QTest::qWait(10);
    QVERIFY(!dlg.isVisible());
    QCOMPARE(dlg.result(), int(QDialog::Accepted));
    QCOMPARE(dlg.text(), QStringLiteral("123456"));
    QCOMPARE(dlg.confirmPassword(), QStringLiteral("123456"));
}

void TestQtUiControls::inputFieldWidthAndCentering()
{
    QWidget host;
    host.resize(640, 400);
    host.show();
    QTest::qWait(30);

    QUInputDialog dlg(&host);
    dlg.setMode(QUInputDialog::Mode::Normal);
    dlg.show();
    QTest::qWait(30);
    QLineEdit *first = dlg.findChildren<QLineEdit *>().value(0);
    QVERIFY(first);
    QCOMPARE(dlg.fieldWidth(), QUDialog::kContentWidth);
    QCOMPARE(first->width(), QUDialog::kContentWidth);
    dlg.close();
    QTest::qWait(10);

    // 密码模式：输入框收窄为 260 并水平居中，两侧留白对称
    dlg.setMode(QUInputDialog::Mode::Password);
    dlg.show();
    QTest::qWait(30);
    first = dlg.findChildren<QLineEdit *>().value(0);
    QCOMPARE(dlg.fieldWidth(), 260);
    QCOMPARE(first->width(), 260);
    const int x = first->mapTo(&dlg, QPoint(0, 0)).x();
    QCOMPARE(x, (dlg.width() - 260) / 2);
    QCOMPARE(dlg.width() - x - 260, x);

    dlg.setFieldWidth(200);
    QTest::qWait(10);
    QCOMPARE(dlg.fieldWidth(), 200);
    QCOMPARE(first->width(), 200);
    dlg.setFieldWidth(0);
    QTest::qWait(10);
    QCOMPARE(dlg.fieldWidth(), 260);
    dlg.close();
    QTest::qWait(10);

    // 确认密码模式：两个输入框同样为 260
    dlg.setMode(QUInputDialog::Mode::ConfirmPassword);
    dlg.show();
    QTest::qWait(30);
    const QList<QLineEdit *> both = dlg.findChildren<QLineEdit *>();
    QCOMPARE(both.size(), 2);
    QCOMPARE(both.at(0)->width(), 260);
    QCOMPARE(both.at(1)->width(), 260);
    dlg.close();
}

void TestQtUiControls::inputPasswordVisibilityToggle()
{
    QUInputDialog dlg;
    dlg.setMode(QUInputDialog::Mode::Password);
    QLineEdit *edit = dlg.findChildren<QLineEdit *>().value(0);
    QVERIFY(edit);
    QCOMPARE(edit->echoMode(), QLineEdit::Password);

    const QList<QAction *> actions = edit->actions();
    QVERIFY(!actions.isEmpty());
    actions.first()->trigger();
    QCOMPARE(edit->echoMode(), QLineEdit::Normal);
    actions.first()->trigger();
    QCOMPARE(edit->echoMode(), QLineEdit::Password);

    dlg.setShowPasswordToggle(false);
    QVERIFY(edit->actions().isEmpty());

    dlg.setMode(QUInputDialog::Mode::Normal);
    QCOMPARE(edit->echoMode(), QLineEdit::Normal);
    QVERIFY(edit->actions().isEmpty());
    QVERIFY(edit->isClearButtonEnabled());
}

void TestQtUiControls::inputModeSwitchClearsInput()
{
    QUInputDialog dlg;
    dlg.setText(QStringLiteral("abc"));
    dlg.setMode(QUInputDialog::Mode::Password);
    QVERIFY(dlg.text().isEmpty());
    dlg.setText(QStringLiteral("secret"));
    dlg.setMode(QUInputDialog::Mode::ConfirmPassword);
    QVERIFY(dlg.text().isEmpty());
    QVERIFY(dlg.confirmPassword().isEmpty());
    dlg.setMode(QUInputDialog::Mode::Normal);
    QVERIFY(dlg.text().isEmpty());
}

QTEST_MAIN(TestQtUiControls)
#include "tst_qucontrol.moc"
