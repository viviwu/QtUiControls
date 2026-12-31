/**
* @file
* @brief LoginWindow 实现
* @author wuxw
*/

#include "view/login_window.h"

#include "net/omc_api_client.h"
#include "qu_switch.h"
#include "view/site_manager_dialog.h"
#include "view/omc_theme.h"

#include <QAction>
#include <QComboBox>
#include <QGuiApplication>
#include <QMenu>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSettings>
#include <QStyleHints>
#include <QTimer>
#include <QVBoxLayout>

namespace {

constexpr int kWindowWidth = 1000;
constexpr int kWindowHeight = 560;
// 左侧品牌区 : 右侧表单区 = 0.618 : 0.382（黄金分割）
constexpr double kBrandRatio = 0.618;
constexpr int kBrandWidth = static_cast<int>(kWindowWidth * kBrandRatio);
constexpr int kFormWidth = 320;

QIcon makeEyeIcon(bool visible)
{
    QPixmap pixmap(36, 36);
    pixmap.fill(Qt::transparent);
    pixmap.setDevicePixelRatio(2.0);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor(OmcTheme::color("textMuted")), 1.5);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    QPainterPath eye;
    eye.moveTo(4.0, 9.0);
    eye.quadTo(9.0, 3.6, 14.0, 9.0);
    eye.quadTo(9.0, 14.4, 4.0, 9.0);
    painter.drawPath(eye);
    painter.setBrush(QColor(OmcTheme::color("textMuted")));
    painter.drawEllipse(QPointF(9.0, 9.0), 1.9, 1.9);
    if (!visible) {
        painter.setPen(QPen(QColor(OmcTheme::color("textMuted")), 1.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(5.2, 13.2), QPointF(12.8, 4.8));
    }
    return QIcon(pixmap);
}

} // namespace

LoginWindow::LoginWindow(const OmcConfig *config, OmcApiClient *client, QWidget *parent)
    : QDialog(parent)
    , m_config(config)
    , m_client(client)
{
    setObjectName(QStringLiteral("loginWindow"));
    setWindowTitle(QStringLiteral("CSP-OMC 登录"));
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFixedSize(kWindowWidth, kWindowHeight);

    QSettings settings;
    m_sites = config ? config->sites : QList<OmcSite>();
    const QString savedSites = settings.value(QStringLiteral("sitesJson")).toString();
    if (!savedSites.isEmpty()) {
        const QJsonArray array = QJsonDocument::fromJson(savedSites.toUtf8()).array();
        QList<OmcSite> parsed;
        for (const QJsonValue &value : array) {
            const QJsonObject object = value.toObject();
            OmcSite site{object.value(QStringLiteral("name")).toString(),
                         object.value(QStringLiteral("ip")).toString()};
            if (!site.ip.isEmpty())
                parsed.append(site);
        }
        if (!parsed.isEmpty())
            m_sites = parsed;
    }
    if (m_sites.isEmpty() && config)
        m_sites = config->sites;

    buildUi();

    const bool remember = settings.value(QStringLiteral("remember"), true).toBool();
    m_rememberSwitch->setChecked(remember);
    const QString lastIp = settings.value(QStringLiteral("lastSiteIp")).toString();
    refreshSites(lastIp);
    if (remember)
        m_userEdit->setText(settings.value(QStringLiteral("lastUsername")).toString());
}

