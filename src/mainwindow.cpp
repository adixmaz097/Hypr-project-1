#include "mainwindow.h"
#include "activityviews.h"
#include "editor.h"
#include "cmakeproject.h"
#include "workspacechrome.h"

#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QFontDatabase>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>
#include <algorithm>

namespace {
const QString starter = QStringLiteral(
    "#include <iostream>\n"
    "#include <string_view>\n\n"
    "namespace bond {\n\n"
    "constexpr std::string_view greeting = \"Hello from Bond!\";\n\n"
    "void welcome(std::ostream& output) {\n"
    "    output << greeting << '\\n';\n"
    "}\n\n"
    "} // namespace bond\n\n"
    "int main() {\n"
    "    bond::welcome(std::cout);\n"
    "    return 0;\n"
    "}\n");

const QString sourceFilter = QStringLiteral("C++ files (*.cpp *.cc *.cxx *.c++ *.hpp *.h *.hh *.hxx);;All files (*)");

QString absolutePath(const QString &path) {
    const QFileInfo info(path);
    const auto canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

bool isCppSource(const QString &path) {
    const auto suffix = QFileInfo(path).suffix().toLower();
    return suffix == u"cpp" || suffix == u"cc" || suffix == u"cxx" || suffix == u"c++";
}

QLabel *label(const QString &text, const char *name = "") {
    auto *widget = new QLabel(text);
    widget->setObjectName(QString::fromLatin1(name));
    widget->setTextFormat(Qt::PlainText);
    return widget;
}

using Chrome::Glyph;

QIcon fileIcon(const QString &path) {
    const auto suffix = QFileInfo(path).suffix().toLower();
    static const auto cpp = Chrome::icon(Glyph::Cpp, QColor("#b7a2d5"));
    static const auto header = Chrome::icon(Glyph::Header, QColor("#9cb49e"));
    static const auto config = Chrome::icon(Glyph::Gear, QColor("#c5a583"));
    static const auto textFile = Chrome::icon(Glyph::File);
    if (path.isEmpty() || isCppSource(path)) return cpp;
    if (suffix == u"h" || suffix == u"hpp" || suffix == u"hh" || suffix == u"hxx") return header;
    if (QFileInfo(path).fileName() == u"CMakeLists.txt" || suffix == u"cmake") return config;
    return textFile;
}

class ProjectIcons final : public QFileIconProvider {
public:
    ProjectIcons() { fileIcon({}); }
    QIcon icon(const QFileInfo &info) const override {
        return info.isDir() ? folder_ : fileIcon(info.fileName());
    }
private:
    const QIcon folder_ = Chrome::icon(Glyph::Folder, QColor("#acaaa0"));
};

QToolButton *toolButton(QAction *action, const char *name = "quietButton",
                        Qt::ToolButtonStyle style = Qt::ToolButtonTextOnly) {
    auto *button = new QToolButton;
    button->setObjectName(QString::fromLatin1(name));
    button->setDefaultAction(action);
    button->setToolButtonStyle(style);
    button->setIconSize(QSize(16, 16));
    const auto syncLabel = [button, action] {
        const auto tooltip = action->toolTip();
        const auto shortcut = action->shortcut().toString(QKeySequence::NativeText);
        button->setToolTip(!shortcut.isEmpty() && !tooltip.contains(shortcut) ?
            QStringLiteral("%1 (%2)").arg(tooltip, shortcut) : tooltip);
        button->setAccessibleName(QString(action->text()).replace(QStringLiteral("&&"), QStringLiteral("&")));
    };
    syncLabel();
    QObject::connect(action, &QAction::changed, button, syncLabel);
    return button;
}

QToolButton *iconButton(QAction *action, const char *name = "iconButton") {
    return toolButton(action, name, Qt::ToolButtonIconOnly);
}
} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setObjectName(QStringLiteral("bondWindow"));
    setWindowTitle(QStringLiteral("Bond"));
    setWindowIcon(Chrome::brandIcon());
    resize(1320, 795);
    setMinimumSize(770, 500);
    const QSettings settings;
    editorFontSize_ = qBound(9, settings.value(QStringLiteral("editor/fontSize"), 13).toInt(), 28);
    showLineNumbers_ = settings.value(QStringLiteral("editor/lineNumbers"), true).toBool();

    auto makeAction = [this](const QString &text, const QKeySequence &shortcut, auto callback) {
        auto *action = new QAction(text, this);
        action->setShortcut(shortcut);
        addAction(action);
        connect(action, &QAction::triggered, this, callback);
        return action;
    };
    auto *settingsAction = makeAction(tr("Settings"), QKeySequence(QStringLiteral("Ctrl+,")), &MainWindow::showSettings);
    settingsAction->setIcon(Chrome::icon(Glyph::Gear));
    auto *newAction = makeAction(tr("New File"), QKeySequence::New, [this] { addEditor({}); });
    newProjectAction_ = makeAction(tr("New C++ Project…"), {}, &MainWindow::newProject);
    openFileAction_ = makeAction(tr("Open File…"), QKeySequence::Open, &MainWindow::openFile);
    openFolderAction_ = makeAction(tr("Open Folder…"), QKeySequence(QStringLiteral("Ctrl+Shift+O")), &MainWindow::openFolder);
    saveAction_ = makeAction(tr("Save"), QKeySequence::Save, [this] { save(activeEditor()); });
    saveAsAction_ = makeAction(tr("Save As…"), QKeySequence::SaveAs, [this] { save(activeEditor(), true); });
    closeAction_ = makeAction(tr("Close Tab"), QKeySequence::Close, [this] {
        if (tabs_->currentIndex() >= 0) emit tabs_->tabCloseRequested(tabs_->currentIndex());
    });
    runAction_ = makeAction(tr("Run File"), QKeySequence(Qt::Key_F5), [this] { runWorkspace(); });
    runFileAction_ = makeAction(tr("Run Current File"), QKeySequence(QStringLiteral("Ctrl+F5")), [this] { runActiveFile(); });
    stopAction_ = makeAction(tr("Stop"), QKeySequence(QStringLiteral("Shift+F5")), [this] { runner_.stop(); });
    newProjectAction_->setIcon(Chrome::icon(Glyph::Plus));
    openFileAction_->setIcon(Chrome::icon(Glyph::File));
    openFolderAction_->setIcon(Chrome::icon(Glyph::Folder));
    saveAction_->setIcon(Chrome::icon(Glyph::Save));
    runAction_->setIcon(Chrome::icon(Glyph::Run, QColor("#a5d0a9")));
    stopAction_->setIcon(Chrome::icon(Glyph::Stop, QColor("#d0a39d")));

