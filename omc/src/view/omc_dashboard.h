/**
* @file
* @brief OmcDashboard：OMC 工作台首页（欢迎横幅、业务概览统计、快捷入口、最近登录与网关状态）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"

#include <QWidget>

class OmcStore;
class QVBoxLayout;
class QLabel;
class QGridLayout;

/**
 * @brief OMC 工作台首页
 *
 * 只做只读汇总展示：业务模块 / 交易员 / 资金账号 / 网关数量统计、常用模块快捷入口、
 * 最近登录日志与网关运行状态。点击快捷入口发出 moduleRequested(key)。
 */
class OmcDashboard : public QWidget {
    Q_OBJECT
public:
    OmcDashboard(const OmcConfig *config, OmcStore *store, const OmcUser &user,
                 const OmcSite &site, QWidget *parent = nullptr);

    /// 重新统计并刷新动态内容（切换到工作台标签页时调用）
    void refresh();

signals:
    void moduleRequested(const QString &moduleKey);

private:
    QWidget *createStatCard(const QString &iconText, const QString &tone, const QString &label,
                            const QString &hint, QLabel **valueLabel);
    void rebuildRecentLogs();
    void rebuildGateways();
    void clearLayout(QLayout *layout);

    const OmcConfig *m_config = nullptr;
    OmcStore *m_store = nullptr;
    OmcUser m_user;
    OmcSite m_site;

    QLabel *m_heroTitle = nullptr;
    QLabel *m_heroSub = nullptr;
    QLabel *m_moduleCount = nullptr;
    QLabel *m_traderCount = nullptr;
    QLabel *m_accountCount = nullptr;
    QLabel *m_gatewayCount = nullptr;
    QLabel *m_gatewayHint = nullptr;
    QLabel *m_logHint = nullptr;
    QVBoxLayout *m_logLayout = nullptr;
    QVBoxLayout *m_gatewayLayout = nullptr;
};
