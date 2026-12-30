/**
* @file
* @brief OmcTheme 实现
* @author wuxw
*/

#include "view/omc_theme.h"

QString omcStyleSheet()
{
    return QStringLiteral(R"QSS(
/* ============================================================ 主窗口骨架 */
QMainWindow#omcMainWindow {
    background-color: #F3F5F9;
}
QWidget#omcCentral {
    background-color: #F3F5F9;
}
QStatusBar#omcStatusBar {
    background-color: #FFFFFF;
    border-top: 1px solid #E6EAF0;
    color: #667085;
    font-size: 12px;
    padding: 0 12px;
}
QStatusBar#omcStatusBar::item {
    border: none;
}
QLabel#statusLeft {
    color: #475467;
    font-size: 12px;
}
QLabel#statusRight {
    color: #98A2B3;
    font-size: 12px;
}

/* ============================================================ 侧边栏 */
QFrame#sidebar {
    background-color: #FFFFFF;
    border-right: 1px solid #E6EAF0;
}
QLabel#brandLogo {
    background-color: #2563EB;
    color: #FFFFFF;
    border-radius: 12px;
    font-size: 20px;
    font-weight: 800;
}
QLabel#brandTitle {
    color: #101828;
    font-size: 17px;
    font-weight: 800;
}
QLabel#brandSub {
    color: #98A2B3;
    font-size: 11px;
}
QLineEdit#navSearch {
    background-color: #F5F7FA;
    border: 1px solid #E4E7EC;
    border-radius: 9px;
    padding: 0 10px 0 30px;
    color: #101828;
    font-size: 12px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}
QLineEdit#navSearch:focus {
    background-color: #FFFFFF;
    border: 1px solid #2563EB;
}
QScrollArea#navScroll, QWidget#navContainer {
    background: transparent;
    border: none;
}
QLabel#navGroupTitle {
    color: #98A2B3;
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
    color: #475467;
    font-size: 13px;
    background-color: transparent;
    min-height: 38px;
}
QPushButton#navItem:hover {
    background-color: #F2F4F7;
    color: #101828;
}
QPushButton#navItem[active="true"] {
    background-color: #EAF2FF;
    color: #1D4ED8;
    font-weight: 700;
}
QPushButton#navItem[active="true"]:hover {
    background-color: #E0ECFF;
}

/* ============================================================ 顶栏 */
QFrame#topBar {
    background-color: #FFFFFF;
    border-bottom: 1px solid #E6EAF0;
}
QLabel#crumbLabel {
    color: #101828;
    font-size: 14px;
    font-weight: 700;
}
QLabel#crumbMuted {
    color: #98A2B3;
    font-size: 13px;
}
QLabel#siteChip {
    background-color: #ECFDF3;
    color: #067647;
    border-radius: 12px;
    padding: 5px 12px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#userChip {
    background-color: #F5F7FA;
    color: #344054;
    border: 1px solid #E4E7EC;
    border-radius: 12px;
    padding: 5px 12px;
    font-size: 12px;
    font-weight: 600;
}
QPushButton#logoutButton {
    background-color: #FFFFFF;
    color: #475467;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 14px;
    font-size: 12px;
    font-weight: 600;
    min-height: 30px;
}
QPushButton#logoutButton:hover {
    background-color: #FEF3F2;
    color: #B42318;
    border-color: #FDA29B;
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
    background-color: #E9EDF4;
    color: #667085;
    border: 1px solid #E6EAF0;
    border-bottom: none;
    border-top-left-radius: 10px;
    border-top-right-radius: 10px;
    padding: 8px 16px;
    margin-right: 4px;
    margin-top: 6px;
    font-size: 13px;
    min-width: 86px;
}
QTabBar::tab:hover {
    color: #101828;
    background-color: #F5F7FA;
}
QTabBar::tab:selected {
    background-color: #FFFFFF;
    color: #1D4ED8;
    font-weight: 700;
    margin-top: 0px;
    padding-top: 11px;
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
                                stop:0 #1D4ED8, stop:0.55 #2563EB, stop:1 #3B82F6);
}
QLabel#heroTitle {
    color: #FFFFFF;
    font-size: 24px;
    font-weight: 800;
    background: transparent;
}
QLabel#heroSub {
    color: #DBEAFE;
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
    background-color: #FFFFFF;
    border: 1px solid #E6EAF0;
    border-radius: 14px;
}
QLabel#statIcon {
    border-radius: 11px;
    font-size: 15px;
    font-weight: 700;
    color: #FFFFFF;
}
QLabel#statIcon[tone="blue"] { background-color: #2563EB; }
QLabel#statIcon[tone="green"] { background-color: #12B76A; }
QLabel#statIcon[tone="amber"] { background-color: #F79009; }
QLabel#statIcon[tone="purple"] { background-color: #7A5AF8; }
QLabel#statValue {
    color: #101828;
    font-size: 24px;
    font-weight: 800;
}
QLabel#statLabel {
    color: #667085;
    font-size: 12px;
    font-weight: 600;
}
QLabel#statHint {
    color: #98A2B3;
    font-size: 11px;
}
QLabel#panelTitle {
    color: #101828;
    font-size: 15px;
    font-weight: 700;
}
QLabel#panelHint {
    color: #98A2B3;
    font-size: 12px;
}
QFrame#logRow, QFrame#gatewayRow {
    background-color: #FAFBFD;
    border: 1px solid #EEF1F5;
    border-radius: 10px;
}
QLabel#logUser, QLabel#gatewayName {
    color: #101828;
    font-size: 13px;
    font-weight: 600;
}
QLabel#logMeta, QLabel#gatewayMeta {
    color: #98A2B3;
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
    color: #475467;
}