    auto *shell = new QSplitter(Qt::Horizontal);
    shell->setObjectName(QStringLiteral("appShell"));
    shell->setChildrenCollapsible(false);
    setCentralWidget(shell);
    auto *central = new QWidget;
    central->setObjectName(QStringLiteral("mainSurface"));
    shell->addWidget(central);
    workspacePanel_ = new WorkspacePanel;
    shell->addWidget(workspacePanel_);
    shell->setStretchFactor(0, 1);
    shell->setSizes({1000, 320});
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *header = new QWidget;
    header->setObjectName(QStringLiteral("header"));
    header->setFixedHeight(44);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(11, 0, 9, 0);
    headerLayout->setSpacing(4);
    auto *mark = new QLabel;
    mark->setObjectName(QStringLiteral("bondLogo"));
    mark->setPixmap(windowIcon().pixmap(29, 29));
    mark->setToolTip(tr("Bond IDE"));
    headerLayout->addWidget(mark);
    headerLayout->addSpacing(3);
    headerLayout->addWidget(label(QStringLiteral("Bond"), "brand"));
    headerLayout->addWidget(label(tr("IDE"), "brandTag"), 0, Qt::AlignVCenter);
    headerLayout->addSpacing(12);
    auto *codeAction = makeAction(tr("Code"), {}, [this] {
        outputAction_->setChecked(false);
        if (auto *editor = activeEditor()) editor->setFocus();
    });
    outputAction_ = makeAction(tr("Output"), QKeySequence(QStringLiteral("Ctrl+`")), [] {});
    outputAction_->setCheckable(true);
    outputAction_->setIcon(Chrome::icon(Glyph::Terminal));
    auto *panelAction = makeAction(tr("Workspace"), QKeySequence(QStringLiteral("Ctrl+Shift+B")), [] {});
    panelAction->setObjectName(QStringLiteral("workspaceToggle"));
    panelAction->setCheckable(true);
    panelAction->setChecked(true);
    panelAction->setIcon(Chrome::icon(Glyph::Panel));
    connect(panelAction, &QAction::toggled, workspacePanel_, &QWidget::setVisible);
    connect(workspacePanel_, &WorkspacePanel::closeRequested, this, [panelAction] { panelAction->setChecked(false); });
    auto *helpAction = makeAction(tr("Help"), QKeySequence(Qt::Key_F1), [this, panelAction] {
        panelAction->setChecked(true);
        handleWorkspaceCommand(QStringLiteral("help"));
    });
    helpAction->setIcon(Chrome::icon(Glyph::Help));
    auto *railActions = new QActionGroup(this);
    railActions->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
    auto railAction = [&](const QString &name, const QString &shortcut, Glyph glyph) {
        auto *action = makeAction(name, QKeySequence(shortcut), [] {});
        action->setCheckable(true);
        action->setIcon(Chrome::icon(glyph));
        railActions->addAction(action);
        return action;
    };
    auto *explorerAction = railAction(tr("Explorer"), QStringLiteral("Ctrl+Shift+E"), Glyph::Files);
    auto *searchAction = railAction(tr("Search"), QStringLiteral("Ctrl+Shift+F"), Glyph::Search);
    auto *gitAction = railAction(tr("Source Control"), QStringLiteral("Ctrl+Shift+G"), Glyph::Branch);
    debugPanelAction_ = railAction(tr("Run && Debug"), QStringLiteral("Ctrl+Shift+D"), Glyph::Debug);
    debugPanelAction_->setToolTip(tr("Run & Debug"));
    auto *extensionsAction = railAction(tr("Extensions"), QStringLiteral("Ctrl+Shift+X"), Glyph::Extensions);
    explorerAction->setChecked(true);
    debugAction_ = makeAction(tr("Start Debugging"), QKeySequence(Qt::Key_F6), [this] {
        debugPanelAction_->setChecked(true);
        runWorkspace(true);
    });
    debugAction_->setIcon(Chrome::icon(Glyph::Debug, QColor("#a5d0a9")));
    breakpointAction_ = makeAction(tr("Toggle Breakpoint"), QKeySequence(Qt::Key_F9), &MainWindow::toggleBreakpoint);
    auto debugStep = [&](const QString &name, const QKeySequence &key, BuildRunner::DebugCommand command) {
        auto *action = makeAction(name, key, [this, command] { runner_.debugCommand(command); });
        action->setEnabled(false);
        debugStepActions_.append(action);
        return action;
    };
    auto *continueAction = debugStep(tr("Continue"), QKeySequence(Qt::Key_F8), BuildRunner::DebugCommand::Continue);
    auto *stepOver = debugStep(tr("Step Over"), QKeySequence(Qt::Key_F10), BuildRunner::DebugCommand::Next);
    auto *stepIn = debugStep(tr("Step Into"), QKeySequence(Qt::Key_F11), BuildRunner::DebugCommand::StepIn);
    auto *stepOut = debugStep(tr("Step Out"), QKeySequence(QStringLiteral("Shift+F11")), BuildRunner::DebugCommand::StepOut);
    auto *callStack = debugStep(tr("Show Call Stack"), {}, BuildRunner::DebugCommand::Backtrace);
    auto *menus = new QMenuBar;
    menus->setObjectName(QStringLiteral("workspaceMenus"));
    menus->setNativeMenuBar(false);
    menus->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
    auto *fileMenu = menus->addMenu(tr("&File"));
    fileMenu->addActions({newAction, newProjectAction_, openFileAction_, openFolderAction_});
    fileMenu->addSeparator();
    auto *saveAll = makeAction(tr("Save All"), QKeySequence(QStringLiteral("Ctrl+Alt+S")), [this] {
        for (int i = 0; i < tabs_->count(); ++i) {
            auto *editor = static_cast<Editor *>(tabs_->widget(i));
            if (editor->document()->isModified() && !save(editor)) break;
        }
    });
    fileMenu->addActions({saveAction_, saveAsAction_, saveAll, closeAction_});
    fileMenu->addSeparator();
    fileMenu->addAction(settingsAction);
    fileMenu->addAction(makeAction(tr("Exit"), QKeySequence::Quit, [this] { close(); }));

    auto *editMenu = menus->addMenu(tr("&Edit"));
    auto edit = [this, editMenu, &makeAction](const QString &title, const QKeySequence &key,
                                            void (QPlainTextEdit::*operation)()) {
        auto *action = makeAction(title, key, [this, operation] {
            if (auto *editor = activeEditor()) (editor->*operation)();
        });
        removeAction(action);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        editMenu->addAction(action);
        editorActions_.append(action);
    };
    edit(tr("Undo"), QKeySequence::Undo, &QPlainTextEdit::undo);
    edit(tr("Redo"), QKeySequence::Redo, &QPlainTextEdit::redo);
    editMenu->addSeparator();
    edit(tr("Cut"), QKeySequence::Cut, &QPlainTextEdit::cut);
    edit(tr("Copy"), QKeySequence::Copy, &QPlainTextEdit::copy);
    edit(tr("Paste"), QKeySequence::Paste, &QPlainTextEdit::paste);
    editMenu->addSeparator();
    addEditorAction(editMenu, tr("Find…"), QKeySequence::Find, &MainWindow::findText);
    addEditorAction(editMenu, tr("Find Next"), QKeySequence::FindNext, &MainWindow::findNext);
    addEditorAction(editMenu, tr("Find Previous"), QKeySequence::FindPrevious, &MainWindow::findPrevious);
    addEditorAction(editMenu, tr("Replace All…"), QKeySequence::Replace, &MainWindow::replaceText);

