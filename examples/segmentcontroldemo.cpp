/**
* @file
* @brief QUSegmentControl 分段控件示例程序，支持离屏截图与程序化自测
* @author wuxw
*/

// QUSegmentControl 分段控件 Demo
// 构建：cmake --build build --target SegmentControlDemo
// 截图：QT_QPA_PLATFORM=offscreen ./build/examples/SegmentControlDemo --shot /tmp/segment.png
// 自测：./build/examples/SegmentControlDemo --autotest

#include <QApplication>
#include <QDebug>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "qu_segment_control.h"

static QLabel *makeHint(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    label->setFixedWidth(552);
    label->setStyleSheet(QStringLiteral("color:#666; font-size:12px;"));
    return label;
}

static QLabel *makeStateLabel()
{
    auto *l = new QLabel;
    l->setStyleSheet(QStringLiteral("color:#8e8e93; font-size:12px;"));
    return l;
}

static void refreshState(QLabel *l, int index, const QString &text)
{
    l->setText(index < 0 ? QStringLiteral("未选中")
                         : QStringLiteral("当前：%1（index %2）").arg(text).arg(index));
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QWidget window;
    window.setWindowTitle(QStringLiteral("QUSegmentControl 分段控件 Demo"));
    window.setFixedWidth(640);

    auto *root = new QVBoxLayout(&window);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(14);

    auto *eventLog = new QLabel(QStringLiteral("最近事件：—"));
    eventLog->setStyleSheet(QStringLiteral("color:#8e8e93; font-size:12px;"));
    auto logEvent = [eventLog](const QString &name, int index, const QString &text) {
        const QString msg = QStringLiteral("最近事件：[%1] index %2（%3）")
                                .arg(name)
                                .arg(index)
                                .arg(text.isEmpty() ? QStringLiteral("无选中") : text);
        eventLog->setText(msg);
        qInfo().noquote() << msg;
    };

    // ================= 1. 基本用法 =================
    auto *g1 = new QGroupBox(QStringLiteral("1. 基本用法（鼠标点击 / 键盘 ←→ 切换）"));
    auto *l1 = new QVBoxLayout(g1);
    l1->setSpacing(10);

    auto *seg1 = new QUSegmentControl;
    seg1->addSegment(QStringLiteral("全部"));
    seg1->addSegment(QStringLiteral("进行中"));
    seg1->addSegment(QStringLiteral("已完成"));
    seg1->setCurrentIndex(0);

    auto *state1 = makeStateLabel();
    refreshState(state1, seg1->currentIndex(), seg1->currentText());

    auto *row1 = new QHBoxLayout;
    row1->addWidget(seg1);
    row1->addStretch();
    row1->addWidget(state1);
    l1->addLayout(row1);

    QObject::connect(seg1, &QUSegmentControl::currentChanged, &window, [=](int idx) {
        refreshState(state1, idx, seg1->currentText());
        logEvent(QStringLiteral("基本用法"), idx, seg1->currentText());
    });

    l1->addWidget(makeHint(QStringLiteral(
        "选中项由白色滑块指示，切换时 180ms 滑动，分隔线在选中段两侧自动隐藏，文字颜色随滑块位置渐变。"
        "默认 currentIndex = -1（不选中），setCurrentIndex(0) 选中第一项。")));
    root->addWidget(g1);

    // ================= 2. 尺寸与状态 =================
    auto *g2 = new QGroupBox(QStringLiteral("2. 尺寸与状态"));
    auto *l2 = new QVBoxLayout(g2);
    l2->setSpacing(10);

    // 2a. 固定宽度：分段等分可用宽度
    auto *seg2 = new QUSegmentControl;
    for (const char *s : {"日", "周", "月", "年"})
        seg2->addSegment(QString::fromUtf8(s));
    seg2->setCurrentIndex(1);
    seg2->setFixedWidth(320);
    auto *row2 = new QHBoxLayout;
    row2->addWidget(seg2);
    row2->addWidget(new QLabel(QStringLiteral("setFixedWidth(320)：分段等分可用宽度")));
    row2->addStretch();
    l2->addLayout(row2);

    // 2b. 无选中状态
    auto *seg3 = new QUSegmentControl;
    seg3->addSegment(QStringLiteral("浅色"));
    seg3->addSegment(QStringLiteral("深色"));
    seg3->addSegment(QStringLiteral("跟随系统"));
    auto *state3 = makeStateLabel();
    refreshState(state3, seg3->currentIndex(), seg3->currentText());
    auto *row3 = new QHBoxLayout;
    row3->addWidget(seg3);
    row3->addWidget(state3);
    row3->addStretch();
    l2->addLayout(row3);
    QObject::connect(seg3, &QUSegmentControl::currentChanged, &window, [=](int idx) {
        refreshState(state3, idx, seg3->currentText());
        logEvent(QStringLiteral("外观模式"), idx, seg3->currentText());
    });

    // 2c. 禁用状态
    auto *seg4 = new QUSegmentControl;
    seg4->addSegment(QStringLiteral("左"));
    seg4->addSegment(QStringLiteral("中"));
    seg4->addSegment(QStringLiteral("右"));
    seg4->setCurrentIndex(1);
    seg4->setEnabled(false);
    auto *row4 = new QHBoxLayout;
    row4->addWidget(seg4);
    row4->addWidget(new QLabel(QStringLiteral("setEnabled(false)：整体 45% 透明，不响应点击")));
    row4->addStretch();
    l2->addLayout(row4);

    // 2d. 自定义高度：圆角、滑块、分隔线按比例缩放
    auto *seg5 = new QUSegmentControl;
    seg5->addSegment(QStringLiteral("小"));
    seg5->addSegment(QStringLiteral("中"));
    seg5->addSegment(QStringLiteral("大"));
    seg5->setCurrentIndex(2);
    seg5->setFixedHeight(40);
    auto *row5 = new QHBoxLayout;
    row5->addWidget(seg5);
    row5->addWidget(new QLabel(QStringLiteral("setFixedHeight(40)：圆角 / 滑块 / 文字按高度自适应")));
    row5->addStretch();
    l2->addLayout(row5);

    root->addWidget(g2);

    // ================= 3. 动态增删分段 =================
    auto *g3 = new QGroupBox(QStringLiteral("3. 动态增删分段"));
    auto *l3 = new QVBoxLayout(g3);
    l3->setSpacing(10);

    auto *seg6 = new QUSegmentControl;
    seg6->addSegment(QStringLiteral("A"));
    seg6->addSegment(QStringLiteral("B"));
    seg6->addSegment(QStringLiteral("C"));
    seg6->setCurrentIndex(0);

    auto *btnAdd = new QPushButton(QStringLiteral("添加分段"));
    auto *btnRemove = new QPushButton(QStringLiteral("删除末段"));
    auto *btnNext = new QPushButton(QStringLiteral("选中下一项"));

    auto *row6 = new QHBoxLayout;
    row6->setSpacing(8);
    row6->addWidget(seg6);
    row6->addSpacing(12);
    row6->addWidget(btnAdd);
    row6->addWidget(btnRemove);
    row6->addWidget(btnNext);
    row6->addStretch();
    l3->addLayout(row6);

    auto *state6 = makeStateLabel();
    refreshState(state6, seg6->currentIndex(), seg6->currentText());
    l3->addWidget(state6);

    QObject::connect(btnAdd, &QPushButton::clicked, &window, [=]() {
        seg6->addSegment(QStringLiteral("分段 %1").arg(seg6->count() + 1));
    });
    QObject::connect(btnRemove, &QPushButton::clicked, &window, [=]() {
        if (seg6->count() > 0)
            seg6->removeSegment(seg6->count() - 1);
    });
    QObject::connect(btnNext, &QPushButton::clicked, &window, [=]() {
        if (seg6->count() > 0)
            seg6->setCurrentIndex((seg6->currentIndex() + 1) % seg6->count());
    });
    QObject::connect(seg6, &QUSegmentControl::currentChanged, &window, [=](int idx) {
        refreshState(state6, idx, seg6->currentText());
        logEvent(QStringLiteral("动态分段"), idx, seg6->currentText());
    });

    l3->addWidget(makeHint(QStringLiteral(
        "addSegment / insertSegment / removeSegment / clear / setSegmentText；"
        "增删分段导致选中项索引偏移时也会发出 currentChanged。")));
    root->addWidget(g3);

    root->addStretch();
    root->addWidget(eventLog);

    // 布局完成后按 sizeHint 定高（offscreen 平台不会自动按 sizeHint 调整窗口）
    window.resize(window.width(), window.sizeHint().height());
    window.show();

    const QStringList args = app.arguments();
    const int shotIdx = args.indexOf(QStringLiteral("--shot"));
    if (shotIdx > 0 && shotIdx + 1 < args.size()) {
        const QString shotPath = args.at(shotIdx + 1);
        QTimer::singleShot(400, &window, [&window, &app, shotPath]() {
            const QPixmap pixmap = window.grab();
            pixmap.save(shotPath);
            qInfo().noquote() << "saved screenshot:" << shotPath
                              << pixmap.width() << "x" << pixmap.height();
            app.quit();
        });
    }
    if (args.contains(QStringLiteral("--autotest"))) {
        QTimer::singleShot(100, &window, [=]() {
            qInfo().noquote() << "autotest: seg1 initial =" << seg1->currentIndex()
                              << seg1->currentText();

            seg1->setCurrentIndex(2);
            QKeyEvent left(QEvent::KeyPress, Qt::Key_Left, Qt::NoModifier);
            QCoreApplication::sendEvent(seg1, &left);
            qInfo().noquote() << "autotest: setCurrentIndex(2) + Key_Left =" << seg1->currentIndex()
                              << seg1->currentText();

            // 模拟点击最右一段（第 3 段）
            const QPointF local(seg1->width() * 5.0 / 6.0, seg1->height() / 2.0);
            QMouseEvent press(QEvent::MouseButtonPress, local,
                              QPointF(seg1->mapToGlobal(local.toPoint())),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(seg1, &press);
            qInfo().noquote() << "autotest: mouse click on 3rd segment =" << seg1->currentIndex()
                              << seg1->currentText();

            // 动态增删：在选中项之前插入 -> 选中项索引右移；删除选中项 -> -1
            seg6->insertSegment(0, QStringLiteral("插入"));
            qInfo().noquote() << "autotest: seg6 after insertSegment(0) =" << seg6->count()
                              << seg6->currentIndex() << seg6->currentText();
            seg6->setCurrentIndex(3);
            seg6->removeSegment(3);
            qInfo().noquote() << "autotest: seg6 after remove selected(3) =" << seg6->count()
                              << seg6->currentIndex() << seg6->currentText();

            seg3->setCurrentIndex(1);
            qInfo().noquote() << "autotest: seg3 =" << seg3->currentIndex() << seg3->currentText();

            // 动画中滑块位置应为小数（1 ~ 2 之间），到位后等于 2
            QTimer::singleShot(60, seg1, [=]() {
                qInfo().noquote() << "autotest: seg1 thumbPosition mid-animation ="
                                  << seg1->thumbPosition();
            });
        });
        QTimer::singleShot(600, &app, &QCoreApplication::quit);
    }

    return app.exec();
}
