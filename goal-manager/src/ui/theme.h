#pragma once

#include <QString>
#include <QPalette>

inline QPalette appPalette(bool dark)
{
    QPalette p;
    const QColor text(dark ? "#EAF1FA" : "#192C47");
    const QColor surface(dark ? "#1C293B" : "#FFFFFF");
    const QColor muted(dark ? "#B3C1D3" : "#52677E");
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText,
                      QPalette::ToolTipText, QPalette::HighlightedText})
        p.setColor(role,text);
    for (auto role : {QPalette::Base,QPalette::Window,QPalette::ToolTipBase})
        p.setColor(role,surface);
    p.setColor(QPalette::Button,dark ? QColor("#263D5D") : QColor("#EEF3FA"));
    p.setColor(QPalette::AlternateBase,dark ? QColor("#243246") : QColor("#F2F5FA"));
    p.setColor(QPalette::Highlight,dark ? QColor("#304F79") : QColor("#D9E7FF"));
    p.setColor(QPalette::PlaceholderText,muted);
    for (auto role : {QPalette::WindowText,QPalette::Text,QPalette::ButtonText})
        p.setColor(QPalette::Disabled,role,muted);
    return p;
}

// Светлая тема: карточки со скруглением, мягкие разделители, один акцентный цвет.
inline QString appStyleSheet(bool dark = false)
{
    QString sheet = QStringLiteral(R"(
QWidget#centralwidget {
    background: #F4F6FA;
}
QMenuBar {
    background: #FFFFFF;
    padding: 2px 8px;
}
QMenuBar::item:selected {
    background: #EEF2F8;
    border-radius: 6px;
}
QStatusBar {
    background: #FFFFFF;
    border-top: 1px solid #E4E8F0;
    color: #475569;
}
QFrame#cardAdd, QFrame#cardTimeline, QFrame#cardGoals, QFrame#cardSummary {
    background: #FFFFFF;
    border: 1px solid #E4E8F0;
    border-radius: 14px;
}
QFrame#panelCard {
    background: #FFFFFF;
    border: 1px solid #E4E8F0;
    border-radius: 16px;
}
QLabel#labelAddTitle, QLabel#labelTimelineTitle, QLabel#labelGoalsTitle,
QLabel#panelTitle {
    color: #0F172A;
    font-size: 15px;
    font-weight: 600;
}
QLabel#goalTitle {
    color: #0F172A;
    font-size: 24px;
    font-weight: 600;
}
QTabWidget::pane {
    border: 0;
}
QTabBar::tab {
    background: #E8EEF6;
    color: #334155;
    margin-right: 4px;
    padding: 8px 18px;
    border-radius: 8px;
}
QTabBar::tab:selected {
    background: #DBEAFE;
    color: #1D4ED8;
}
QListView#listViewGoals::item {
    padding: 9px 10px;
    border-radius: 7px;
}
QPushButton#btnDelete:disabled {
    color: #8793A5;
}
QLabel {
    color: #475569;
}
QLineEdit, QDateEdit, QSpinBox, QComboBox, QPlainTextEdit, QTextEdit {
    background: #F8FAFC;
    border: 1px solid #DBE2EC;
    border-radius: 10px;
    padding: 6px 10px;
    color: #0F172A;
    selection-background-color: #BFDBFE;
}
QLineEdit:focus, QDateEdit:focus, QSpinBox:focus, QPlainTextEdit:focus {
    border: 1px solid #2563EB;
    background: #FFFFFF;
}
QPushButton {
    background: #EEF2F8;
    border: 1px solid #DBE2EC;
    border-radius: 10px;
    padding: 6px 16px;
    color: #1E293B;
}
QPushButton:hover {
    background: #E4EAF3;
}
QPushButton:pressed {
    background: #D8E0EC;
}
QPushButton#btnAdd, QPushButton#btnNewGoal, QPushButton#panelClose {
    background: #2563EB;
    border: none;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#btnAdd:hover, QPushButton#btnNewGoal:hover, QPushButton#panelClose:hover {
    background: #1D4ED8;
}
QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 12px;
    padding: 8px 4px;
    color: #334155;
    font-size: 11px;
}
QToolButton:hover {
    background: #EEF2F8;
    border-color: #DBE2EC;
}
QToolButton:checked {
    background: #E0EAFF;
    border-color: #BFD3FF;
    color: #1D4ED8;
}
QListView, QTreeView, QTableView {
    background: #FFFFFF;
    border: none;
    selection-background-color: #E0EAFF;
    selection-color: #1D4ED8;
    outline: none;
}
QHeaderView::section {
    background: #F1F5F9;
    border: none;
    border-bottom: 1px solid #E2E8F0;
    padding: 6px;
    color: #475569;
}
QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #CBD5E1;
    border-radius: 4px;
    min-height: 24px;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}
QScrollBar:horizontal {
    background: transparent;
    height: 8px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: #CBD5E1;
    border-radius: 4px;
    min-width: 24px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}