    auto *selectionMenu = menus->addMenu(tr("&Selection"));
    auto *selectAll = makeAction(tr("Select All"), QKeySequence::SelectAll, [this] {
        if (auto *editor = activeEditor()) editor->selectAll();
    });
    removeAction(selectAll);
    selectAll->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    editorActions_.append(selectAll);
    selectionMenu->addAction(selectAll);
    addEditorAction(selectionMenu, tr("Select Line"), QKeySequence(QStringLiteral("Ctrl+L")), &MainWindow::selectLine);
    addEditorAction(selectionMenu, tr("Clear Selection"), {}, &MainWindow::clearSelection);

    auto *viewMenu = menus->addMenu(tr("&View"));
    viewMenu->addActions({codeAction, explorerAction, searchAction, gitAction, debugPanelAction_, extensionsAction});
    viewMenu->addActions({outputAction_, panelAction});
    viewMenu->addSeparator();
    lineNumbersAction_ = makeAction(tr("Show Line Numbers"), {}, [this](bool checked) {
        setEditorAppearance(editorFontSize_, checked);
    });
    lineNumbersAction_->setCheckable(true);
    lineNumbersAction_->setChecked(showLineNumbers_);
    viewMenu->addAction(lineNumbersAction_);
    viewMenu->addAction(makeAction(tr("Increase Editor Font"), QKeySequence::ZoomIn,
        [this] { setEditorAppearance(editorFontSize_ + 1, showLineNumbers_); }));
    viewMenu->addAction(makeAction(tr("Decrease Editor Font"), QKeySequence::ZoomOut,
        [this] { setEditorAppearance(editorFontSize_ - 1, showLineNumbers_); }));
    viewMenu->addAction(makeAction(tr("Reset Editor Font"), QKeySequence(QStringLiteral("Ctrl+0")),
        [this] { setEditorAppearance(13, showLineNumbers_); }));
    viewMenu->addSeparator();
    viewMenu->addActions({settingsAction, helpAction});

    auto *goMenu = menus->addMenu(tr("&Go"));
    addEditorAction(goMenu, tr("Go to Line…"), QKeySequence(QStringLiteral("Ctrl+G")), &MainWindow::goToLine);
    goMenu->addSeparator();
    auto switchTab = [this](int direction) {
        const auto count = tabs_->count();
        if (count > 1) tabs_->setCurrentIndex((tabs_->currentIndex() + direction + count) % count);
        if (auto *editor = activeEditor()) editor->setFocus();
    };
    goMenu->addAction(makeAction(tr("Next Tab"), QKeySequence(QStringLiteral("Ctrl+Tab")), [switchTab] { switchTab(1); }));
    goMenu->addAction(makeAction(tr("Previous Tab"), QKeySequence(QStringLiteral("Ctrl+Shift+Tab")), [switchTab] { switchTab(-1); }));

    auto *runMenu = menus->addMenu(tr("&Run"));
    runMenu->addActions({runAction_, runFileAction_, stopAction_});
    runMenu->addSeparator();
    runMenu->addActions({debugAction_, breakpointAction_, continueAction, stepOver, stepIn, stepOut, callStack});
    headerLayout->addWidget(menus, 0, Qt::AlignVCenter);
    headerLayout->addStretch();
    headerLayout->addWidget(iconButton(runAction_, "runButton"));
    headerLayout->addWidget(iconButton(panelAction));
    layout->addWidget(header);

    auto *content = new QWidget;
    auto *contentLayout = new QHBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    layout->addWidget(content, 1);
    auto *rail = new QWidget;
    rail->setObjectName(QStringLiteral("activityRail"));
    rail->setFixedWidth(46);
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(7, 7, 7, 7);
    railLayout->setSpacing(5);
    const QList<QAction *> activities{explorerAction, searchAction, gitAction, debugPanelAction_, extensionsAction};
    for (int i = 0; i < activities.size(); ++i) {
        auto *button = iconButton(activities.at(i), "railButton");
        button->setProperty("activityIndex", i);
        button->setIconSize(QSize(21, 21));
        railLayout->addWidget(button);
    }
    railLayout->addStretch();
    railLayout->addWidget(iconButton(helpAction, "railButton"));
    auto *settingsButton = iconButton(settingsAction, "railButton");
    settingsButton->setProperty("settingsButton", true);
    railLayout->addWidget(settingsButton);
    contentLayout->addWidget(rail);

    auto *workspace = new QSplitter(Qt::Horizontal);
    workspace->setChildrenCollapsible(false);
    contentLayout->addWidget(workspace, 1);
    auto *sidebar = new QWidget;
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setMinimumWidth(175);
    auto *sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->setSpacing(0);
    auto *explorerHead = new QWidget;
    explorerHead->setObjectName(QStringLiteral("explorerHeader"));
    explorerHead->setFixedHeight(39);
    auto *explorerHeadLayout = new QHBoxLayout(explorerHead);
    explorerHeadLayout->setContentsMargins(11, 0, 4, 0);
    explorerHeadLayout->setSpacing(3);
    explorerHeadLayout->addWidget(label(tr("Project"), "panelHeading"));
    explorerHeadLayout->addStretch();
    explorerHeadLayout->addWidget(iconButton(openFolderAction_));
    explorerHeadLayout->addWidget(iconButton(newProjectAction_));
    sidebarLayout->addWidget(explorerHead);
    projectStack_ = new QStackedWidget;
    sidebarLayout->addWidget(projectStack_, 1);

    auto *empty = new QWidget;
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setContentsMargins(9, 8, 9, 0);
    emptyLayout->setSpacing(7);
    emptyLayout->addWidget(label(tr("OPEN EDITORS"), "sectionCaption"));
    auto *openEditorRow = new QWidget;
    openEditorRow->setObjectName(QStringLiteral("sidebarFile"));
    auto *openEditorLayout = new QHBoxLayout(openEditorRow);
    openEditorLayout->setContentsMargins(5, 4, 6, 4);
    openEditorLayout->setSpacing(6);
    auto *openEditorIcon = new QLabel;
    openEditorIcon->setPixmap(fileIcon({}).pixmap(14, 14));
    openEditorIcon->setToolTip(tr("Active editor"));
    openEditorLayout->addWidget(openEditorIcon);
    openEditorLabel_ = label({}, "sidebarFileLabel");
    openEditorLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    openEditorLayout->addWidget(openEditorLabel_, 1);
    emptyLayout->addWidget(openEditorRow);
    emptyLayout->addSpacing(15);
    emptyLayout->addWidget(label(tr("WORKSPACE"), "sectionCaption"));
    auto *emptyHint = label(tr("No project folder open."), "muted");
    emptyHint->setWordWrap(true);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addWidget(toolButton(openFolderAction_, "sidebarAction", Qt::ToolButtonTextBesideIcon));
    emptyLayout->addWidget(toolButton(newProjectAction_, "sidebarAction", Qt::ToolButtonTextBesideIcon));
    emptyLayout->addStretch();
    projectStack_->addWidget(empty);

