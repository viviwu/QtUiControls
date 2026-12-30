/**
* @file
* @brief SiteManagerDialog：基于 QUDialog 的登录站点管理弹窗（新增 / 删除站点）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"
#include "qu_dialog.h"

#include <QList>

class QLabel;
class QLineEdit;
class QListWidget;

/**
 * @brief 站点管理弹窗
 *
 * 列出当前已配置的 OMC 站点（名称 + 访问地址），支持新增与删除；
 * 点击保存后由 sites() 返回最新站点列表。
 */
class SiteManagerDialog : public QUDialog {
    Q_OBJECT
public:
    explicit SiteManagerDialog(const QList<OmcSite> &sites, QWidget *parent = nullptr);

    QList<OmcSite> sites() const { return m_sites; }

private:
    void refreshList();
    void addSite();
    void removeSelected();

    QList<OmcSite> m_sites;
    QListWidget *m_list = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_ipEdit = nullptr;
    QLabel *m_hint = nullptr;
};
