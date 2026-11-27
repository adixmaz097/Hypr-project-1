#include "editor.h"

#include <QFileInfo>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>

namespace {
class Gutter final : public QWidget {
public:
    explicit Gutter(Editor *editor) : QWidget(editor), editor_(editor) {}
protected:
    void paintEvent(QPaintEvent *event) override { editor_->drawGutter(event); }
private:
    Editor *editor_;
};

QTextCharFormat syntaxColor(const char *hex) {
    QTextCharFormat style;
    style.setForeground(QColor(QString::fromLatin1(hex)));
    return style;
}

class CppHighlighter final : public QSyntaxHighlighter {
public:
    explicit CppHighlighter(QTextDocument *document) : QSyntaxHighlighter(document) {}
protected:
    void highlightBlock(const QString &line) override {
        setCurrentBlockState(0);
        qsizetype pos = 0;
        if (previousBlockState() == 1) {
            const auto end = line.indexOf(QStringLiteral("*/"));
            pos = end < 0 ? line.size() : end + 2;
            setFormat(0, int(pos), comment_);
            if (end < 0) {
                setCurrentBlockState(1);
                return;
            }
        }
        while (pos < line.size()) {
            const auto match = tokens_.match(line, pos);
            if (!match.hasMatch()) break;
            const auto start = match.capturedStart();
            pos = match.capturedEnd();
            const auto token = match.capturedView();
            if (token == u"/*") {
                const auto end = line.indexOf(QStringLiteral("*/"), pos);
                pos = end < 0 ? line.size() : end + 2;
                if (end < 0) setCurrentBlockState(1);
                setFormat(int(start), int(pos - start), comment_);
            } else if (token.startsWith(u"//")) {
                setFormat(int(start), int(pos - start), comment_);
            } else if (token.startsWith(u'"') || token.startsWith(u'\'')) {
                setFormat(int(start), int(pos - start), string_);
            } else if (token.startsWith(u'#')) {
                setFormat(int(start), int(pos - start), directive_);
            } else if (token.front().isDigit()) {
                setFormat(int(start), int(pos - start), number_);
            } else {
                setFormat(int(start), int(pos - start), keyword_);
            }
        }
    }
private:
    const QTextCharFormat comment_ = syntaxColor("#8792a8");
    const QTextCharFormat string_ = syntaxColor("#a7dfad");
    const QTextCharFormat directive_ = syntaxColor("#76d9fb");
    const QTextCharFormat number_ = syntaxColor("#ffc494");
    const QTextCharFormat keyword_ = syntaxColor("#c7a8ff");
    const QRegularExpression tokens_{QStringLiteral(
        R"rx(//.*|/\*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|#\s*[A-Za-z_]\w*|\b(?:0[xX][0-9a-fA-F]+|\d+(?:\.\d+)?)\b|\b(?:alignas|auto|bool|break|case|catch|char|class|const|constexpr|continue|default|delete|do|double|else|enum|explicit|false|float|for|friend|if|inline|int|long|namespace|new|noexcept|nullptr|operator|private|protected|public|return|short|signed|sizeof|static|struct|switch|template|this|throw|true|try|typedef|typename|union|unsigned|using|virtual|void|volatile|while)\b)rx")};
};
} // namespace

Editor::Editor(QWidget *parent) : QPlainTextEdit(parent), gutter_(new Gutter(this)) {
    setObjectName(QStringLiteral("editor"));
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setFrameStyle(QFrame::NoFrame);
    document()->setDocumentMargin(12);
    connect(this, &QPlainTextEdit::blockCountChanged, this, &Editor::updateGutterWidth);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &Editor::highlightCurrentLine);
    connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect &rect, int dy) {
        if (dy) gutter_->scroll(0, dy);
        else gutter_->update(0, rect.y(), gutter_->width(), rect.height());
        if (rect.contains(viewport()->rect())) updateGutterWidth();
    });
    updateGutterWidth();
    highlightCurrentLine();
}

void Editor::setPath(const QString &path) {
    path_ = path;
    const auto suffix = QFileInfo(path).suffix().toLower();
    const bool cpp = path.isEmpty() || QStringList{QStringLiteral("c"), QStringLiteral("cpp"), QStringLiteral("cc"),
        QStringLiteral("cxx"), QStringLiteral("c++"), QStringLiteral("h"), QStringLiteral("hpp"),
        QStringLiteral("hh"), QStringLiteral("hxx"), QStringLiteral("ipp"), QStringLiteral("tpp")}.contains(suffix);
    if (cpp && !highlighter_) highlighter_ = new CppHighlighter(document());
    if (!cpp && highlighter_) {
        delete highlighter_;
        highlighter_ = nullptr;
    }
}