    auto *opened = new QWidget;
    auto *openedLayout = new QVBoxLayout(opened);
    openedLayout->setContentsMargins(0, 0, 0, 0);
    openedLayout->setSpacing(0);
    projectLabel_ = label({}, "projectLabel");
    projectLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    openedLayout->addWidget(projectLabel_);
    fileModel_ = new QFileSystemModel(this);
    fileModel_->setIconProvider(new ProjectIcons);
    fileModel_->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    tree_ = new QTreeView;
    tree_->setObjectName(QStringLiteral("projectTree"));
    tree_->setModel(fileModel_);
    tree_->setHeaderHidden(true);
    tree_->setUniformRowHeights(true);
    tree_->setIndentation(15);
    tree_->setIconSize(QSize(15, 15));
    for (int column = 1; column < fileModel_->columnCount(); ++column) tree_->hideColumn(column);
    connect(tree_, &QTreeView::activated, this, [this](const QModelIndex &index) {
        if (!fileModel_->isDir(index)) openPath(fileModel_->filePath(index));
    });
    openedLayout->addWidget(tree_, 1);
    projectStack_->addWidget(opened);
    auto *activityStack = new QStackedWidget;
    activityStack->setObjectName(QStringLiteral("activityStack"));
    activityStack->setMinimumWidth(190);
    activityStack->addWidget(sidebar);
    searchView_ = new SearchView;
    activityStack->addWidget(searchView_);
    gitView_ = new GitView;
    activityStack->addWidget(gitView_);

    auto *debugPage = new QWidget;
    debugPage->setObjectName(QStringLiteral("activityView"));
    auto *debugLayout = new QVBoxLayout(debugPage);
    debugLayout->setContentsMargins(9, 12, 9, 10);
    debugLayout->setSpacing(7);
    debugLayout->addWidget(label(tr("Run & Debug"), "panelHeading"));
    debugStatus_ = label(tr("Start a GDB session with F6. Bond pauses at main and at your breakpoints."), "muted");
    debugStatus_->setWordWrap(true);
    debugLayout->addWidget(debugStatus_);
    debugLayout->addWidget(toolButton(debugAction_, "sidebarAction", Qt::ToolButtonTextBesideIcon));
    debugLayout->addWidget(toolButton(stopAction_, "sidebarAction", Qt::ToolButtonTextBesideIcon));
    auto *steps = new QGridLayout;
    steps->setContentsMargins(0, 0, 0, 0);
    steps->setSpacing(3);
    steps->addWidget(toolButton(continueAction, "quietButton"), 0, 0);
    steps->addWidget(toolButton(stepOver, "quietButton"), 0, 1);
    steps->addWidget(toolButton(stepIn, "quietButton"), 1, 0);
    steps->addWidget(toolButton(stepOut, "quietButton"), 1, 1);
    debugLayout->addLayout(steps);
    debugLayout->addWidget(toolButton(callStack));
    debugLayout->addSpacing(8);
    debugLayout->addWidget(label(tr("BREAKPOINTS"), "sectionCaption"));
    debugLayout->addWidget(toolButton(breakpointAction_));
    debugBreakpoints_ = new QListWidget;
    debugBreakpoints_->setAccessibleName(tr("Breakpoints"));
    debugLayout->addWidget(debugBreakpoints_, 1);
    activityStack->addWidget(debugPage);

