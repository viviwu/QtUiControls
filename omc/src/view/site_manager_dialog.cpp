/**
* @file
* @brief SiteManagerDialog 实现
* @author wuxw
*/

#include "view/site_manager_dialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

SiteManagerDialog::SiteManagerDialog(const QList<OmcSite> &sites, QWidget *parent)
    : QUDialog(parent)
    , m_sites(sites)
{
    setTitle(QStringLiteral("站点管理"));
    setCloseButtonEnabled(true);

    auto *content = new QWidget(contentWidget());
    auto *column = new QVBoxLayout(content);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8);

    m_hint = new QLabel(QStringLiteral("维护 OMC 可登录的站点，保存后立即在登录页生效。"), content);
    m_hint->setObjectName(QStringLiteral("formSubtitle"));
    m_hint->setWordWrap(true);
    column->addWidget(m_hint);

    m_list = new QListWidget(content);
    m_list->setObjectName(QStringLiteral("siteList"));
    m_list->setFixedHeight(142);
    column->addWidget(m_list);

    auto *editRow = new QHBoxLayout;
    editRow->setContentsMargins(0, 0, 0, 0);
    editRow->setSpacing(6);
    m_nameEdit = new QLineEdit(content);
    m_nameEdit->setObjectName(QStringLiteral("siteEdit"));
    m_nameEdit->setPlaceholderText(QStringLiteral("站点名称"));
    m_nameEdit->setMaxLength(16);
    m_ipEdit = new QLineEdit(content);
    m_ipEdit->setObjectName(QStringLiteral("siteEdit"));
    m_ipEdit->setPlaceholderText(QStringLiteral("IP / 主机名"));
    m_ipEdit->setMaxLength(64);
    editRow->addWidget(m_nameEdit, 1);
    editRow->addWidget(m_ipEdit, 2);
    column->addLayout(editRow);

    auto *actionRow = new QHBoxLayout;
    actionRow->setContentsMargins(0, 0, 0, 0);
    actionRow->setSpacing(6);
    auto *addSiteButton = new QPushButton(QStringLiteral("添加站点"), content);
    addSiteButton->setObjectName(QStringLiteral("actionButton"));
    addSiteButton->setCursor(Qt::PointingHandCursor);
    auto *removeSiteButton = new QPushButton(QStringLiteral("删除选中"), content);
    removeSiteButton->setObjectName(QStringLiteral("ghostButton"));
    removeSiteButton->setCursor(Qt::PointingHandCursor);
    actionRow->addWidget(addSiteButton);
    actionRow->addWidget(removeSiteButton);
    actionRow->addStretch(1);
    column->addLayout(actionRow);

    contentLayout()->addWidget(content);
    refreshList();

    connect(addSiteButton, &QPushButton::clicked, this, &SiteManagerDialog::addSite);
    connect(removeSiteButton, &QPushButton::clicked, this, &SiteManagerDialog::removeSelected);
    connect(m_ipEdit, &QLineEdit::returnPressed, this, &SiteManagerDialog::addSite);

    auto *cancelButton = createButton(QStringLiteral("取消"), false, this);
    auto *saveButton = createButton(QStringLiteral("保存"), true, this);
    addSiteButton->setAutoDefault(false);
    removeSiteButton->setAutoDefault(false);
    QUDialog::addButton(cancelButton, false);
    QUDialog::addButton(saveButton, true);
    connect(cancelButton, &QAbstractButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QAbstractButton::clicked, this, &QDialog::accept);
}

void SiteManagerDialog::refreshList()
{
    m_list->clear();
    for (const OmcSite &site : m_sites)
        m_list->addItem(QStringLiteral("%1    %2").arg(site.name, site.ip));
    if (!m_sites.isEmpty())
        m_list->setCurrentRow(0);
}

void SiteManagerDialog::addSite()
{
    const QString name = m_nameEdit->text().trimmed();
    const QString ip = m_ipEdit->text().trimmed();
    if (name.isEmpty() || ip.isEmpty()) {
        m_hint->setText(QStringLiteral("请同时填写站点名称与访问地址。"));
        return;
    }
    for (const OmcSite &site : m_sites) {
        if (site.ip == ip) {
            m_hint->setText(QStringLiteral("站点地址 %1 已存在。").arg(ip));
            return;
        }
    }
    m_sites.append({name, ip});
    m_nameEdit->clear();
    m_ipEdit->clear();
    m_hint->setText(QStringLiteral("已添加站点「%1」，点击保存后生效。").arg(name));
    refreshList();
    m_list->setCurrentRow(m_sites.size() - 1);
}

void SiteManagerDialog::removeSelected()
{
    const int row = m_list->currentRow();
    if (row < 0 || row >= m_sites.size())
        return;
    if (m_sites.size() <= 1) {
        m_hint->setText(QStringLiteral("至少需要保留一个登录站点。"));
        return;
    }
    const QString name = m_sites.at(row).name;
    m_sites.removeAt(row);
    m_hint->setText(QStringLiteral("已删除站点「%1」。").arg(name));
    refreshList();
}
