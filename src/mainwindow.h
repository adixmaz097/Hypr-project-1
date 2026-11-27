#pragma once

#include "buildrunner.h"
#include <QMainWindow>

class QAction;
class Editor;
class SearchView;
class GitView;
class QListWidget;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QMenu;
class OutputPane;
class QPushButton;
class QStackedWidget;
class QTabWidget;
class QTreeView;
class WorkspacePanel;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    Editor *activeEditor() const;
    Editor *addEditor(const QString &path, const QString &text = {});
    Editor *openPath(const QString &path);
    void newProject();
    void openFolder();
    void setProjectFolder(const QString &path);
    bool hasCMakeProject() const;
    void openFile();
    bool save(Editor *editor, bool choosePath = false);
    bool confirmClose(Editor *editor);
    void refreshTab(Editor *editor);
    void refreshUi();
    void runWorkspace(bool debug = false);
    void runActiveFile(bool debug = false);
    void toggleBreakpoint();
    void updateBreakpoints();
    void showGitDiff(const QString &text);
    void clearRunOutput(bool isProject);
    QAction *addEditorAction(QMenu *menu, const QString &text, const QKeySequence &shortcut, void (MainWindow::*handler)());
    void showSettings();
    void setEditorAppearance(int fontSize, bool lineNumbers);
    void findText();
    void findNext();
    void findPrevious();
    void findFromCursor(bool backwards);
    void replaceText();
    void selectLine();
    void clearSelection();
    void goToLine();
    void handleWorkspaceCommand(const QString &command);

    QTabWidget *tabs_;
    QFileSystemModel *fileModel_;
    QStackedWidget *projectStack_;
    QTreeView *tree_;
    OutputPane *output_;
    QLineEdit *input_;
    QPushButton *eofButton_;
    QLabel *projectLabel_;
    QLabel *openEditorLabel_;
    QLabel *statusMessage_;
    QLabel *cursorLabel_;
    QLabel *languageLabel_;
    SearchView *searchView_;
    GitView *gitView_;
    QAction *debugAction_;
    QAction *debugPanelAction_;
    QAction *breakpointAction_;
    QList<QAction *> debugStepActions_;
    QLabel *debugStatus_;
    QListWidget *debugBreakpoints_;
    BuildRunner::Breakpoints breakpoints_;
    QAction *openFileAction_;
    QAction *openFolderAction_;
    QAction *newProjectAction_;
    QAction *outputAction_;
    WorkspacePanel *workspacePanel_;
    QAction *saveAction_;
    QAction *saveAsAction_;
    QAction *runAction_;
    QAction *runFileAction_;
    QAction *stopAction_;
    QAction *closeAction_;
    QAction *lineNumbersAction_ = nullptr;
    QList<QAction *> editorActions_;
    int editorFontSize_ = 13;
    bool showLineNumbers_ = true;
    QString searchText_;
    BuildRunner runner_;
    QString projectPath_;
    QString runDirectory_;
    QString runBuildDirectory_;
    bool inputClosed_ = true;
    bool debugRunRequested_ = false;
};
