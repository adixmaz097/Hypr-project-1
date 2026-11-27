#include "workspacechrome.h"

#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

QIcon Chrome::brandIcon() {
    return QIcon(QStringLiteral(":/bond/logo.png"));
}

QIcon Chrome::icon(Glyph glyph, const QColor &color) {
    QPixmap image(48, 48);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2, 2);
    p.setPen(QPen(color, 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    auto path = [&](std::initializer_list<QPointF> points, bool closed = false, bool filled = false) {
        QPainterPath shape(*points.begin());
        for (auto it = points.begin() + 1; it != points.end(); ++it) shape.lineTo(*it);
        if (closed) shape.closeSubpath();
        if (filled) p.fillPath(shape, color); else p.drawPath(shape);
    };
    auto box = [&](qreal x, qreal y, qreal w, qreal h, qreal r = 2) { p.drawRoundedRect(QRectF(x, y, w, h), r, r); };
    switch (glyph) {
    case Glyph::Files:
        box(7, 6, 13, 14); path({{4,17},{4,4},{16,4}}); path({{10,10},{16,10}}); break;
    case Glyph::Search:
        p.drawEllipse(QRectF(4,4,11,11)); path({{13.5,13.5},{20.5,20.5}}); break;
    case Glyph::Branch:
        p.drawEllipse(QRectF(4,3,5.5,5.5)); p.drawEllipse(QRectF(4,15.5,5.5,5.5)); p.drawEllipse(QRectF(15,6,5.5,5.5));
        path({{6.75,8.5},{6.75,15.5}});
        { QPainterPath branch(QPointF(6.75,15.5)); branch.cubicTo(7,11.5,17.75,17,17.75,11.5); p.drawPath(branch); } break;
    case Glyph::Debug:
        path({{5,13},{5,3.5},{20.5,12},{13.5,16}}, false);
        p.drawEllipse(QRectF(4.8,14,6.4,6.5)); path({{8,15},{8,19.5}});
        path({{3,14},{5.4,15.5}}); path({{12.9,14},{10.5,15.5}});
        path({{2.5,18},{4.7,18}}); path({{11.3,18},{13.5,18}}); break;
    case Glyph::Extensions:
        box(3.5,5,6.5,6.5,.8); box(3.5,14,6.5,6.5,.8); box(12.5,14,6.5,6.5,.8);
        path({{16,2.5},{21,7.5},{16,12.5},{11,7.5}}, true); break;
    case Glyph::Folder:
        path({{3.5,7},{9,7},{11,9},{20.5,9},{20.5,18.5},{3.5,18.5}}, true); break;
    case Glyph::File: case Glyph::Cpp: case Glyph::Header:
        path({{6,3.5},{14,3.5},{18,7.5},{18,20},{6,20}}, true);
        path({{14,4},{14,8},{17.5,8}});
        if (glyph == Glyph::Cpp) { path({{10.5,12},{8.5,14},{10.5,16}}); path({{13.5,12},{15.5,14},{13.5,16}}); }
        if (glyph == Glyph::Header) { path({{9.5,12},{14.5,12}}); path({{9.5,15},{13,15}}); }
        break;
    case Glyph::Plus:
        path({{6,12},{18,12}}); path({{12,6},{12,18}}); break;
    case Glyph::Save:
        path({{4.5,4.5},{16.5,4.5},{19.5,7.5},{19.5,19.5},{4.5,19.5}}, true);
        path({{8,4.5},{8,9},{15,9},{15,4.5}}); path({{8,19},{8,13},{16,13},{16,19}}); break;
    case Glyph::Terminal:
        box(3,5,18,14); path({{7,9},{10,12},{7,15}}); path({{12,15},{17,15}}); break;
    case Glyph::Run: path({{7.5,4.5},{20,12},{7.5,19.5}}, true, true); break;
    case Glyph::Stop: box(6,6,12,12,2.5); break;
    case Glyph::Panel:
        box(3,5,18,14); path({{14,5.5},{14,18.5}}); path({{17,9},{18,9}}); path({{17,12},{18,12}}); break;
    case Glyph::Help:
        p.drawEllipse(QRectF(4,4,16,16));
        p.drawArc(QRectF(9.2,7.5,5.5,5.2), -60 * 16, 230 * 16);
        path({{12,12.7},{12,14}}); p.drawPoint(QPointF(12,16.6)); break;
    case Glyph::Gear:
        p.drawEllipse(QRectF(6,6,12,12)); p.drawEllipse(QRectF(10,10,4,4));
        for (int i = 0; i < 8; ++i) { p.drawLine(QPointF(12,4), QPointF(12,6)); p.translate(12,12); p.rotate(45); p.translate(-12,-12); }
        break;
    case Glyph::Chevron: path({{7,10},{12,15},{17,10}}); break;
    case Glyph::Close: path({{7,7},{17,17}}); path({{17,7},{7,17}}); break;
    case Glyph::Arrow: path({{5,12},{18,12}}); path({{13,7},{18,12},{13,17}}); break;
    case Glyph::Spark: {
        QPainterPath shape(QPointF(12,1));
        shape.quadTo(14,10,23,12); shape.quadTo(14,14,12,23);
        shape.quadTo(10,14,1,12); shape.quadTo(10,10,12,1);
        p.fillPath(shape, color); break;
    }
    case Glyph::Check: path({{6,12},{10,16},{18,8}}); break;
    case Glyph::Circle: p.drawEllipse(QRectF(7.5,7.5,9,9)); break;
    case Glyph::Warning: path({{12,4},{21,19},{3,19}}, true); path({{12,9},{12,13}}); p.drawPoint(QPointF(12,16)); break;
    }
    p.end();
    image.setDevicePixelRatio(2);
    return QIcon(image);
}

namespace {
QLabel *text(const QString &value, const char *name) {
    auto *label = new QLabel(value);
    label->setObjectName(QString::fromLatin1(name));
    label->setTextFormat(Qt::PlainText);
    return label;
}
}

WorkspacePanel::WorkspacePanel(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("workspacePanel"));
    setAttribute(Qt::WA_StyledBackground);
    setMinimumWidth(260);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *head = new QWidget;
    head->setObjectName(QStringLiteral("workspaceHeader"));
    auto *headLayout = new QHBoxLayout(head);
    headLayout->setContentsMargins(16, 0, 10, 0);
    headLayout->setSpacing(8);
    head->setFixedHeight(44);
    auto *orb = new QLabel;
    orb->setPixmap(Chrome::brandIcon().pixmap(20, 20));
    orb->setToolTip(tr("Bond IDE"));
    headLayout->addWidget(orb);
    headLayout->addWidget(text(tr("Workspace"), "workspaceHeaderTitle"));
    headLayout->addStretch();
    auto *close = new QToolButton;
    close->setObjectName(QStringLiteral("iconButton"));
    close->setIcon(Chrome::icon(Chrome::Glyph::Close));
    close->setToolTip(tr("Hide workspace panel"));
    close->setAccessibleName(close->toolTip());
    connect(close, &QToolButton::clicked, this, &WorkspacePanel::closeRequested);
    headLayout->addWidget(close);
    outer->addWidget(head);

    auto *scroll = new QScrollArea;
    scroll->setObjectName(QStringLiteral("workspaceScroll"));
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *details = new QWidget;
    details->setObjectName(QStringLiteral("workspaceDetails"));
    auto *body = new QVBoxLayout(details);
    body->setContentsMargins(19, 20, 18, 12);
    body->setSpacing(9);
    body->addWidget(text(tr("WORKSPACE BRIEF"), "sectionCaption"));
    contextTitle_ = text({}, "workspaceTitle");
    contextTitle_->setWordWrap(true);
    body->addWidget(contextTitle_);
    contextDescription_ = text({}, "workspaceBody");
    contextDescription_->setWordWrap(true);
    body->addWidget(contextDescription_);
    body->addSpacing(11);
    body->addWidget(text(tr("Checklist"), "workspaceSubtitle"));
    auto makeCheck = [&](const QString &value) {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        auto *mark = new QLabel;
        mark->setFixedSize(15, 15);
        row->addWidget(mark);
        auto *description = text(value, "workspaceBody");
        description->setWordWrap(true);
        row->addWidget(description, 1);
        body->addLayout(row);
        return mark;
    };
    projectCheck_ = makeCheck(tr("Open or create a CMake project"));
    editorCheck_ = makeCheck(tr("Open a file in the editor"));
    buildCheck_ = makeCheck(tr("Build and run your code"));
    buildCheck_->setPixmap(Chrome::icon(Chrome::Glyph::Circle).pixmap(14, 14));
    body->addSpacing(7);
    auto *rule = new QFrame;
    rule->setObjectName(QStringLiteral("sectionRule"));
    rule->setFixedHeight(1);
    body->addWidget(rule);
    body->addSpacing(5);
    body->addWidget(text(tr("ACTIVITY"), "sectionCaption"));
    activity_ = new QVBoxLayout;
    activity_->setSpacing(10);
    body->addLayout(activity_);
    body->addStretch();
    scroll->setWidget(details);
    scroll->viewport()->setObjectName(QStringLiteral("workspaceViewport"));
    scroll->viewport()->setAutoFillBackground(false);
    details->setAutoFillBackground(false);
    outer->addWidget(scroll, 1);
    addActivity(tr("Workspace ready"), tr("Open a folder or try the C++ starter."), QColor("#8ba58d"));

    auto *bottom = new QVBoxLayout;
    bottom->setContentsMargins(14, 3, 14, 8);
    bottom->setSpacing(7);
    auto *accentRow = new QHBoxLayout;
    accentRow->addStretch();
    auto *accent = new QLabel;
    accent->setPixmap(Chrome::icon(Chrome::Glyph::Spark, QColor("#625c62")).pixmap(36, 36));
    accentRow->addWidget(accent);
    accentRow->addSpacing(27);
    bottom->addLayout(accentRow);
    feedback_ = text({}, "workspaceBody");
    feedback_->setWordWrap(true);
    feedback_->hide();
    bottom->addWidget(feedback_);
    auto *composer = new QWidget;
    composer->setObjectName(QStringLiteral("commandBox"));
    auto *compose = new QVBoxLayout(composer);
    compose->setContentsMargins(10, 7, 8, 7);
    compose->setSpacing(2);
    command_ = new QLineEdit;
    command_->setObjectName(QStringLiteral("commandInput"));
    command_->setPlaceholderText(tr("Type a workspace command…"));
    command_->setAccessibleName(tr("Local workspace command"));
    compose->addWidget(command_);
    auto *commandFooter = new QHBoxLayout;
    auto *prompt = new QLabel;
    prompt->setPixmap(Chrome::icon(Chrome::Glyph::Terminal).pixmap(13, 13));
    commandFooter->addWidget(prompt);
    commandFooter->addWidget(text(tr("Local commands"), "workspaceFootnote"));
    commandFooter->addStretch();
    auto *send = new QToolButton;
    send->setObjectName(QStringLiteral("commandSend"));
    send->setIcon(Chrome::icon(Chrome::Glyph::Arrow));
    send->setToolTip(tr("Run command"));
    send->setAccessibleName(send->toolTip());
    commandFooter->addWidget(send);
    compose->addLayout(commandFooter);
    bottom->addWidget(composer);
    auto *foot = new QHBoxLayout;
    connection_ = text(tr("●  Local workspace"), "workspaceConnection");
    foot->addWidget(connection_);
    foot->addStretch();
    foot->addWidget(text(tr("C++  /  CMake"), "workspaceFootnote"));
    bottom->addLayout(foot);
    outer->addLayout(bottom);
    connect(command_, &QLineEdit::returnPressed, this, &WorkspacePanel::submit);
    connect(send, &QToolButton::clicked, this, &WorkspacePanel::submit);
    setContext(false, true);
}

