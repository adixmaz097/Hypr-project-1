#include "mainwindow.h"

#include <QApplication>
#include <QPlainTextEdit>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTimer>

namespace {
const auto theme = R"qss(
QWidget { color: #d8e4f4; }
QMainWindow, QWidget#blankEditor, QStackedWidget { background: #101621; }
QMenuBar, QMenu { background: #141d2b; }
QMenu { border: 1px solid #2a3950; padding: 4px; }
QMenuBar::item { padding: 5px 10px; }
QMenu::item { padding: 5px 24px 5px 9px; }
QMenuBar::item:selected, QMenu::item:selected { background: #26354b; }
QMenu::item:disabled { color: #76839a; }
QMenu::separator { height: 1px; background: #2a3950; margin: 4px; }
QWidget#header { background: #172131; border-bottom: 1px solid #2a3950; }
QLabel#brand { font-size: 22px; font-weight: 700; color: #f0f6ff; }
QLabel#eyebrow { color: #91a5be; font-size: 10px; font-weight: 700; }
QLabel#panelHeading { color: #aabdd5; font-size: 11px; font-weight: 700; }
QLabel#emptyTitle { font-size: 15px; font-weight: 700; }
QLabel#muted { color: #9aacc5; }
QLabel#projectLabel { background: #1a2739; padding: 7px 11px; font-weight: 700; }
QToolButton, QPushButton { background: #202d40; border: 1px solid #34465f; border-radius: 5px; padding: 5px 9px; }
QToolButton:hover, QPushButton:hover { background: #2b3c55; }
QToolButton:focus, QPushButton:focus { border-color: #5ce4b1; }
QToolButton:pressed, QPushButton:pressed { background: #303e54; }
QToolButton:disabled, QPushButton:disabled { color: #738298; background: #172131; border-color: #26344a; }
QToolButton#primary { background: #5ce4b1; color: #11251f; border: 1px solid #5ce4b1; font-weight: 700; padding: 5px 18px; }
QToolButton#primary:hover { background: #96f1cf; }
QToolButton#primary:focus { border-color: #edfff8; }
QToolButton#primary:disabled { color: #93adab; background: #24383c; border-color: #354c50; }
QWidget#sidebar, QTreeView, QWidget#sidebar QStackedWidget { background: #141d2b; }
QTreeView { border: 0; padding: 3px 0; show-decoration-selected: 1; }
QTreeView::item { min-height: 24px; }
QTreeView::item:hover { background: #1e2d42; }
QTreeView::item:selected { background: #29415b; color: #f2f6ff; }
QTabWidget::pane { border: 0; }
QTabBar { background: #141d2b; }
QTabBar::tab { background: #172131; border-right: 1px solid #2a3950; border-top: 2px solid transparent; padding: 8px 10px; min-width: 72px; color: #9db0c9; }
QTabBar::tab:selected { background: #101621; border-top-color: #5ce4b1; color: #edf5ff; }
QTabBar::tab:hover:!selected { background: #202d40; }
QTabBar::close-button:hover { background: #35465c; }
QPlainTextEdit { background: #101621; color: #d8e4f4; selection-background-color: #375672; selection-color: #ffffff; }
QPlainTextEdit#output { background: #0d131d; }
QWidget#console, QWidget#consoleHeader { background: #141d2b; }
QWidget#consoleHeader { border-bottom: 1px solid #26364b; }
QLineEdit, QComboBox { background: #101621; border: 1px solid #34465f; border-radius: 4px; padding: 4px; }
QLineEdit:focus { border-color: #5ce4b1; }
QLineEdit:disabled { border-color: #26344a; }
QSplitter::handle { background: #2a3950; }
QSplitter::handle:horizontal { width: 2px; }
QSplitter::handle:vertical { height: 2px; }
QSplitter::handle:hover { background: #5ce4b1; }
QStatusBar { background: #172737; border-top: 1px solid #2a3950; }
QStatusBar QLabel { color: #b6ccdf; padding: 1px 8px; }
QStatusBar::item { border: 0; }
QDialog { background: #141d2b; }
QToolTip { background: #26374b; color: #d8e4f4; border: 1px solid #40546b; }
)qss";
} // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Bond"));
    app.setApplicationVersion(QStringLiteral("0.2.0"));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setStyleSheet(QString::fromUtf8(theme));
    MainWindow window;
    window.show();
    if (app.arguments().contains(QStringLiteral("--smoke-test"))) {
        QTimer::singleShot(0, &app, [&] {
            const auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("editorTabs"));
            const auto *editor = window.findChild<QPlainTextEdit *>(QStringLiteral("editor"));
            const auto *output = window.findChild<QPlainTextEdit *>(QStringLiteral("output"));
            const bool ready = tabs && tabs->count() == 1 && editor && editor->isVisible() &&
                editor->toPlainText().contains(QStringLiteral("Hello from Bond!")) &&
                output && output->isReadOnly() && output->toPlainText().contains(QStringLiteral("F5"));
            app.exit(ready ? 0 : 1);
        });
    }
    return app.exec();
}
