#include "mainwindow.h"

#include <QApplication>
#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QFontDatabase>
#include <QLineEdit>
#include <QMenuBar>
#include <QPalette>
#include <QPlainTextEdit>
#include <QStyleFactory>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <memory>

namespace {
const auto theme = R"qss(
QWidget { color: #dedbd4; }
QMainWindow, QWidget#mainSurface, QWidget#blankEditor { background: #111111; }
QWidget#header { background: #181817; border-bottom: 1px solid #292827; }
QLabel#brand { font-size: 15px; font-weight: 700; color: #f1eeea; }
QLabel#brandTag { color: #86837f; font-size: 9px; font-weight: 700; padding: 2px 4px; background: #252423; border-radius: 3px; }
QLabel#panelHeading { color: #e5e1d9; font-size: 13px; font-weight: 600; }
QLabel#sectionCaption { color: #aaa5a0; font-size: 10px; font-weight: 700; }
QLabel#emptyTitle { font-size: 16px; font-weight: 600; }
QLabel#muted { color: #a7a39c; font-size: 12px; }
QLabel#projectLabel { background: #1b1b19; color: #d3cec5; padding: 7px 11px; font-weight: 600; }
QLabel#sidebarFileLabel { color: #e0dbd5; font-size: 12px; }
QWidget#sidebarFile { background: #21201f; border: 1px solid #2b2928; border-radius: 5px; }
QWidget#activityRail { background: #161615; border-right: 1px solid #282726; }
QWidget#sidebar, QWidget#activityView, QTreeView { background: #151514; }
QListWidget { background: #161615; alternate-background-color: #1c1b1a; border: 1px solid #2d2b29; outline: none; }
QListWidget::item { padding: 4px; }
QListWidget::item:selected { background: #39303c; color: #f1ecf2; }
QWidget#explorerHeader { border-bottom: 1px solid #252422; }
QTreeView { border: 0; padding: 5px 3px; show-decoration-selected: 1; }
QTreeView::item { min-height: 23px; padding: 0 3px; color: #b8b4ad; }
QTreeView::item:hover { background: #211f20; }
QTreeView::item:selected { background: #302a32; color: #f0eaf3; border-radius: 3px; }
QToolButton, QPushButton { background: #222120; border: 1px solid #33312f; border-radius: 5px; padding: 5px 8px; }
QToolButton:hover, QPushButton:hover { background: #2c2928; }
QToolButton:pressed, QPushButton:pressed { background: #373232; }
QToolButton:focus, QPushButton:focus { border-color: #a98db2; }
QToolButton:disabled, QPushButton:disabled { color: #7b7772; background: #1b1a19; border-color: #292725; }
QToolButton#iconButton, QToolButton#runButton, QToolButton#railButton, QToolButton#statusButton {
    min-width: 23px; min-height: 23px; padding: 1px; background: transparent; border: 1px solid transparent;
}
QToolButton#iconButton:hover, QToolButton#runButton:hover, QToolButton#railButton:hover, QToolButton#statusButton:hover,
QToolButton#iconButton:checked, QToolButton#statusButton:checked { background: #2c292b; }
QToolButton#runButton { background: #212b23; border-color: #334237; }
QToolButton#runButton:hover { background: #2d3c31; }
QToolButton#runButton:disabled { background: transparent; border-color: transparent; }
QToolButton#railButton { min-height: 30px; }
QToolButton#railButton:checked { background: #2b282d; border-color: #39333c; border-left: 2px solid #bea2c7; }
QToolButton#statusButton { min-height: 20px; }
QToolButton#iconButton:focus, QToolButton#runButton:focus, QToolButton#railButton:focus, QToolButton#statusButton:focus { border-color: #a98db2; }
QMenuBar#workspaceMenus { background: transparent; color: #bdb8b1; spacing: 2px; }
QMenuBar#workspaceMenus::item { background: transparent; padding: 5px 8px; border-radius: 3px; }
QMenuBar#workspaceMenus::item:selected { background: #302b30; color: #f3eef3; }
QMenuBar#workspaceMenus::item:pressed { background: #3a313b; color: #f3eef3; }
QToolButton#sidebarAction { text-align: left; font-size: 12px; padding: 5px; background: #1e1d1c; border-color: #2d2b29; color: #c5c1b9; }
QToolButton#sidebarAction:hover { background: #2b2828; }
QToolButton#sidebarAction:focus { border-color: #a98db2; }
QToolButton#quietButton, QPushButton#quietButton { font-size: 11px; padding: 4px 7px; }
QMenu { background: #20201e; border: 1px solid #393633; padding: 4px; }
QMenu::item { padding: 6px 24px 6px 22px; }
QMenu::item:selected { background: #342d35; }
QMenu::item:disabled { color: #807a74; }
QMenu::separator { height: 1px; background: #393633; margin: 4px; }
QTabWidget::pane { border: 0; border-top: 1px solid #232221; top: -1px; }
QTabBar { background: #181817; }
QTabBar::tab { background: #171716; border: 1px solid #242322; border-radius: 5px; margin: 4px 0 4px 4px;
    padding: 5px 9px; min-width: 57px; color: #a9a49e; font-size: 12px; }
QTabBar::tab:selected { background: #272524; border-color: #333030; color: #efebe9; }
QTabBar::tab:hover:!selected { background: #211f20; }
QToolButton#tabClose { background: transparent; border: 0; padding: 0; min-width: 16px; min-height: 16px; border-radius: 3px; }
QToolButton#tabClose:hover { background: #4b404b; }
QPlainTextEdit { background: #111111; color: #d7d4cb; selection-background-color: #4a384e; selection-color: #fcf5ff; }
QPlainTextEdit#output { background: #121211; }
QWidget#console, QWidget#consoleHeader { background: #191918; }
QWidget#consoleHeader { border-bottom: 1px solid #2a2827; }
QLineEdit, QComboBox, QSpinBox { background: #1b1a19; border: 1px solid #3a3633; border-radius: 5px; padding: 5px; }
QLineEdit:focus { border-color: #ad8fb6; }
QLineEdit:disabled { border-color: #292725; }
QSplitter::handle { background: #272624; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 2px; }
QSplitter::handle:hover { background: #a98db2; }
QWidget#statusStrip { background: #181817; border-top: 1px solid #292827; }
QLabel#statusText, QLabel#statusMessage { color: #aba69f; font-size: 11px; }
QWidget#workspacePanel { background: qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #272522,stop:0.53 #201e1c,stop:1 #171615); }
QWidget#workspaceHeader { background: #24221f; border-bottom: 1px solid #35312e; }
QLabel#workspaceHeaderTitle { color: #e4e0d9; font-size: 12px; font-weight: 600; }
QScrollArea#workspaceScroll, QWidget#workspaceViewport, QWidget#workspaceDetails { background: transparent; border: 0; }
QLabel#workspaceTitle { color: #f0ebe2; font-weight: 600; font-size: 18px; }
QLabel#workspaceBody { color: #c4beb3; font-size: 12px; }
QLabel#workspaceSubtitle { color: #ded8cf; font-size: 13px; font-weight: 600; }
QLabel#workspaceFootnote { color: #a8a097; font-size: 11px; }
QLabel#workspaceConnection { color: #a6bfa5; font-size: 11px; }
QLabel#activityTitle { color: #d8d2c9; font-size: 12px; }
QLabel#activityDot { font-size: 10px; }
QFrame#sectionRule { border: 0; background: #393431; }
QWidget#commandBox { background: #1a1917; border: 1px solid #3e3834; border-radius: 11px; }
QLineEdit#commandInput { background: transparent; padding: 4px 2px; border: 1px solid transparent; font-size: 12px; }
QLineEdit#commandInput:focus { border-bottom-color: #8f7497; }
QToolButton#commandSend { background: #2b2826; border-color: #3c3632; padding: 1px; margin: 1px; }
QToolButton#commandSend:hover { background: #413642; }
QScrollBar:vertical { background: transparent; width: 7px; margin: 1px; }
QScrollBar:horizontal { background: transparent; height: 7px; margin: 1px; }
QScrollBar::handle { background: #3d3a38; border-radius: 2px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:hover { background: #5b5551; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QDialog { background: #201f1d; }
QToolTip { background: #2a2725; color: #e6ded4; border: 1px solid #4a433d; padding: 3px; }
)qss";

void applyTheme(QApplication &app) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    auto font = app.font();
    const int googleSans = QFontDatabase::addApplicationFont(QStringLiteral(":/bond/google-sans.ttf"));
    const auto families = QFontDatabase::applicationFontFamilies(googleSans);
    if (!families.isEmpty()) font.setFamily(families.first());
    font.setPixelSize(13);
    app.setFont(font);
    auto palette = app.palette();
    palette.setColor(QPalette::Window, QColor("#1a1918"));
    palette.setColor(QPalette::WindowText, QColor("#dedbd4"));
    palette.setColor(QPalette::Base, QColor("#111111"));
    palette.setColor(QPalette::AlternateBase, QColor("#191817"));
    palette.setColor(QPalette::Text, QColor("#dedbd4"));
    palette.setColor(QPalette::PlaceholderText, QColor("#a09a94"));
    palette.setColor(QPalette::Button, QColor("#242221"));
    palette.setColor(QPalette::ButtonText, QColor("#dedbd4"));
    palette.setColor(QPalette::Highlight, QColor("#503c54"));
    palette.setColor(QPalette::HighlightedText, QColor("#fcf5ff"));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#76716b"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#76716b"));
    app.setPalette(palette);
    app.setStyleSheet(QString::fromUtf8(theme));
}
} // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    const bool smoke = app.arguments().contains(QStringLiteral("--smoke-test"));
    std::unique_ptr<QTemporaryDir> testSettings;
    if (smoke) {
        testSettings = std::make_unique<QTemporaryDir>();
        if (!testSettings->isValid()) return 1;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, testSettings->path());
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, testSettings->path());
    }
    app.setOrganizationName(QStringLiteral("Bond"));
    app.setApplicationName(QStringLiteral("Bond"));
    app.setApplicationVersion(QStringLiteral("0.2.0"));
    applyTheme(app);
    MainWindow window;
    window.show();
    if (smoke) {
        QTimer::singleShot(0, &app, [&] {
            const auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("editorTabs"));
            const auto *editor = window.findChild<QPlainTextEdit *>(QStringLiteral("editor"));
            const auto *output = window.findChild<QPlainTextEdit *>(QStringLiteral("output"));
            const auto *panel = window.findChild<QWidget *>(QStringLiteral("workspacePanel"));
            auto *command = window.findChild<QLineEdit *>(QStringLiteral("commandInput"));
            const auto *menus = window.findChild<QMenuBar *>(QStringLiteral("workspaceMenus"));
            QStringList titles;
            if (menus) for (const auto *menu : menus->actions()) titles.append(QString(menu->text()).remove(u'&'));
            auto *rail = window.findChild<QWidget *>(QStringLiteral("activityRail"));
            QToolButton *settings = nullptr;
            bool tooltipsPresent = rail != nullptr;
            if (rail) for (auto *button : rail->findChildren<QToolButton *>()) {
                tooltipsPresent &= !button->toolTip().isEmpty();
                if (button->property("settingsButton").toBool()) settings = button;
            }
            const bool chromeReady = titles == QStringList{QStringLiteral("File"), QStringLiteral("Edit"),
                QStringLiteral("Selection"), QStringLiteral("View"), QStringLiteral("Go"), QStringLiteral("Run")} &&
                tooltipsPresent && settings && !window.windowIcon().pixmap(24, 24).isNull();
            auto *activityStack = window.findChild<QStackedWidget *>(QStringLiteral("activityStack"));
            QList<QToolButton *> activities(5, nullptr);
            if (rail) for (auto *button : rail->findChildren<QToolButton *>()) {
                bool valid = false;
                const int index = button->property("activityIndex").toInt(&valid);
                if (valid && index >= 0 && index < activities.size()) activities[index] = button;
            }
            bool activitiesReady = activityStack && activityStack->count() == 5 &&
                app.font().family().contains(QStringLiteral("Google Sans"));
            if (activitiesReady) {
                for (int i = 1; i < activities.size(); ++i) {
                    if (!activities.at(i)) { activitiesReady = false; break; }
                    activities.at(i)->click();
                    if (!activityStack->isVisible() || activityStack->currentIndex() != i) activitiesReady = false;
                }
                if (activities.first()) activities.first()->click();
                else activitiesReady = false;
            }
            const bool ready = tabs && tabs->count() == 1 && editor && editor->isVisible() &&
                editor->toPlainText().contains(QStringLiteral("Hello from Bond!")) &&
                output && output->isReadOnly() && !output->isVisible() && panel && panel->isVisible() && command;
            if (!ready || !chromeReady || !activitiesReady) { app.exit(1); return; }
            const auto screenshot = qEnvironmentVariable("BOND_SMOKE_SCREENSHOT");
            if (!screenshot.isEmpty() && !window.grab().save(screenshot)) { app.exit(1); return; }
            bool openedSettings = false;
            QTimer::singleShot(0, &window, [&] {
                if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                    openedSettings = dialog->objectName() == u"bondSettings";
                    auto *fontSize = dialog->findChild<QSpinBox *>();
                    auto *lineNumbers = dialog->findChild<QCheckBox *>();
                    if (!openedSettings || !fontSize || !lineNumbers) { dialog->reject(); return; }
                    fontSize->setValue(17);
                    lineNumbers->setChecked(false);
                    dialog->accept();
                }
            });
            settings->click();
            const bool preferencesApplied = openedSettings && editor->font().pixelSize() == 17 &&
                !QSettings().value(QStringLiteral("editor/lineNumbers"), true).toBool();
            command->setText(QStringLiteral("output"));
            QMetaObject::invokeMethod(command, "returnPressed", Qt::DirectConnection);
            const bool opened = output->isVisible();
            command->setText(QStringLiteral("clear"));
            QMetaObject::invokeMethod(command, "returnPressed", Qt::DirectConnection);
            const bool cleared = output->toPlainText().isEmpty();
            auto *toggle = window.findChild<QAction *>(QStringLiteral("workspaceToggle"));
            auto *closeTab = window.findChild<QToolButton *>(QStringLiteral("tabClose"));
            if (!toggle || !closeTab) { app.exit(1); return; }
            toggle->trigger();
            const bool panelHidden = !panel->isVisible();
            toggle->trigger();
            closeTab->click();
            app.exit(preferencesApplied && opened && cleared && panelHidden && panel->isVisible() && tabs->count() == 0 ? 0 : 1);
        });
    }
    return app.exec();
}
