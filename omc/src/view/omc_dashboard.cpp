/**
* @file
* @brief OmcDashboard 实现
* @author wuxw
*/

#include "view/omc_dashboard.h"

#include "app/omc_store.h"
#include "storage/record_repository.h"
#include "view/omc_theme.h"

#include <QAbstractButton>
#include <QDateTime>
#include <QEnterEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QVBoxLayout>

namespace {

/// 快捷入口磁贴：自绘圆角卡片（图标 + 标题 + 副标题），整块可点击
class QuickTileButton : public QAbstractButton {
public:
    QuickTileButton(const QString &icon, const QString &title, const QString &subtitle,
                    QWidget *parent = nullptr)
        : QAbstractButton(parent)
        , m_icon(icon.left(1))
        , m_title(title)
        , m_subtitle(subtitle)
    {
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(74);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setToolTip(QStringLiteral("%1 · %2").arg(title, subtitle));
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        m_hover = true;
        update();
        QAbstractButton::enterEvent(event);
    }
    void leaveEvent(QEvent *event) override
    {
        m_hover = false;
        update();
        QAbstractButton::leaveEvent(event);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        painter.setPen(QPen(m_hover ? QColor(OmcTheme::color("brandBorder"))
                                    : QColor(OmcTheme::color("borderSubtle")), 1));
        painter.setBrush(m_hover ? QColor(OmcTheme::color("brandSoft"))
                                 : QColor(OmcTheme::color("surfaceRowAlt")));
        painter.drawRoundedRect(card, 12, 12);

        const QRectF iconRect(12, (height() - 36) / 2.0, 36, 36);
        QLinearGradient gradient(iconRect.topLeft(), iconRect.bottomRight());
        gradient.setColorAt(0.0, QColor(OmcTheme::color("brand")));
        gradient.setColorAt(1.0, QColor(OmcTheme::color("brandPrimaryHover")));
        painter.setPen(Qt::NoPen);
        painter.setBrush(gradient);
        painter.drawRoundedRect(iconRect, 10, 10);

        QFont iconFont = font();
        iconFont.setPointSizeF(13.0);
        iconFont.setWeight(QFont::Bold);
        painter.setFont(iconFont);
        painter.setPen(QColor(QStringLiteral("#FFFFFF")));
        painter.drawText(iconRect, Qt::AlignCenter, m_icon);

        const qreal textX = iconRect.right() + 12.0;
        const qreal textWidth = qMax<qreal>(10.0, width() - textX - 12.0);
        QFont titleFont = font();
        titleFont.setPointSizeF(12.5);
        titleFont.setWeight(QFont::DemiBold);
        painter.setFont(titleFont);
        painter.setPen(QColor(OmcTheme::color("text")));
        const QFontMetricsF titleMetrics(titleFont);
        painter.drawText(QRectF(textX, 16, textWidth, 20), Qt::AlignLeft | Qt::AlignVCenter,
                         titleMetrics.elidedText(m_title, Qt::ElideRight, textWidth));

        QFont subFont = font();
        subFont.setPointSizeF(10.5);
        painter.setFont(subFont);
        painter.setPen(QColor(OmcTheme::color("textFaint")));
        const QFontMetricsF subMetrics(subFont);
        painter.drawText(QRectF(textX, 38, textWidth, 18), Qt::AlignLeft | Qt::AlignVCenter,
                         subMetrics.elidedText(m_subtitle, Qt::ElideRight, textWidth));
    }

private:
    QString m_icon;
    QString m_title;
    QString m_subtitle;
    bool m_hover = false;
};

/// 网关会话状态：在线（绿）/ 异常（会话丢失或被踢出，红）/ 离线（灰）
QString toneForGatewayStatus(int status)
{
    if (status == 1)
        return QStringLiteral("green");
    if (status == 2)
        return QStringLiteral("red");
    return QStringLiteral("gray");
}

QString labelForGatewayStatus(int status)
{
    if (status == 1)
        return QStringLiteral("在线");
    if (status == 2)
        return QStringLiteral("异常");
    return QStringLiteral("离线");
}

/// 把 ISO 时间文本格式化为「MM-dd HH:mm」，无法解析时原样返回
QString shortTime(const QString &isoText)
{
    const QDateTime dateTime = QDateTime::fromString(isoText, Qt::ISODate);
    return dateTime.isValid() ? dateTime.toString(QStringLiteral("MM-dd HH:mm")) : isoText;
}

} // namespace