int Editor::gutterWidth() const {
    return 20 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * qMax(2, int(QString::number(blockCount()).size()));
}

void Editor::updateGutterWidth() {
    setViewportMargins(gutterWidth(), 0, 0, 0);
    const auto area = contentsRect();
    gutter_->setGeometry(area.x(), area.y(), gutterWidth(), area.height());
}

void Editor::resizeEvent(QResizeEvent *event) {
    QPlainTextEdit::resizeEvent(event);
    updateGutterWidth();
}

void Editor::drawGutter(QPaintEvent *event) {
    QPainter painter(gutter_);
    painter.fillRect(event->rect(), QColor(QStringLiteral("#101621")));
    painter.setFont(font());
    const auto active = textCursor().blockNumber();
    for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
        const int top = qRound(blockBoundingGeometry(block).top() + contentOffset().y());
        if (top > event->rect().bottom()) break;
        if (block.isVisible() && top + blockBoundingRect(block).height() >= event->rect().top()) {
            painter.setPen(QColor(block.blockNumber() == active ? QStringLiteral("#a4b5cc") : QStringLiteral("#74849d")));
            painter.drawText(0, top, gutter_->width() - 9, fontMetrics().height(),
                             Qt::AlignRight, QString::number(block.blockNumber() + 1));
        }
    }
}

void Editor::highlightCurrentLine() {
    QTextEdit::ExtraSelection selection;
    selection.format.setBackground(QColor(QStringLiteral("#182234")));
    selection.format.setProperty(QTextFormat::FullWidthSelection, true);
    selection.cursor = textCursor();
    selection.cursor.clearSelection();
    setExtraSelections({selection});
    gutter_->update();
}

void Editor::goTo(int line, int column) {
    if (line < 1 || line > blockCount()) return;
    const auto block = document()->findBlockByNumber(line - 1);
    QTextCursor cursor(block);
    cursor.setPosition(block.position() + qBound(0, column - 1, block.length() - 1));
    setTextCursor(cursor);
    centerCursor();
    setFocus();
}

void Editor::keyPressEvent(QKeyEvent *event) {
    auto cursor = textCursor();
    if (event->modifiers() == Qt::NoModifier && !cursor.hasSelection() && !isReadOnly()) {
        if (event->key() == Qt::Key_Tab) {
            insertPlainText(QString(4 - cursor.positionInBlock() % 4, QLatin1Char(' ')));
            return;
        }
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            const auto prefix = cursor.block().text().left(cursor.positionInBlock());
            qsizetype indentation = 0;
            while (indentation < prefix.size() && (prefix[indentation] == u' ' || prefix[indentation] == u'\t'))
                ++indentation;
            const auto extra = prefix.trimmed().endsWith(u'{') ? QStringLiteral("    ") : QString();
            insertPlainText(QStringLiteral("\n") + prefix.left(indentation) + extra);
            return;
        }
    }
    QPlainTextEdit::keyPressEvent(event);
}

OutputPane::OutputPane(QWidget *parent) : QPlainTextEdit(parent) {
    setObjectName(QStringLiteral("output"));
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setReadOnly(true);
    setFrameStyle(QFrame::NoFrame);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setMaximumBlockCount(5000);
    document()->setDocumentMargin(10);
}

void OutputPane::appendOutput(const QString &text, const QColor &color) {
    auto *scroll = verticalScrollBar();
    const bool following = scroll->value() == scroll->maximum();
    QTextCursor cursor(document());
    cursor.movePosition(QTextCursor::End);
    QTextCharFormat style;
    style.setForeground(color);
    cursor.insertText(text, style);
    if (following) scroll->setValue(scroll->maximum());
}

void OutputPane::mouseDoubleClickEvent(QMouseEvent *event) {
    static const QRegularExpression diagnostic(QStringLiteral(
        R"(^\s*(.+?):(\d+)(?::(\d+))?:\s*(?:fatal error|error|warning|note):)"));
    const auto match = diagnostic.match(cursorForPosition(event->pos()).block().text());
    if (match.hasMatch() && event->button() == Qt::LeftButton) {
        emit diagnosticActivated(match.captured(1), match.captured(2).toInt(), qMax(1, match.captured(3).toInt()));
        return;
    }
    QPlainTextEdit::mouseDoubleClickEvent(event);
}