void WorkspacePanel::setContext(bool isProject, bool hasFile) {
    if (hasContext_ && isProject == isProject_ && hasFile == hasFile_) return;
    hasContext_ = true;
    isProject_ = isProject;
    hasFile_ = hasFile;
    const auto mark = [](bool done) {
        return Chrome::icon(done ? Chrome::Glyph::Check : Chrome::Glyph::Circle,
                            QColor(done ? "#95b99a" : "#7c7975")).pixmap(14, 14);
    };
    projectCheck_->setPixmap(mark(isProject));
    editorCheck_->setPixmap(mark(hasFile));
    contextTitle_->setText(isProject ? tr("CMake workspace") : tr("Get started with Bond"));
    contextDescription_->setText(isProject ? tr("Edit your project files and press F5 to build and run a CMake target. Build results appear here and in Output.") :
        tr("Run a C++ file with F5, or open a CMake folder to build a complete project. This panel keeps track of what runs."));
}

void WorkspacePanel::buildStarted(bool isProject) {
    buildCheck_->setPixmap(Chrome::icon(Chrome::Glyph::Circle, QColor("#c9a76f")).pixmap(14, 14));
    connection_->setText(tr("●  Build active"));
    addActivity(isProject ? tr("Project run requested") : tr("File run requested"), tr("Follow the build in Output."), QColor("#c9a76f"));
}

