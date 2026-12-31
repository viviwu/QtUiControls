/**
* @file
* @brief RbacChangePreview：授权变更影响预览卡片（新增 / 移除 / 高危提示 / 安全说明）
* @author wuxw
*/

#pragma once

#include <QStringList>
#include <QWidget>

class QFrame;
class QLabel;

/**
 * @brief 授权变更的即时影响预览
 *
 * 让用户在同一屏内看清「将新增什么、将回收什么、是否涉及高危能力」，
 * 再决定是否点击保存；不依赖事后弹窗才知道授权结果。
 */
class RbacChangePreview : public QWidget {
    Q_OBJECT
public:
    explicit RbacChangePreview(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    /// 更新变更预览；unit 如「项权限」「个角色」
    void setChange(const QStringList &addedNames, const QStringList &removedNames,
                   const QString &unit, const QString &riskLine = QString());
    /// 补充安全说明（如「删除角色不会自动回收绑定」）
    void setNotice(const QString &notice);
    void clear();
    QString summaryText() const;

private:
    static QString joinNames(const QStringList &names);

    QFrame *m_card = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_empty = nullptr;
    QLabel *m_added = nullptr;
    QLabel *m_removed = nullptr;
    QLabel *m_risk = nullptr;
    QLabel *m_notice = nullptr;
    QString m_summary;
};
