/**
* @file
* @brief OmcTheme 实现：典雅白 / 时尚黑双主题与跟随系统配色
* @author wuxw
*/

#include "view/omc_theme.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QColor>
#include <QGuiApplication>
#include <QMenu>
#include <QObject>
#include <QPalette>
#include <QSettings>
#include <QStyle>
#include <QStyleHints>
#include <QWidget>
#include <optional>

namespace OmcTheme {
namespace {

std::optional<Mode> &runtimeOverride()
{
    static std::optional<Mode> overrideMode;
    return overrideMode;
}

constexpr const char *kThemeModeKey = "themeMode";

QSettings settings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope,
                     QStringLiteral("CSCO"), QStringLiteral("omc"));
}

bool systemIsDark()
{
    if (const QStyleHints *hints = QGuiApplication::styleHints()) {
        if (hints->colorScheme() == Qt::ColorScheme::Dark)
            return true;
        if (hints->colorScheme() == Qt::ColorScheme::Light)
            return false;
    }
    const QColor window = qApp ? qApp->palette().window().color() : QColor();
    return window.isValid() && window.lightness() < 128;
}

const QString kQssTemplate = QStringLiteral(R"QSS(

/* 尺寸约定：
 * - 常见组件由 QSS 统一提供固定高度：按钮、输入控件默认总高 34px；
 * - min-height 与 max-height 成对且相等；特殊组件用更具体的选择器覆盖；
 * - Qt QSS 按内容盒计算高度，1px 边框会额外占 2px，因此有边框控件的内容高度为 32px；
 * - 滚动条滑块的 min-height 是视口自适应所需，不受此约定限制。
 */
QPushButton {
    min-height: 32px;
    max-height: 32px;
}
QMainWindow#omcMainWindow QLineEdit,
QMainWindow#omcMainWindow QComboBox,
QMainWindow#omcMainWindow QSpinBox,
QMainWindow#omcMainWindow QDoubleSpinBox,
QMainWindow#omcMainWindow QDateEdit,
QMainWindow#omcMainWindow QDateTimeEdit,
QDialog#loginWindow QLineEdit,
QDialog#loginWindow QComboBox,
QDialog#recordEditDialog QLineEdit,
QDialog#recordEditDialog QComboBox,
QDialog#recordEditDialog QSpinBox,
QDialog#recordEditDialog QDoubleSpinBox,
QDialog#recordEditDialog QDateEdit,
QDialog#recordEditDialog QDateTimeEdit,
QLineEdit#permSearch,
QLineEdit#siteEdit {
    min-height: 32px;
    max-height: 32px;
}

/* ============================================================ 主窗口骨架 */
QMainWindow#omcMainWindow {
    background-color: {{bg}};
}
QWidget#omcCentral {
    background-color: {{bg}};
}
QStatusBar#omcStatusBar {
    background-color: {{surface}};
    border-top: 1px solid {{border}};
    color: {{textMuted}};
    font-size: 12px;
    padding: 0 12px;
}
QStatusBar#omcStatusBar::item {
    border: none;
}
QLabel#statusLeft {
    color: {{textSecondary}};
    font-size: 12px;
}
QLabel#statusRight {
    color: {{textFaint}};
    font-size: 12px;
}

/* ============================================================ 侧边栏 */
QFrame#sidebar {
    background-color: {{surface}};
    border-right: 1px solid {{border}};
}
QLabel#brandLogo {
    background-color: #FFFFFF;
    border: 1px solid rgba(0, 0, 0, 0.06);
    border-radius: 10px;
}
QLabel#brandTitle {
    color: {{text}};
    font-size: 17px;
    font-weight: 800;
}
QLabel#brandSub {
    color: {{textFaint}};
    font-size: 11px;
}
QLineEdit#navSearch {
    background-color: {{surfaceAlt}};
    border: 1px solid {{borderSoft}};
    border-radius: 9px;
    padding: 0 10px 0 30px;
    color: {{text}};
    font-size: 12px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
}
QLineEdit#navSearch:focus {
    background-color: {{surface}};
    border: 1px solid {{brand}};
}
QScrollArea#navScroll, QWidget#navContainer {
    background: transparent;
    border: none;
}
QLabel#navGroupTitle {
    color: {{textFaint}};
    font-size: 11px;
    font-weight: 700;
    padding: 6px 10px 4px 10px;
    letter-spacing: 1px;
}
QPushButton#navItem {
    text-align: left;
    border: none;
    border-radius: 10px;
    padding: 0 12px;
    color: {{textSecondary}};
    font-size: 13px;
    background-color: transparent;
    min-height: 38px;
    max-height: 38px;
}
QPushButton#navItem:hover {
    background-color: {{navHover}};
    color: {{text}};
}
QPushButton#navItem[active="true"] {
    background-color: {{brandSoft}};
    color: {{brandText}};
    font-weight: 700;
}
QPushButton#navItem[active="true"]:hover {
    background-color: {{brandSoftHover}};
}

/* ============================================================ 顶栏 */
QFrame#topBar {
    background-color: {{surface}};
    border-bottom: 1px solid {{border}};
}
QLabel#crumbLabel {
    color: {{text}};
    font-size: 14px;
    font-weight: 700;
}
QLabel#crumbMuted {
    color: {{textFaint}};
    font-size: 13px;
}
QLabel#siteChip {
    background-color: #ECFDF3;
    color: #067647;
    border: 1px solid #ABEFC6;
    border-radius: 8px;
    padding: 0 12px;
    font-size: 12px;
    font-weight: 600;
    min-height: 28px;
    max-height: 28px;
}
QLabel#userChip {
    background-color: {{surfaceAlt}};
    color: {{textBody}};
    border: 1px solid {{borderSoft}};
    border-radius: 8px;
    padding: 0 12px;
    font-size: 12px;
    font-weight: 600;
    min-height: 28px;
    max-height: 28px;
}

