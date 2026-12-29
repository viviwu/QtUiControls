/**
* @file
* @brief QUSwitchButton 带标题开关的示例程序，支持离屏截图与程序化自测
* @author wuxw
*/

// SwitchButton Demo：QUSwitchButton（带标题文字的开关）的用法
//   继承自 QUSwitch，在「轨道 + 滑块」旁直接绘制标题文字，整块区域可点击切换
// 构建：cmake --build build --target SwitchButtonDemo
// 截图：QT_QPA_PLATFORM=offscreen ./build/examples/SwitchButtonDemo --shot /tmp/switch_button.png
// 自测：./build/examples/SwitchButtonDemo --autotest

#include <QAbstractButton>
#include <QApplication>
#include <QDebug>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "qu_switch_button.h"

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
    // 样式表会改字体：先 polish 再按固定宽度锁定高度，避免换行后的高度在布局阶段算不准
    label->ensurePolished();
    const int h = label->heightForWidth(552);
    if (h > 0)
        label->setFixedHeight(h);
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
    window.setWindowTitle(QStringLiteral("SwitchButton Demo：带标题文字的 QUSwitchButton"));
    window.setFixedWidth(640);

    auto *root = new QVBoxLayout(&window);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(14);

    auto *eventLog = new QLabel(QStringLiteral("最近事件：—"));
    eventLog->setStyleSheet(QStringLiteral("color:#8e8e93; font-size:12px;"));
    auto logEvent = [eventLog](const QString &name, bool on) {
        const QString msg = QStringLiteral("最近事件：[QUSwitchButton] %1 → %2")
                                .arg(name, on ? QStringLiteral("开启") : QStringLiteral("关闭"));
        eventLog->setText(msg);
        qInfo().noquote() << msg;
    };

    // 每一行：控件 + 伸缩 + 右侧状态文字
    auto makeRow = [](QBoxLayout *parentLayout, QWidget *widget) {
        auto *row = new QHBoxLayout;
        row->setSpacing(10);
        auto *state = makeStateLabel();
        row->addWidget(widget);
        row->addStretch();
        row->addWidget(state);
        parentLayout->addLayout(row);
        return state;
    };

    // ================= 分组一：默认排版（文字在开关右侧） =================
    auto *g1 = new QGroupBox(QStringLiteral("默认：文字在开关右侧（类似 QCheckBox）"));
    auto *l1 = new QVBoxLayout(g1);
    l1->setSpacing(10);

    auto *sbNotify = new QUSwitchButton(QStringLiteral("开启通知"), true);
    auto *sbBattery = new QUSwitchButton(QStringLiteral("低电量模式"));
    auto *sbAirplane = new QUSwitchButton(QStringLiteral("飞行模式（禁用状态）"), true);
    sbAirplane->setEnabled(false);

    auto *stateNotify = makeRow(l1, sbNotify);
    auto *stateBattery = makeRow(l1, sbBattery);
    auto *stateAirplane = makeRow(l1, sbAirplane);
    refreshStateLabel(stateNotify, true);
    refreshStateLabel(stateBattery, false);
    refreshStateLabel(stateAirplane, true, false);

    QObject::connect(sbNotify, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateNotify, on);
        logEvent(sbNotify->text(), on);
    });
    QObject::connect(sbBattery, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateBattery, on);
        logEvent(sbBattery->text(), on);
    });

    l1->addWidget(makeHint(QStringLiteral(
        "构造时传入标题即可：new QUSwitchButton(\"开启通知\", true)；标题就是 QAbstractButton::text()，"
        "setText() 会触发重新布局与重绘，sizeHint() 按开关 52×30 + 间距 10px + 文字宽度计算。")));
    root->addWidget(g1);

    // ================= 分组二：标题在左（设置列表风格） =================
    auto *g2 = new QGroupBox(QStringLiteral("标题在左：setTextPosition(QUSwitchButton::TextLeft)"));
    auto *l2 = new QVBoxLayout(g2);
    l2->setSpacing(10);

    auto *sbDark = new QUSwitchButton(QStringLiteral("深色模式"), true);
    sbDark->setTextPosition(QUSwitchButton::TextLeft);
    auto *sbAuto = new QUSwitchButton(QStringLiteral("自动更新"));
    sbAuto->setTextPosition(QUSwitchButton::TextLeft);
    auto *sbBlue = new QUSwitchButton(QStringLiteral("蓝色主题（setOnColor）"), true);
    sbBlue->setTextPosition(QUSwitchButton::TextLeft);
    sbBlue->setOnColor(QColor("#0a84ff"));

    auto *stateDark = makeRow(l2, sbDark);
    auto *stateAuto = makeRow(l2, sbAuto);
    auto *stateBlue = makeRow(l2, sbBlue);
    refreshStateLabel(stateDark, true);
    refreshStateLabel(stateAuto, false);
    refreshStateLabel(stateBlue, true);

    QObject::connect(sbDark, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateDark, on);
        logEvent(sbDark->text(), on);
    });
    QObject::connect(sbAuto, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateAuto, on);
        logEvent(sbAuto->text(), on);
    });
    QObject::connect(sbBlue, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateBlue, on);
        logEvent(sbBlue->text(), on);
    });

    l2->addWidget(makeHint(QStringLiteral(
        "设置列表里常见的「标题 —— 开关」排版：标题右对齐贴住开关，控件其余行为（点击 / 空格键切换、"
        "滑动动画、setOnColor / setOffColor）与 QUSwitch 完全一致。")));
    root->addWidget(g2);

    // ================= 分组三：间距、文字颜色与动态改标题 =================
    auto *g3 = new QGroupBox(QStringLiteral("自定义：间距 / 文字颜色 / 动态 setText"));
    auto *l3 = new QVBoxLayout(g3);
    l3->setSpacing(10);

    auto *sbSpacing = new QUSwitchButton(QStringLiteral("文字间距 18px"), true);
    sbSpacing->setTextSpacing(18);
    auto *sbRed = new QUSwitchButton(QStringLiteral("红色文字（#ff3b30）"));
    sbRed->setTextColor(QColor("#ff3b30"));
    auto *sbDynamic = new QUSwitchButton(QStringLiteral("动态标题：点击下方按钮切换"));

    auto *stateSpacing = makeRow(l3, sbSpacing);
    auto *stateRed = makeRow(l3, sbRed);
    auto *stateDynamic = makeRow(l3, sbDynamic);
    refreshStateLabel(stateSpacing, true);
    refreshStateLabel(stateRed, false);
    refreshStateLabel(stateDynamic, false);

    QObject::connect(sbDynamic, &QAbstractButton::toggled, &window, [=](bool on) {
        refreshStateLabel(stateDynamic, on);
        logEvent(QStringLiteral("动态标题"), on);
    });

    auto *renameRow = new QHBoxLayout;
    auto *renameBtn = new QPushButton(QStringLiteral("切换 QUSwitchButton 的标题文字"));
    auto *renameHint = new QLabel(QStringLiteral("每次点击调用 setText()，控件宽度随文字自动变化"));
    renameHint->setStyleSheet(QStringLiteral("color:#8e8e93; font-size:12px;"));
    renameRow->addWidget(renameBtn);
    renameRow->addWidget(renameHint);
    renameRow->addStretch();
    l3->addLayout(renameRow);

    QObject::connect(renameBtn, &QPushButton::clicked, &window, [=]() {
        const bool longText = sbDynamic->text().size() > 8;
        sbDynamic->setText(longText ? QStringLiteral("简短标题")
                                    : QStringLiteral("动态标题：setText 后自动变宽"));
        sbDynamic->adjustSize();
        logEvent(QStringLiteral("setText → ") + sbDynamic->text(), sbDynamic->isChecked());
    });

    l3->addWidget(makeHint(QStringLiteral(
        "宽度不足时文字按 Qt::ElideRight 显示省略号；禁用态开关 45% 透明、文字变灰 #a1a1a6；"
        "文字颜色默认 #1d1d1f，可用 setTextColor() 修改。")));
    root->addWidget(g3);

    root->addStretch();
    root->addWidget(eventLog);

    // 布局完成后按 sizeHint 定高（部分平台如 offscreen 不会自动按 sizeHint 调整窗口）
    window.show();
    window.resize(window.width(), window.sizeHint().height());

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
            sbNotify->click();
            sbBattery->click();
            sbAirplane->click();   // 禁用态，应被忽略
            sbDark->click();
            sbAuto->click();
            sbBlue->click();
            sbSpacing->click();
            sbRed->click();
            sbDynamic->click();
            renameBtn->click();
            qInfo().noquote() << "autotest: sbNotify =" << sbNotify->isChecked()
                              << "| sbBattery =" << sbBattery->isChecked()
                              << "| sbAirplane(disabled) =" << sbAirplane->isChecked()
                              << "| sbDark =" << sbDark->isChecked()
                              << "| sbAuto =" << sbAuto->isChecked()
                              << "| sbBlue =" << sbBlue->isChecked()
                              << "| sbSpacing =" << sbSpacing->isChecked()
                              << "| sbRed =" << sbRed->isChecked()
                              << "| sbDynamic =" << sbDynamic->isChecked()
                              << "| sbDynamic->text() =" << sbDynamic->text()
                              << "| sbDynamic->width() =" << sbDynamic->width();
        });
        QTimer::singleShot(600, &app, &QCoreApplication::quit);
    }

    return app.exec();
}
