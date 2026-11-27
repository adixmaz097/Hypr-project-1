#include "mainwindow.h"
#include "editor.h"
#include "cmakeproject.h"

#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

namespace {
const QString starter = QStringLiteral(
    "#include <iostream>\n\n"
    "int main() {\n"
    "    std::cout << \"Hello from Bond!\\n\";\n"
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
    return widget;
}

QIcon bondIcon() {
    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#5ce4b1")));
    painter.drawRoundedRect(QRectF(0, 0, 64, 64), 15, 15);
    QFont font = painter.font();
    font.setPixelSize(41);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(QStringLiteral("#10221f")));
    painter.drawText(QRectF(0, 0, 64, 64), Qt::AlignCenter, QStringLiteral("B"));
    return QIcon(pixmap);
}

QToolButton *toolButton(QAction *action, const char *name = "") {
    auto *button = new QToolButton;
    button->setObjectName(QString::fromLatin1(name));
    button->setDefaultAction(action);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    return button;
}
} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setObjectName(QStringLiteral("bondWindow"));
    setWindowTitle(QStringLiteral("Bond"));
    setWindowIcon(bondIcon());
    resize(1120, 740);
    setMinimumSize(740, 520);

    auto makeAction = [this](const QString &text, const QKeySequence &shortcut, auto callback) {
        auto *action = new QAction(text, this);
        action->setShortcut(shortcut);
        addAction(action);
        connect(action, &QAction::triggered, this, callback);
        return action;
    };
    auto *newAction = makeAction(tr("New File"), QKeySequence::New, [this] { addEditor({}); });
    auto *newProjectAction = makeAction(tr("New C++ Project…"), {}, &MainWindow::newProject);
    auto *openAction = makeAction(tr("Open File…"), QKeySequence::Open, &MainWindow::openFile);
    auto *folderAction = makeAction(tr("Open Folder…"), QKeySequence(QStringLiteral("Ctrl+Shift+O")), &MainWindow::openFolder);
    saveAction_ = makeAction(tr("Save"), QKeySequence::Save, [this] { save(activeEditor()); });
    saveAsAction_ = makeAction(tr("Save As…"), QKeySequence::SaveAs, [this] { save(activeEditor(), true); });
    closeAction_ = makeAction(tr("Close Tab"), QKeySequence::Close, [this] {
        if (tabs_->currentIndex() >= 0) emit tabs_->tabCloseRequested(tabs_->currentIndex());
    });
    runAction_ = makeAction(tr("Run File"), QKeySequence(Qt::Key_F5), &MainWindow::runWorkspace);
    runFileAction_ = makeAction(tr("Run Current File"), QKeySequence(QStringLiteral("Ctrl+F5")), &MainWindow::runActiveFile);
    stopAction_ = makeAction(tr("Stop"), QKeySequence(QStringLiteral("Shift+F5")), [this] { runner_.stop(); });
    auto *fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addActions({newAction, newProjectAction, openAction, folderAction});
    fileMenu->addSeparator();
    fileMenu->addActions({saveAction_, saveAsAction_, closeAction_});
    auto *runMenu = menuBar()->addMenu(tr("&Run"));
    runMenu->addActions({runAction_, runFileAction_, stopAction_});

    auto *central = new QWidget;
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    setCentralWidget(central);

    auto *header = new QWidget;
    header->setObjectName(QStringLiteral("header"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(16, 10, 16, 10);
    headerLayout->setSpacing(9);
    auto *mark = new QLabel;
    mark->setPixmap(windowIcon().pixmap(30, 30));
    headerLayout->addWidget(mark);
    headerLayout->addWidget(label(QStringLiteral("Bond"), "brand"));
    headerLayout->addWidget(label(tr("C++ WORKSPACE"), "eyebrow"));
    headerLayout->addStretch();
    headerLayout->addWidget(toolButton(newProjectAction));
    headerLayout->addWidget(toolButton(folderAction));
    headerLayout->addWidget(toolButton(saveAction_));
    headerLayout->addSpacing(8);
    headerLayout->addWidget(toolButton(stopAction_));
    headerLayout->addWidget(toolButton(runAction_, "primary"));
    layout->addWidget(header);

    auto *workspace = new QSplitter(Qt::Horizontal);
    workspace->setChildrenCollapsible(false);
    layout->addWidget(workspace, 1);
    auto *sidebar = new QWidget;
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setMinimumWidth(175);
    auto *sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->setSpacing(0);
    auto *explorer = label(tr("EXPLORER"), "panelHeading");
    explorer->setContentsMargins(14, 10, 10, 9);
    sidebarLayout->addWidget(explorer);
    projectStack_ = new QStackedWidget;
    sidebarLayout->addWidget(projectStack_, 1);

    auto *empty = new QWidget;
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setContentsMargins(14, 17, 14, 0);
    emptyLayout->setSpacing(10);
    emptyLayout->addWidget(label(tr("No folder open"), "emptyTitle"));
    auto *emptyHint = label(tr("Open a folder to browse its files here."), "muted");
    emptyHint->setWordWrap(true);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addWidget(toolButton(folderAction), 0, Qt::AlignLeft);
    emptyLayout->addWidget(toolButton(newProjectAction), 0, Qt::AlignLeft);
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
    fileModel_->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    tree_ = new QTreeView;
    tree_->setObjectName(QStringLiteral("projectTree"));
    tree_->setModel(fileModel_);
    tree_->setHeaderHidden(true);
    tree_->setUniformRowHeights(true);
    for (int column = 1; column < fileModel_->columnCount(); ++column) tree_->hideColumn(column);
    connect(tree_, &QTreeView::activated, this, [this](const QModelIndex &index) {
        if (!fileModel_->isDir(index)) openPath(fileModel_->filePath(index));
    });
    openedLayout->addWidget(tree_, 1);
    projectStack_->addWidget(opened);
    workspace->addWidget(sidebar);

    auto *right = new QSplitter(Qt::Vertical);
    right->setChildrenCollapsible(false);
    workspace->addWidget(right);
    workspace->setStretchFactor(1, 1);
    workspace->setSizes({225, 895});

    auto *editorStack = new QStackedWidget;
    tabs_ = new QTabWidget;
    tabs_->setObjectName(QStringLiteral("editorTabs"));
    tabs_->setDocumentMode(true);
    tabs_->setTabsClosable(true);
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
    quickActions->addWidget(toolButton(openAction));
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
    consoleHeaderLayout->addWidget(clear);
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
    right->setSizes({490, 205});

    statusMessage_ = label(tr("Ready"));
    cursorLabel_ = label({});
    languageLabel_ = label({});
    statusBar()->addWidget(statusMessage_, 1);
    statusBar()->addPermanentWidget(languageLabel_);
    statusBar()->addPermanentWidget(cursorLabel_);
    statusBar()->setSizeGripEnabled(false);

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
        const auto color = stream == BuildRunner::Stream::Error ? "#ffaaa4" :
                           stream == BuildRunner::Stream::Info ? "#77dfb6" : "#d8e4f4";
        output_->appendOutput(text, QColor(QString::fromLatin1(color)));
    });
    connect(&runner_, &BuildRunner::stateChanged, this, [this](BuildRunner::State state) {
        switch (state) {
        case BuildRunner::State::Configuring: statusMessage_->setText(tr("Configuring CMake…")); break;
        case BuildRunner::State::ChoosingTarget: statusMessage_->setText(tr("Choosing a CMake target…")); break;
        case BuildRunner::State::Building: statusMessage_->setText(tr("Building…")); break;
        case BuildRunner::State::Running: statusMessage_->setText(tr("Running…")); inputClosed_ = false; break;
        case BuildRunner::State::Stopping: statusMessage_->setText(tr("Stopping…")); break;
        case BuildRunner::State::Idle: break;
        }
        refreshUi();
    });
    connect(&runner_, &BuildRunner::projectTargetsAvailable, this, [this](const QStringList &targets) {
        bool ok = false;
        const auto target = QInputDialog::getItem(this, tr("Run CMake Target"), tr("Executable target:"), targets, 0, false, &ok);
        runner_.selectProjectTarget(ok ? target : QString());
    });
    connect(&runner_, &BuildRunner::completed, this, [this](bool success, const QString &summary) {
        statusMessage_->setText(summary);
        output_->appendOutput(QStringLiteral("\n") + summary + QStringLiteral("\n"),
                              QColor(success ? QStringLiteral("#77dfb6") : QStringLiteral("#ffaaa4")));
    });

    output_->appendOutput(tr("Ready. Open a CMake project or save a C++ file, then press F5 to build and run.\n"), QColor(QStringLiteral("#8e9db3")));
    addEditor({}, starter);
}