/* 主题切换按钮与下拉菜单 */
QPushButton#themeButton {
    background-color: {{surfaceAlt}};
    color: {{textBody}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 12px;
    font-size: 12px;
    font-weight: 600;
    min-height: 26px;
    max-height: 26px;
}
QPushButton#themeButton:hover {
    background-color: {{surfaceHover}};
    border-color: {{scrollHandleHover}};
}
/* 顶栏操作按钮：同为白底，共用尺寸、边框与圆角 */
QFrame#topBar QPushButton#themeButton,
QFrame#topBar QPushButton#logoutButton {
    background-color: {{surface}};
    color: {{textSecondary}};
    border: 1px solid {{borderControl}};
    border-radius: 8px;
    padding: 0 12px;
    font-size: 12px;
    font-weight: 600;
    min-height: 28px;
    max-height: 28px;
}
QFrame#topBar QPushButton#themeButton:hover {
    background-color: {{surfaceHover}};
    color: {{textBody}};
    border-color: {{scrollHandleHover}};
}
QFrame#topBar QPushButton#logoutButton:hover {
    background-color: #FEF3F2;
    color: #B42318;
    border-color: #FDA29B;
}
QMenu#themeMenu, QMenu#contextMenu {
    background-color: {{surface}};
    border: 1px solid {{border}};
    border-radius: 10px;
    padding: 6px;
    color: {{textBody}};
    font-size: 12px;
}
QMenu#themeMenu::item, QMenu#contextMenu::item {
    padding: 8px 14px;
    border-radius: 6px;
    color: {{textBody}};
}
QMenu#themeMenu::item:selected, QMenu#contextMenu::item:selected {
    background-color: {{tableSelBg}};
    color: {{tableSelText}};
}
QMenu#themeMenu::separator, QMenu#contextMenu::separator {
    height: 1px;
    background: {{border}};
    margin: 4px 6px;
}


/* ============================================================ 工作区标签页 */
QTabWidget#workspace {
    background: transparent;
}
QTabWidget#workspace::pane {
    border: none;
    background: transparent;
    top: -1px;
}
QTabWidget#workspace QTabBar {
    background: transparent;
}
QTabBar::tab {
    background-color: {{tabIdle}};
    color: {{textMuted}};
    border: 1px solid {{border}};
    border-bottom: none;
    border-top-left-radius: 8px;
    border-top-right-radius: 8px;
    padding: 4px 12px;
    margin-right: 4px;
    margin-top: 3px;
    font-size: 12px;
    min-width: 72px;
}
QTabBar::tab:hover {
    color: {{text}};
    background-color: {{surfaceAlt}};
}
QTabBar::tab:selected {
    background-color: {{surface}};
    color: {{brandText}};
    font-weight: 700;
    margin-top: 0px;
    padding-top: 7px;
}

/* ============================================================ 工作台 */
QWidget#dashboardPage, QScrollArea#dashboardScroll {
    background: transparent;
    border: none;
}
QScrollArea#dashboardScroll > QWidget > QWidget {
    background: transparent;
}
QFrame#heroCard {
    border-radius: 18px;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                stop:0 {{brandGradientStart}}, stop:0.55 {{brandGradientMid}},
                                stop:1 {{brand}});
}
QLabel#heroTitle {
    color: #FFFFFF;
    font-size: 24px;
    font-weight: 800;
    background: transparent;
}
QLabel#heroSub {
    color: {{onBrandMuted}};
    font-size: 13px;
    background: transparent;
}
QLabel#heroMeta {
    color: #FFFFFF;
    font-size: 12px;
    font-weight: 600;
    background-color: rgba(255, 255, 255, 0.16);
    border-radius: 12px;
    padding: 6px 14px;
}
QFrame#statCard, QFrame#panelCard {
    background-color: {{surface}};
    border: 1px solid {{border}};
    border-radius: 14px;
}
QLabel#statIcon {
    border-radius: 11px;
    font-size: 15px;
    font-weight: 700;
    color: #FFFFFF;
}
QLabel#statIcon[tone="brand"] { background-color: {{brand}}; }
QLabel#statIcon[tone="green"] { background-color: #12B76A; }
QLabel#statIcon[tone="amber"] { background-color: #F79009; }
QLabel#statIcon[tone="purple"] { background-color: #7A5AF8; }
QLabel#statValue {
    color: {{text}};
    font-size: 24px;
    font-weight: 800;
}
QLabel#statLabel {
    color: {{textMuted}};
    font-size: 12px;
    font-weight: 600;
}
QLabel#statHint {
    color: {{textFaint}};
    font-size: 11px;
}
QLabel#panelTitle {
    color: {{text}};
    font-size: 15px;
    font-weight: 700;
}
QLabel#panelHint {
    color: {{textFaint}};
    font-size: 12px;
}
QFrame#logRow, QFrame#gatewayRow {
    background-color: {{surfaceRowAlt}};
    border: 1px solid {{borderSubtle}};
    border-radius: 10px;
}
QLabel#logUser, QLabel#gatewayName {
    color: {{text}};
    font-size: 13px;
    font-weight: 600;
}
QLabel#logMeta, QLabel#gatewayMeta {
    color: {{textFaint}};
    font-size: 11px;
}
QLabel#logBadge, QLabel#gatewayBadge {
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 11px;
    font-weight: 600;
}
QLabel#logBadge[tone="green"], QLabel#gatewayBadge[tone="green"] {
    background-color: #E8F8EF;
    color: #087443;
}
QLabel#logBadge[tone="red"], QLabel#gatewayBadge[tone="red"] {
    background-color: #FEF3F2;
    color: #B42318;
}
QLabel#logBadge[tone="amber"], QLabel#gatewayBadge[tone="amber"] {
    background-color: #FFF4E5;
    color: #B54708;
}
QLabel#logBadge[tone="gray"], QLabel#gatewayBadge[tone="gray"] {
    background-color: #F2F4F7;
    color: {{textSecondary}};
}