QCheckBox, QRadioButton {
    color: #334155;
}
QToolTip {
    background: #0F172A;
    color: #F8FAFC;
    border: none;
    border-radius: 6px;
    padding: 4px 8px;
}
QFrame#cardGoals {background:#F2F5FA; border:none;}
QLabel#labelGoalsTitle {font-size:38px; color:#192C47; font-weight:700;}
QTreeView#listViewGoals {border:1px solid #D7E1EC; border-radius:10px; font-size:17px; color:#192C47;}
QTreeView#listViewGoals::item {height:42px; padding:2px 6px;}
QTreeView#listViewGoals::item:selected {background:#E8F0FE; color:#192C47;}
QTreeView#listViewGoals::item:has-children:open {background:#E8F0FE;}
QPushButton#btnNewGoal {background:#245BC0; color:white; padding:10px 24px;}
QPushButton#statusButton {background:transparent; border:none; padding:8px 10px;}
QPushButton#statusButton:checked {background:#E8F0FE; color:#245BC0; font-weight:600;}
QLineEdit#goalSearch {padding:9px 14px;}
QHeaderView::section {padding:10px; color:#52677E;}
)"); 
    if (dark) {
        sheet.replace("#FFFFFF","#1C293B",Qt::CaseInsensitive);
        sheet.replace("#F2F5FA","#141D2B");
        sheet.replace("#192C47","#EAF1FA");
        sheet.replace("#E8F0FE","#263D5D");
        sheet += QStringLiteral(R"(
QWidget {background-color:#141D2B; color:#EAF1FA;}
QFrame#cardGoals,QWidget#centralwidget {background:#141D2B;}
QLineEdit,QDateEdit,QComboBox,QSpinBox,QPlainTextEdit,QTextEdit,QTreeView,QListView,QTableView,QHeaderView::section,QMenu,QMenuBar,QToolBar,QPushButton,QTabBar::tab,QStatusBar {background:#1C293B; color:#EAF1FA;}
QLabel,QToolButton {color:#B3C1D3;}
QPushButton#btnNewGoal,QTabBar::tab:selected {background:#91B8FF; color:#141D2B;}
QLineEdit:focus,QDateEdit:focus {background:#263D5D; color:#EAF1FA;}
)");
    }
    sheet += QStringLiteral(R"(
QToolBar#navigationSidebar {min-width:145px; background:%1; border:0; border-right:1px solid %4; padding:8px 0;}
QToolBar#navigationSidebar QToolButton {background:transparent; color:%2; border:none; border-bottom:1px solid %4; border-radius:0; margin:0; padding:14px 16px; font-size:15px;}
QToolBar#navigationSidebar QToolButton:hover,QToolBar#navigationSidebar QToolButton:focus {background:qradialgradient(cx:0.5,cy:0.5,radius:0.8,fx:0.5,fy:0.5,stop:0 %5,stop:1 %1);}
QTabBar::tab {margin:0; padding:8px 20px; border:1px solid %4; border-radius:0; background:%3; color:%2;}
QTabBar::tab:first {border-top-left-radius:16px; border-bottom-left-radius:16px; border-right:0;}
QTabBar::tab:last {border-top-right-radius:16px; border-bottom-right-radius:16px;}
QTabBar::tab:selected {background:#245BC0; color:white;}
QLabel#labelTimelineTitle {font-size:34px; font-weight:700; color:%2;}
QDialog,QMessageBox,QInputDialog,QMenu,QMenuBar,QToolBar {background:%1; color:%2;}
QDialog {border:2px solid %4; min-width:480px; padding:16px;}
QMessageBox {min-width:440px; padding:20px;}
QDialog QLabel {font-size:16px;}
QDialog QPushButton {min-height:28px; min-width:76px; padding:8px 16px;}
QDialog QLineEdit,QDialog QDateEdit {min-height:30px;}
QDialog QLabel,QMessageBox QLabel {background:transparent; color:%2;}
QMenuBar::item,QToolBar QToolButton {background:%3; color:%2; border:1px solid %4; border-radius:6px; margin:2px; padding:5px 10px; font-size:14px;}
QMenuBar::item:selected,QToolBar QToolButton:hover,QMenu::item:selected {background:%5; color:%2;}
QToolBar QToolButton:disabled {background:%1; color:%6;}
QTreeView,QListView,QTableView,QCalendarWidget QAbstractItemView {background:%1; alternate-background-color:%3; color:%2; selection-background-color:%5; selection-color:%2;}
QDateEdit,QSpinBox {padding-right:30px; min-height:24px;}
QDateEdit::drop-down,QSpinBox::up-button,QSpinBox::down-button {width:23px; border:0; border-left:1px solid %4; background:#E8F0FE;}
QDateEdit::drop-down {subcontrol-origin:border; subcontrol-position:top right; border-top-right-radius:8px; border-bottom-right-radius:8px;}
QSpinBox::up-button {subcontrol-origin:border; subcontrol-position:top right; border-top-right-radius:8px;}
QSpinBox::down-button {subcontrol-origin:border; subcontrol-position:bottom right; border-bottom-right-radius:8px;}
QDateEdit::down-arrow,QSpinBox::down-arrow {image:url(:/controls/down.png); width:14px; height:14px;}
QSpinBox::up-arrow {image:url(:/controls/up.png); width:14px; height:14px;}
QCalendarWidget QWidget#qt_calendar_navigationbar,QCalendarWidget QToolButton {background:%3; color:%2;}
QCalendarWidget QToolButton {padding:4px; font-size:14px;}
QCalendarWidget QAbstractItemView {font-size:14px; outline:0;}
QLabel#dialogTitle {font-size:25px; font-weight:600; color:%2;}
QPushButton#primaryAction {background:#245BC0; color:white;}
QPushButton#primaryAction:disabled {background:%3; color:%6;}
)").arg(dark ? "#1C293B" : "#FFFFFF",dark ? "#EAF1FA" : "#192C47",
        dark ? "#243246" : "#EEF3FA",dark ? "#465972" : "#C6D3E5",
        dark ? "#304F79" : "#D9E7FF",dark ? "#B3C1D3" : "#52677E");
    return sheet;
}
