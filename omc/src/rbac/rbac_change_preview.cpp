/**
* @file
* @brief RbacChangePreview 实现
* @author wuxw
*/

#include "rbac/rbac_change_preview.h"

#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>

RbacChangePreview::RbacChangePreview(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("rbacChangePreview"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(4);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("rbacPreviewCard"));
    m_card->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QVBoxLayout(m_card);
    layout->setContentsMargins(10, 8, 10, 9);
    layout->setSpacing(4);

    m_title = new QLabel(QStringLiteral("变更影响预览"), m_card);
    m_title->setObjectName(QStringLiteral("rbacPreviewTitle"));
    layout->addWidget(m_title);

    m_empty = new QLabel(QStringLiteral("当前未产生变更"), m_card);
    m_empty->setObjectName(QStringLiteral("rbacPreviewMuted"));
    layout->addWidget(m_empty);

    m_added = new QLabel(m_card);
    m_added->setObjectName(QStringLiteral("rbacPreviewAdd"));
    m_added->setWordWrap(true);
    m_added->hide();
    layout->addWidget(m_added);

    m_removed = new QLabel(m_card);
    m_removed->setObjectName(QStringLiteral("rbacPreviewRemove"));
    m_removed->setWordWrap(true);
    m_removed->hide();
    layout->addWidget(m_removed);

    m_risk = new QLabel(m_card);
    m_risk->setObjectName(QStringLiteral("rbacPreviewRisk"));
    m_risk->setWordWrap(true);
    m_risk->hide();
    layout->addWidget(m_risk);

    m_notice = new QLabel(m_card);
    m_notice->setObjectName(QStringLiteral("rbacPreviewMuted"));
    m_notice->setWordWrap(true);
    m_notice->hide();
    layout->addWidget(m_notice);

    root->addWidget(m_card);
    clear();
}

void RbacChangePreview::setTitle(const QString &title)
{
    m_title->setText(title);
}

QString RbacChangePreview::joinNames(const QStringList &names)
{
    if (names.size() <= 4)
        return names.join(QStringLiteral("、"));
    return QStringList(names.mid(0, 4)).join(QStringLiteral("、"))
        + QStringLiteral(" 等 %1 项").arg(names.size());
}

void RbacChangePreview::setChange(const QStringList &addedNames, const QStringList &removedNames,
                                  const QString &unit, const QString &riskLine)
{
    const bool hasChange = !addedNames.isEmpty() || !removedNames.isEmpty();
    m_empty->setVisible(!hasChange);

    if (!addedNames.isEmpty()) {
        m_added->setText(QStringLiteral("＋ 新增 %1 %2：%3")
                             .arg(addedNames.size()).arg(unit).arg(joinNames(addedNames)));
        m_added->show();
    } else {
        m_added->hide();
    }
    if (!removedNames.isEmpty()) {
        m_removed->setText(QStringLiteral("－ 移除 %1 %2：%3")
                               .arg(removedNames.size()).arg(unit).arg(joinNames(removedNames)));
        m_removed->show();
    } else {
        m_removed->hide();
    }
    if (!riskLine.isEmpty()) {
        m_risk->setText(QStringLiteral("高危：%1（保存时需二次确认）").arg(riskLine));
        m_risk->show();
    } else {
        m_risk->hide();
    }
    m_summary = m_added->text() + (m_removed->isVisible() ? QStringLiteral("；") + m_removed->text() : QString());
}

void RbacChangePreview::setNotice(const QString &notice)
{
    m_notice->setText(notice);
    m_notice->setVisible(!notice.isEmpty());
}

void RbacChangePreview::clear()
{
    m_empty->show();
    m_added->hide();
    m_removed->hide();
    m_risk->hide();
    m_summary.clear();
}

QString RbacChangePreview::summaryText() const
{
    return m_summary;
}
