/**
* @file
* @brief LoginWindow：OMC 无边框登录窗口（品牌展示区 + 站点选择 / 站点管理 + 账号密码 + 记住账号）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"

#include <QDialog>
#include <QList>
#include <QPoint>

class OmcApiClient;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QUSwitch;

/**
 * @brief OMC 登录窗口
 *
 * 左侧为品牌渐变展示区，右侧为登录表单：站点下拉选择（可打开站点管理弹窗增删）、
 * 登录账号、登录密码（支持明文切换）、记住账号开关、离线演示模式开关。
 * 在线模式（默认）通过所选站点的 OMS HTTP 接口（POST /login）校验账号并建立会话；
 * 离线演示模式使用 omc.json 中的本地演示账号与本地示例数据。登录成功后 exec() 返回
 * Accepted，调用方通过 user() / site() / isOffline() 获取认证结果。
 */
class LoginWindow : public QDialog {
    Q_OBJECT
public:
    explicit LoginWindow(const OmcConfig *config, OmcApiClient *client = nullptr,
                         bool offlineDefault = false, QWidget *parent = nullptr);

    const OmcUser &user() const { return m_user; }
    const OmcSite &site() const { return m_site; }
    QList<OmcSite> sites() const { return m_sites; }
    bool isOffline() const;
    OmcApiClient *apiClient() const { return m_client; }

    /// 当前选中的站点下标（自动化测试用）
    int currentSiteIndex() const;
    /// 以指定账号密码尝试登录（返回是否成功，成功后窗口 accept()）
    bool attemptLogin(const QString &username, const QString &password);
    /// 程序化切换离线演示模式（自动化测试用）
    void setOfflineMode(bool offline);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void buildUi();
    void refreshSites(const QString &preferredIp = QString());
    void openSiteManager();
    void updateModeHint();
    void showError(const QString &message);
    void clearError();

    const OmcConfig *m_config = nullptr;
    OmcApiClient *m_client = nullptr;
    QList<OmcSite> m_sites;
    OmcUser m_user;
    OmcSite m_site;

    QComboBox *m_siteCombo = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passEdit = nullptr;
    QUSwitch *m_rememberSwitch = nullptr;
    QUSwitch *m_offlineSwitch = nullptr;
    QLabel *m_errorLabel = nullptr;
    QLabel *m_demoLabel = nullptr;

    bool m_dragging = false;
    QPoint m_dragOffset;
};