    auto *extensions = new ExtensionsView;
    activityStack->addWidget(extensions);
    connect(searchView_, &SearchView::resultActivated, this, [this](const QString &path, int line, int column) {
        if (auto *editor = openPath(path)) editor->goTo(line, column);
    });
    connect(gitView_, &GitView::diffReady, this, &MainWindow::showGitDiff);
    connect(debugBreakpoints_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (auto *editor = openPath(item->data(Qt::UserRole).toString())) editor->goTo(item->data(Qt::UserRole + 1).toInt(), 1);
    });
    connect(extensions, &ExtensionsView::insertRequested, this, [this](const QString &text) {
        auto *editor = activeEditor();
        if (!editor) editor = addEditor({});
        editor->insertPlainText(text);
        editor->setFocus();
    });
    for (int i = 0; i < activities.size(); ++i) {
        connect(activities.at(i), &QAction::toggled, this, [this, i, activityStack](bool checked) {
            if (checked) {
                activityStack->setCurrentIndex(i);
                activityStack->show();
                if (i == 1) searchView_->findChild<QLineEdit *>(QStringLiteral("projectSearchQuery"))->setFocus();
                if (i == 2) gitView_->refresh();
            } else if (activityStack->currentIndex() == i) {
                activityStack->hide();
            }
        });
    }
    workspace->addWidget(activityStack);

    auto *right = new QSplitter(Qt::Vertical);
    right->setChildrenCollapsible(false);
    workspace->addWidget(right);
    workspace->setStretchFactor(1, 1);
    workspace->setSizes({196, 758});

    auto *editorStack = new QStackedWidget;
    tabs_ = new QTabWidget;
    tabs_->setObjectName(QStringLiteral("editorTabs"));
    tabs_->setDocumentMode(true);
    tabs_->tabBar()->setDrawBase(false);
    tabs_->setMovable(true);
    tabs_->setElideMode(Qt::ElideRight);
    editorStack->addWidget(tabs_);
    auto *noFile = new QWidget;
    noFile->setObjectName(QStringLiteral("blankEditor"));
    auto *noFileLayout = new QVBoxLayout(noFile);
    noFileLayout->addStretch();
    noFileLayout->addWidget(label(tr("No file open"), "emptyTitle"), 0, Qt::AlignCenter);
    noFileLayout->addWidget(label(tr("Create a file or open an existing one to start coding."), "muted"), 0, Qt::AlignCenter);
    auto *quickActions = new QHBoxLayout;
    quickActions->addStretch();
    quickActions->addWidget(toolButton(newAction));
    quickActions->addWidget(toolButton(openFileAction_));
    quickActions->addStretch();
    noFileLayout->addLayout(quickActions);
    noFileLayout->addStretch();
    editorStack->addWidget(noFile);
    right->addWidget(editorStack);
    connect(tabs_, &QTabWidget::currentChanged, this, [this, editorStack, noFile] {
        editorStack->setCurrentWidget(tabs_->count() ? static_cast<QWidget *>(tabs_) : noFile);
        refreshUi();
    });
    connect(tabs_, &QTabWidget::tabCloseRequested, this, [this](int index) {
        auto *editor = static_cast<Editor *>(tabs_->widget(index));
        if (editor && confirmClose(editor)) {
            tabs_->removeTab(tabs_->indexOf(editor));
            editor->deleteLater();
        }
    });

    auto *console = new QWidget;
    console->setObjectName(QStringLiteral("console"));
    console->setMinimumHeight(140);
    auto *consoleLayout = new QVBoxLayout(console);
    consoleLayout->setContentsMargins(0, 0, 0, 0);
    consoleLayout->setSpacing(0);
    auto *consoleHeader = new QWidget;
    consoleHeader->setObjectName(QStringLiteral("consoleHeader"));
    auto *consoleHeaderLayout = new QHBoxLayout(consoleHeader);
    consoleHeaderLayout->setContentsMargins(12, 4, 9, 4);
    consoleHeaderLayout->addWidget(label(tr("OUTPUT"), "panelHeading"));
    consoleHeaderLayout->addStretch();
    consoleHeaderLayout->addWidget(label(tr("Double-click a compiler diagnostic to jump to it"), "muted"));
    auto *clear = new QPushButton(tr("Clear"));
    clear->setObjectName(QStringLiteral("quietButton"));
    consoleHeaderLayout->addWidget(clear);
    auto *hideOutput = new QToolButton;
    hideOutput->setObjectName(QStringLiteral("iconButton"));
    hideOutput->setIcon(Chrome::icon(Glyph::Close));
    hideOutput->setToolTip(tr("Hide output"));
    hideOutput->setAccessibleName(hideOutput->toolTip());
    consoleHeaderLayout->addWidget(hideOutput);
    connect(hideOutput, &QToolButton::clicked, this, [this] { outputAction_->setChecked(false); });
    consoleLayout->addWidget(consoleHeader);
    output_ = new OutputPane;
    consoleLayout->addWidget(output_, 1);
    connect(clear, &QPushButton::clicked, output_, &QPlainTextEdit::clear);

    auto *inputBar = new QWidget;
    auto *inputLayout = new QHBoxLayout(inputBar);
    inputLayout->setContentsMargins(10, 4, 10, 5);
    inputLayout->addWidget(label(tr("STDIN"), "eyebrow"));
    input_ = new QLineEdit;
    input_->setAccessibleName(tr("Program input"));
    input_->setPlaceholderText(tr("Type a line and press Enter while a program is running"));
    inputLayout->addWidget(input_, 1);
    eofButton_ = new QPushButton(tr("Send EOF"));
    eofButton_->setToolTip(tr("Close standard input so the program can finish reading."));
    inputLayout->addWidget(eofButton_);
    consoleLayout->addWidget(inputBar);
    right->addWidget(console);
    right->setStretchFactor(0, 1);
    right->setSizes({540, 200});
    console->hide();
    connect(outputAction_, &QAction::toggled, console, &QWidget::setVisible);

    auto *statusBar = new QWidget;
    statusBar->setObjectName(QStringLiteral("statusStrip"));
    statusBar->setFixedHeight(27);
    auto *statusLayout = new QHBoxLayout(statusBar);
    statusLayout->setContentsMargins(9, 0, 12, 0);
    statusLayout->setSpacing(13);
    statusLayout->addWidget(iconButton(outputAction_, "statusButton"));
    statusMessage_ = label(tr("Ready"), "statusMessage");
    statusMessage_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    statusLayout->addWidget(statusMessage_, 1);
    cursorLabel_ = label({}, "statusText");
    languageLabel_ = label({}, "statusText");
    statusLayout->addWidget(cursorLabel_);
    statusLayout->addWidget(label(QStringLiteral("UTF-8"), "statusText"));
    statusLayout->addWidget(languageLabel_);
    layout->addWidget(statusBar);

    connect(workspacePanel_, &WorkspacePanel::commandRequested, this, &MainWindow::handleWorkspaceCommand);

    connect(input_, &QLineEdit::returnPressed, this, [this] {
        runner_.sendLine(input_->text());
        input_->clear();
    });
    connect(eofButton_, &QPushButton::clicked, this, [this] {
        runner_.closeInput();
        inputClosed_ = true;
        refreshUi();
    });
    connect(output_, &OutputPane::diagnosticActivated, this, [this](const QString &path, int line, int column) {
        if (runDirectory_.isEmpty()) return;
        auto resolved = QDir(runDirectory_).absoluteFilePath(path);
        if (QDir::isRelativePath(path) && !runBuildDirectory_.isEmpty() && !QFileInfo(resolved).isFile())
            resolved = QDir(runBuildDirectory_).absoluteFilePath(path);
        if (QFileInfo(resolved).isFile())
            if (auto *editor = openPath(resolved)) editor->goTo(line, column);
    });
    connect(&runner_, &BuildRunner::output, this, [this](const QString &text, BuildRunner::Stream stream) {
        const auto color = stream == BuildRunner::Stream::Error ? "#e2a29a" :
                           stream == BuildRunner::Stream::Info ? "#a6cba7" : "#dddbd3";
        output_->appendOutput(text, QColor(QString::fromLatin1(color)));
    });
    connect(&runner_, &BuildRunner::stateChanged, this, [this](BuildRunner::State state) {
        switch (state) {
        case BuildRunner::State::Configuring: statusMessage_->setText(tr("Configuring CMake…")); break;
        case BuildRunner::State::ChoosingTarget: statusMessage_->setText(tr("Choosing a CMake target…")); break;
        case BuildRunner::State::Building: statusMessage_->setText(tr("Building…")); break;
        case BuildRunner::State::Running:
            statusMessage_->setText(runner_.debugging() ? tr("Debugging…") : tr("Running…"));
            if (runner_.debugging()) debugStatus_->setText(tr("Debugger running."));
            inputClosed_ = false;
            break;
        case BuildRunner::State::Stopping: statusMessage_->setText(tr("Stopping…")); break;
        case BuildRunner::State::Idle: break;
        }
        refreshUi();
    });
    connect(&runner_, &BuildRunner::debugPauseChanged, this, [this](bool paused) {
        for (auto *action : debugStepActions_) action->setEnabled(paused);
        if (runner_.debugging()) debugStatus_->setText(paused ? tr("Paused. Local variables appear in Output.") : tr("Debugger running."));
    });
    connect(&runner_, &BuildRunner::debugLocation, this, [this](const QString &path, int line) {
        const auto file = QDir(runDirectory_).absoluteFilePath(path);
        if (QFileInfo(file).isFile()) if (auto *editor = openPath(file)) editor->goTo(line, 1);
    });
    connect(&runner_, &BuildRunner::projectTargetsAvailable, this, [this](const QStringList &targets) {
        bool ok = false;
        const auto target = QInputDialog::getItem(this, tr("Run CMake Target"), tr("Executable target:"), targets, 0, false, &ok);
        runner_.selectProjectTarget(ok ? target : QString());
    });
    connect(&runner_, &BuildRunner::completed, this, [this](bool success, const QString &summary) {
        statusMessage_->setText(summary);
        workspacePanel_->buildFinished(success, summary);
        if (debugRunRequested_) {
            debugStatus_->setText(summary);
            debugRunRequested_ = false;
        }
        output_->appendOutput(QStringLiteral("\n") + summary + QStringLiteral("\n"),
                              QColor(success ? QStringLiteral("#a6cba7") : QStringLiteral("#e2a29a")));
    });

    output_->appendOutput(tr("Ready. Open a CMake project or save a C++ file, then press F5 to build and run.\n"), QColor(QStringLiteral("#9c9a94")));
    addEditor({}, starter);
}

