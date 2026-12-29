/**
* @file
* @brief 调研程序：验证顶层窗口最大化 / 还原时各层子控件如何感知窗口状态变化
* @author wuxw
*/

// 验证：顶层窗口「最大化 / 还原」状态变化时，各个 widget 如何感知
// 结论（运行后看日志即可确认）：
//   1) QEvent::WindowStateChange 只发给顶层窗口，子控件、孙子控件的 changeEvent 收不到；
//   2) 子控件把 eventFilter 装到 window()（顶层窗口）上，可以收到 WindowStateChange，
//      且收到事件时 window()->isMaximized() 已经是新状态；
//   3) 子控件也可以连接 window()->windowHandle() 的 QWindow::windowStateChanged 信号。

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <QDebug>

static const char *stateName(Qt::WindowStates states)
{
    if (states & Qt::WindowMinimized)  return "WindowMinimized";
    if (states & Qt::WindowFullScreen) return "WindowFullScreen";
    if (states & Qt::WindowMaximized)  return "WindowMaximized";
    if (states & Qt::WindowActive)     return "WindowActive";
    return "WindowNoState";
}

// 普通子控件：演示「监听顶层窗口状态变化」的两种可行方式
class StateAwareChild : public QWidget
{
    Q_OBJECT
public:
    explicit StateAwareChild(const QString &name, QWidget *parent = nullptr)
        : QWidget(parent), m_name(name)
    {
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(8, 4, 8, 4);
        m_label = new QLabel(this);
        m_label->setStyleSheet("color: #2c3e50;");
        lay->addWidget(m_label);
        refreshLabel();
    }

    // 监听器安装：showEvent 时 window() 一定指向最终顶层窗口
    void installWatchers()
    {
        if (m_installed)
            return;
        QWidget *top = window();
        if (!top || top == this)
            return;

        // 方式 A：把 eventFilter 装到顶层窗口上
        top->installEventFilter(this);
        qInfo().noquote() << tag() << "已对顶层窗口 installEventFilter:" << top->metaObject()->className();

        // 方式 B：连接 QWindow::windowStateChanged 信号（show 之后 windowHandle() 才非空）
        if (QWindow *handle = top->windowHandle()) {
            connect(handle, &QWindow::windowStateChanged, this, [this](Qt::WindowState s) {
                qInfo().noquote() << tag() << "[QWindow::windowStateChanged] state ="
                                  << stateName(s)
                                  << "| window()->isMaximized() =" << window()->isMaximized();
                refreshLabel();
            });
            qInfo().noquote() << tag() << "已连接顶层窗口的 QWindow::windowStateChanged 信号";
        } else {
            qInfo().noquote() << tag() << "windowHandle() 为空，跳过信号连接";
        }
        m_installed = true;
    }

    QString name() const { return m_name; }

protected:
    void showEvent(QShowEvent *e) override
    {
        QWidget::showEvent(e);
        installWatchers();
    }

    // 方式 C（对子控件无效，仅用于验证）：子控件自身的 changeEvent 收不到 WindowStateChange
    void changeEvent(QEvent *e) override
    {
        if (e->type() == QEvent::WindowStateChange) {
            qInfo().noquote() << tag() << "[自身 changeEvent] 收到 WindowStateChange (意外)";
        }
        QWidget::changeEvent(e);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::WindowStateChange) {
            QWidget *top = window();
            qInfo().noquote() << tag() << "[eventFilter] 收到 WindowStateChange, watched ="
                              << watched->metaObject()->className()
                              << "| isMaximized() =" << (top && top->isMaximized())
                              << "| windowState() =" << stateName(top ? top->windowState() : Qt::WindowNoState);
            refreshLabel();
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    QString tag() const { return QStringLiteral("[%1]").arg(m_name); }

    void refreshLabel()
    {
        QWidget *top = window();
        const bool max = top && top->isMaximized();
        m_label->setText(QStringLiteral("%1：顶层窗口当前%2")
                             .arg(m_name, max ? QStringLiteral("已最大化 ✔") : QStringLiteral("未最大化")));
    }

    QString m_name;
    QLabel *m_label = nullptr;
    bool m_installed = false;
};

// 顶层窗口
class DemoWindow : public QWidget
{
    Q_OBJECT
public:
    DemoWindow()
    {
        setWindowTitle(QStringLiteral("窗口最大化状态监听 Demo"));
        resize(460, 280);

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(16, 16, 16, 16);
        root->setSpacing(10);

        m_topLabel = new QLabel(this);
        m_topLabel->setStyleSheet("font-size: 16px; font-weight: 600;");
        root->addWidget(m_topLabel);

        // 子控件（直接子级）
        m_child = new StateAwareChild(QStringLiteral("子控件 Child"), this);
        m_child->setStyleSheet("StateAwareChild { border: 1px solid #2980b9; border-radius: 4px; }");
        root->addWidget(m_child);

        // 孙子控件（嵌套更深，同样能监听顶层窗口）
        m_grandChild = new StateAwareChild(QStringLiteral("孙子控件 GrandChild"), m_child);
        m_grandChild->setStyleSheet("StateAwareChild { border: 1px dashed #27ae60; border-radius: 4px; }");
        m_child->layout()->addWidget(m_grandChild);

        auto *btnMax = new QPushButton(QStringLiteral("showMaximized()"), this);
        auto *btnNormal = new QPushButton(QStringLiteral("showNormal()"), this);
        connect(btnMax, &QPushButton::clicked, this, [this]() { showMaximized(); });
        connect(btnNormal, &QPushButton::clicked, this, [this]() { showNormal(); });

        auto *btnRow = new QHBoxLayout;
        btnRow->addWidget(btnMax);
        btnRow->addWidget(btnNormal);
        btnRow->addStretch();
        root->addLayout(btnRow);

        refreshLabel();
    }

protected:
    // 顶层窗口自己可以直接重写 changeEvent
    void changeEvent(QEvent *e) override
    {
        if (e->type() == QEvent::WindowStateChange) {
            qInfo().noquote() << "[顶层窗口] changeEvent: WindowStateChange | isMaximized() ="
                              << isMaximized() << "| windowState() =" << stateName(windowState());
            refreshLabel();
        }
        QWidget::changeEvent(e);
    }

private:
    void refreshLabel()
    {
        m_topLabel->setText(QStringLiteral("顶层窗口状态：%1")
                                .arg(isMaximized() ? QStringLiteral("已最大化 ✔") : QStringLiteral("普通 / 未最大化")));
    }

    QLabel *m_topLabel = nullptr;
    StateAwareChild *m_child = nullptr;
    StateAwareChild *m_grandChild = nullptr;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    DemoWindow window;
    window.show();

    // --autotest：程序化最大化/还原，验证日志
    if (app.arguments().contains(QStringLiteral("--autotest"))) {
        QTimer::singleShot(200, &window, [&window]() {
            qInfo().noquote() << "===== 调用 showMaximized() =====";
            window.showMaximized();
        });
        QTimer::singleShot(500, &window, [&window]() {
            qInfo().noquote() << "----- 当前 isMaximized() =" << window.isMaximized()
                              << "windowState() =" << stateName(window.windowState());
            qInfo().noquote() << "===== 调用 showNormal() =====";
            window.showNormal();
        });
        QTimer::singleShot(800, &window, [&window, &app]() {
            qInfo().noquote() << "----- 当前 isMaximized() =" << window.isMaximized()
                              << "windowState() =" << stateName(window.windowState());
            app.quit();
        });
    }

    return app.exec();
}

#include "windowstatedemo.moc"
