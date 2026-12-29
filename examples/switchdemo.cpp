/**
* @file
* @brief QUSwitch 与 QSSwitch 两种开关的对比示例程序，支持离屏截图与程序化自测
* @author wuxw
*/

// Switch 开关 Demo：QUControl 里两种 iOS 风格开关的用法
//   方案一：QUSwitch（自定义 QAbstractButton，paintEvent 自绘轨道 + 滑块，带滑动动画）
//   方案二：QSSwitch（QSS 定制 QCheckBox：::indicator 画轨道，image 放 SVG 滑块，无动画）
// 构建：cmake --build build --target SwitchDemo
// 截图：QT_QPA_PLATFORM=offscreen ./build/examples/SwitchDemo --shot /tmp/switch.png
// 自测：./build/examples/SwitchDemo --autotest

#include <QAbstractButton>
#include <QApplication>
#include <QDebug>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>

#include "qu_switch.h"
#include "qsswitch.h"

// ============================================================================
// 公共小工具
// ============================================================================
static QLabel *makeHint(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    // 固定说明文字宽度：让 QLabel 在布局阶段就能算出正确的换行后高度
    label->setFixedWidth(552);
    label->setStyleSheet(QStringLiteral("color:#666; font-size:12px;"));
    return label;
}

static QLabel *makeStateLabel()
{
    auto *l = new QLabel;
    l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    l->setMinimumWidth(56);
    return l;
}