OmcDashboard::OmcDashboard(const OmcConfig *config, OmcStore *store, const OmcUser &user,
                           const OmcSite &site, QWidget *parent)
    : QWidget(parent)
    , m_config(config)
    , m_store(store)
    , m_user(user)
    , m_site(site)
{
    setObjectName(QStringLiteral("dashboardPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("dashboardScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);

    auto *page = new QWidget(scroll);
    page->setObjectName(QStringLiteral("dashboardPage"));
    scroll->setWidget(page);

    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 22);
    layout->setSpacing(16);

    // ------------------------------------------------------------------ 欢迎横幅
    auto *hero = new QFrame(page);
    hero->setObjectName(QStringLiteral("heroCard"));
    hero->setFixedHeight(128);
    auto *heroLayout = new QHBoxLayout(hero);
    heroLayout->setContentsMargins(28, 22, 28, 22);
    heroLayout->setSpacing(16);

    auto *heroLeft = new QVBoxLayout;
    heroLeft->setContentsMargins(0, 0, 0, 0);
    heroLeft->setSpacing(6);
    m_heroTitle = new QLabel(hero);
    m_heroTitle->setObjectName(QStringLiteral("heroTitle"));
    m_heroSub = new QLabel(hero);
    m_heroSub->setObjectName(QStringLiteral("heroSub"));
    heroLeft->addWidget(m_heroTitle);
    heroLeft->addWidget(m_heroSub);
    heroLeft->addStretch(1);
    heroLayout->addLayout(heroLeft, 1);

    auto *heroRight = new QVBoxLayout;
    heroRight->setContentsMargins(0, 0, 0, 0);
    heroRight->setSpacing(8);
    heroRight->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    const bool online = store && store->isOnline();
    auto *siteMeta = new QLabel(online ? QStringLiteral("站点  %1").arg(config->siteLabel(site))
                                       : QStringLiteral("离线演示  ·  本地数据"),
                                hero);
    siteMeta->setObjectName(QStringLiteral("heroMeta"));
    siteMeta->setAttribute(Qt::WA_StyledBackground, true);
    siteMeta->setAlignment(Qt::AlignCenter);
    auto *userMeta = new QLabel(QStringLiteral("当前登录  %1 · %2").arg(user.name, user.role), hero);
    userMeta->setObjectName(QStringLiteral("heroMeta"));
    userMeta->setAttribute(Qt::WA_StyledBackground, true);
    userMeta->setAlignment(Qt::AlignCenter);
    heroRight->addWidget(siteMeta, 0, Qt::AlignRight);
    heroRight->addWidget(userMeta, 0, Qt::AlignRight);
    heroLayout->addLayout(heroRight);
    layout->addWidget(hero);

    // ------------------------------------------------------------------ 统计卡片
    auto *statsRow = new QHBoxLayout;
    statsRow->setContentsMargins(0, 0, 0, 0);
    statsRow->setSpacing(14);
    statsRow->addWidget(createStatCard(QStringLiteral("模"), QStringLiteral("brand"),
                                       QStringLiteral("业务模块"), QStringLiteral("覆盖 6 大业务域"), &m_moduleCount));
    statsRow->addWidget(createStatCard(QStringLiteral("员"), QStringLiteral("green"),
                                       QStringLiteral("个人交易员"), QStringLiteral("账号授权与状态管理"), &m_traderCount));
    statsRow->addWidget(createStatCard(QStringLiteral("账"), QStringLiteral("amber"),
                                       QStringLiteral("资金账号"), QStringLiteral("存量账户档案"), &m_accountCount));
    statsRow->addWidget(createStatCard(QStringLiteral("网"), QStringLiteral("purple"),
                                       QStringLiteral("在线网关"), QStringLiteral("交易与行情会话"), &m_gatewayCount));
    layout->addLayout(statsRow);

    // ------------------------------------------------------------------ 快捷入口
    auto *quickPanel = new QFrame(page);
    quickPanel->setObjectName(QStringLiteral("panelCard"));
    auto *quickLayout = new QVBoxLayout(quickPanel);
    quickLayout->setContentsMargins(18, 16, 18, 18);
    quickLayout->setSpacing(12);
    auto *quickHeader = new QHBoxLayout;
    auto *quickTitle = new QLabel(QStringLiteral("快捷入口"), quickPanel);
    quickTitle->setObjectName(QStringLiteral("panelTitle"));
    auto *quickHint = new QLabel(QStringLiteral("点击磁贴直接打开对应业务模块"), quickPanel);
    quickHint->setObjectName(QStringLiteral("panelHint"));
    quickHeader->addWidget(quickTitle);
    quickHeader->addStretch(1);
    quickHeader->addWidget(quickHint);
    quickLayout->addLayout(quickHeader);

    auto *grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(10);
    const QStringList quickKeys = {
        QStringLiteral("legacy_acct"), QStringLiteral("indi_trader"), QStringLiteral("indi_acct"),
        QStringLiteral("institution"), QStringLiteral("order"), QStringLiteral("position"),
        QStringLiteral("adminuser_role"), QStringLiteral("operator"),
        QStringLiteral("agreement"), QStringLiteral("config"),
    };
    int tileIndex = 0;
    for (const QString &key : quickKeys) {
        const OmcModuleDef *def = config->module(key);
        if (!def)
            continue;
        auto *tile = new QuickTileButton(def->icon, def->schema.titleOrName(), def->schema.subtitle, quickPanel);
        connect(tile, &QAbstractButton::clicked, this, [this, key]() { emit moduleRequested(key); });
        grid->addWidget(tile, tileIndex / 5, tileIndex % 5);
        ++tileIndex;
    }
    for (int column = 0; column < 5; ++column)
        grid->setColumnStretch(column, 1);
    quickLayout->addLayout(grid);
    layout->addWidget(quickPanel);

    // ------------------------------------------------------------------ 最近登录 + 网关状态
    auto *bottomRow = new QHBoxLayout;
    bottomRow->setContentsMargins(0, 0, 0, 0);
    bottomRow->setSpacing(14);

    auto *logPanel = new QFrame(page);
    logPanel->setObjectName(QStringLiteral("panelCard"));
    auto *logOuter = new QVBoxLayout(logPanel);
    logOuter->setContentsMargins(18, 16, 18, 16);
    logOuter->setSpacing(10);
    auto *logHeader = new QHBoxLayout;
    auto *logTitle = new QLabel(QStringLiteral("最近登录"), logPanel);
    logTitle->setObjectName(QStringLiteral("panelTitle"));
    m_logHint = new QLabel(logPanel);
    m_logHint->setObjectName(QStringLiteral("panelHint"));
    logHeader->addWidget(logTitle);
    logHeader->addStretch(1);
    logHeader->addWidget(m_logHint);
    logOuter->addLayout(logHeader);
    m_logLayout = new QVBoxLayout;
    m_logLayout->setContentsMargins(0, 0, 0, 0);
    m_logLayout->setSpacing(8);
    logOuter->addLayout(m_logLayout);
    logOuter->addStretch(1);
    bottomRow->addWidget(logPanel, 1);

    auto *gatewayPanel = new QFrame(page);
    gatewayPanel->setObjectName(QStringLiteral("panelCard"));
    auto *gatewayOuter = new QVBoxLayout(gatewayPanel);
    gatewayOuter->setContentsMargins(18, 16, 18, 16);
    gatewayOuter->setSpacing(10);
    auto *gatewayHeader = new QHBoxLayout;
    auto *gatewayTitle = new QLabel(QStringLiteral("网关状态"), gatewayPanel);
    gatewayTitle->setObjectName(QStringLiteral("panelTitle"));
    m_gatewayHint = new QLabel(gatewayPanel);
    m_gatewayHint->setObjectName(QStringLiteral("panelHint"));
    gatewayHeader->addWidget(gatewayTitle);
    gatewayHeader->addStretch(1);
    gatewayHeader->addWidget(m_gatewayHint);
    gatewayOuter->addLayout(gatewayHeader);
    m_gatewayLayout = new QVBoxLayout;
    m_gatewayLayout->setContentsMargins(0, 0, 0, 0);
    m_gatewayLayout->setSpacing(8);
    gatewayOuter->addLayout(m_gatewayLayout);
    gatewayOuter->addStretch(1);
    bottomRow->addWidget(gatewayPanel, 1);

    layout->addLayout(bottomRow);
    layout->addStretch(1);

    refresh();
}

