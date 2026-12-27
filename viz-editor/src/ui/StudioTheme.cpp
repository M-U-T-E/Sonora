#include "StudioTheme.h"

#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

namespace StudioTheme {

QString globalStyleSheet() {
    return QStringLiteral(R"QSS(
* {
    font-family: "Segoe UI", "Inter", "Cantarell", sans-serif;
    font-size: 12px;
    color: #e6eaf2;
    outline: 0;
}

QMainWindow, QDialog {
    background-color: #0b0d12;
}

QWidget {
    background-color: transparent;
}

QToolTip {
    background-color: #1c212e;
    color: #e6eaf2;
    border: 1px solid #323b50;
    padding: 4px 8px;
    border-radius: 4px;
}

/* ---- Menu Bar & Menus ---- */
QMenuBar {
    background-color: #11141c;
    border-bottom: 1px solid #202635;
    padding: 2px 6px;
    spacing: 2px;
}
QMenuBar::item {
    background: transparent;
    padding: 4px 9px;
    border-radius: 4px;
    color: #cbd5e1;
}
QMenuBar::item:selected, QMenuBar::item:pressed {
    background-color: #232938;
    color: #ffffff;
}
QMenu {
    background-color: #171b26;
    border: 1px solid #2b3245;
    border-radius: 6px;
    padding: 4px;
}
QMenu::item {
    padding: 6px 26px 6px 12px;
    border-radius: 4px;
    color: #dce2ee;
}
QMenu::item:selected {
    background-color: #263147;
    color: #00e5ff;
}
QMenu::item:disabled {
    color: #556075;
}
QMenu::separator {
    height: 1px;
    background: #252b3b;
    margin: 4px 8px;
}

/* ---- Top Studio Toolbar ---- */
QFrame#StudioHeaderBar {
    background-color: #11141c;
    border-bottom: 1px solid #252b3b;
}
QFrame#TransportBar {
    background-color: #10131b;
    border-top: 1px solid #252b3b;
}
QFrame#PanelSurface {
    background-color: #151923;
}
QFrame#CardBox {
    background-color: #191e2a;
    border: 1px solid #252b3b;
    border-radius: 6px;
}
QFrame#SubHeader {
    background-color: #131720;
    border-bottom: 1px solid #222838;
}
QFrame#FloatingToolbar {
    background-color: rgba(15, 18, 25, 215);
    border: 1px solid #2e364a;
    border-radius: 7px;
}
QFrame#TelemetryPill {
    background-color: #0f1219;
    border: 1px solid #252b3b;
    border-radius: 5px;
}
QFrame#RecoveryBanner {
    background-color: #2a1c0d;
    border-bottom: 1px solid #b45309;
}

/* ---- Buttons ---- */
QPushButton, QToolButton {
    background-color: #1d2230;
    color: #dce2ee;
    border: 1px solid #2a3144;
    border-radius: 5px;
    padding: 4px 10px;
    min-height: 20px;
}
QPushButton:hover, QToolButton:hover {
    background-color: #262d3f;
    border-color: #3a4560;
    color: #ffffff;
}
QPushButton:pressed, QToolButton:pressed {
    background-color: #161a24;
}
QPushButton:disabled, QToolButton:disabled {
    color: #4f596e;
    background-color: #141821;
    border-color: #1f2533;
}
QPushButton:checked, QToolButton:checked {
    background-color: rgba(0, 229, 255, 34);
    border-color: #00b8d4;
    color: #00e5ff;
}
QPushButton#PrimaryButton {
    background-color: #00b8d4;
    border: 1px solid #00e5ff;
    color: #061018;
    font-weight: 600;
}
QPushButton#PrimaryButton:hover {
    background-color: #22d3ee;
}
QPushButton#AccentVioletButton {
    background-color: #6d28d9;
    border: 1px solid #8b5cf6;
    color: #ffffff;
    font-weight: 600;
}
QPushButton#AccentVioletButton:hover {
    background-color: #7c3aed;
}
QPushButton#DangerButton {
    background-color: #2c141c;
    border: 1px solid #7f1d38;
    color: #fda4af;
}
QPushButton#DangerButton:hover {
    background-color: #4c1728;
    border-color: #f43f5e;
}
QPushButton#FlatIconButton, QToolButton#FlatIconButton {
    background: transparent;
    border: 1px solid transparent;
    padding: 3px 5px;
    border-radius: 4px;
}
QPushButton#FlatIconButton:hover, QToolButton#FlatIconButton:hover {
    background-color: #252c3d;
    border-color: #323b50;
}
QPushButton#FlatIconButton:checked, QToolButton#FlatIconButton:checked {
    background-color: rgba(0, 229, 255, 30);
    border-color: #00b8d4;
    color: #00e5ff;
}
QPushButton#SegmentedLeft {
    border-top-right-radius: 0px;
    border-bottom-right-radius: 0px;
    padding: 3px 9px;
}
QPushButton#SegmentedMid {
    border-radius: 0px;
    border-left: none;
    padding: 3px 9px;
}
QPushButton#SegmentedRight {
    border-top-left-radius: 0px;
    border-bottom-left-radius: 0px;
    border-left: none;
    padding: 3px 9px;
}