/* ============================================================ 模块页 */
QWidget#modulePage {
    background: transparent;
}
QLabel#pageTitle {
    color: {{text}};
    font-size: 20px;
    font-weight: 700;
}
QLabel#pageSubtitle {
    color: {{textMuted}};
    font-size: 12px;
}
QLabel#pageCount {
    background-color: {{brandSoft}};
    color: {{brandText}};
    border-radius: 12px;
    padding: 4px 12px;
    font-size: 12px;
    font-weight: 600;
}
QFrame#toolbarCard, QFrame#tableCard {
    background-color: {{surface}};
    border: 1px solid {{border}};
    border-radius: 14px;
}
QLineEdit#searchEdit {
    background-color: {{surfaceAlt}};
    border: 1px solid {{borderSoft}};
    border-radius: 9px;
    padding: 0 12px 0 30px;
    color: {{text}};
    font-size: 13px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
}
QLineEdit#searchEdit:focus {
    background-color: {{surface}};
    border: 1px solid {{brand}};
}
QComboBox#filterCombo {
    background-color: {{surface}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 26px 0 10px;
    color: {{textBody}};
    font-size: 12px;
}
QComboBox#filterCombo:hover {
    border-color: {{scrollHandleHover}};
}
QComboBox#filterCombo:focus {
    border-color: {{brand}};
}
QComboBox#filterCombo::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 24px;
    border: none;
    background: transparent;
}
QComboBox#filterCombo QAbstractItemView {
    background-color: {{surface}};
    border: 1px solid {{borderSoft}};
    border-radius: 8px;
    padding: 4px;
    outline: 0;
    color: {{text}};
    font-size: 12px;
    selection-background-color: {{tableSelBg}};
    selection-color: {{tableSelText}};
}
QLineEdit#filterEdit {
    background-color: {{surface}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 10px;
    color: {{text}};
    font-size: 12px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
}
QLineEdit#filterEdit:focus {
    border-color: {{brand}};
}
QDateEdit#filterDate {
    background-color: {{surface}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 8px;
    color: {{textBody}};
    font-size: 12px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
}
QDateEdit#filterDate:focus {
    border-color: {{brand}};
}
QDateEdit#filterDate::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 22px;
    border: none;
    background: transparent;
}
QLabel#filterLabel {
    color: {{textMuted}};
    font-size: 12px;
    font-weight: 600;
}
QSpinBox#pageSpin {
    background-color: {{surface}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 4px;
    color: {{text}};
    font-size: 12px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
}
QSpinBox#pageSpin:focus {
    border-color: {{brand}};
}
QSpinBox#pageSpin:disabled {
    background-color: {{surfaceAlt}};
    color: {{textFaint}};
    border-color: {{borderDisabled}};
}
QPushButton#newButton, QPushButton#saveButton {
    background-color: {{brandPrimary}};
    color: #FFFFFF;
    border: none;
    border-radius: 9px;
    padding: 0 16px;
    font-size: 13px;
    font-weight: 600;
}
QPushButton#newButton {
    min-height: 30px;
    max-height: 30px;
}
QPushButton#saveButton {
    min-height: 38px;
    max-height: 38px;
}
QPushButton#newButton:hover, QPushButton#saveButton:hover {
    background-color: {{brandPrimaryHover}};
}
QPushButton#newButton:pressed, QPushButton#saveButton:pressed {
    background-color: {{brandPrimaryPressed}};
}
QPushButton#newButton:disabled, QPushButton#saveButton:disabled {
    background-color: {{brandDisabled}};
    color: #F8FAFC;
}
QPushButton#actionButton {
    background-color: {{brandSoft}};
    color: {{brandText}};
    border: 1px solid {{brandBorder}};
    border-radius: 9px;
    padding: 0 14px;
    font-size: 12px;
    font-weight: 600;
}
QPushButton#actionButton:hover {
    background-color: {{brandSoftHover}};
}
QPushButton#actionButton:disabled {
    background-color: {{surfaceAlt}};
    color: {{textFaint}};
    border-color: {{borderDisabled}};
}
QPushButton#ghostButton {
    background-color: {{surface}};
    color: {{textBody}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 14px;
    font-size: 12px;
    font-weight: 600;
}
QPushButton#ghostButton:hover {
    background-color: {{surfaceHover}};
    border-color: {{scrollHandleHover}};
}
/* 模块筛选栏：与列表操作按钮统一为 30px 总高，输入控件带 1px 边框（内容区 28px） */
QFrame#toolbarCard QLineEdit#searchEdit,
QFrame#toolbarCard QLineEdit#filterEdit,
QFrame#toolbarCard QComboBox#filterCombo,
QFrame#toolbarCard QDateEdit#filterDate {
    min-height: 28px;
    max-height: 28px;
}
QFrame#toolbarCard QPushButton#ghostButton {
    min-height: 28px;
    max-height: 28px;
}
/* 列表卡片标题行：导出按钮带 1px 边框（内容区 28px），新建按钮无边框（30px） */
QFrame#tableCard QPushButton#ghostButton {
    min-height: 28px;
    max-height: 28px;
}
/* 分页栏：紧凑 32px（带边框控件内容区 30px） */
QComboBox#filterCombo[compact="true"],
QSpinBox#pageSpin[compact="true"],
QPushButton#ghostButton[compact="true"] {
    min-height: 30px;
    max-height: 30px;
}
QLabel#cardTitle {
    color: {{text}};
    font-size: 15px;
    font-weight: 700;
}
QLabel#tableHint {
    color: {{textFaint}};
    font-size: 12px;
}
QLabel#statusLabel {
    color: {{textMuted}};
    font-size: 12px;
}
QPushButton#cancelButton {
    background-color: {{surface}};
    color: {{textBody}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 16px;
    font-size: 13px;
    font-weight: 600;
    min-height: 36px;
    max-height: 36px;
}
QPushButton#cancelButton:hover {
    background-color: {{surfaceHover}};
}
QPushButton#deleteButton {
    background-color: {{surface}};
    color: #D92D20;
    border: 1px solid #FDA29B;
    border-radius: 9px;
    padding: 0 14px;
    font-size: 12px;
    font-weight: 600;
    min-height: 36px;
    max-height: 36px;
}
QPushButton#deleteButton:hover {
    background-color: #FEF3F2;
    border-color: #F04438;
}
QPushButton#deleteButton:disabled {
    background-color: {{surface}};
    color: #F2A5A0;
    border-color: #FEE4E2;
}
QTableView#recordTable {
    background-color: {{surface}};
    alternate-background-color: {{surfaceRowAlt}};
    border: none;
    gridline-color: transparent;
    outline: 0;
    selection-background-color: {{tableSelBg}};
    selection-color: {{tableSelText}};
    color: {{textBody}};
    font-size: 13px;
}
QTableView#recordTable::item {
    border: none;
    padding: 0 10px;
}
QTableView#recordTable QHeaderView::section {
    background-color: {{surfaceSoft}};
    color: {{textMuted}};
    border: none;
    border-bottom: 1px solid {{borderSoft}};
    padding: 10px 10px;
    font-size: 12px;
    font-weight: 600;
}
QTableView#recordTable QHeaderView::section:hover {
    color: {{brandText}};
}
QTableView#recordTable QTableCornerButton::section {
    background-color: {{surfaceSoft}};
    border: none;
}
QTableView#recordTable QScrollBar:vertical,
QScrollArea#formScroll QScrollBar:vertical,
QScrollArea#dashboardScroll QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px;
}
QTableView#recordTable QScrollBar::handle:vertical,
QScrollArea#formScroll QScrollBar::handle:vertical,
QScrollArea#dashboardScroll QScrollBar::handle:vertical {
    background-color: {{scrollHandle}};
    border-radius: 4px;
    min-height: 28px;
}
QTableView#recordTable QScrollBar::add-line:vertical,
QTableView#recordTable QScrollBar::sub-line:vertical,
QScrollArea#formScroll QScrollBar::add-line:vertical,
QScrollArea#formScroll QScrollBar::sub-line:vertical,
QScrollArea#dashboardScroll QScrollBar::add-line:vertical,
QScrollArea#dashboardScroll QScrollBar::sub-line:vertical {
    height: 0;
    background: transparent;
}
QTableView#recordTable QScrollBar::add-page:vertical,
QTableView#recordTable QScrollBar::sub-page:vertical,
QScrollArea#formScroll QScrollBar::add-page:vertical,
QScrollArea#formScroll QScrollBar::sub-page:vertical,
QScrollArea#dashboardScroll QScrollBar::add-page:vertical,
QScrollArea#dashboardScroll QScrollBar::sub-page:vertical {
    background: transparent;
}
QTableView#recordTable QScrollBar:horizontal {
    background: transparent;
    height: 8px;
    margin: 2px;
}
QTableView#recordTable QScrollBar::handle:horizontal {
    background-color: {{scrollHandle}};
    border-radius: 4px;
    min-width: 28px;
}
QTableView#recordTable QScrollBar::add-line:horizontal,
QTableView#recordTable QScrollBar::sub-line:horizontal {
    width: 0;
    background: transparent;
}
QTableView#recordTable QScrollBar::add-page:horizontal,
QTableView#recordTable QScrollBar::sub-page:horizontal {
    background: transparent;
}
QWidget#emptyState {
    background: transparent;
}
QLabel#emptyTitle {
    color: {{textBody}};
    font-size: 15px;
    font-weight: 600;
}
QLabel#emptyHint {
    color: {{textFaint}};
    font-size: 12px;
}
QLabel#toast {
    background-color: {{toastBg}};
    color: #FFFFFF;
    border-radius: 10px;
    padding: 9px 18px;
    font-size: 13px;
    font-weight: 500;
}
QLabel#toast[kind="error"] {
    background-color: #B42318;
}