void LoginWindow::buildUi()
{
    // ------------------------------------------------------------------ 左侧品牌区
    auto *brand = new QWidget(this);
    brand->setObjectName(QStringLiteral("loginBrand"));
    brand->setAttribute(Qt::WA_TranslucentBackground, true);
    brand->setGeometry(0, 0, kBrandWidth, kWindowHeight);
    brand->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    auto *brandLayout = new QVBoxLayout(brand);
    brandLayout->setContentsMargins(56, 56, 56, 44);
    brandLayout->setSpacing(0);

    auto *logo = new QLabel(brand);
    logo->setObjectName(QStringLiteral("loginLogo"));
    logo->setFixedSize(199, 74);
    logo->setAlignment(Qt::AlignCenter);
    logo->setPixmap(QPixmap(QStringLiteral(":/brand/csco-logo4.png")));
    logo->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    brandLayout->addWidget(logo);
    brandLayout->addSpacing(26);

    auto *brandTitle = new QLabel(QStringLiteral("CSP-OMC"), brand);
    brandTitle->setObjectName(QStringLiteral("loginBrandTitle"));
    brandTitle->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    brandLayout->addWidget(brandTitle);
    brandLayout->addSpacing(10);

    auto *brandSub = new QLabel(QStringLiteral("世纪金牛座交易系统\n运营运维管理客户端"), brand);
    brandSub->setObjectName(QStringLiteral("loginBrandSub"));
    brandSub->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    brandLayout->addWidget(brandSub);
    brandLayout->addSpacing(36);

    const QStringList features = {
        QStringLiteral("多站点统一接入与账号授权"),
        QStringLiteral("客户 / 交易 / 运营一体化管理"),
        QStringLiteral("角色权限配置与合规审计"),
        QStringLiteral("交易与行情网关状态总览"),
    };
    for (const QString &feature : features) {
        auto *label = new QLabel(QStringLiteral("●  %1").arg(feature), brand);
        label->setObjectName(QStringLiteral("loginFeature"));
        label->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        brandLayout->addWidget(label);
        brandLayout->addSpacing(18);
    }
    brandLayout->addStretch(1);

    auto *brandFooter = new QLabel(QStringLiteral("© 2026 CSCO · Operation & Maintenance"), brand);
    brandFooter->setObjectName(QStringLiteral("loginBrandSub"));
    brandFooter->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    brandLayout->addWidget(brandFooter);

    // ------------------------------------------------------------------ 右侧表单区
    auto *panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("loginPanel"));
    panel->setAttribute(Qt::WA_TranslucentBackground, true);
    panel->setGeometry(kBrandWidth, 0, kWindowWidth - kBrandWidth, kWindowHeight);

    const int panelSideMargin = (kWindowWidth - kBrandWidth - kFormWidth) / 2;
    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(panelSideMargin, 44, panelSideMargin, 34);
    panelLayout->setSpacing(0);

    auto *topRow = new QHBoxLayout;
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->addStretch(1);
    auto *themeButton = new QPushButton(OmcTheme::themeButtonLabel(), panel);
    themeButton->setObjectName(QStringLiteral("themeButton"));
    themeButton->setCursor(Qt::PointingHandCursor);
    themeButton->setAutoDefault(false);
    auto updateThemeTip = [themeButton]() {
        themeButton->setText(OmcTheme::themeButtonLabel());
        themeButton->setToolTip(QStringLiteral("界面配色：%1 · 当前生效 %2")
                                    .arg(OmcTheme::themeButtonLabel(),
                                         OmcTheme::isDark() ? QStringLiteral("时尚黑")
                                                            : QStringLiteral("典雅白")));
    };
    updateThemeTip();
    connect(themeButton, &QPushButton::clicked, this, [themeButton, updateThemeTip]() {
        auto *menu = themeButton->findChild<QMenu *>(QStringLiteral("themeMenu"));
        if (!menu)
            menu = OmcTheme::createThemeMenu(themeButton, updateThemeTip);
        menu->exec(themeButton->mapToGlobal(QPoint(0, themeButton->height() + 4)));
    });
    if (QStyleHints *hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this,
                [updateThemeTip](Qt::ColorScheme) { updateThemeTip(); });
    }
    topRow->addWidget(themeButton);
    topRow->addSpacing(6);
    auto *closeButton = new QPushButton(QStringLiteral("×"), panel);
    closeButton->setObjectName(QStringLiteral("loginClose"));
    closeButton->setFixedWidth(28);
    closeButton->setCursor(Qt::PointingHandCursor);
    closeButton->setFlat(true);
    closeButton->setAutoDefault(false);
    topRow->addWidget(closeButton);
    panelLayout->addLayout(topRow);
    panelLayout->addSpacing(10);

    auto *title = new QLabel(QStringLiteral("欢迎登录"), panel);
    title->setObjectName(QStringLiteral("loginTitle"));
    panelLayout->addWidget(title);
    panelLayout->addSpacing(6);

    auto *subtitle = new QLabel(QStringLiteral("选择站点并使用管理员账号登录"), panel);
    subtitle->setObjectName(QStringLiteral("loginSubtitle"));
    subtitle->setWordWrap(true);
    panelLayout->addWidget(subtitle);
    panelLayout->addSpacing(22);

    auto *siteLabel = new QLabel(QStringLiteral("登录站点"), panel);
    siteLabel->setObjectName(QStringLiteral("loginLabel"));
    panelLayout->addWidget(siteLabel);
    panelLayout->addSpacing(6);

    auto *siteRow = new QHBoxLayout;
    siteRow->setContentsMargins(0, 0, 0, 0);
    siteRow->setSpacing(8);
    m_siteCombo = new QComboBox(panel);
    m_siteCombo->setObjectName(QStringLiteral("loginCombo"));
    m_siteCombo->setCursor(Qt::PointingHandCursor);
    auto *manageButton = new QPushButton(QStringLiteral("管理"), panel);
    manageButton->setObjectName(QStringLiteral("loginGhost"));
    manageButton->setFixedWidth(64);
    manageButton->setCursor(Qt::PointingHandCursor);
    manageButton->setAutoDefault(false);
    siteRow->addWidget(m_siteCombo, 1);
    siteRow->addWidget(manageButton);
    panelLayout->addLayout(siteRow);
    panelLayout->addSpacing(12);

    auto *userLabel = new QLabel(QStringLiteral("登录账号"), panel);
    userLabel->setObjectName(QStringLiteral("loginLabel"));
    panelLayout->addWidget(userLabel);
    panelLayout->addSpacing(6);
    m_userEdit = new QLineEdit(panel);
    m_userEdit->setObjectName(QStringLiteral("loginEdit"));
    m_userEdit->setPlaceholderText(QStringLiteral("请输入管理员登录账号"));
    m_userEdit->setClearButtonEnabled(true);
    panelLayout->addWidget(m_userEdit);
    panelLayout->addSpacing(12);

    auto *passLabel = new QLabel(QStringLiteral("登录密码"), panel);
    passLabel->setObjectName(QStringLiteral("loginLabel"));
    panelLayout->addWidget(passLabel);
    panelLayout->addSpacing(6);
    m_passEdit = new QLineEdit(panel);
    m_passEdit->setObjectName(QStringLiteral("loginEdit"));
    m_passEdit->setPlaceholderText(QStringLiteral("请输入登录密码"));
    m_passEdit->setEchoMode(QLineEdit::Password);
    auto *eyeAction = m_passEdit->addAction(makeEyeIcon(false), QLineEdit::TrailingPosition);
    eyeAction->setToolTip(QStringLiteral("显示 / 隐藏密码"));
    connect(eyeAction, &QAction::triggered, this, [this, eyeAction]() {
        const bool plain = m_passEdit->echoMode() == QLineEdit::Normal;
        m_passEdit->setEchoMode(plain ? QLineEdit::Password : QLineEdit::Normal);
        eyeAction->setIcon(makeEyeIcon(!plain));
    });
    panelLayout->addWidget(m_passEdit);
    panelLayout->addSpacing(12);

    auto *optionRow = new QHBoxLayout;
    optionRow->setContentsMargins(0, 0, 0, 0);
    optionRow->setSpacing(8);
    m_rememberSwitch = new QUSwitch(false, panel);
    m_rememberSwitch->setFixedSize(44, 26);
    auto *rememberLabel = new QLabel(QStringLiteral("记住账号与站点"), panel);
    rememberLabel->setObjectName(QStringLiteral("loginLabel"));
    optionRow->addWidget(m_rememberSwitch);
    optionRow->addWidget(rememberLabel);
    optionRow->addStretch(1);
    panelLayout->addLayout(optionRow);
    panelLayout->addSpacing(4);

    m_modeHintLabel = new QLabel(panel);
    m_modeHintLabel->setObjectName(QStringLiteral("loginVersion"));
