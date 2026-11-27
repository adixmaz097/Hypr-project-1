#pragma once

#include <QColor>
#include <QIcon>
#include <QWidget>

class QLabel;
class QLineEdit;
class QVBoxLayout;

namespace Chrome {
enum class Glyph { Files, Search, Branch, Debug, Extensions, Folder, File, Cpp, Header, Plus, Save, Terminal, Run, Stop, Panel, Help, Gear,
                   Chevron, Close, Arrow, Spark, Check, Circle, Warning };
QIcon brandIcon();
QIcon icon(Glyph glyph, const QColor &color = QColor(QStringLiteral("#aaaaa7")));
}

class WorkspacePanel final : public QWidget {
    Q_OBJECT
public:
    explicit WorkspacePanel(QWidget *parent = nullptr);
    void setContext(bool isProject, bool hasFile);
    void buildStarted(bool isProject);
    void buildFinished(bool success, const QString &summary);
    void setFeedback(const QString &text);

signals:
    void commandRequested(const QString &command);
    void closeRequested();

private:
    void addActivity(const QString &title, const QString &description, const QColor &color);
    void submit();

    QLabel *contextTitle_;
    QLabel *contextDescription_;
    QLabel *projectCheck_;
    QLabel *editorCheck_;
    QLabel *buildCheck_;
    QLabel *feedback_;
    QLabel *connection_;
    QLineEdit *command_;
    QVBoxLayout *activity_;
    bool hasContext_ = false;
    bool isProject_ = false;
    bool hasFile_ = false;
};