/* ============================================================ 编辑 / 查看弹窗（框架 RecordEditDialog） */
QDialog#recordEditDialog {
    background: transparent;
}
QFrame#dialogCard {
    background-color: {{surface}};
    border: 1px solid {{border}};
    border-radius: 16px;
}
QLabel#formTitle {
    color: {{text}};
    font-size: 18px;
    font-weight: 700;
}
QLabel#formSubtitle {
    color: {{textMuted}};
    font-size: 12px;
}
QLabel#modeChip {
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#modeChip[mode="edit"] {
    background-color: {{brandSoft}};
    color: {{brandText}};
}
QLabel#modeChip[mode="create"] {
    background-color: #E8F8EF;
    color: #087443;
}
QLabel#modeChip[mode="empty"] {
    background-color: #F2F4F7;
    color: {{textMuted}};
}
QLabel#dirtyLabel {
    background-color: #FFFAEB;
    color: #B54708;
    border-radius: 10px;
    padding: 3px 9px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#dialogError {
    color: #D92D20;
    font-size: 12px;
    background-color: #FEF3F2;
    border: 1px solid #FDA29B;
    border-radius: 8px;
    padding: 7px 10px;
}
QScrollArea#formScroll, QScrollArea#formScroll > QWidget > QWidget {
    background: transparent;
    border: none;
}
QWidget#recordFormWidget {
    background: transparent;
}
QWidget#recordFormWidget QLabel[role="fieldLabel"] {
    color: {{textBody}};
    font-size: 13px;
    font-weight: 500;
    background: transparent;
}
QWidget#recordFormWidget QLabel[role="fieldError"] {
    color: #D92D20;
    font-size: 12px;
    padding-left: 2px;
    background: transparent;
}
QWidget#recordFormWidget QLineEdit,
QWidget#recordFormWidget QSpinBox,
QWidget#recordFormWidget QDoubleSpinBox,
QWidget#recordFormWidget QDateEdit,
QWidget#recordFormWidget QDateTimeEdit,
QWidget#recordFormWidget QComboBox {
    background-color: {{surface}};
    border: 1px solid {{borderControl}};
    border-radius: 8px;
    padding: 0 10px;
    color: {{text}};
    font-size: 13px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
    min-height: 34px;
    max-height: 34px;
}
QWidget#recordFormWidget QComboBox {
    padding-right: 28px;
}
QWidget#recordFormWidget QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 26px;
    border: none;
    background: transparent;
}
QWidget#recordFormWidget QComboBox QAbstractItemView {
    background-color: {{surface}};
    border: 1px solid {{borderSoft}};
    border-radius: 8px;
    padding: 4px;
    outline: 0;
    color: {{text}};
    selection-background-color: {{tableSelBg}};
    selection-color: {{tableSelText}};
}
QWidget#recordFormWidget QPlainTextEdit {
    background-color: {{surface}};
    border: 1px solid {{borderControl}};
    border-radius: 8px;
    padding: 8px 10px;
    color: {{text}};
    font-size: 13px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
    /* 多行编辑框上下内边距各 8px、边框各 1px，内容区 68px 对应总高 86px */
    min-height: 68px;
    max-height: 68px;
}
QWidget#recordFormWidget QLineEdit:focus,
QWidget#recordFormWidget QPlainTextEdit:focus,
QWidget#recordFormWidget QSpinBox:focus,
QWidget#recordFormWidget QDoubleSpinBox:focus,
QWidget#recordFormWidget QDateEdit:focus,
QWidget#recordFormWidget QDateTimeEdit:focus,
QWidget#recordFormWidget QComboBox:focus {
    border: 1px solid {{brand}};
}
QWidget#recordFormWidget QLineEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QPlainTextEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QSpinBox[fieldReadOnly="true"],
QWidget#recordFormWidget QDoubleSpinBox[fieldReadOnly="true"],
QWidget#recordFormWidget QDateEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QDateTimeEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QComboBox[fieldReadOnly="true"] {
    background-color: {{surfaceAlt}};
    color: {{textMuted}};
    border-color: {{borderDisabled}};
}
QWidget#recordFormWidget QLineEdit[invalid="true"],
QWidget#recordFormWidget QPlainTextEdit[invalid="true"],
QWidget#recordFormWidget QSpinBox[invalid="true"],
QWidget#recordFormWidget QDoubleSpinBox[invalid="true"],
QWidget#recordFormWidget QDateEdit[invalid="true"],
QWidget#recordFormWidget QDateTimeEdit[invalid="true"],
QWidget#recordFormWidget QComboBox[invalid="true"] {
    border: 1px solid #F04438;
    background-color: #FFFBFB;
}
QWidget#recordFormWidget QCheckBox {
    color: {{textBody}};
    font-size: 13px;
    spacing: 8px;
}