/* ---- Inputs & Combos ---- */
QLineEdit, QTextEdit, QPlainTextEdit, QSpinBox, QDoubleSpinBox {
    background-color: #0f1219;
    border: 1px solid #262d3f;
    border-radius: 4px;
    padding: 3px 7px;
    color: #e6eaf2;
    selection-background-color: #2b4a6f;
    selection-color: #ffffff;
}
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
    border-color: #00b8d4;
}
QComboBox {
    background-color: #0f1219;
    border: 1px solid #262d3f;
    border-radius: 4px;
    padding: 3px 8px;
    min-height: 20px;
}
QComboBox:hover {
    border-color: #38435d;
}
QComboBox QAbstractItemView {
    background-color: #171b26;
    border: 1px solid #323b50;
    selection-background-color: #263147;
    selection-color: #00e5ff;
    padding: 2px;
}

/* ---- CheckBox ---- */
QCheckBox {
    spacing: 6px;
    color: #cbd5e1;
}
QCheckBox::indicator {
    width: 14px;
    height: 14px;
    border-radius: 3px;
    border: 1px solid #38435d;
    background-color: #0f1219;
}
QCheckBox::indicator:checked {
    background-color: #00b8d4;
    border: 2px solid #0f1219;
    outline: 1px solid #00e5ff;
}

/* ---- Sliders ---- */
QSlider::groove:horizontal {
    height: 4px;
    background: #232a3a;
    border-radius: 2px;
}
QSlider::sub-page:horizontal {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #7c5cff, stop:1 #00e5ff);
    border-radius: 2px;
}
QSlider::handle:horizontal {
    background: #e6eaf2;
    border: 1px solid #00b8d4;
    width: 10px;
    height: 10px;
    margin: -4px 0;
    border-radius: 6px;
}
QSlider::handle:horizontal:hover {
    background: #00e5ff;
}

/* ---- Lists / Trees ---- */
QListWidget, QListView, QTreeWidget, QTreeView {
    background-color: #11141c;
    border: 1px solid #202635;
    border-radius: 4px;
    alternate-background-color: #141822;
    show-decoration-selected: 1;
}
QListWidget::item, QListView::item, QTreeWidget::item, QTreeView::item {
    padding: 3px 6px;
    border-radius: 4px;
    color: #cbd5e1;
}
QListWidget::item:hover, QListView::item:hover, QTreeWidget::item:hover, QTreeView::item:hover {
    background-color: #1d2332;
}
QListWidget::item:selected, QListView::item:selected, QTreeWidget::item:selected, QTreeView::item:selected {
    background-color: #20314a;
    color: #ffffff;
    border: 1px solid rgba(0, 229, 255, 80);
}

/* ---- Inner TabWidget ---- */
QTabWidget::pane {
    border: none;
    background-color: #151923;
}
QTabBar::tab {
    background-color: #11141c;
    color: #8b95aa;
    padding: 5px 12px;
    border: none;
    border-bottom: 2px solid transparent;
}
QTabBar::tab:hover {
    color: #dce2ee;
    background-color: #181c27;
}
QTabBar::tab:selected {
    color: #00e5ff;
    background-color: #151923;
    border-bottom: 2px solid #00e5ff;
    font-weight: 600;
}

/* ---- ScrollAreas & Ultra-thin Pro Scrollbars ---- */
QScrollArea {
    border: none;
    background: transparent;
}
QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #2b3347;
    min-height: 24px;
    border-radius: 4px;
}
QScrollBar::handle:vertical:hover {
    background: #3d4966;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    height: 0px;
    background: transparent;
}
QScrollBar:horizontal {
    background: transparent;
    height: 8px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: #2b3347;
    min-width: 24px;
    border-radius: 4px;
}
QScrollBar::handle:horizontal:hover {
    background: #3d4966;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    width: 0px;
    background: transparent;
}

/* ---- Splitter ---- */
QSplitter::handle {
    background-color: #0b0d12;
}
QSplitter::handle:hover {
    background-color: #00b8d4;
}