QWidget *OmcDashboard::createStatCard(const QString &iconText, const QString &tone, const QString &label,
                                      const QString &hint, QLabel **valueLabel)
{
    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("statCard"));
    card->setFixedHeight(92);
    auto *row = new QHBoxLayout(card);
    row->setContentsMargins(16, 14, 16, 14);
    row->setSpacing(12);

    auto *icon = new QLabel(iconText, card);
    icon->setObjectName(QStringLiteral("statIcon"));
    icon->setProperty("tone", tone);
    icon->setFixedSize(40, 40);
    icon->setAlignment(Qt::AlignCenter);
    row->addWidget(icon);

    auto *column = new QVBoxLayout;
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto *value = new QLabel(QStringLiteral("0"), card);
    value->setObjectName(QStringLiteral("statValue"));
    auto *name = new QLabel(label, card);
    name->setObjectName(QStringLiteral("statLabel"));
    auto *hintLabel = new QLabel(hint, card);
    hintLabel->setObjectName(QStringLiteral("statHint"));
    column->addWidget(value);
    column->addWidget(name);
    column->addWidget(hintLabel);
    row->addLayout(column, 1);
    if (valueLabel)
        *valueLabel = value;
    return card;
}

void OmcDashboard::clearLayout(QLayout *layout)
{
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }
}