/* ============================================================ 登录窗口 */
QDialog#loginWindow {
    background: transparent;
}
QLabel#loginBrandTitle {
    color: #FFFFFF;
    font-size: 28px;
    font-weight: 800;
    background: transparent;
}
QLabel#loginBrandSub {
    color: {{onBrandMuted}};
    font-size: 13px;
    background: transparent;
}
QLabel#loginFeature {
    color: {{onBrandMuted}};
    font-size: 13px;
    background: transparent;
}
QLabel#loginLogo {
    background-color: rgba(255, 255, 255, 0.96);
    border: 1px solid rgba(255, 255, 255, 0.75);
    border-radius: 14px;
}
QLabel#loginTitle {
    color: {{text}};
    font-size: 22px;
    font-weight: 800;
}
QLabel#loginSubtitle {
    color: {{textMuted}};
    font-size: 12px;
}
QLabel#loginLabel {
    color: {{textBody}};
    font-size: 12px;
    font-weight: 600;
}
QLabel#loginError {
    color: #B42318;
    font-size: 12px;
    background-color: #FEF3F2;
    border: 1px solid #FDA29B;
    border-radius: 8px;
    padding: 7px 10px;
}
QLabel#loginVersion {
    color: {{textFaint}};
    font-size: 11px;
}
QDialog#loginWindow QLineEdit#loginEdit,
QDialog#loginWindow QComboBox#loginCombo {
    background-color: {{surfaceAlt}};
    border: 1px solid {{borderSoft}};
    border-radius: 10px;
    padding: 0 12px;
    color: {{text}};
    font-size: 13px;
    selection-background-color: {{brandSelection}};
    selection-color: #101828;
    min-height: 38px;
    max-height: 38px;
}
QLineEdit#loginEdit:focus, QComboBox#loginCombo:focus {
    background-color: {{surface}};
    border: 1px solid {{brand}};
}
QComboBox#loginCombo {
    padding-right: 28px;
}
QComboBox#loginCombo::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 26px;
    border: none;
    background: transparent;
}
QComboBox#loginCombo QAbstractItemView {
    background-color: {{surface}};
    border: 1px solid {{borderSoft}};
    border-radius: 8px;
    padding: 4px;
    outline: 0;
    color: {{text}};
    font-size: 13px;
    selection-background-color: {{tableSelBg}};
    selection-color: {{tableSelText}};
}
QPushButton#loginButton {
    background-color: {{brandPrimary}};
    color: #FFFFFF;
    border: none;
    border-radius: 10px;
    font-size: 14px;
    font-weight: 700;
    min-height: 42px;
    max-height: 42px;
}
QPushButton#loginButton:hover {
    background-color: {{brandPrimaryHover}};
}
QPushButton#loginButton:pressed {
    background-color: {{brandPrimaryPressed}};
}
QPushButton#loginGhost {
    background-color: {{surface}};
    color: {{textBody}};
    border: 1px solid {{borderControl}};
    border-radius: 9px;
    padding: 0 12px;
    font-size: 12px;
    font-weight: 600;
    min-height: 38px;
    max-height: 38px;
}
QPushButton#loginGhost:hover {
    background-color: {{surfaceHover}};
    border-color: {{scrollHandleHover}};
}
QPushButton#loginClose {
    background-color: transparent;
    border: none;
    color: {{textFaint}};
    font-size: 18px;
    font-weight: 600;
    border-radius: 14px;
    min-height: 28px;
    max-height: 28px;
}
QPushButton#loginClose:hover {
    background-color: {{navHover}};
    color: {{textBody}};
}

/* ============================================================ 权限配置 / 站点管理弹窗（QUDialog 内容区） */
QWidget#permContent {
    background: transparent;
}
QLineEdit#permSearch {
    background-color: {{surfaceAlt}};
    border: 1px solid {{borderSoft}};
    border-radius: 8px;
    padding: 0 10px;
    color: {{text}};
    font-size: 12px;
}
QLineEdit#permSearch:focus {
    background-color: {{surface}};
    border: 1px solid {{brand}};
}
QScrollArea#permScroll {
    background: transparent;
    border: 1px solid {{borderSubtle}};
    border-radius: 10px;
}
QScrollArea#permScroll > QWidget,
QScrollArea#permScroll > QWidget > QWidget {
    background: transparent;
    border: none;
}
QFrame#permGroup {
    background-color: {{surfaceRowAlt}};
    border: 1px solid {{borderSubtle}};
    border-radius: 10px;
}
QLabel#permGroupTitle {
    color: {{text}};
    font-size: 12px;
    font-weight: 700;
    background: transparent;
}
QCheckBox#permItem {
    color: {{textBody}};
    font-size: 12px;
    spacing: 8px;
    background: transparent;
}
QPushButton#permLink {
    background: transparent;
    border: none;
    color: {{brandText}};
    font-size: 12px;
    font-weight: 600;
    padding: 0 2px;
    min-height: 20px;
    max-height: 20px;
}
QPushButton#permLink:hover {
    color: {{brandTextHover}};
    text-decoration: underline;
}
QCheckBox#permOnlySelected {
    color: {{textSecondary}};
    font-size: 12px;
    spacing: 6px;
    background: transparent;
}
QCheckBox#permItem::indicator,
QCheckBox#permOnlySelected::indicator {
    width: 15px;
    height: 15px;
    border: 1px solid {{borderControl}};
    border-radius: 4px;
    background-color: {{surface}};
}
QCheckBox#permItem::indicator:hover,
QCheckBox#permOnlySelected::indicator:hover {
    border-color: {{brand}};
}
QCheckBox#permItem::indicator:checked,
QCheckBox#permOnlySelected::indicator:checked {
    background-color: {{brandPrimary}};
    border: 1px solid {{brandPrimary}};
}
QCheckBox#permItem:checked {
    color: {{text}};
    font-weight: 600;
}
QWidget#permRow {
    background: transparent;
}
QLabel#permRiskTag {
    color: #B54708;
    background-color: {{surfaceSoft}};
    border: 1px solid #FEDF89;
    border-radius: 6px;
    padding: 1px 6px;
    font-size: 11px;
    font-weight: 600;
}