/* ---- Labels ---- */
QLabel#SectionTitle {
    color: #9aa5ba;
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 0.8px;
}
QLabel#MutedLabel {
    color: #6b768d;
    font-size: 11px;
}
QLabel#BadgeCyan {
    background-color: rgba(0, 229, 255, 28);
    border: 1px solid rgba(0, 229, 255, 95);
    color: #00e5ff;
    border-radius: 3px;
    padding: 1px 6px;
    font-size: 10px;
    font-weight: 600;
}
QLabel#BadgeViolet {
    background-color: rgba(139, 92, 246, 36);
    border: 1px solid rgba(139, 92, 246, 110);
    color: #c4b5fd;
    border-radius: 3px;
    padding: 1px 6px;
    font-size: 10px;
    font-weight: 600;
}
QLabel#BadgeAmber {
    background-color: rgba(245, 158, 11, 32);
    border: 1px solid rgba(245, 158, 11, 110);
    color: #fbbf24;
    border-radius: 3px;
    padding: 1px 6px;
    font-size: 10px;
    font-weight: 600;
}
QStatusBar {
    background-color: #0e1118;
    border-top: 1px solid #1e2433;
    color: #8b95aa;
}
)QSS");
}

QString adsDockStyleSheet() {
    return QStringLiteral(R"QSS(
ads--CDockManager {
    background-color: #0b0d12;
}
ads--CDockSplitter::handle {
    background-color: #0b0d12;
}
ads--CDockSplitter::handle:hover {
    background-color: #00b8d4;
}
ads--CDockContainerWidget {
    background-color: #0b0d12;
}
ads--CDockAreaWidget {
    background-color: #151923;
    border: 1px solid #222838;
    border-radius: 3px;
}
ads--CDockAreaTitleBar {
    background-color: #10131b;
    border-bottom: 1px solid #222838;
    min-height: 26px;
    padding: 0px 2px;
}
ads--CDockWidgetTab {
    background-color: transparent;
    border: none;
    border-right: 1px solid #1d2332;
    padding: 4px 10px;
    margin: 0px;
    min-height: 24px;
}
ads--CDockWidgetTab:hover {
    background-color: #1a202e;
}
ads--CDockWidgetTab[activeTab="true"] {
    background-color: #151923;
    border-top: 2px solid #00e5ff;
}
ads--CDockWidgetTab QLabel {
    color: #828da3;
    font-size: 11px;
    font-weight: 600;
}
ads--CDockWidgetTab[activeTab="true"] QLabel {
    color: #e6eaf2;
}
ads--CDockWidget {
    background-color: #151923;
    border: none;
}
ads--CTitleBarButton {
    padding: 2px;
    margin: 1px;
    background: transparent;
    border: none;
    border-radius: 3px;
}
ads--CTitleBarButton:hover {
    background-color: #252c3d;
}
ads--CAutoHideSideBar {
    background-color: #0e1118;
    border: 1px solid #1f2534;
}
ads--CAutoHideTab {
    background-color: #151923;
    color: #9aa5ba;
    padding: 4px 8px;
    border: 1px solid #252b3b;
}
ads--CAutoHideTab:hover {
    color: #00e5ff;
    border-color: #00b8d4;
}
ads--CFloatingDockContainer {
    background-color: #0b0d12;
}
ads--CDockOverlayCross {
    qproperty-iconFrameColor: #00b8d4;
    qproperty-iconBackgroundColor: #141925;
    qproperty-iconOverlayColor: rgba(0, 229, 255, 72);
    qproperty-iconArrowColor: #00e5ff;
    qproperty-iconShadowColor: #000000;
}
)QSS");
}

void apply(QApplication &app) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(kBgWindow));
    pal.setColor(QPalette::WindowText, QColor(kTextPrimary));
    pal.setColor(QPalette::Base, QColor(kBgInput));
    pal.setColor(QPalette::AlternateBase, QColor(kBgPanel));
    pal.setColor(QPalette::ToolTipBase, QColor(kBgElevated));
    pal.setColor(QPalette::ToolTipText, QColor(kTextPrimary));
    pal.setColor(QPalette::Text, QColor(kTextPrimary));
    pal.setColor(QPalette::Button, QColor(kBgElevated));
    pal.setColor(QPalette::ButtonText, QColor(kTextPrimary));
    pal.setColor(QPalette::BrightText, Qt::white);
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#203a58")));
    pal.setColor(QPalette::HighlightedText, QColor(kAccentCyan));
    pal.setColor(QPalette::Link, QColor(kAccentCyan));
    pal.setColor(QPalette::PlaceholderText, QColor(kTextMuted));
    app.setPalette(pal);
    app.setStyleSheet(globalStyleSheet());
}

} // namespace StudioTheme