void OmcDashboard::refresh()
{
    const QDateTime now = QDateTime::currentDateTime();
    const int hour = now.time().hour();
    QString greeting;
    if (hour < 6)
        greeting = QStringLiteral("夜深了");
    else if (hour < 12)
        greeting = QStringLiteral("上午好");
    else if (hour < 14)
        greeting = QStringLiteral("中午好");
    else if (hour < 18)
        greeting = QStringLiteral("下午好");
    else
        greeting = QStringLiteral("晚上好");
    m_heroTitle->setText(QStringLiteral("%1，%2").arg(greeting, m_user.name));
    const QLocale chinese(QLocale::Chinese, QLocale::China);
    m_heroSub->setText(QStringLiteral("今天是 %1 · %2")
                           .arg(chinese.toString(now.date(), QStringLiteral("yyyy年M月d日 dddd")),
                                m_config ? m_config->appTitle : QStringLiteral("CSP-OMC")));

    if (!m_store)
        return;

    int onlineGateways = 0;
    for (const QString &key : {QStringLiteral("trade_gateway"), QStringLiteral("market_gateway")}) {
        RecordQuery query;
        query.limit = 100; // 网关数量很少：在线模式按接口分页参数一次取回，不做整表拉取
        for (const QJsonObject &record : m_store->queryPage(key, query).rows) {
            if (record.value(QStringLiteral("is_login")).toBool())
                ++onlineGateways;
        }
    }
    m_moduleCount->setText(QString::number(m_config ? m_config->modules.size() : 0));
    m_traderCount->setText(QString::number(m_store->count(QStringLiteral("indi_trader"))));
    m_accountCount->setText(QString::number(m_store->count(QStringLiteral("legacy_acct"))));
    m_gatewayCount->setText(QString::number(onlineGateways));
    m_gatewayHint->setText(QStringLiteral("交易网关 %1 · 行情网关 %2")
                               .arg(m_store->count(QStringLiteral("trade_gateway")))
                               .arg(m_store->count(QStringLiteral("market_gateway"))));

    rebuildRecentLogs();
    rebuildGateways();
}