Editor *MainWindow::activeEditor() const {
    return static_cast<Editor *>(tabs_->currentWidget());
}

Editor *MainWindow::addEditor(const QString &path, const QString &text) {
    auto *editor = new Editor;
    editor->addActions(editorActions_);
    editor->setPath(path);
    editor->setAppearance(editorFontSize_, showLineNumbers_);
    editor->setPlainText(text);
    editor->document()->setModified(false);
    editor->setBreakpoints(breakpoints_.value(path));
    const int index = tabs_->addTab(editor, fileIcon(path), {});
    auto *close = new QToolButton;
    close->setObjectName(QStringLiteral("tabClose"));
    close->setIcon(Chrome::icon(Glyph::Close, QColor("#aaa39c")));
    close->setIconSize(QSize(13, 13));
    close->setToolTip(tr("Close tab"));
    close->setAccessibleName(close->toolTip());
    close->setFocusPolicy(Qt::NoFocus);
    connect(close, &QToolButton::clicked, editor, [this, editor] {
        emit tabs_->tabCloseRequested(tabs_->indexOf(editor));
    });
    tabs_->tabBar()->setTabButton(index, QTabBar::RightSide, close);
    connect(editor->document(), &QTextDocument::modificationChanged, this, [this, editor] { refreshTab(editor); });
    connect(editor, &QPlainTextEdit::cursorPositionChanged, this, [this, editor] {
        if (editor == activeEditor()) refreshUi();
    });
    refreshTab(editor);
    tabs_->setCurrentIndex(index);
    editor->setFocus();
    return editor;
}

Editor *MainWindow::openPath(const QString &path) {
    const auto normalized = absolutePath(path);
    for (int i = 0; i < tabs_->count(); ++i) {
        auto *editor = static_cast<Editor *>(tabs_->widget(i));
        if (editor->path() == normalized) {
            tabs_->setCurrentIndex(i);
            editor->setFocus();
            return editor;
        }
    }
    QFile file(normalized);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Could not open file"), file.errorString());
        return nullptr;
    }
    constexpr qint64 maxEditableBytes = 8 * 1024 * 1024;
    const auto bytes = file.read(maxEditableBytes + 1);
    if (file.error() != QFileDevice::NoError) {
        QMessageBox::warning(this, tr("Could not read file"), file.errorString());
        return nullptr;
    }
    if (bytes.size() > maxEditableBytes) {
        QMessageBox::warning(this, tr("File is too large"), tr("Bond opens text files up to 8 MiB."));
        return nullptr;
    }
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    const QString text = decoder(bytes);
    if (decoder.hasError() || bytes.contains('\0')) {
        QMessageBox::warning(this, tr("Unsupported file"), tr("Bond can edit UTF-8 text files only."));
        return nullptr;
    }
    auto *editor = addEditor(normalized, text);
    editor->setProperty("bom", bytes.startsWith("\xEF\xBB\xBF"));
    editor->setProperty("crlf", bytes.contains("\r\n"));
    return editor;
}

void MainWindow::newProject() {
    bool accepted = false;
    const auto name = QInputDialog::getText(this, tr("New C++ Project"), tr("Project name:"),
                                            QLineEdit::Normal, QStringLiteral("HelloBond"), &accepted).trimmed();
    if (!accepted) return;
    const auto parent = QFileDialog::getExistingDirectory(this, tr("Choose Parent Folder"),
        projectPath_.isEmpty() ? QDir::homePath() : QFileInfo(projectPath_).absolutePath());
    if (parent.isEmpty()) return;
    QString error;
    const auto project = CMakeProject::create(parent, name, error);
    if (project.isEmpty()) {
        QMessageBox::warning(this, tr("Could not create project"), error);
        return;
    }
    setProjectFolder(project);
    openPath(QDir(project).filePath(QStringLiteral("main.cpp")));
    statusMessage_->setText(tr("Project created. Press F5 to build and run."));
}

void MainWindow::openFolder() {
    const auto folder = QFileDialog::getExistingDirectory(this, tr("Open Project Folder"), projectPath_.isEmpty() ? QDir::homePath() : projectPath_);
    if (!folder.isEmpty()) setProjectFolder(folder);
}

bool MainWindow::hasCMakeProject() const {
    return !projectPath_.isEmpty() && QFileInfo(QDir(projectPath_).filePath(QStringLiteral("CMakeLists.txt"))).isFile();
}

void MainWindow::setProjectFolder(const QString &path) {
    projectPath_ = absolutePath(path);
    searchView_->setRoot(projectPath_);
    gitView_->setRoot(projectPath_);
    const auto name = QDir(projectPath_).dirName();
    projectLabel_->setText(name.isEmpty() ? QDir::toNativeSeparators(projectPath_) : name);
    projectLabel_->setToolTip(QDir::toNativeSeparators(projectPath_));
    tree_->setRootIndex(fileModel_->setRootPath(projectPath_));
    projectStack_->setCurrentIndex(1);
    refreshUi();
}

void MainWindow::openFile() {
    const auto path = QFileDialog::getOpenFileName(this, tr("Open File"), projectPath_, sourceFilter);
    if (!path.isEmpty()) openPath(path);
}