/* ============================================================ RBAC 变更影响预览 */
QWidget#rbacChangePreview {
    background: transparent;
}
QFrame#rbacPreviewCard {
    background-color: {{surfaceRowAlt}};
    border: 1px solid {{borderSubtle}};
    border-radius: 10px;
}
QLabel#rbacPreviewTitle {
    color: {{text}};
    font-size: 12px;
    font-weight: 700;
    background: transparent;
}
QLabel#rbacPreviewMuted {
    color: {{textMuted}};
    font-size: 11px;
    background: transparent;
}
QLabel#rbacPreviewAdd {
    color: #067647;
    font-size: 11px;
    font-weight: 600;
    background: transparent;
}
QLabel#rbacPreviewRemove {
    color: #D92D20;
    font-size: 11px;
    font-weight: 600;
    background: transparent;
}
QLabel#rbacPreviewRisk {
    color: #B54708;
    font-size: 11px;
    font-weight: 600;
    background: transparent;
}
QListWidget#siteList {
    background-color: {{surfaceRowAlt}};
    border: 1px solid {{borderSubtle}};
    border-radius: 10px;
    padding: 6px;
    color: {{textBody}};
    font-size: 12px;
    outline: 0;
}
QListWidget#siteList::item {
    padding: 8px 8px;
    border-radius: 8px;
}
QListWidget#siteList::item:selected {
    background-color: {{brandSoft}};
    color: {{brandText}};
}
QLineEdit#siteEdit {
    background-color: {{surface}};
    border: 1px solid {{borderControl}};
    border-radius: 8px;
    padding: 0 10px;
    color: {{text}};
    font-size: 12px;
}
QLineEdit#siteEdit:focus {
    border: 1px solid {{brand}};
}
QLabel#siteHint {
    color: {{textFaint}};
    font-size: 11px;
    background: transparent;
}
)QSS");

} // namespace

namespace {

const Scheme &lightScheme()
{
    // 典雅白：与重构基线完全一致，仅将中性色收拢为语义色
    static const Scheme s = {
        QStringLiteral("#F3F5F9"), // bg
        QStringLiteral("#FFFFFF"), // surface
        QStringLiteral("#F5F7FA"), // surfaceAlt
        QStringLiteral("#F8FAFC"), // surfaceSoft
        QStringLiteral("#FAFBFD"), // surfaceRowAlt
        QStringLiteral("#F9FAFB"), // surfaceHover
        QStringLiteral("#F2F4F7"), // navHover
        QStringLiteral("#E9EDF4"), // tabIdle
        QStringLiteral("#E6EAF0"), // border
        QStringLiteral("#E4E7EC"), // borderSoft
        QStringLiteral("#EEF1F5"), // borderSubtle
        QStringLiteral("#EAECF0"), // borderDisabled
        QStringLiteral("#D0D5DD"), // borderControl
        QStringLiteral("#D0D5DD"), // scrollHandle
        QStringLiteral("#98A2B3"), // scrollHandleHover
        QStringLiteral("#101828"), // text
        QStringLiteral("#344054"), // textBody
        QStringLiteral("#475467"), // textSecondary
        QStringLiteral("#667085"), // textMuted
        QStringLiteral("#98A2B3"), // textFaint
        QStringLiteral("#101828"), // toastBg
        QStringLiteral("#FFF1E6"), // tableSelBg
        QStringLiteral("#101828"), // tableSelText
        QStringLiteral("#FFFFFF"), // onBrand
        QStringLiteral("#EB5A17"), // brand
        QStringLiteral("#CC4A12"), // brandPrimary
        QStringLiteral("#B84310"), // brandPrimaryHover
        QStringLiteral("#9A3412"), // brandPrimaryPressed
        QStringLiteral("#F4B99E"), // brandDisabled
        QStringLiteral("#B84310"), // brandText
        QStringLiteral("#9A3412"), // brandTextHover
        QStringLiteral("#FFF1E6"), // brandSoft
        QStringLiteral("#FFE3D1"), // brandSoftHover
        QStringLiteral("#FFD0B5"), // brandBorder
        QStringLiteral("#FFD0B5"), // brandSelection
        QStringLiteral("#FFF1E6"), // onBrandMuted
        QStringLiteral("#9A3412"), // brandGradientStart
        QStringLiteral("#D24C0F"), // brandGradientMid
        QStringLiteral("#F7934C"), // brandGradientLight
    };
    return s;
}

const Scheme &darkScheme()
{
    // 时尚黑：只改黑白灰背景与文字层级；品牌橙、状态色、徽章等彩色配置保持不变
    static const Scheme s = {
        QStringLiteral("#0E1015"), // bg
        QStringLiteral("#181B22"), // surface
        QStringLiteral("#222630"), // surfaceAlt
        QStringLiteral("#1E222B"), // surfaceSoft
        QStringLiteral("#1C2028"), // surfaceRowAlt
        QStringLiteral("#262B36"), // surfaceHover
        QStringLiteral("#252A35"), // navHover
        QStringLiteral("#20242E"), // tabIdle
        QStringLiteral("#2B303B"), // border
        QStringLiteral("#343A46"), // borderSoft
        QStringLiteral("#272C36"), // borderSubtle
        QStringLiteral("#2F3542"), // borderDisabled
        QStringLiteral("#3C4352"), // borderControl
        QStringLiteral("#3C4352"), // scrollHandle
        QStringLiteral("#5C6578"), // scrollHandleHover
        QStringLiteral("#F2F4F8"), // text
        QStringLiteral("#D5DAE3"), // textBody
        QStringLiteral("#B4BCCB"), // textSecondary
        QStringLiteral("#909AAE"), // textMuted
        QStringLiteral("#6E788C"), // textFaint
        QStringLiteral("#2E3440"), // toastBg
        QStringLiteral("#3A2117"), // tableSelBg（浅橙选区的暗色变体，配亮色文字）
        QStringLiteral("#F2F4F8"), // tableSelText
        QStringLiteral("#FFFFFF"), // onBrand
        QStringLiteral("#EB5A17"), // brand
        QStringLiteral("#CC4A12"), // brandPrimary
        QStringLiteral("#B84310"), // brandPrimaryHover
        QStringLiteral("#9A3412"), // brandPrimaryPressed
        QStringLiteral("#F4B99E"), // brandDisabled
        QStringLiteral("#FB923C"), // brandText
        QStringLiteral("#FDBA8C"), // brandTextHover
        QStringLiteral("#3A2117"), // brandSoft
        QStringLiteral("#4A2A1A"), // brandSoftHover
        QStringLiteral("#6A3C24"), // brandBorder
        QStringLiteral("#FFD0B5"), // brandSelection
        QStringLiteral("#FFF1E6"), // onBrandMuted
        QStringLiteral("#9A3412"), // brandGradientStart
        QStringLiteral("#D24C0F"), // brandGradientMid
        QStringLiteral("#F7934C"), // brandGradientLight
    };
    return s;
}

void replaceAll(QString &qss, const QString &name, const QString &value)
{
    qss.replace(QStringLiteral("{{") + name + QStringLiteral("}}"), value);
}

void refreshWidgets()
{
    for (QWidget *w : QApplication::topLevelWidgets()) {
        if (!w)
            continue;
        w->style()->polish(w);
        w->update();
        for (QWidget *child : w->findChildren<QWidget *>())
            child->update();
    }
}

} // namespace

