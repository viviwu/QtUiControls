/**
* @file
* @brief OmcMainWindow：OMC 主窗口（侧边栏分组导航 + 面包屑顶栏 + 多标签工作区 + 状态栏）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"

#include <QHash>
#include <QMainWindow>

class OmcDashboard;
class OmcModulePage;
class OmcStore;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QTabWidget;
class QHBoxLayout;
class QVBoxLayout;

/**
 * @brief OMC 运营运维主窗口
 *
 * 左侧为可搜索的分组导航（客户管理 / 交易数据 / 运营管理 / 合规风控 / 系统运维 / 网关监控），
 * 右侧为顶栏（面包屑、站点、当前用户、退出登录）、标签页工作区与状态栏。
 * 首标签页为工作台，业务模块在首次点击时懒加载为 OmcModulePage 并以标签页打开。
 * 本客户端不接入行情 API，不做实时行情监测，状态栏不包含行情配额组件。
 */
class OmcMainWindow : public QMainWindow {
    Q_OBJECT
public:
    OmcMainWindow(const OmcConfig *config, OmcStore *store, const OmcUser &user,
                  const OmcSite &site, QWidget *parent = nullptr);

    /// 打开（或切换到）指定模块标签页
    OmcModulePage *openModule(const QString &key);
    /// 当前激活的模块 key（工作台返回空串）
    QString currentModuleKey() const;
    OmcModulePage *pageFor(const QString &key) const { return m_pages.value(key, nullptr); }
    OmcDashboard *dashboard() const { return m_dashboard; }
    QTabWidget *tabs() const { return m_tabs; }
    QLabel *crumbLabel() const { return m_crumbLabel; }
    QLabel *siteChip() const { return m_siteChip; }
    QLabel *userChip() const { return m_userChip; }
    QPushButton *navButton(const QString &key) const { return m_navButtons.value(key, nullptr); }
    QStringList openModuleKeys() const;

    /// 自动化测试时关闭退出确认弹窗
    void setConfirmationsEnabled(bool enabled) { m_confirmationsEnabled = enabled; }
    /// 模拟点击侧边栏导航项
    void clickNav(const QString &key);
    /// 在导航搜索框输入关键词
    void setNavFilter(const QString &keyword);

signals:
    void logoutRequested();
    void moduleOpened(const QString &key);

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onTabChanged(int index);
    void onTabCloseRequested(int index);

private:
    void buildUi();
    void buildSidebar(QWidget *parent, QHBoxLayout *layout);
    void buildTopBar(QWidget *parent, QVBoxLayout *layout);
    void buildStatusBar();
    void updateNavigationState();
    void updateCrumb();
    void applyNavFilter();
    static void repolish(QWidget *widget);

    const OmcConfig *m_config = nullptr;
    OmcStore *m_store = nullptr;
    OmcUser m_user;
    OmcSite m_site;

    QFrame *m_sidebar = nullptr;
    QLineEdit *m_navSearch = nullptr;
    QScrollArea *m_navScroll = nullptr;
    QHash<QString, QPushButton *> m_navButtons;
    QHash<QString, QLabel *> m_navGroupTitles;
    QHash<QString, QStringList> m_navGroupModules;

    QLabel *m_crumbLabel = nullptr;
    QLabel *m_siteChip = nullptr;
    QLabel *m_userChip = nullptr;
    QTabWidget *m_tabs = nullptr;
    OmcDashboard *m_dashboard = nullptr;
    QHash<QString, OmcModulePage *> m_pages;

    bool m_confirmationsEnabled = true;
};