void WorkspacePanel::buildFinished(bool success, const QString &summary) {
    const QColor color(success ? "#95b99a" : "#dd9990");
    buildCheck_->setPixmap(Chrome::icon(success ? Chrome::Glyph::Check : Chrome::Glyph::Warning, color).pixmap(14, 14));
    connection_->setText(tr("●  Local workspace"));
    addActivity(success ? tr("Run complete") : tr("Run ended"), summary, color);
}

void WorkspacePanel::setFeedback(const QString &value) {
    feedback_->setText(value);
    feedback_->setVisible(!value.isEmpty());
}

void WorkspacePanel::addActivity(const QString &title, const QString &description, const QColor &color) {
    auto *entry = new QWidget;
    auto *row = new QHBoxLayout(entry);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    auto *dot = text(QStringLiteral("●"), "activityDot");
    dot->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
    row->addWidget(dot, 0, Qt::AlignTop);
    auto *words = new QVBoxLayout;
    words->setSpacing(2);
    auto *heading = text(title, "activityTitle");
    heading->setWordWrap(true);
    words->addWidget(heading);
    auto *detail = text(description, "workspaceFootnote");
    detail->setWordWrap(true);
    words->addWidget(detail);
    row->addLayout(words, 1);
    activity_->addWidget(entry);
    if (activity_->count() > 5) {
        auto *item = activity_->takeAt(0);
        item->widget()->deleteLater();
        delete item;
    }
}

void WorkspacePanel::submit() {
    const auto input = command_->text().trimmed().toLower();
    if (input.isEmpty()) return;
    command_->clear();
    emit commandRequested(input);
}