Mode mode()
{
    if (runtimeOverride().has_value())
        return *runtimeOverride();
    const QString key = settings().value(kThemeModeKey, modeKey(Mode::System)).toString();
    return modeFromKey(key);
}

void setMode(Mode newMode, bool persist)
{
    if (persist) {
        runtimeOverride().reset();
        settings().setValue(kThemeModeKey, modeKey(newMode));
    } else {
        runtimeOverride() = newMode;
    }
    apply();
}

QString modeKey(Mode m)
{
    switch (m) {
    case Mode::Light:  return QStringLiteral("light");
    case Mode::Dark:   return QStringLiteral("dark");
    case Mode::System: break;
    }
    return QStringLiteral("system");
}

QString modeLabel(Mode m)
{
    switch (m) {
    case Mode::Light:  return QStringLiteral("典雅白");
    case Mode::Dark:   return QStringLiteral("时尚黑");
    case Mode::System: break;
    }
    return QStringLiteral("跟随系统");
}

Mode modeFromKey(const QString &key, bool *ok)
{
    const QString normalized = key.trimmed().toLower();
    Mode result = Mode::System;
    bool valid = true;
    if (normalized == QLatin1String("light") || normalized == QStringLiteral("典雅白")
        || normalized == QLatin1String("white")) {
        result = Mode::Light;
    } else if (normalized == QLatin1String("dark") || normalized == QStringLiteral("时尚黑")
               || normalized == QLatin1String("black")) {
        result = Mode::Dark;
    } else if (normalized == QLatin1String("system") || normalized == QStringLiteral("跟随系统")
               || normalized.isEmpty()) {
        result = Mode::System;
    } else {
        valid = false;
    }
    if (ok)
        *ok = valid;
    return result;
}

Palette effectivePalette()
{
    switch (mode()) {
    case Mode::Light: return Palette::Light;
    case Mode::Dark:  return Palette::Dark;
    case Mode::System: break;
    }
    return systemIsDark() ? Palette::Dark : Palette::Light;
}

bool isDark()
{
    return effectivePalette() == Palette::Dark;
}

const Scheme &scheme(Palette palette)
{
    return palette == Palette::Dark ? darkScheme() : lightScheme();
}

QString color(const QString &name, Palette palette)
{
    const Scheme &t = scheme(palette);
    if (name == QLatin1String("bg")) return t.bg;
    if (name == QLatin1String("surface")) return t.surface;
    if (name == QLatin1String("surfaceAlt")) return t.surfaceAlt;
    if (name == QLatin1String("surfaceSoft")) return t.surfaceSoft;
    if (name == QLatin1String("surfaceRowAlt")) return t.surfaceRowAlt;
    if (name == QLatin1String("surfaceHover")) return t.surfaceHover;
    if (name == QLatin1String("navHover")) return t.navHover;
    if (name == QLatin1String("tabIdle")) return t.tabIdle;
    if (name == QLatin1String("border")) return t.border;
    if (name == QLatin1String("borderSoft")) return t.borderSoft;
    if (name == QLatin1String("borderSubtle")) return t.borderSubtle;
    if (name == QLatin1String("borderDisabled")) return t.borderDisabled;
    if (name == QLatin1String("borderControl")) return t.borderControl;
    if (name == QLatin1String("scrollHandle")) return t.scrollHandle;
    if (name == QLatin1String("scrollHandleHover")) return t.scrollHandleHover;
    if (name == QLatin1String("text")) return t.text;
    if (name == QLatin1String("textBody")) return t.textBody;
    if (name == QLatin1String("textSecondary")) return t.textSecondary;
    if (name == QLatin1String("textMuted")) return t.textMuted;
    if (name == QLatin1String("textFaint")) return t.textFaint;
    if (name == QLatin1String("toastBg")) return t.toastBg;
    if (name == QLatin1String("tableSelBg")) return t.tableSelBg;
    if (name == QLatin1String("tableSelText")) return t.tableSelText;
    if (name == QLatin1String("onBrand")) return t.onBrand;
    if (name == QLatin1String("brand")) return t.brand;
    if (name == QLatin1String("brandPrimary")) return t.brandPrimary;
    if (name == QLatin1String("brandPrimaryHover")) return t.brandPrimaryHover;
    if (name == QLatin1String("brandPrimaryPressed")) return t.brandPrimaryPressed;
    if (name == QLatin1String("brandDisabled")) return t.brandDisabled;
    if (name == QLatin1String("brandText")) return t.brandText;
    if (name == QLatin1String("brandTextHover")) return t.brandTextHover;
    if (name == QLatin1String("brandSoft")) return t.brandSoft;
    if (name == QLatin1String("brandSoftHover")) return t.brandSoftHover;
    if (name == QLatin1String("brandBorder")) return t.brandBorder;
    if (name == QLatin1String("brandSelection")) return t.brandSelection;
    if (name == QLatin1String("onBrandMuted")) return t.onBrandMuted;
    if (name == QLatin1String("brandGradientStart")) return t.brandGradientStart;
    if (name == QLatin1String("brandGradientMid")) return t.brandGradientMid;
    if (name == QLatin1String("brandGradientLight")) return t.brandGradientLight;
    return QString();
}