static void refreshStateLabel(QLabel *l, bool on, bool enabled = true)
{
    l->setText(!enabled ? QStringLiteral("已禁用")
                        : on ? QStringLiteral("已开启")
                             : QStringLiteral("已关闭"));
    const QString color = !enabled ? QStringLiteral("#a1a1a6")
                          : on ? QStringLiteral("#34c759")
                               : QStringLiteral("#8e8e93");
    l->setStyleSheet(QStringLiteral("color:%1; font-size:12px;").arg(color));
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QWidget window;
    window.setWindowTitle(QStringLiteral("Switch 开关 Demo：QUSwitch 自绘 vs QSSwitch 样式表"));
    window.setFixedWidth(640);

    auto *root = new QVBoxLayout(&window);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(14);

    auto *eventLog = new QLabel(QStringLiteral("最近事件：—"));
    eventLog->setStyleSheet(QStringLiteral("color:#8e8e93; font-size:12px;"));
    auto logEvent = [eventLog](const QString &source, const QString &name, bool on) {
        const QString msg = QStringLiteral("最近事件：[%1] %2 → %3")
                                .arg(source, name,
                                     on ? QStringLiteral("开启") : QStringLiteral("关闭"));
        eventLog->setText(msg);
        qInfo().noquote() << msg;
    };

    // ================= 方案一：自定义 QAbstractButton =================
    auto *g1 = new QGroupBox(QStringLiteral("方案一：QUSwitch（自定义 QAbstractButton，paintEvent 自绘 + 滑块动画）"));
    auto *l1 = new QVBoxLayout(g1);
    l1->setSpacing(10);

    auto makeSwitchRow = [l1](QWidget *sw, const QString &text) {
        auto *row = new QHBoxLayout;
        row->setSpacing(10);
        auto *label = new QLabel(text);
        auto *state = makeStateLabel();
        row->addWidget(sw);
        row->addWidget(label);
        row->addStretch();
        row->addWidget(state);
        l1->addLayout(row);
        return state;
    };

    auto *swNotify = new QUSwitch(true);
    auto *swBattery = new QUSwitch(false);
    auto *swDisabled = new QUSwitch(true);
    swDisabled->setEnabled(false);

    auto *stateNotify = makeSwitchRow(swNotify, QStringLiteral("开启通知"));
    auto *stateBattery = makeSwitchRow(swBattery, QStringLiteral("低电量模式"));
    auto *stateDisabled = makeSwitchRow(swDisabled, QStringLiteral("飞行模式（禁用状态）"));
    refreshStateLabel(stateNotify, true);
    refreshStateLabel(stateBattery, false);
    refreshStateLabel(stateDisabled, true, false);

    QObject::connect(swNotify, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateNotify, on);
        logEvent(QStringLiteral("方案一"), QStringLiteral("开启通知"), on);
    });
    QObject::connect(swBattery, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateBattery, on);
        logEvent(QStringLiteral("方案一"), QStringLiteral("低电量模式"), on);
    });

    // 尺寸自适应：任意 setFixedSize 都按比例重绘，无需换图
    auto *swSmall = new QUSwitch(false);
    swSmall->setFixedSize(36, 20);
    auto *swNormal = new QUSwitch(true);
    auto *swLarge = new QUSwitch(true);
    swLarge->setFixedSize(68, 38);

    auto *sizeRow = new QHBoxLayout;
    sizeRow->setSpacing(10);
    auto *sizeTitle = new QLabel(QStringLiteral("尺寸自适应："));
    sizeRow->addWidget(sizeTitle);
    sizeRow->addWidget(swSmall);
    sizeRow->addWidget(new QLabel(QStringLiteral("小 36×20")));
    sizeRow->addSpacing(8);
    sizeRow->addWidget(swNormal);
    sizeRow->addWidget(new QLabel(QStringLiteral("中 52×30")));
    sizeRow->addSpacing(8);
    sizeRow->addWidget(swLarge);
    sizeRow->addWidget(new QLabel(QStringLiteral("大 68×38")));
    sizeRow->addStretch();
    l1->addLayout(sizeRow);

    for (QWidget *sw : {static_cast<QWidget *>(swSmall), static_cast<QWidget *>(swNormal),
                        static_cast<QWidget *>(swLarge)}) {
        QObject::connect(static_cast<QAbstractButton *>(sw), &QAbstractButton::toggled, &window,
                [=](bool on) { logEvent(QStringLiteral("方案一"), QStringLiteral("尺寸示例"), on); });
    }

    l1->addWidget(makeHint(QStringLiteral(
        "QAbstractButton 自带点击 / 空格键切换、isChecked() 和 toggled(bool) 信号；"
        "滑块位置用 QPropertyAnimation 做 160ms 过渡，轨道颜色随位置渐变，禁用时整体 45% 透明。")));
    root->addWidget(g1);

    // ================= 方案二：QSSwitch（QSS 定制 QCheckBox） =================
    auto *g2 = new QGroupBox(QStringLiteral("方案二：QSSwitch（QSS 定制 QCheckBox：::indicator 轨道 + SVG 滑块）"));
    auto *l2 = new QVBoxLayout(g2);
    l2->setSpacing(10);

    // 开关本身不带文字，文字由行里的 QLabel 提供（和方案一保持同一种排版）
    auto makeQssSwitch = [](bool checked, bool enabled, bool blue) {
        auto *sw = new QSSwitch(checked);
        sw->setEnabled(enabled);
        if (blue)
            sw->setOnColor(QColor("#0a84ff"));   // 换主题色：只改轨道颜色，滑块图不变
        return sw;
    };

    auto makeQssRow = [l2](QWidget *sw, const QString &text) {
        auto *row = new QHBoxLayout;
        row->setSpacing(10);
        auto *label = new QLabel(text);
        auto *state = makeStateLabel();
        row->addWidget(sw);
        row->addWidget(label);
        row->addStretch();
        row->addWidget(state);
        l2->addLayout(row);
        return state;
    };

    auto *cbWifi = makeQssSwitch(true, true, false);
    auto *cbBt = makeQssSwitch(false, true, false);
    auto *cbAirplane = makeQssSwitch(true, false, false);
    auto *cbBlue = makeQssSwitch(true, true, true);

    auto *qssStateWifi = makeQssRow(cbWifi, QStringLiteral("Wi-Fi"));
    auto *qssStateBt = makeQssRow(cbBt, QStringLiteral("蓝牙"));
    auto *qssStateAirplane = makeQssRow(cbAirplane, QStringLiteral("飞行模式（禁用状态）"));
    auto *qssStateBlue = makeQssRow(cbBlue, QStringLiteral("深色外观（蓝色主题）"));
    refreshStateLabel(qssStateWifi, true);
    refreshStateLabel(qssStateBt, false);
    refreshStateLabel(qssStateAirplane, true, false);
    refreshStateLabel(qssStateBlue, true);

    QObject::connect(cbWifi, &QCheckBox::toggled, &window, [=](bool on) {
        refreshStateLabel(qssStateWifi, on);
        logEvent(QStringLiteral("方案二"), QStringLiteral("Wi-Fi"), on);
    });
    QObject::connect(cbBt, &QCheckBox::toggled, &window, [=](bool on) {
        refreshStateLabel(qssStateBt, on);
        logEvent(QStringLiteral("方案二"), QStringLiteral("蓝牙"), on);
    });
    QObject::connect(cbBlue, &QCheckBox::toggled, &window, [=](bool on) {
        refreshStateLabel(qssStateBlue, on);
        logEvent(QStringLiteral("方案二"), QStringLiteral("深色外观"), on);
    });

    l2->addWidget(makeHint(QStringLiteral(
        "QSSwitch 把轨道 QSS 和 46×26 的 SVG 滑块（QUControl 资源）封装在一起，"
        "setOnColor() / setOffColor() 即可换主题色。不足：没有滑动动画；"
        "QSS 的 image 不缩放，尺寸固定 46×26，换尺寸要另出同画布规格的 SVG。")));
    root->addWidget(g2);

    root->addStretch();
    root->addWidget(eventLog);

    // 布局完成后按 sizeHint 定高（部分平台如 offscreen 不会自动按 sizeHint 调整窗口）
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
            swNotify->click();
            swBattery->click();
            swSmall->click();
            cbWifi->click();
            cbBt->click();
            cbBlue->click();
            qInfo().noquote() << "autotest: swNotify =" << swNotify->isChecked()
                              << "| swBattery =" << swBattery->isChecked()
                              << "| swSmall =" << swSmall->isChecked()
                              << "| swDisabled =" << swDisabled->isChecked()
                              << "| cbWifi =" << cbWifi->isChecked()
                              << "| cbBt =" << cbBt->isChecked()
                              << "| cbBlue =" << cbBlue->isChecked();
        });
        QTimer::singleShot(600, &app, &QCoreApplication::quit);
    }

    return app.exec();
}
