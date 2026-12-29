/**
* @file
* @brief RecordTheme 样式表实现
* @author wuxw
*/

#include "view/record_theme.h"

QString recordManagerStyleSheet()
{
    return QStringLiteral(R"QSS(
QWidget#mainWindow,
QWidget#centralWidget {
    background-color: #F3F5F9;
}

QFrame#topBar,
QFrame#tableCard {
    background-color: #FFFFFF;
    border: 1px solid #E6EAF0;
    border-radius: 16px;
}

QDialog#recordEditDialog {
    background: transparent;
}

QFrame#dialogCard {
    background-color: #FFFFFF;
    border: 1px solid #E6EAF0;
    border-radius: 16px;
}

QLabel#appIcon {
    background-color: #2563EB;
    color: #FFFFFF;
    border-radius: 12px;
    font-size: 19px;
    font-weight: 700;
}

QLabel#appTitle {
    color: #101828;
    font-size: 22px;
    font-weight: 700;
}

QLabel#appSubtitle {
    color: #667085;
    font-size: 12px;
}

QLineEdit#searchEdit {
    background-color: #F5F7FA;
    border: 1px solid #E4E7EC;
    border-radius: 10px;
    padding: 0 12px 0 6px;
    color: #101828;
    font-size: 13px;
    selection-background-color: #BFDBFE;
    selection-color: #101828;
}

QLineEdit#searchEdit:focus {
    background-color: #FFFFFF;
    border: 1px solid #2563EB;
}

QPushButton#newButton,
QPushButton#saveButton {
    background-color: #2563EB;
    color: #FFFFFF;
    border: none;
    border-radius: 10px;
    padding: 0 16px;
    font-size: 13px;
    font-weight: 600;
}

QPushButton#newButton:hover,
QPushButton#saveButton:hover {
    background-color: #1D4ED8;
}

QPushButton#newButton:pressed,
QPushButton#saveButton:pressed {
    background-color: #1E40AF;
}

QPushButton#newButton:disabled,
QPushButton#saveButton:disabled {
    background-color: #A9C1F8;
    color: #F8FAFC;
}

QPushButton#cancelButton {
    background-color: #FFFFFF;
    color: #344054;
    border: 1px solid #D0D5DD;
    border-radius: 10px;
    padding: 0 16px;
    font-size: 13px;
    font-weight: 600;
}

QPushButton#cancelButton:hover {
    background-color: #F9FAFB;
}

QPushButton#cancelButton:pressed {
    background-color: #F2F4F7;
}

QPushButton#cancelButton:disabled {
    background-color: #FFFFFF;
    color: #98A2B3;
    border-color: #EAECF0;
}

QPushButton#deleteButton {
    background-color: #FFFFFF;
    color: #D92D20;
    border: 1px solid #FDA29B;
    border-radius: 10px;
    padding: 0 14px;
    font-size: 13px;
    font-weight: 600;
}

QPushButton#deleteButton:hover {
    background-color: #FEF3F2;
    border-color: #F04438;
}

QPushButton#deleteButton:pressed {
    background-color: #FEE4E2;
}

QPushButton#deleteButton:disabled {
    background-color: #FFFFFF;
    color: #F2A5A0;
    border-color: #FEE4E2;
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

QLabel#dialogError {
    color: #D92D20;
    font-size: 12px;
    background-color: #FEF3F2;
    border: 1px solid #FDA29B;
    border-radius: 8px;
    padding: 7px 10px;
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
QScrollArea#formScroll QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px;
}

QTableView#recordTable QScrollBar::handle:vertical,
QScrollArea#formScroll QScrollBar::handle:vertical {
    background-color: #D0D5DD;
    border-radius: 4px;
    min-height: 28px;
}

QTableView#recordTable QScrollBar::handle:vertical:hover,
QScrollArea#formScroll QScrollBar::handle:vertical:hover {
    background-color: #98A2B3;
}

QTableView#recordTable QScrollBar::add-line:vertical,
QTableView#recordTable QScrollBar::sub-line:vertical,
QScrollArea#formScroll QScrollBar::add-line:vertical,
QScrollArea#formScroll QScrollBar::sub-line:vertical {
    height: 0;
    background: transparent;
}

QTableView#recordTable QScrollBar::add-page:vertical,
QTableView#recordTable QScrollBar::sub-page:vertical,
QScrollArea#formScroll QScrollBar::add-page:vertical,
QScrollArea#formScroll QScrollBar::sub-page:vertical {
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

QStackedWidget#tableStack {
    background: transparent;
    border: none;
}

QScrollArea#formScroll,
QScrollArea#formScroll > QWidget > QWidget {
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

QWidget#recordFormWidget QCheckBox[fieldReadOnly="true"] {
    color: #98A2B3;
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
)QSS");
}
