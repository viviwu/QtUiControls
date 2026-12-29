/**
* @file
* @brief 调研程序：验证子控件不持有主窗口指针时如何感知窗口最大化事件
* @author wuxw
*/

// 验证：子控件拿不到 main window 指针时，如何感知窗口最大化事件
// 方案：子控件在构造时给 qApp 安装事件过滤器（不依赖 window()），
//       收到 QEvent::WindowStateChange 后用 w->isAncestorOf(this) 判断是否属于自己的顶层窗口。
// 场景：Panel A 构造时 parent=nullptr，show 前才挂进主窗口；
//       Panel B 构造时 parent=nullptr，主窗口显示之后才动态挂载。

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QDebug>

class ResponsivePanel : public QWidget
{
    Q_OBJECT
public:
    // parent 故意默认为 nullptr：构造时既没有父对象，也没有 main window 指针
    explicit ResponsivePanel(const QString &name, QWidget *parent = nullptr)
        : QWidget(parent), m_name(name)
    {
        // 关键一步：装到 qApp 上，而不是 window() 上
        qApp->installEventFilter(this);

        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(10, 8, 10, 8);
        lay->setSpacing(4);

        m_title = new QLabel(name, this);
        m_title->setStyleSheet("font-weight: 600;");
        m_state = new QLabel(QStringLiteral("状态：等待挂载 / 尚未收到状态变化"), this);
        m_extra = new QLabel(QStringLiteral("附加说明：窗口最大化时我会隐藏，普通尺寸时显示。"), this);
        m_extra->setStyleSheet("color: #666;");
        lay->addWidget(m_title);
        lay->addWidget(m_state);
        lay->addWidget(m_extra);

        setStyleSheet("ResponsivePanel { border: 1px solid #2980b9; border-radius: 4px; }");
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::WindowStateChange) {
            // 注意：qApp 会收到所有窗口的事件，必须过滤出「自己的顶层窗口」
            // 这里不调用 window()，用 isAncestorOf 判断归属
            auto *w = qobject_cast<QWidget *>(watched);
            if (w && w->isWindow() && (w == this || w->isAncestorOf(this))) {
                applyMaximized(w->isMaximized(), w);
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    void applyMaximized(bool max, QWidget *topLevel)
    {
        qInfo().noquote() << QStringLiteral("[%1] 收到 WindowStateChange: isMaximized = %2 | 顶层窗口 = %3")
                                 .arg(m_name,
                                      max ? QStringLiteral("true") : QStringLiteral("false"),
                                      topLevel->metaObject()->className());

        // 响应 UI 调整：最大化时隐藏次要说明，普通尺寸时显示
        m_extra->setVisible(!max);
        m_state->setText(max ? QStringLiteral("状态：窗口已最大化 → 隐藏次要说明，收紧布局")
                             : QStringLiteral("状态：窗口未最大化 → 显示次要说明，宽松布局"));
        setStyleSheet(max ? "ResponsivePanel { border: 2px solid #e67e22; border-radius: 4px; "
                            "background: #fff7ec; }"
                          : "ResponsivePanel { border: 1px solid #2980b9; border-radius: 4px; }");
    }

    QString m_name;
    QLabel *m_title = nullptr;
    QLabel *m_state = nullptr;
    QLabel *m_extra = nullptr;
};

class HubDemoWindow : public QWidget
{
    Q_OBJECT
public:
    HubDemoWindow()
    {
        setWindowTitle(QStringLiteral("无主窗口指针的子控件 · 最大化监听 Demo"));
        resize(520, 360);

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(16, 16, 16, 16);
        root->setSpacing(10);

        m_topLabel = new QLabel(this);
        m_topLabel->setStyleSheet("font-size: 16px; font-weight: 600;");
        root->addWidget(m_topLabel);

        // Panel A：构造时没有父对象，随后才放进布局
        m_panelA = new ResponsivePanel(QStringLiteral("Panel A（show 前挂载）"));
        root->addWidget(m_panelA);

        auto *btnRow = new QHBoxLayout;
        auto *btnAdd = new QPushButton(QStringLiteral("运行时挂载 Panel B"), this);
        auto *btnMax = new QPushButton(QStringLiteral("showMaximized()"), this);
        auto *btnNormal = new QPushButton(QStringLiteral("showNormal()"), this);
        connect(btnAdd, &QPushButton::clicked, this, [this]() { addPanelB(); });
        connect(btnMax, &QPushButton::clicked, this, [this]() { showMaximized(); });
        connect(btnNormal, &QPushButton::clicked, this, [this]() { showNormal(); });
        btnRow->addWidget(btnAdd);
        btnRow->addWidget(btnMax);
        btnRow->addWidget(btnNormal);
        btnRow->addStretch();
        root->addLayout(btnRow);

        m_root = root;
        refreshLabel();
    }

    // 主窗口显示之后才动态创建并挂载的子控件
    void addPanelB()
    {
        if (m_panelB)
            return;
        m_panelB = new ResponsivePanel(QStringLiteral("Panel B（运行时动态挂载）"));
        m_root->insertWidget(1, m_panelB);   // 插入到 Panel A 上方
        qInfo().noquote() << "[主窗口] 已动态挂载 Panel B，此时它之前从未持有过主窗口指针";
    }

protected:
    void changeEvent(QEvent *e) override
    {
        if (e->type() == QEvent::WindowStateChange) {
            qInfo().noquote() << "[顶层窗口] WindowStateChange | isMaximized ="
                              << isMaximized();
            refreshLabel();
        }
        QWidget::changeEvent(e);
    }

private:
    void refreshLabel()
    {
        m_topLabel->setText(QStringLiteral("顶层窗口：%1")
                                .arg(isMaximized() ? QStringLiteral("已最大化") : QStringLiteral("普通尺寸")));
    }

    QLabel *m_topLabel = nullptr;
    QVBoxLayout *m_root = nullptr;
    ResponsivePanel *m_panelA = nullptr;
    ResponsivePanel *m_panelB = nullptr;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    HubDemoWindow window;
    window.show();

    if (app.arguments().contains(QStringLiteral("--autotest"))) {
        QTimer::singleShot(150, &window, [&window]() {
            qInfo().noquote() << "===== 运行时挂载 Panel B =====";
            window.addPanelB();
        });
        QTimer::singleShot(350, &window, [&window]() {
            qInfo().noquote() << "===== 调用 showMaximized() =====";
            window.showMaximized();
        });
        QTimer::singleShot(650, &window, [&window]() {
            qInfo().noquote() << "===== 调用 showNormal() =====";
            window.showNormal();
        });
        QTimer::singleShot(950, &window, [&window, &app]() {
            qInfo().noquote() << "----- 结束：isMaximized =" << window.isMaximized();
            app.quit();
        });
    }

    return app.exec();
}

#include "windowstatehubdemo.moc"
