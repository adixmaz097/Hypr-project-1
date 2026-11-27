#pragma once

#include <QPlainTextEdit>
#include <QSet>
#include <QSyntaxHighlighter>
#include <QRegularExpression>

class Editor final : public QPlainTextEdit {
public:
    explicit Editor(QWidget *parent = nullptr);
    void setPath(const QString &path);
    QString path() const { return path_; }
    void goTo(int line, int column);
    void setBreakpoints(const QSet<int> &lines);
    void setAppearance(int fontSize, bool showLineNumbers);
    int gutterWidth() const;
    void drawGutter(QPaintEvent *event);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void updateGutterWidth();
    void highlightCurrentLine();

    QWidget *gutter_;
    QSyntaxHighlighter *highlighter_ = nullptr;
    QString path_;
    QSet<int> breakpoints_;
    bool showLineNumbers_ = true;
};

class OutputPane final : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit OutputPane(QWidget *parent = nullptr);
    void appendOutput(const QString &text, const QColor &color);

signals:
    void diagnosticActivated(const QString &path, int line, int column);

protected:
    void mouseDoubleClickEvent(QMouseEvent *event) override;
};