QString applyScheme(const QString &qssTemplate, Palette palette)
{
    const Scheme &t = scheme(palette);
    QString qss = qssTemplate;
    replaceAll(qss, QStringLiteral("bg"), t.bg);
    replaceAll(qss, QStringLiteral("surface"), t.surface);
    replaceAll(qss, QStringLiteral("surfaceAlt"), t.surfaceAlt);
    replaceAll(qss, QStringLiteral("surfaceSoft"), t.surfaceSoft);
    replaceAll(qss, QStringLiteral("surfaceRowAlt"), t.surfaceRowAlt);
    replaceAll(qss, QStringLiteral("surfaceHover"), t.surfaceHover);
    replaceAll(qss, QStringLiteral("navHover"), t.navHover);
    replaceAll(qss, QStringLiteral("tabIdle"), t.tabIdle);
    replaceAll(qss, QStringLiteral("border"), t.border);
    replaceAll(qss, QStringLiteral("borderSoft"), t.borderSoft);
    replaceAll(qss, QStringLiteral("borderSubtle"), t.borderSubtle);
    replaceAll(qss, QStringLiteral("borderDisabled"), t.borderDisabled);
    replaceAll(qss, QStringLiteral("borderControl"), t.borderControl);
    replaceAll(qss, QStringLiteral("scrollHandle"), t.scrollHandle);
    replaceAll(qss, QStringLiteral("scrollHandleHover"), t.scrollHandleHover);
    replaceAll(qss, QStringLiteral("text"), t.text);
    replaceAll(qss, QStringLiteral("textBody"), t.textBody);
    replaceAll(qss, QStringLiteral("textSecondary"), t.textSecondary);
    replaceAll(qss, QStringLiteral("textMuted"), t.textMuted);
    replaceAll(qss, QStringLiteral("textFaint"), t.textFaint);
    replaceAll(qss, QStringLiteral("toastBg"), t.toastBg);
    replaceAll(qss, QStringLiteral("tableSelBg"), t.tableSelBg);
    replaceAll(qss, QStringLiteral("tableSelText"), t.tableSelText);
    replaceAll(qss, QStringLiteral("onBrand"), t.onBrand);
    replaceAll(qss, QStringLiteral("brand"), t.brand);
    replaceAll(qss, QStringLiteral("brandPrimary"), t.brandPrimary);
    replaceAll(qss, QStringLiteral("brandPrimaryHover"), t.brandPrimaryHover);
    replaceAll(qss, QStringLiteral("brandPrimaryPressed"), t.brandPrimaryPressed);
    replaceAll(qss, QStringLiteral("brandDisabled"), t.brandDisabled);
    replaceAll(qss, QStringLiteral("brandText"), t.brandText);
    replaceAll(qss, QStringLiteral("brandTextHover"), t.brandTextHover);
    replaceAll(qss, QStringLiteral("brandSoft"), t.brandSoft);
    replaceAll(qss, QStringLiteral("brandSoftHover"), t.brandSoftHover);
    replaceAll(qss, QStringLiteral("brandBorder"), t.brandBorder);
    replaceAll(qss, QStringLiteral("brandSelection"), t.brandSelection);
    replaceAll(qss, QStringLiteral("onBrandMuted"), t.onBrandMuted);
    replaceAll(qss, QStringLiteral("brandGradientStart"), t.brandGradientStart);
    replaceAll(qss, QStringLiteral("brandGradientMid"), t.brandGradientMid);
    replaceAll(qss, QStringLiteral("brandGradientLight"), t.brandGradientLight);
    return qss;
}

QString omcStyleSheet(Palette palette)
{
    return applyScheme(kQssTemplate, palette);
}

void apply(QApplication *app)
{
    if (!app)
        app = qApp;
    if (!app)
        return;

    const Scheme &t = scheme(effectivePalette());
    app->setStyleSheet(omcStyleSheet());

    // 自绘控件（表格 delegate、图标、仪表盘卡片）通过 QPalette 取中性色
    QPalette p = app->palette();
    p.setColor(QPalette::Window, t.bg);
    p.setColor(QPalette::WindowText, t.text);
    p.setColor(QPalette::Base, t.surface);
    p.setColor(QPalette::AlternateBase, t.surfaceRowAlt);
    p.setColor(QPalette::Text, t.textBody);
    p.setColor(QPalette::Button, t.borderSoft);
    p.setColor(QPalette::ButtonText, t.textBody);
    p.setColor(QPalette::Highlight, t.tableSelBg);
    p.setColor(QPalette::HighlightedText, t.tableSelText);
    p.setColor(QPalette::PlaceholderText, t.textFaint);
    p.setColor(QPalette::ToolTipBase, t.surface);
    p.setColor(QPalette::ToolTipText, t.textBody);
    p.setColor(QPalette::Disabled, QPalette::Text, t.textFaint);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, t.textFaint);
    p.setColor(QPalette::Disabled, QPalette::WindowText, t.textFaint);
    app->setPalette(p);

    // 跟随系统时监听 macOS / Windows 深浅外观变化
    static bool systemListenerInstalled = false;
    if (!systemListenerInstalled && QGuiApplication::styleHints()) {
        systemListenerInstalled = true;
        QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
                         app, [](Qt::ColorScheme) {
                             if (OmcTheme::mode() == Mode::System)
                                 OmcTheme::apply();
                         });
    }
    refreshWidgets();
}

QString themeButtonLabel()
{
    return modeLabel(mode());
}

QMenu *createThemeMenu(QWidget *parent, const std::function<void()> &onChanged)
{
    auto *menu = new QMenu(QStringLiteral("界面配色"), parent);
    menu->setObjectName(QStringLiteral("themeMenu"));
    auto *group = new QActionGroup(menu);
    group->setExclusive(true);
    for (Mode m : {Mode::Light, Mode::Dark, Mode::System}) {
        auto *action = menu->addAction(modeLabel(m));
        action->setCheckable(true);
        action->setChecked(mode() == m);
        group->addAction(action);
        QObject::connect(action, &QAction::triggered, menu, [m, onChanged]() {
            setMode(m);
            if (onChanged)
                onChanged();
        });
    }
    return menu;
}

} // namespace OmcTheme

QString omcStyleSheet()
{
    return OmcTheme::omcStyleSheet();
}