void OmcDashboard::rebuildRecentLogs()
{
    clearLayout(m_logLayout);
    // 只取最近 20 条（在线模式带 begin_date/end_date + limit=20 由接口返回），按时间倒序展示前 5 条
    RecordQuery logQuery;
    logQuery.limit = 20;
    logQuery.dateField = QStringLiteral("sign_time");
    const RecordPage logPage = m_store->queryPage(QStringLiteral("signlog"), logQuery);
    QList<QJsonObject> logs = logPage.rows;
    std::sort(logs.begin(), logs.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value(QStringLiteral("sign_time")).toString() > b.value(QStringLiteral("sign_time")).toString();
    });
    m_logHint->setText(QStringLiteral("共 %1 条登录记录").arg(qMax(logPage.totalCount, static_cast<int>(logs.size()))));
    const int limit = qMin(5, logs.size());
    for (int i = 0; i < limit; ++i) {
        const QJsonObject &log = logs.at(i);
        auto *row = new QFrame(this);
        row->setObjectName(QStringLiteral("logRow"));
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(12, 8, 12, 8);
        rowLayout->setSpacing(10);

        auto *column = new QVBoxLayout;
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(2);
        const QString clientName = log.value(QStringLiteral("client_name")).toString();
        const QString clientInfo = log.value(QStringLiteral("client_info")).toString();
        auto *user = new QLabel(QStringLiteral("%1 · %2")
                                    .arg(log.value(QStringLiteral("account_no")).toString(),
                                         clientName.isEmpty() ? clientInfo : clientName),
                                row);
        user->setObjectName(QStringLiteral("logUser"));
        auto *meta = new QLabel(QStringLiteral("%1  ·  %2  ·  %3")
                                    .arg(log.value(QStringLiteral("lan_ip")).toString(),
                                         shortTime(log.value(QStringLiteral("sign_time")).toString()),
                                         log.value(QStringLiteral("sign_message")).toString()),
                                row);
        meta->setObjectName(QStringLiteral("logMeta"));
        column->addWidget(user);
        column->addWidget(meta);
        rowLayout->addLayout(column, 1);

        const bool ok = log.value(QStringLiteral("sign_result")).toInt() == 1;
        auto *badge = new QLabel(ok ? QStringLiteral("成功") : QStringLiteral("失败"), row);
        badge->setObjectName(QStringLiteral("logBadge"));
        badge->setProperty("tone", ok ? QStringLiteral("green") : QStringLiteral("red"));
        badge->setAlignment(Qt::AlignCenter);
        rowLayout->addWidget(badge, 0, Qt::AlignVCenter);
        m_logLayout->addWidget(row);
    }
}

void OmcDashboard::rebuildGateways()
{
    clearLayout(m_gatewayLayout);
    struct GatewayRow {
        QString name;
        QString meta;
        int status = 0;
    };
    QList<GatewayRow> rows;
    auto appendGateway = [&rows](const QJsonObject &record, const QString &kindLabel,
                                 const QString &discardLabel) {
        const bool online = record.value(QStringLiteral("is_login")).toBool();
        const bool abnormal = record.value(QStringLiteral("is_sess_lost")).toBool()
            || record.value(QStringLiteral("is_kicked_out")).toBool();
        QString name = record.value(QStringLiteral("user_name")).toString();
        if (name.isEmpty())
            name = record.value(QStringLiteral("client_term_id")).toString();
        rows.append({name,
                     QStringLiteral("%1 · 今日登录 %2 次 · %3 %4")
                         .arg(kindLabel)
                         .arg(record.value(QStringLiteral("login_cnt")).toInt())
                         .arg(discardLabel)
                         .arg(record.value(QStringLiteral("accu_discarded_msg_cnt")).toInt()),
                     online ? 1 : (abnormal ? 2 : 0)});
    };
    RecordQuery gatewayQuery;
    gatewayQuery.limit = 100;
    for (const QJsonObject &record : m_store->queryPage(QStringLiteral("trade_gateway"), gatewayQuery).rows)
        appendGateway(record, QStringLiteral("交易网关"), QStringLiteral("累计丢弃消息"));
    for (const QJsonObject &record : m_store->queryPage(QStringLiteral("market_gateway"), gatewayQuery).rows)
        appendGateway(record, QStringLiteral("行情网关"), QStringLiteral("累计丢弃行情消息"));
    const int limit = qMin(6, rows.size());
    for (int i = 0; i < limit; ++i) {
        const GatewayRow &info = rows.at(i);
        auto *row = new QFrame(this);
        row->setObjectName(QStringLiteral("gatewayRow"));
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(12, 8, 12, 8);
        rowLayout->setSpacing(10);
        auto *column = new QVBoxLayout;
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(2);
        auto *name = new QLabel(info.name, row);
        name->setObjectName(QStringLiteral("gatewayName"));
        auto *meta = new QLabel(info.meta, row);
        meta->setObjectName(QStringLiteral("gatewayMeta"));
        column->addWidget(name);
        column->addWidget(meta);
        rowLayout->addLayout(column, 1);
        auto *badge = new QLabel(labelForGatewayStatus(info.status), row);
        badge->setObjectName(QStringLiteral("gatewayBadge"));
        badge->setProperty("tone", toneForGatewayStatus(info.status));
        badge->setAlignment(Qt::AlignCenter);
        rowLayout->addWidget(badge, 0, Qt::AlignVCenter);
        m_gatewayLayout->addWidget(row);
    }
}