Editor *MainWindow::activeEditor() const {
    return static_cast<Editor *>(tabs_->currentWidget());
}

Editor *MainWindow::addEditor(const QString &path, const QString &text) {
    auto *editor = new Editor;
    editor->setPath(path);
    editor->setPlainText(text);
    editor->document()->setModified(false);
    const int index = tabs_->addTab(editor, {});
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
    auto name = editor->path().isEmpty() ? tr("Untitled") : QFileInfo(editor->path()).fileName();
    if (editor->document()->isModified()) name.prepend(QStringLiteral("● "));
    tabs_->setTabText(index, name.replace(u'&', QStringLiteral("&&")));
    tabs_->setTabToolTip(index, QDir::toNativeSeparators(editor->path()));
    if (editor == activeEditor()) refreshUi();
}

void MainWindow::refreshUi() {
    const auto state = runner_.state();
    const auto *editor = activeEditor();
    const bool canRunFile = editor && (editor->path().isEmpty() || isCppSource(editor->path()));
    const bool project = hasCMakeProject();
    const bool idle = state == BuildRunner::State::Idle;
    runAction_->setText(project ? tr("Run Project") : tr("Run File"));
    runAction_->setToolTip(project ? tr("Save project files, build a CMake target, and run it (F5)") :
                                    tr("Build and run the current C++ file (F5)"));
    runAction_->setEnabled((project || canRunFile) && idle);
    runFileAction_->setEnabled(canRunFile && idle);
    stopAction_->setEnabled(state == BuildRunner::State::Configuring || state == BuildRunner::State::ChoosingTarget ||
                            state == BuildRunner::State::Building || state == BuildRunner::State::Running);
    saveAction_->setEnabled(editor);
    saveAsAction_->setEnabled(editor);
    closeAction_->setEnabled(editor);
    const bool canSend = state == BuildRunner::State::Running && !inputClosed_;
    input_->setEnabled(canSend);
    eofButton_->setEnabled(canSend);
    if (editor) {
        const auto cursor = editor->textCursor();
        cursorLabel_->setText(tr("Ln %1, Col %2").arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1));
        const auto suffix = QFileInfo(editor->path()).suffix().toLower();
        languageLabel_->setText(canRunFile ? QStringLiteral("C++17") :
            suffix.isEmpty() ? tr("Text") : suffix.toUpper());
        const auto name = editor->path().isEmpty() ? tr("Untitled") : QFileInfo(editor->path()).fileName();
        const auto title = QStringLiteral("%1%2 — Bond").arg(editor->document()->isModified() ? QStringLiteral("● ") : QString(), name);
        if (windowTitle() != title) setWindowTitle(title);
    } else {
        cursorLabel_->clear();
        languageLabel_->clear();
        setWindowTitle(QStringLiteral("Bond"));
    }
}

void MainWindow::clearRunOutput() {
    output_->clear();
    input_->clear();
}

void MainWindow::runWorkspace() {
    if (runner_.state() != BuildRunner::State::Idle) return;
    if (!hasCMakeProject()) {
        runActiveFile();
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
    clearRunOutput();
    runner_.startProject(projectPath_);
}

void MainWindow::runActiveFile() {
    auto *editor = activeEditor();
    if (!editor || runner_.state() != BuildRunner::State::Idle) return;
    if ((editor->path().isEmpty() || editor->document()->isModified()) && !save(editor)) return;
    if (!isCppSource(editor->path())) {
        statusMessage_->setText(tr("Run requires a .cpp, .cc, .cxx, or .c++ file."));
        return;
    }
    runDirectory_ = QFileInfo(editor->path()).absolutePath();
    runBuildDirectory_.clear();
    clearRunOutput();
    runner_.start(editor->path());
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