bool MainWindow::save(Editor *editor, bool choosePath) {
    if (!editor) return false;
    auto path = editor->path();
    if (choosePath || path.isEmpty()) {
        if (path.isEmpty()) path = QDir(projectPath_.isEmpty() ? QDir::homePath() : projectPath_).filePath(QStringLiteral("main.cpp"));
        path = QFileDialog::getSaveFileName(this, tr("Save File"), path, sourceFilter);
        if (path.isEmpty()) return false;
        path = absolutePath(path);
        for (int i = 0; i < tabs_->count(); ++i) {
            auto *other = static_cast<Editor *>(tabs_->widget(i));
            if (other != editor && other->path() == path) {
                QMessageBox::warning(this, tr("File already open"), tr("Choose another path or close the other tab first."));
                return false;
            }
        }
    }
    auto bytes = editor->document()->toRawText().toUtf8();
    // QTextDocument uses Unicode paragraph separators internally for line breaks.
    bytes.replace("\xE2\x80\xA9", "\n");
    if (editor->property("crlf").toBool()) bytes.replace("\n", "\r\n");
    if (editor->property("bom").toBool()) bytes.prepend("\xEF\xBB\xBF");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        QMessageBox::warning(this, tr("Could not save file"), file.errorString());
        return false;
    }
    editor->setPath(path);
    editor->setBreakpoints(breakpoints_.value(path));
    editor->document()->setModified(false);
    refreshTab(editor);
    statusMessage_->setText(tr("Saved %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool MainWindow::confirmClose(Editor *editor) {
    if (!editor->document()->isModified()) return true;
    const auto name = editor->path().isEmpty() ? tr("Untitled") : QFileInfo(editor->path()).fileName();
    const auto choice = QMessageBox::question(this, tr("Unsaved changes"), tr("Save changes to %1?").arg(name),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return choice == QMessageBox::Discard || (choice == QMessageBox::Save && save(editor));
}

void MainWindow::refreshTab(Editor *editor) {
    const int index = tabs_->indexOf(editor);
    if (index < 0) return;
    auto name = editor->path().isEmpty() ? tr("untitled.cpp") : QFileInfo(editor->path()).fileName();
    if (editor->document()->isModified()) name.prepend(QStringLiteral("● "));
    tabs_->setTabText(index, name.replace(u'&', QStringLiteral("&&")));
    tabs_->setTabIcon(index, fileIcon(editor->path()));
    tabs_->setTabToolTip(index, QDir::toNativeSeparators(editor->path()));
    if (editor == activeEditor()) refreshUi();
}

void MainWindow::refreshUi() {
    const auto state = runner_.state();
    const auto *editor = activeEditor();
    const bool canRunFile = editor && (editor->path().isEmpty() || isCppSource(editor->path()));
    const bool project = hasCMakeProject();
    const bool idle = state == BuildRunner::State::Idle;
    workspacePanel_->setContext(project, editor != nullptr);
    runAction_->setText(project ? tr("Run Project") : tr("Run File"));
    runAction_->setToolTip(project ? tr("Run Project") : tr("Run File"));
    runAction_->setEnabled((project || canRunFile) && idle);
    runFileAction_->setEnabled(canRunFile && idle);
    debugAction_->setEnabled((project || canRunFile) && idle);
    breakpointAction_->setEnabled(editor && !editor->path().isEmpty());
    stopAction_->setEnabled(state == BuildRunner::State::Configuring || state == BuildRunner::State::ChoosingTarget ||
                            state == BuildRunner::State::Building || state == BuildRunner::State::Running);
    for (auto *action : editorActions_) action->setEnabled(editor != nullptr);
    saveAction_->setEnabled(editor);
    saveAsAction_->setEnabled(editor);
    closeAction_->setEnabled(editor);
    const bool canSend = state == BuildRunner::State::Running && !runner_.debugging() && !inputClosed_;
    input_->setEnabled(canSend);
    eofButton_->setEnabled(canSend);
    if (editor) {
        const auto cursor = editor->textCursor();
        cursorLabel_->setText(tr("Ln %1, Col %2").arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1));
        const auto suffix = QFileInfo(editor->path()).suffix().toLower();
        languageLabel_->setText(canRunFile ? QStringLiteral("C++17") :
            suffix.isEmpty() ? tr("Text") : suffix.toUpper());
        const auto name = editor->path().isEmpty() ? tr("untitled.cpp") : QFileInfo(editor->path()).fileName();
        openEditorLabel_->setText(name);
        openEditorLabel_->setToolTip(name);
        const auto title = QStringLiteral("%1%2 — Bond").arg(editor->document()->isModified() ? QStringLiteral("● ") : QString(), name);
        if (windowTitle() != title) setWindowTitle(title);
    } else {
        cursorLabel_->clear();
        languageLabel_->clear();
        openEditorLabel_->setText(tr("No file open"));
        openEditorLabel_->setToolTip({});
        setWindowTitle(QStringLiteral("Bond"));
    }
}

QAction *MainWindow::addEditorAction(QMenu *menu, const QString &text, const QKeySequence &shortcut,
                                      void (MainWindow::*handler)()) {
    auto *action = menu->addAction(text);
    action->setShortcut(shortcut);
    action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(action, &QAction::triggered, this, handler);
    editorActions_.append(action);
    return action;
}

void MainWindow::showSettings() {
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("bondSettings"));
    dialog.setWindowTitle(tr("Bond Settings"));
    dialog.setMinimumWidth(330);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 16, 18, 14);
    layout->setSpacing(12);
    layout->addWidget(label(tr("Editor appearance"), "emptyTitle"));
    auto *form = new QFormLayout;
    auto *fontSize = new QSpinBox;
    fontSize->setRange(9, 28);
    fontSize->setValue(editorFontSize_);
    fontSize->setSuffix(tr(" px"));
    form->addRow(tr("Font size"), fontSize);
    auto *lineNumbers = new QCheckBox(tr("Show line numbers"));
    lineNumbers->setChecked(showLineNumbers_);
    form->addRow(lineNumbers);
    layout->addLayout(form);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        setEditorAppearance(fontSize->value(), lineNumbers->isChecked());
        statusMessage_->setText(tr("Editor settings saved."));
    }
}

void MainWindow::setEditorAppearance(int fontSize, bool lineNumbers) {
    editorFontSize_ = qBound(9, fontSize, 28);
    showLineNumbers_ = lineNumbers;
    const QSignalBlocker block(lineNumbersAction_);
    lineNumbersAction_->setChecked(showLineNumbers_);
    for (int i = 0; i < tabs_->count(); ++i)
        static_cast<Editor *>(tabs_->widget(i))->setAppearance(editorFontSize_, showLineNumbers_);
    QSettings settings;
    settings.setValue(QStringLiteral("editor/fontSize"), editorFontSize_);
    settings.setValue(QStringLiteral("editor/lineNumbers"), showLineNumbers_);
}

void MainWindow::findText() {
    auto *editor = activeEditor();
    if (!editor) return;
    bool accepted = false;
    const auto selection = editor->textCursor().selectedText();
    const auto term = QInputDialog::getText(this, tr("Find in File"), tr("Find:"), QLineEdit::Normal,
        selection.isEmpty() || selection.contains(QChar::ParagraphSeparator) ? searchText_ : selection, &accepted);
    if (!accepted || term.isEmpty()) return;
    searchText_ = term;
    findNext();
}

void MainWindow::findNext() {
    if (searchText_.isEmpty()) findText();
    else findFromCursor(false);
}

void MainWindow::findPrevious() {
    if (searchText_.isEmpty()) findText();
    else findFromCursor(true);
}

void MainWindow::findFromCursor(bool backwards) {
    auto *editor = activeEditor();
    if (!editor) return;
    const auto flags = backwards ? QTextDocument::FindFlags(QTextDocument::FindBackward) : QTextDocument::FindFlags{};
    if (!editor->find(searchText_, flags)) {
        const auto original = editor->textCursor();
        auto cursor = original;
        cursor.movePosition(backwards ? QTextCursor::End : QTextCursor::Start);
        editor->setTextCursor(cursor);
        if (!editor->find(searchText_, flags)) {
            editor->setTextCursor(original);
            statusMessage_->setText(tr("No match found."));
        } else {
            statusMessage_->setText(tr("Search wrapped."));
        }
    } else {
        statusMessage_->setText(tr("Match found."));
    }
    editor->setFocus();
}

