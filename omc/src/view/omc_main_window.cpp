/**
* @file
* @brief OmcMainWindow 实现
* @author wuxw
*/

#include "view/omc_main_window.h"

#include "app/omc_store.h"
#include "qu_notice_dialog.h"
#include "view/omc_dashboard.h"
#include "view/omc_module_page.h"
#include "view/omc_theme.h"

#include <QCloseEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {

QIcon makeNavIcon(const QString &glyph)
{
    QPixmap pixmap(52, 52);
    pixmap.fill(Qt::transparent);
    pixmap.setDevicePixelRatio(2.0);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient gradient(0, 0, 26, 26);
    gradient.setColorAt(0.0, QColor(OmcTheme::color("brandGradientLight")));
    gradient.setColorAt(1.0, QColor(OmcTheme::color("brand")));
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(QRectF(1, 1, 24, 24), 7, 7);
    QFont font;
    font.setPixelSize(12);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(QStringLiteral("#FFFFFF")));
    painter.drawText(QRectF(1, 1, 24, 24), Qt::AlignCenter, glyph.left(1));
    return QIcon(pixmap);
}

QIcon makeSearchIcon()
{
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);
    pixmap.setDevicePixelRatio(2.0);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor(OmcTheme::color("textFaint")), 1.6);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QPointF(7.0, 7.0), 4.2, 4.2);
    painter.drawLine(QPointF(10.2, 10.2), QPointF(13.4, 13.4));
    return QIcon(pixmap);
}

} // namespace

OmcMainWindow::OmcMainWindow(const OmcConfig *config, OmcStore *store, const OmcUser &user,
                             const OmcSite &site, QWidget *parent)
    : QMainWindow(parent)
    , m_config(config)
    , m_store(store)
    , m_user(user)
    , m_site(site)
{
    setObjectName(QStringLiteral("omcMainWindow"));
    setWindowTitle(QStringLiteral("OMC(%1@%2)").arg(user.username, site.name));
    resize(1440, 900);
    setMinimumSize(1180, 720);

    buildUi();
    buildStatusBar();
    updateNavigationState();
    updateCrumb();
}

void OmcMainWindow::buildUi()
{
    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("omcCentral"));
    setCentralWidget(central);

    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ------------------------------------------------------------------ 侧边栏
    buildSidebar(central, root);

    // ------------------------------------------------------------------ 右侧区域
    auto *right = new QWidget(central);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);
    buildTopBar(right, rightLayout);

    m_tabs = new QTabWidget(right);
    m_tabs->setObjectName(QStringLiteral("workspace"));
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->setElideMode(Qt::ElideRight);
    m_tabs->setUsesScrollButtons(true);

    m_dashboard = new OmcDashboard(m_config, m_store, m_user, m_site, m_tabs);
    m_tabs->addTab(m_dashboard, QStringLiteral("工作台"));
    m_tabs->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
    m_tabs->tabBar()->setTabButton(0, QTabBar::LeftSide, nullptr);
    m_tabs->setTabToolTip(0, QStringLiteral("工作台首页"));
    connect(m_dashboard, &OmcDashboard::moduleRequested, this, &OmcMainWindow::openModule);
    connect(m_tabs, &QTabWidget::currentChanged, this, &OmcMainWindow::onTabChanged);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &OmcMainWindow::onTabCloseRequested);
    rightLayout->addWidget(m_tabs, 1);

    root->addWidget(right, 1);
}

