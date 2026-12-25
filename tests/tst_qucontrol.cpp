// QtUiControls 单元测试（Qt Test）
// 运行：ctest --test-dir build --output-on-failure
//      或 QT_QPA_PLATFORM=offscreen ./build/tests/tst_qucontrol

#include <QtTest>

#include <QFile>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSignalSpy>

#include "qu_segment_control.h"
#include "qu_switch.h"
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

QTEST_MAIN(TestQtUiControls)
#include "tst_qucontrol.moc"