/* ============================================================ 模块页 */
QWidget#modulePage {
    background: transparent;
}
QLabel#pageTitle {
    color: #101828;
    font-size: 20px;
    font-weight: 700;
}
QLabel#pageSubtitle {
    color: #667085;
    font-size: 12px;
}
QLabel#pageCount {
    background-color: #EAF2FF;
    color: #1D4ED8;
    border-radius: 12px;
    padding: 4px 12px;
    font-size: 12px;
    font-weight: 600;
}
QFrame#toolbarCard, QFrame#tableCard {
    background-color: #FFFFFF;
    border: 1px solid #E6EAF0;
    border-radius: 14px;
}
QLineEdit#searchEdit {
    background-color: #F5F7FA;
    border: 1px solid #E4E7EC;
    border-radius: 9px;
    padding: 0 12px 0 30px;
    color: #101828;
    font-size: 13px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}
QLineEdit#searchEdit:focus {
    background-color: #FFFFFF;
    border: 1px solid #2563EB;
}
QComboBox#filterCombo {
    background-color: #FFFFFF;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 26px 0 10px;
    color: #344054;
    font-size: 12px;
    min-height: 34px;
}
QComboBox#filterCombo:hover {
    border-color: #98A2B3;
}
QComboBox#filterCombo:focus {
    border-color: #2563EB;
}
QComboBox#filterCombo::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 24px;
    border: none;
    background: transparent;
}
QComboBox#filterCombo QAbstractItemView {
    background-color: #FFFFFF;
    border: 1px solid #E4E7EC;
    border-radius: 8px;
    padding: 4px;
    outline: 0;
    color: #101828;
    font-size: 12px;
    selection-background-color: #EAF2FF;
    selection-color: #101828;
}
QLineEdit#filterEdit {
    background-color: #FFFFFF;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 10px;
    color: #101828;
    font-size: 12px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}
QLineEdit#filterEdit:focus {
    border-color: #2563EB;
}
QDateEdit#filterDate {
    background-color: #FFFFFF;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 8px;
    color: #344054;
    font-size: 12px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}
QDateEdit#filterDate:focus {
    border-color: #2563EB;
}
QDateEdit#filterDate::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 22px;
    border: none;
    background: transparent;
}
QLabel#filterLabel {
    color: #667085;
    font-size: 12px;
    font-weight: 600;
}
QSpinBox#pageSpin {
    background-color: #FFFFFF;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 4px;
    color: #101828;
    font-size: 12px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}