#ifdef FAKE_DATA_MODE
    m_modeHintLabel->setText(QStringLiteral("模拟数据模式 · 通过 API 客户端返回本地响应"));
#else
    m_modeHintLabel->setText(QStringLiteral("在线校验 · 站点接口登录"));
#endif
    panelLayout->addWidget(m_modeHintLabel);
    panelLayout->addSpacing(10);

    m_errorLabel = new QLabel(panel);
    m_errorLabel->setObjectName(QStringLiteral("loginError"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->hide();
    panelLayout->addWidget(m_errorLabel);
    panelLayout->addStretch(1);

    auto *loginButton = new QPushButton(QStringLiteral("登 录"), panel);
    loginButton->setObjectName(QStringLiteral("loginButton"));
    loginButton->setCursor(Qt::PointingHandCursor);
    loginButton->setDefault(true);
    panelLayout->addWidget(loginButton);
    panelLayout->addSpacing(10);

    auto *versionLabel = new QLabel(panel);
    versionLabel->setObjectName(QStringLiteral("loginVersion"));
    versionLabel->setAlignment(Qt::AlignCenter);
    versionLabel->setText(QStringLiteral("%1  v%2")
                              .arg(m_config ? m_config->appTitle : QStringLiteral("CSP-OMC"),
                                   m_config ? m_config->version : QStringLiteral("2.0.0")));
    panelLayout->addWidget(versionLabel);

    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(manageButton, &QPushButton::clicked, this, &LoginWindow::openSiteManager);
    connect(loginButton, &QPushButton::clicked, this, [this]() {
        attemptLogin(m_userEdit->text().trimmed(), m_passEdit->text());
    });
    connect(m_userEdit, &QLineEdit::returnPressed, this, [this]() {
        m_passEdit->setFocus(Qt::OtherFocusReason);
        m_passEdit->selectAll();
    });
    connect(m_passEdit, &QLineEdit::returnPressed, this, [this]() {
        attemptLogin(m_userEdit->text().trimmed(), m_passEdit->text());
    });
    connect(m_userEdit, &QLineEdit::textChanged, this, [this](const QString &) { clearError(); });
    connect(m_passEdit, &QLineEdit::textChanged, this, [this](const QString &) { clearError(); });

    m_userEdit->setFocus(Qt::OtherFocusReason);
}

void LoginWindow::refreshSites(const QString &preferredIp)
{
    m_siteCombo->clear();
    int activeIndex = 0;
    for (int i = 0; i < m_sites.size(); ++i) {
        const OmcSite &site = m_sites.at(i);
        m_siteCombo->addItem(QStringLiteral("%1  ·  %2").arg(site.name, site.ip));
        if (!preferredIp.isEmpty() && site.ip == preferredIp)
            activeIndex = i;
    }
    if (!m_sites.isEmpty())
        m_siteCombo->setCurrentIndex(activeIndex);
}

int LoginWindow::currentSiteIndex() const
{
    return m_siteCombo ? m_siteCombo->currentIndex() : -1;
}

void LoginWindow::openSiteManager()
{
    SiteManagerDialog dialog(m_sites, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_sites = dialog.sites();
    if (m_sites.isEmpty())
        m_sites = m_config ? m_config->sites : QList<OmcSite>();
    QJsonArray array;
    for (const OmcSite &site : m_sites) {
        QJsonObject object;
        object.insert(QStringLiteral("name"), site.name);
        object.insert(QStringLiteral("ip"), site.ip);
        array.append(object);
    }
    QSettings().setValue(QStringLiteral("sitesJson"),
                         QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
    const int index = qMax(0, m_siteCombo->currentIndex());
    const QString currentIp = index >= 0 && index < m_sites.size() ? m_sites.at(index).ip : QString();
    refreshSites(currentIp);
    if (m_siteCombo->count() > 0)
        m_siteCombo->setCurrentIndex(qMin(index, m_siteCombo->count() - 1));
}

bool LoginWindow::attemptLogin(const QString &username, const QString &password)
{
    if (m_siteCombo->currentIndex() < 0 || m_siteCombo->currentIndex() >= m_sites.size()) {
        showError(QStringLiteral("请先选择登录站点，或点击「管理」添加站点。"));
        return false;
    }
    if (username.isEmpty()) {
        showError(QStringLiteral("请输入登录账号。"));
        m_userEdit->setFocus(Qt::OtherFocusReason);
        return false;
    }
    if (password.isEmpty()) {
        showError(QStringLiteral("请输入登录密码。"));
        m_passEdit->setFocus(Qt::OtherFocusReason);
        return false;
    }

    const OmcSite site = m_sites.at(m_siteCombo->currentIndex());
    OmcUser user;
    if (!m_client) {
        showError(QStringLiteral("未配置接口客户端，无法登录。"));
        return false;
    } else {
        m_client->setHost(site.ip);
        const OmcApiResponse response = m_client->login(username, password);
        if (!response.ok()) {
            const QString message = response.message();
            showError(message.isEmpty() ? QStringLiteral("登录失败，请检查账号或密码。") : message);
            m_passEdit->setFocus(Qt::OtherFocusReason);
            m_passEdit->selectAll();
            return false;
        }
        user.username = m_client->username().isEmpty() ? username : m_client->username();
        user.password.clear();
        user.name = m_client->displayName().isEmpty() ? user.username : m_client->displayName();
        user.role = m_client->hasPermission(10000) ? QStringLiteral("系统管理员")
            : (m_client->hasPermission(10001) ? QStringLiteral("业务运营人员") : QStringLiteral("管理员"));
    }

    m_user = user;
    m_site = site;
    QSettings settings;
    settings.setValue(QStringLiteral("remember"), m_rememberSwitch->isChecked());
    settings.remove(QStringLiteral("offlineMode"));
    settings.setValue(QStringLiteral("lastSiteIp"), m_site.ip);
    if (m_rememberSwitch->isChecked())
        settings.setValue(QStringLiteral("lastUsername"), m_user.username);
    else
        settings.remove(QStringLiteral("lastUsername"));
    clearError();
    accept();
    return true;
}

void LoginWindow::showError(const QString &message)
{
    m_errorLabel->setText(message);
    m_errorLabel->show();
}

void LoginWindow::clearError()
{
    if (!m_errorLabel->isHidden()) {
        m_errorLabel->clear();
        m_errorLabel->hide();
    }
}

void LoginWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF cardRect = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath card;
    card.addRoundedRect(cardRect, 20, 20);

    painter.setPen(QPen(QColor(OmcTheme::color("border")), 1));
    painter.setBrush(QColor(OmcTheme::color("surface")));
    painter.drawPath(card);

    painter.save();
    painter.setClipPath(card);

    const QRectF brandRect(0, 0, kBrandWidth, kWindowHeight);
    QLinearGradient gradient(brandRect.topLeft(), brandRect.bottomRight());
    gradient.setColorAt(0.0, QColor(OmcTheme::color("brandGradientStart")));
    gradient.setColorAt(0.55, QColor(OmcTheme::color("brandGradientMid")));
    gradient.setColorAt(1.0, QColor(OmcTheme::color("brandGradientLight")));
    painter.fillRect(brandRect, gradient);

    // 装饰性半透明圆环（限定在左侧品牌区内，不溢出到表单区）
    painter.setClipRect(brandRect, Qt::IntersectClip);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 18));
    painter.drawEllipse(QPointF(520, 90), 185, 185);
    painter.setBrush(QColor(255, 255, 255, 14));
    painter.drawEllipse(QPointF(90, 520), 220, 220);
    painter.setBrush(QColor(255, 255, 255, 22));
    painter.drawEllipse(QPointF(540, 460), 100, 100);

    painter.restore();
}

void LoginWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && event->position().y() < 72) {
        m_dragging = true;
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QDialog::mousePressEvent(event);
}

void LoginWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragOffset);
        event->accept();
        return;
    }
    QDialog::mouseMoveEvent(event);
}

void LoginWindow::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    QDialog::mouseReleaseEvent(event);
}

void LoginWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }
    QDialog::keyPressEvent(event);
}
