/**
* @file
* @brief QCheckBox 多行文本行为调研示例（Qt Widgets 原生行为，不依赖 QUControl 库）
* @author wuxw
*/

// QCheckBox 多行文本 Demo（Qt Widgets 原生行为调研，不依赖 QUControl 库）
// 演示：\n 固定换行、长文本被裁剪、以及「空 QCheckBox + 自动换行 QLabel」的替代方案
// 构建：cmake --build build --target CheckBoxWrapDemo
// 截图：./build/examples/CheckBoxWrapDemo --shot /tmp/checkboxwrap.png

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFontMetrics>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QDebug>
#include <QEvent>

// 点击右侧 QLabel 时联动切换左侧勾选框
class ToggleFilter : public QObject
{
public:
    explicit ToggleFilter(QCheckBox *cb) : m_cb(cb) {}

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (ev->type() == QEvent::MouseButtonRelease) {
            m_cb->toggle();
            return true;
        }
        return QObject::eventFilter(obj, ev);
    }

private:
    QCheckBox *m_cb;
};

// 小号灰色说明文字
static QLabel *makeHint(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    label->setStyleSheet("color: #666; font-size: 12px;");
    return label;
}

// 给 QCheckBox 加一圈虚线边框，方便观察它的实际几何尺寸
static void markBounds(QCheckBox *cb)
{
    cb->setStyleSheet("QCheckBox { border: 1px dashed #c0392b; }");
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QWidget window;
    window.setWindowTitle(QStringLiteral("QCheckBox 多行文本 Demo"));
    window.setFixedWidth(620);

    auto *root = new QVBoxLayout(&window);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(14);

    // ---------------- 1. 手动插入 \n：固定换行位置 ----------------
    auto *g1 = new QGroupBox(QStringLiteral("1. 手动插入 \\n（固定换行位置）"));
    auto *l1 = new QVBoxLayout(g1);

    auto *cbWrap = new QCheckBox(QStringLiteral("我已阅读并同意\n《用户协议》和《隐私政策》"));
    cbWrap->setChecked(true);
    markBounds(cbWrap);

    l1->addWidget(cbWrap);
    l1->addWidget(makeHint(QStringLiteral(
        "sizeHint = %1 × %2 px。文本按 \\n 分成两行，控件高度约为单行的两倍。")
        .arg(cbWrap->sizeHint().width()).arg(cbWrap->sizeHint().height())));
    root->addWidget(g1);

    // ---------------- 2. 不写 \n 的长文本 ----------------
    auto *g2 = new QGroupBox(QStringLiteral("2. 不写 \\n 的长文本（无自动换行）"));
    auto *l2 = new QVBoxLayout(g2);

    // 2a. 不限制宽度：控件被文本撑大
    auto *cbWide = new QCheckBox(QStringLiteral("我已阅读并同意《用户协议》和《隐私政策》以及全部补充条款"));
    markBounds(cbWide);
    l2->addWidget(cbWide);
    l2->addWidget(makeHint(QStringLiteral(
        "不限宽度：sizeHint = %1 × %2 px，控件被单行文本撑大，不会换行。")
        .arg(cbWide->sizeHint().width()).arg(cbWide->sizeHint().height())));

    // 2b. 限制 CheckBox 宽度为 128 px：文本被直接裁剪（不是自动换行，也不是省略号）
    auto *cbClip = new QCheckBox(QStringLiteral("我已阅读并同意《用户协议》和《隐私政策》以及全部补充条款"));
    cbClip->setFixedWidth(128);
    markBounds(cbClip);
    l2->addWidget(cbClip);
    l2->addWidget(makeHint(QStringLiteral(
        "setFixedWidth(128)：sizeHint 仍是 %1 × %2 px，但控件被压到 128 px，"
        "文本在右侧被硬裁剪，既不换行，也没有省略号。")
        .arg(cbClip->sizeHint().width()).arg(cbClip->sizeHint().height())));

    // 2c. 即使手动加了 \n，单行文本超过 128 px 依然会被裁剪
    auto *cbClipWrap = new QCheckBox(QStringLiteral("我已阅读并同意\n《用户协议》和《隐私政策》"));
    cbClipWrap->setFixedWidth(128);
    markBounds(cbClipWrap);
    l2->addWidget(cbClipWrap);
    l2->addWidget(makeHint(QStringLiteral(
        "带 \\n 的文本 + setFixedWidth(128)：换行生效了（高度 %1 px），"
        "但第二行仍超出 128 px 被裁剪。").arg(cbClipWrap->sizeHint().height())));
    root->addWidget(g2);

    // ---------------- 3. 自动换行的替代方案 ----------------
    auto *g3 = new QGroupBox(QStringLiteral("3. 需要自动换行时的替代方案"));
    auto *l3 = new QVBoxLayout(g3);

    auto *row = new QHBoxLayout;
    row->setSpacing(6);
    auto *cbEmpty = new QCheckBox;  // 文本留空，只保留勾选框
    auto *label = new QLabel(QStringLiteral(
        "我已阅读并同意《用户协议》和《隐私政策》以及全部补充条款，本段文字很长，会在容器宽度内自动换行。"));
    label->setWordWrap(true);
    // 让复选框与文字第一行大致对齐
    cbEmpty->setStyleSheet("QCheckBox { margin-top: 2px; }");
    row->addWidget(cbEmpty, 0, Qt::AlignTop);
    row->addWidget(label, 1);
    l3->addLayout(row);
    l3->addWidget(makeHint(QStringLiteral(
        "QCheckBox 文本留空 + 右侧 QLabel::setWordWrap(true)，并让 label 的点击切换勾选状态。")));

    label->setCursor(Qt::PointingHandCursor);
    label->installEventFilter(new ToggleFilter(cbEmpty));
    root->addWidget(g3);

    root->addStretch();

    window.show();

    // 命令行参数 --shot <path>：渲染成 PNG 便于离线检查
    const QStringList args = app.arguments();
    const int shotIdx = args.indexOf("--shot");
    if (shotIdx > 0 && shotIdx + 1 < args.size()) {
        const QString shotPath = args.at(shotIdx + 1);
        QTimer::singleShot(300, &window, [&window, &app, shotPath]() {
            const QPixmap pixmap = window.grab();
            pixmap.save(shotPath);
            qInfo().noquote() << "saved screenshot:" << shotPath
                              << pixmap.width() << "x" << pixmap.height();
            app.quit();
        });
    }

    return app.exec();
}