QSpinBox#pageSpin:focus {
    border-color: #2563EB;
}
QSpinBox#pageSpin:disabled {
    background-color: #F5F7FA;
    color: #98A2B3;
    border-color: #EAECF0;
}
QPushButton#newButton, QPushButton#saveButton {
    background-color: #2563EB;
    color: #FFFFFF;
    border: none;
    border-radius: 9px;
    padding: 0 16px;
    font-size: 13px;
    font-weight: 600;
    min-height: 34px;
}
QPushButton#newButton:hover, QPushButton#saveButton:hover {
    background-color: #1D4ED8;
}
QPushButton#newButton:pressed, QPushButton#saveButton:pressed {
    background-color: #1E40AF;
}
QPushButton#newButton:disabled, QPushButton#saveButton:disabled {
    background-color: #A9C1F8;
    color: #F8FAFC;
}
QPushButton#actionButton {
    background-color: #EAF2FF;
    color: #1D4ED8;
    border: 1px solid #C7DBFF;
    border-radius: 9px;
    padding: 0 14px;
    font-size: 12px;
    font-weight: 600;
    min-height: 34px;
}
QPushButton#actionButton:hover {
    background-color: #DCE9FF;
}
QPushButton#actionButton:disabled {
    background-color: #F5F7FA;
    color: #98A2B3;
    border-color: #EAECF0;
}
QPushButton#ghostButton {
    background-color: #FFFFFF;
    color: #344054;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 14px;
    font-size: 12px;
    font-weight: 600;
    min-height: 34px;
}
QPushButton#ghostButton:hover {
    background-color: #F9FAFB;
    border-color: #98A2B3;
}
QLabel#cardTitle {
    color: #101828;
    font-size: 15px;
    font-weight: 700;
}
QLabel#tableHint {
    color: #98A2B3;
    font-size: 12px;
}
QLabel#statusLabel {
    color: #667085;
    font-size: 12px;
}
QPushButton#cancelButton {
    background-color: #FFFFFF;
    color: #344054;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 16px;
    font-size: 13px;
    font-weight: 600;
    min-height: 34px;
}
QPushButton#cancelButton:hover {
    background-color: #F9FAFB;
}
QPushButton#deleteButton {
    background-color: #FFFFFF;
    color: #D92D20;
    border: 1px solid #FDA29B;
    border-radius: 9px;
    padding: 0 14px;
    font-size: 12px;
    font-weight: 600;
    min-height: 30px;
}
QPushButton#deleteButton:hover {
    background-color: #FEF3F2;
    border-color: #F04438;
}
QPushButton#deleteButton:disabled {
    background-color: #FFFFFF;
    color: #F2A5A0;
    border-color: #FEE4E2;
}
QTableView#recordTable {
    background-color: #FFFFFF;
    alternate-background-color: #FAFBFD;
    border: none;
    gridline-color: transparent;
    outline: 0;
    selection-background-color: #EAF2FF;
    selection-color: #101828;
    color: #344054;
    font-size: 13px;
}
QTableView#recordTable::item {
    border: none;
    padding: 0 10px;
}
QTableView#recordTable QHeaderView::section {
    background-color: #F8FAFC;
    color: #667085;
    border: none;
    border-bottom: 1px solid #E4E7EC;
    padding: 10px 10px;
    font-size: 12px;
    font-weight: 600;
}
QTableView#recordTable QHeaderView::section:hover {
    color: #2563EB;
}
QTableView#recordTable QTableCornerButton::section {
    background-color: #F8FAFC;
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
    background-color: #D0D5DD;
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
    background-color: #D0D5DD;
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
    color: #344054;
    font-size: 15px;
    font-weight: 600;
}
QLabel#emptyHint {
    color: #98A2B3;
    font-size: 12px;
}
QLabel#toast {
    background-color: #101828;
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
    background-color: #FFFFFF;
    border: 1px solid #E6EAF0;
    border-radius: 16px;
}
QLabel#formTitle {
    color: #101828;
    font-size: 18px;
    font-weight: 700;
}
QLabel#formSubtitle {
    color: #667085;
    font-size: 12px;
}
QLabel#modeChip {
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#modeChip[mode="edit"] {
    background-color: #EAF2FF;
    color: #1D4ED8;
}
QLabel#modeChip[mode="create"] {
    background-color: #E8F8EF;
    color: #087443;
}
QLabel#modeChip[mode="empty"] {
    background-color: #F2F4F7;
    color: #667085;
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
    color: #344054;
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
    background-color: #FFFFFF;
    border: 1px solid #D0D5DD;
    border-radius: 8px;
    padding: 0 10px;
    color: #101828;
    font-size: 13px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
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
    background-color: #FFFFFF;
    border: 1px solid #E4E7EC;
    border-radius: 8px;
    padding: 4px;
    outline: 0;
    color: #101828;
    selection-background-color: #EAF2FF;
    selection-color: #101828;
}
QWidget#recordFormWidget QPlainTextEdit {
    background-color: #FFFFFF;
    border: 1px solid #D0D5DD;
    border-radius: 8px;
    padding: 8px 10px;
    color: #101828;
    font-size: 13px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}