void MainWindow::replaceText() {
    auto *editor = activeEditor();
    if (!editor) return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Replace All in File"));
    dialog.setMinimumWidth(350);
    auto *form = new QFormLayout(&dialog);
    auto *search = new QLineEdit(searchText_);
    auto *replacement = new QLineEdit;
    form->addRow(tr("Find:"), search);
    form->addRow(tr("Replace with:"), replacement);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto *replaceAll = buttons->addButton(tr("Replace All"), QDialogButtonBox::AcceptRole);
    replaceAll->setEnabled(!search->text().isEmpty());
    connect(search, &QLineEdit::textChanged, replaceAll, [replaceAll](const QString &text) {
        replaceAll->setEnabled(!text.isEmpty());
    });
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || search->text().isEmpty()) return;
    searchText_ = search->text();
    const auto value = replacement->text();
    QTextCursor editBlock(editor->document());
    editBlock.beginEditBlock();
    auto match = editor->document()->find(searchText_, 0);
    int count = 0;
    while (!match.isNull()) {
        match.insertText(value);
        ++count;
        match = editor->document()->find(searchText_, match.position());
    }
    editBlock.endEditBlock();
    statusMessage_->setText(tr("Replaced %n occurrence(s).", nullptr, count));
    editor->setFocus();
}

void MainWindow::selectLine() {
    if (auto *editor = activeEditor()) {
        auto cursor = editor->textCursor();
        cursor.movePosition(QTextCursor::StartOfBlock);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
        editor->setFocus();
    }
}

void MainWindow::clearSelection() {
    if (auto *editor = activeEditor()) {
        auto cursor = editor->textCursor();
        cursor.clearSelection();
        editor->setTextCursor(cursor);
        editor->setFocus();
    }
}

void MainWindow::goToLine() {
    if (auto *editor = activeEditor()) {
        bool accepted = false;
        const auto line = QInputDialog::getInt(this, tr("Go to Line"), tr("Line number:"),
            editor->textCursor().blockNumber() + 1, 1, editor->blockCount(), 1, &accepted);
        if (accepted) editor->goTo(line, 1);
    }
}

void MainWindow::handleWorkspaceCommand(const QString &command) {
    workspacePanel_->setFeedback({});
    if (command == u"help") {
        workspacePanel_->setFeedback(tr("Commands: run, run file, output, clear, open file, open folder, new project, stop.\nF5 runs code; Shift+F5 stops it."));
    } else if (command == u"output") {
        outputAction_->setChecked(true);
    } else if (command == u"clear") {
        output_->clear();
        workspacePanel_->setFeedback(tr("Output cleared."));
    } else {
        QAction *action = nullptr;
        if (command == u"run") action = runAction_;
        else if (command == u"run file") action = runFileAction_;
        else if (command == u"open file") action = openFileAction_;
        else if (command == u"open folder") action = openFolderAction_;
        else if (command == u"new project") action = newProjectAction_;
        else if (command == u"stop") action = stopAction_;
        if (action && action->isEnabled()) action->trigger();
        else workspacePanel_->setFeedback(action ? tr("That action is not available right now.") :
                                                   tr("Unknown command. Type help to see available commands."));
    }
}

void MainWindow::clearRunOutput(bool isProject) {
    output_->clear();
    input_->clear();
    outputAction_->setChecked(true);
    workspacePanel_->buildStarted(isProject);
}

void MainWindow::runWorkspace(bool debug) {
    if (runner_.state() != BuildRunner::State::Idle) return;
    if (!hasCMakeProject()) {
        runActiveFile(debug);
        return;
    }
    const QDir project(projectPath_);
    for (int i = 0; i < tabs_->count(); ++i) {
        auto *editor = static_cast<Editor *>(tabs_->widget(i));
        if (editor->path().isEmpty() || !editor->document()->isModified()) continue;
        const auto relative = project.relativeFilePath(editor->path());
        if (QDir::isRelativePath(relative) && relative != u".." && !relative.startsWith(u"../") && !save(editor)) return;
    }
    runDirectory_ = projectPath_;
    runBuildDirectory_ = CMakeProject::buildDirectory(projectPath_);
    clearRunOutput(true);
    debugRunRequested_ = debug;
    if (debug) debugStatus_->setText(tr("Building for debugging…"));
    runner_.startProject(projectPath_, debug, breakpoints_);
}

void MainWindow::runActiveFile(bool debug) {
    auto *editor = activeEditor();
    if (!editor || runner_.state() != BuildRunner::State::Idle) return;
    if ((editor->path().isEmpty() || editor->document()->isModified()) && !save(editor)) return;
    if (!isCppSource(editor->path())) {
        statusMessage_->setText(tr("Run requires a .cpp, .cc, .cxx, or .c++ file."));
        return;
    }
    runDirectory_ = QFileInfo(editor->path()).absolutePath();
    runBuildDirectory_.clear();
    clearRunOutput(false);
    debugRunRequested_ = debug;
    if (debug) debugStatus_->setText(tr("Building for debugging…"));
    runner_.start(editor->path(), debug, breakpoints_);
}

void MainWindow::toggleBreakpoint() {
    auto *editor = activeEditor();
    if (!editor || editor->path().isEmpty()) return;
    const auto path = editor->path();
    const int line = editor->textCursor().blockNumber() + 1;
    auto &lines = breakpoints_[path];
    if (!lines.remove(line)) lines.insert(line);
    if (lines.isEmpty()) breakpoints_.remove(path);
    editor->setBreakpoints(breakpoints_.value(path));
    updateBreakpoints();
    if (runner_.debugging()) statusMessage_->setText(tr("Breakpoint change applies to the next debug session."));
}

void MainWindow::updateBreakpoints() {
    debugBreakpoints_->clear();
    for (auto it = breakpoints_.cbegin(); it != breakpoints_.cend(); ++it) {
        auto lines = it.value().values();
        std::sort(lines.begin(), lines.end());
        for (int line : lines) {
            auto *item = new QListWidgetItem(QStringLiteral("%1:%2").arg(QFileInfo(it.key()).fileName()).arg(line), debugBreakpoints_);
            item->setToolTip(QDir::toNativeSeparators(it.key()));
            item->setData(Qt::UserRole, it.key());
            item->setData(Qt::UserRole + 1, line);
        }
    }
}

void MainWindow::showGitDiff(const QString &text) {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Git Diff"));
    dialog.resize(780, 520);
    auto *layout = new QVBoxLayout(&dialog);
    auto *diff = new QPlainTextEdit(text);
    diff->setReadOnly(true);
    diff->setLineWrapMode(QPlainTextEdit::NoWrap);
    diff->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    layout->addWidget(diff);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.exec();
}

void MainWindow::closeEvent(QCloseEvent *event) {
    for (int i = 0; i < tabs_->count(); ++i) {
        if (!confirmClose(static_cast<Editor *>(tabs_->widget(i)))) {
            event->ignore();
            return;
        }
    }
    if (runner_.state() != BuildRunner::State::Idle) {
        if (QMessageBox::question(this, tr("Process still active"), tr("Stop the current process and close Bond?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
            event->ignore();
            return;
        }
        runner_.stop();
    }
    event->accept();
}