void OmcMainWindow::buildSidebar(QWidget *parent, QHBoxLayout *rootLayout)
{
    m_sidebar = new QFrame(parent);
    m_sidebar->setObjectName(QStringLiteral("sidebar"));
    m_sidebar->setAttribute(Qt::WA_StyledBackground, true);
    m_sidebar->setFixedWidth(238);
    auto *sidebarLayout = new QVBoxLayout(m_sidebar);
    sidebarLayout->setContentsMargins(12, 16, 12, 12);
    sidebarLayout->setSpacing(10);

    auto *brandRow = new QHBoxLayout;
    brandRow->setContentsMargins(6, 0, 6, 0);
    brandRow->setSpacing(10);
    auto *logo = new QLabel(m_sidebar);
    logo->setObjectName(QStringLiteral("brandLogo"));
    logo->setFixedSize(40, 40);
    logo->setAlignment(Qt::AlignCenter);
    logo->setPixmap(QPixmap(QStringLiteral(":/brand/csco-logo-mark.png"))
                        .scaled(30, 30, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto *brandColumn = new QVBoxLayout;
    brandColumn->setContentsMargins(0, 0, 0, 0);
    brandColumn->setSpacing(0);
    auto *brandTitle = new QLabel(QStringLiteral("OMC"), m_sidebar);
    brandTitle->setObjectName(QStringLiteral("brandTitle"));
    auto *brandSub = new QLabel(QStringLiteral("运营运维管理端"), m_sidebar);
    brandSub->setObjectName(QStringLiteral("brandSub"));
    brandColumn->addWidget(brandTitle);
    brandColumn->addWidget(brandSub);
    brandRow->addWidget(logo);
    brandRow->addLayout(brandColumn);
    brandRow->addStretch(1);
    sidebarLayout->addLayout(brandRow);

    m_navSearch = new QLineEdit(m_sidebar);
    m_navSearch->setObjectName(QStringLiteral("navSearch"));
    m_navSearch->setPlaceholderText(QStringLiteral("搜索功能模块…"));
    m_navSearch->setClearButtonEnabled(true);
    m_navSearch->addAction(makeSearchIcon(), QLineEdit::LeadingPosition);
    connect(m_navSearch, &QLineEdit::textChanged, this, [this](const QString &) { applyNavFilter(); });
    sidebarLayout->addWidget(m_navSearch);

    m_navScroll = new QScrollArea(m_sidebar);
    m_navScroll->setObjectName(QStringLiteral("navScroll"));
    m_navScroll->setWidgetResizable(true);
    m_navScroll->setFrameShape(QFrame::NoFrame);
    m_navScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *container = new QWidget(m_navScroll);
    container->setObjectName(QStringLiteral("navContainer"));
    auto *navLayout = new QVBoxLayout(container);
    navLayout->setContentsMargins(0, 2, 0, 2);
    navLayout->setSpacing(2);

    for (const OmcGroupDef &group : m_config->groups) {
        auto *groupTitle = new QLabel(group.name, container);
        groupTitle->setObjectName(QStringLiteral("navGroupTitle"));
        navLayout->addWidget(groupTitle);
        m_navGroupTitles.insert(group.name, groupTitle);
        m_navGroupModules.insert(group.name, group.modules);

        for (const QString &key : group.modules) {
            const OmcModuleDef *def = m_config->module(key);
            if (!def)
                continue;
            auto *button = new QPushButton(def->schema.titleOrName(), container);
            button->setObjectName(QStringLiteral("navItem"));
            button->setIcon(makeNavIcon(def->icon));
            button->setIconSize(QSize(24, 24));
            button->setCursor(Qt::PointingHandCursor);
            button->setProperty("active", false);
            button->setToolTip(QStringLiteral("%1 · %2").arg(group.name, def->schema.subtitle));
            connect(button, &QPushButton::clicked, this, [this, key]() { openModule(key); });
            navLayout->addWidget(button);
            m_navButtons.insert(key, button);
        }
    }
    navLayout->addStretch(1);
    m_navScroll->setWidget(container);
    sidebarLayout->addWidget(m_navScroll, 1);

    auto *footer = new QLabel(QStringLiteral("CSP-OMC v%1 · 不接入行情").arg(m_config->version), m_sidebar);
    footer->setObjectName(QStringLiteral("brandSub"));
    footer->setAlignment(Qt::AlignCenter);
    sidebarLayout->addWidget(footer);

    rootLayout->addWidget(m_sidebar);
}

void OmcMainWindow::buildTopBar(QWidget *parent, QVBoxLayout *layout)
{
    auto *topBar = new QFrame(parent);
    topBar->setObjectName(QStringLiteral("topBar"));
    topBar->setAttribute(Qt::WA_StyledBackground, true);
    topBar->setFixedHeight(54);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(22, 0, 18, 0);
    topLayout->setSpacing(8);

    m_crumbLabel = new QLabel(QStringLiteral("工作台"), topBar);
    m_crumbLabel->setObjectName(QStringLiteral("crumbLabel"));
    topLayout->addWidget(m_crumbLabel, 0, Qt::AlignVCenter);
    topLayout->addStretch(1);

    const bool online = m_store && m_store->isOnline();
#ifdef FAKE_DATA_MODE
    const bool fakeData = online;
#else
    const bool fakeData = false;
#endif
    const QString siteChipText = fakeData
        ? QStringLiteral("● 模拟数据 · 本地")
        : (online ? QStringLiteral("● 已连接 · %1").arg(m_config->siteLabel(m_site))
                  : QStringLiteral("● 离线演示 · 本地数据"));
    m_siteChip = new QLabel(siteChipText, topBar);
    m_siteChip->setObjectName(QStringLiteral("siteChip"));
    m_siteChip->setAlignment(Qt::AlignCenter);
    m_siteChip->setToolTip(fakeData
                               ? QStringLiteral("FAKE_DATA_MODE：由本地 RecordRepository 生成模拟接口响应")
                               : (online ? QStringLiteral("当前接入站点（接口地址 http://%1:9999）").arg(m_site.ip)
                                         : QStringLiteral("离线演示模式：使用本地示例数据与演示账号")));
    m_userChip = new QLabel(QStringLiteral("%1 · %2").arg(m_user.username, m_user.name), topBar);
    m_userChip->setObjectName(QStringLiteral("userChip"));
    m_userChip->setAlignment(Qt::AlignCenter);
    m_userChip->setToolTip(QStringLiteral("当前登录账号：%1（%2）").arg(m_user.name, m_user.role));
    auto *themeButton = new QPushButton(OmcTheme::themeButtonLabel(), topBar);
    themeButton->setObjectName(QStringLiteral("themeButton"));
    themeButton->setCursor(Qt::PointingHandCursor);
    auto updateThemeTip = [themeButton]() {
        themeButton->setText(OmcTheme::themeButtonLabel());
        themeButton->setToolTip(QStringLiteral("界面配色：%1 · 当前生效 %2")
                                    .arg(OmcTheme::themeButtonLabel(),
                                         OmcTheme::isDark() ? QStringLiteral("时尚黑")
                                                            : QStringLiteral("典雅白")));
    };
    updateThemeTip();
    connect(themeButton, &QPushButton::clicked, this, [this, themeButton, updateThemeTip]() {
        auto *menu = themeButton->findChild<QMenu *>(QStringLiteral("themeMenu"));
        if (!menu)
            menu = OmcTheme::createThemeMenu(themeButton, updateThemeTip);
        menu->exec(themeButton->mapToGlobal(QPoint(0, themeButton->height() + 4)));
    });
    if (QStyleHints *hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this,
                [updateThemeTip](Qt::ColorScheme) { updateThemeTip(); });
    }
    auto *logoutButton = new QPushButton(QStringLiteral("退出登录"), topBar);
    logoutButton->setObjectName(QStringLiteral("logoutButton"));
    logoutButton->setCursor(Qt::PointingHandCursor);
    connect(logoutButton, &QPushButton::clicked, this, [this]() { emit logoutRequested(); });

    topLayout->addWidget(m_siteChip, 0, Qt::AlignVCenter);
    topLayout->addWidget(m_userChip, 0, Qt::AlignVCenter);
    topLayout->addWidget(themeButton, 0, Qt::AlignVCenter);
    topLayout->addWidget(logoutButton, 0, Qt::AlignVCenter);
    layout->addWidget(topBar);
}

void OmcMainWindow::buildStatusBar()
{
    QStatusBar *bar = statusBar();
    bar->setObjectName(QStringLiteral("omcStatusBar"));
    bar->setSizeGripEnabled(false);
    const bool online = m_store && m_store->isOnline();
#ifdef FAKE_DATA_MODE
    const bool fakeData = online;
#else
    const bool fakeData = false;
#endif
    const QString connectionText = fakeData
        ? QStringLiteral("<span style=\"color:#F79009\">●</span>  模拟数据 · 本地响应 · %1")
              .arg(m_config->appTitle)
        : (online
        ? QStringLiteral("<span style=\"color:#12B76A\">●</span>  已连接 · %1 · %2")
              .arg(m_config->siteLabel(m_site), m_config->appTitle)
        : QStringLiteral("<span style=\"color:#F79009\">●</span>  离线演示 · 本地数据 · %1")
              .arg(m_config->appTitle));
    auto *left = new QLabel(connectionText, bar);
    left->setObjectName(QStringLiteral("statusLeft"));
    left->setTextFormat(Qt::RichText);
    auto *right = new QLabel(QStringLiteral("当前登录：%1（%2） · v%3").arg(m_user.username, m_user.role, m_config->version), bar);
    right->setObjectName(QStringLiteral("statusRight"));
    bar->addWidget(left, 1);
    bar->addPermanentWidget(right);
}

OmcModulePage *OmcMainWindow::openModule(const QString &key)
{
    const OmcModuleDef *def = m_config->module(key);
    if (!def)
        return nullptr;
    OmcModulePage *page = m_pages.value(key, nullptr);
    if (!page) {
        page = new OmcModulePage(def, m_config, m_store, m_tabs);
        m_pages.insert(key, page);
        const int index = m_tabs->addTab(page, def->schema.titleOrName());
        m_tabs->setTabToolTip(index, QStringLiteral("%1 · %2").arg(def->group, def->schema.titleOrName()));
    }
    m_tabs->setCurrentWidget(page);
    updateNavigationState();
    updateCrumb();
    emit moduleOpened(key);
    return page;
}

QString OmcMainWindow::currentModuleKey() const
{
    QWidget *current = m_tabs ? m_tabs->currentWidget() : nullptr;
    for (auto it = m_pages.constBegin(); it != m_pages.constEnd(); ++it) {
        if (it.value() == current)
            return it.key();
    }
    return QString();
}

QStringList OmcMainWindow::openModuleKeys() const
{
    return m_pages.keys();
}

void OmcMainWindow::clickNav(const QString &key)
{
    if (QPushButton *button = m_navButtons.value(key, nullptr))
        button->click();
}

void OmcMainWindow::setNavFilter(const QString &keyword)
{
    m_navSearch->setText(keyword);
    applyNavFilter();
}

void OmcMainWindow::applyNavFilter()
{
    const QString keyword = m_navSearch->text().trimmed();
    for (const OmcGroupDef &group : m_config->groups) {
        bool anyVisible = false;
        for (const QString &key : group.modules) {
            const OmcModuleDef *def = m_config->module(key);
            QPushButton *button = m_navButtons.value(key, nullptr);
            if (!def || !button)
                continue;
            const bool visible = keyword.isEmpty()
                || def->schema.titleOrName().contains(keyword, Qt::CaseInsensitive)
                || group.name.contains(keyword, Qt::CaseInsensitive)
                || def->schema.subtitle.contains(keyword, Qt::CaseInsensitive);
            button->setVisible(visible);
            anyVisible = anyVisible || visible;
        }
        if (QLabel *title = m_navGroupTitles.value(group.name, nullptr))
            title->setVisible(anyVisible);
    }
}

void OmcMainWindow::repolish(QWidget *widget)
{
    if (!widget)
        return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

void OmcMainWindow::updateNavigationState()
{
    const QString current = currentModuleKey();
    for (auto it = m_navButtons.constBegin(); it != m_navButtons.constEnd(); ++it) {
        const bool active = it.key() == current;
        if (it.value()->property("active").toBool() != active) {
            it.value()->setProperty("active", active);
            repolish(it.value());
        }
    }
}

void OmcMainWindow::updateCrumb()
{
    const QString key = currentModuleKey();
    const OmcModuleDef *def = key.isEmpty() ? nullptr : m_config->module(key);
    if (def)
        m_crumbLabel->setText(QStringLiteral("%1  /  %2").arg(def->group, def->schema.titleOrName()));
    else
        m_crumbLabel->setText(QStringLiteral("工作台"));
}

void OmcMainWindow::onTabChanged(int index)
{
    Q_UNUSED(index);
    updateNavigationState();
    updateCrumb();
    if (m_tabs && m_tabs->currentWidget() == m_dashboard && m_dashboard)
        m_dashboard->refresh();
}

void OmcMainWindow::onTabCloseRequested(int index)
{
    if (index <= 0)
        return;
    QWidget *widget = m_tabs->widget(index);
    QString key;
    for (auto it = m_pages.constBegin(); it != m_pages.constEnd(); ++it) {
        if (it.value() == widget) {
            key = it.key();
            break;
        }
    }
    if (!key.isEmpty())
        m_pages.remove(key);
    m_tabs->removeTab(index);
    if (widget)
        widget->deleteLater();
    updateNavigationState();
    updateCrumb();
}

void OmcMainWindow::closeEvent(QCloseEvent *event)
{
    if (m_confirmationsEnabled) {
        if (!QUNoticeDialog::confirm(this, QStringLiteral("退出 OMC"),
                                     QStringLiteral("确定要退出运营运维管理端吗？未保存的表单修改将丢失。"),
                                     QStringLiteral("退出登录"), QStringLiteral("取消"))) {
            event->ignore();
            return;
        }
    }
    event->accept();
}

void OmcMainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    for (OmcModulePage *page : std::as_const(m_pages)) {
        if (page && page->isVisible())
            page->update();
    }
}