QWidget#recordFormWidget QLineEdit:focus,
QWidget#recordFormWidget QPlainTextEdit:focus,
QWidget#recordFormWidget QSpinBox:focus,
QWidget#recordFormWidget QDoubleSpinBox:focus,
QWidget#recordFormWidget QDateEdit:focus,
QWidget#recordFormWidget QDateTimeEdit:focus,
QWidget#recordFormWidget QComboBox:focus {
    border: 1px solid #2563EB;
}
QWidget#recordFormWidget QLineEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QPlainTextEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QSpinBox[fieldReadOnly="true"],
QWidget#recordFormWidget QDoubleSpinBox[fieldReadOnly="true"],
QWidget#recordFormWidget QDateEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QDateTimeEdit[fieldReadOnly="true"],
QWidget#recordFormWidget QComboBox[fieldReadOnly="true"] {
    background-color: #F5F7FA;
    color: #667085;
    border-color: #EAECF0;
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
    color: #344054;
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
    color: #DBEAFE;
    font-size: 13px;
    background: transparent;
}
QLabel#loginFeature {
    color: #EAF2FF;
    font-size: 13px;
    background: transparent;
}
QLabel#loginLogo {
    background-color: rgba(255, 255, 255, 0.18);
    color: #FFFFFF;
    border-radius: 14px;
    font-size: 24px;
    font-weight: 800;
}
QLabel#loginTitle {
    color: #101828;
    font-size: 22px;
    font-weight: 800;
}
QLabel#loginSubtitle {
    color: #667085;
    font-size: 12px;
}
QLabel#loginLabel {
    color: #344054;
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
    color: #98A2B3;
    font-size: 11px;
}
QLineEdit#loginEdit, QComboBox#loginCombo {
    background-color: #F5F7FA;
    border: 1px solid #E4E7EC;
    border-radius: 10px;
    padding: 0 12px;
    color: #101828;
    font-size: 13px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}
QLineEdit#loginEdit:focus, QComboBox#loginCombo:focus {
    background-color: #FFFFFF;
    border: 1px solid #2563EB;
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
    background-color: #FFFFFF;
    border: 1px solid #E4E7EC;
    border-radius: 8px;
    padding: 4px;
    outline: 0;
    color: #101828;
    font-size: 13px;
    selection-background-color: #EAF2FF;
    selection-color: #101828;
}
QPushButton#loginButton {
    background-color: #2563EB;
    color: #FFFFFF;
    border: none;
    border-radius: 10px;
    font-size: 14px;
    font-weight: 700;
    min-height: 42px;
}
QPushButton#loginButton:hover {
    background-color: #1D4ED8;
}
QPushButton#loginButton:pressed {
    background-color: #1E40AF;
}
QPushButton#loginGhost {
    background-color: #FFFFFF;
    color: #344054;
    border: 1px solid #D0D5DD;
    border-radius: 9px;
    padding: 0 12px;
    font-size: 12px;
    font-weight: 600;
    min-height: 36px;
}
QPushButton#loginGhost:hover {
    background-color: #F9FAFB;
    border-color: #98A2B3;
}
QPushButton#loginClose {
    background-color: transparent;
    border: none;
    color: #98A2B3;
    font-size: 18px;
    font-weight: 600;
    border-radius: 14px;
}
QPushButton#loginClose:hover {
    background-color: #F2F4F7;
    color: #344054;
}

/* ============================================================ 权限配置 / 站点管理弹窗（QUDialog 内容区） */
QWidget#permContent {
    background: transparent;
}
QLineEdit#permSearch {
    background-color: #F5F7FA;
    border: 1px solid #E4E7EC;
    border-radius: 8px;
    padding: 0 10px;
    color: #101828;
    font-size: 12px;
    min-height: 32px;
}
QLineEdit#permSearch:focus {
    background-color: #FFFFFF;
    border: 1px solid #2563EB;
}
QScrollArea#permScroll {
    background: transparent;
    border: 1px solid #EEF1F5;
    border-radius: 10px;
}
QScrollArea#permScroll > QWidget > QWidget {
    background: transparent;
}
QFrame#permGroup {
    background-color: #FAFBFD;
    border: 1px solid #EEF1F5;
    border-radius: 10px;
}
QLabel#permGroupTitle {
    color: #101828;
    font-size: 12px;
    font-weight: 700;
    background: transparent;
}
QCheckBox#permItem {
    color: #344054;
    font-size: 12px;
    spacing: 8px;
    background: transparent;
}
QPushButton#permLink {
    background: transparent;
    border: none;
    color: #2563EB;
    font-size: 12px;
    font-weight: 600;
    padding: 0 2px;
}
QPushButton#permLink:hover {
    color: #1D4ED8;
    text-decoration: underline;
}
QListWidget#siteList {
    background-color: #FAFBFD;
    border: 1px solid #EEF1F5;
    border-radius: 10px;
    padding: 6px;
    color: #344054;
    font-size: 12px;
    outline: 0;
}
QListWidget#siteList::item {
    padding: 8px 8px;
    border-radius: 8px;
}
QListWidget#siteList::item:selected {
    background-color: #EAF2FF;
    color: #1D4ED8;
}
QLineEdit#siteEdit {
    background-color: #FFFFFF;
    border: 1px solid #D0D5DD;
    border-radius: 8px;
    padding: 0 10px;
    color: #101828;
    font-size: 12px;
    min-height: 34px;
}
QLineEdit#siteEdit:focus {
    border: 1px solid #2563EB;
}
QLabel#siteHint {
    color: #98A2B3;
    font-size: 11px;
    background: transparent;
}
)QSS");
}
