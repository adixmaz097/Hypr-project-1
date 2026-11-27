#include "activityviews.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QStringConverter>
#include <QVBoxLayout>

namespace {
QVBoxLayout *panel(QWidget *widget, const QString &name) {
    widget->setObjectName(QStringLiteral("activityView"));
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(9, 12, 9, 10);
    layout->setSpacing(7);
    auto *title = new QLabel(name);
    title->setObjectName(QStringLiteral("panelHeading"));
    layout->addWidget(title);
    return layout;
}

QLabel *description(QVBoxLayout *layout, const QString &text = {}) {
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setObjectName(QStringLiteral("muted"));
    layout->addWidget(label);
    return label;
}

QListWidget *list(QVBoxLayout *layout) {
    auto *widget = new QListWidget;
    widget->setTextElideMode(Qt::ElideRight);
    widget->setAlternatingRowColors(true);
    layout->addWidget(widget, 1);
    return widget;
}

void putPack(const QJsonObject &pack) {
    QSettings settings;
    settings.beginGroup(QStringLiteral("snippetPacks"));
    settings.setValue(pack.value(QStringLiteral("id")).toString(), QJsonDocument(pack).toJson(QJsonDocument::Compact));
}

QJsonObject starterPack() {
    return QJsonObject{
        {QStringLiteral("id"), QStringLiteral("bond.cpp-basics")},
        {QStringLiteral("name"), QStringLiteral("C++ Basics")},
        {QStringLiteral("enabled"), true},
        {QStringLiteral("snippets"), QJsonArray{
            QJsonObject{{QStringLiteral("name"), QStringLiteral("Main function")},
                        {QStringLiteral("body"), QStringLiteral("int main() {\n    return 0;\n}\n")}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("Range-based loop")},
                        {QStringLiteral("body"), QStringLiteral("for (const auto& item : items) {\n    // Use item here.\n}\n")}},
        }},
    };
}
} // namespace

SearchView::SearchView(QWidget *parent) : QWidget(parent) {
    setAccessibleName(tr("Search"));
    auto *layout = panel(this, tr("Search"));
    query_ = new QLineEdit;
    query_->setObjectName(QStringLiteral("projectSearchQuery"));
    query_->setPlaceholderText(tr("Search project files…"));
    query_->setAccessibleName(tr("Search text"));
    query_->setMaxLength(512);
    layout->addWidget(query_);
    matchCase_ = new QCheckBox(tr("Match case"));
    layout->addWidget(matchCase_);
    auto *button = new QPushButton(tr("Search"));
    layout->addWidget(button);
    status_ = description(layout, tr("Open a project folder to search its files."));
    results_ = list(layout);
    results_->setObjectName(QStringLiteral("projectSearchResults"));
    connect(button, &QPushButton::clicked, this, &SearchView::search);
    connect(query_, &QLineEdit::returnPressed, this, &SearchView::search);
    connect(results_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        emit resultActivated(item->data(Qt::UserRole).toString(), item->data(Qt::UserRole + 1).toInt(),
                             item->data(Qt::UserRole + 2).toInt());
    });
}

void SearchView::setRoot(const QString &path) {
    root_ = path;
    results_->clear();
    status_->setText(path.isEmpty() ? tr("Open a project folder to search its files.") : tr("Searches saved text files in this folder."));
}

void SearchView::search() {
    results_->clear();
    const auto term = query_->text();
    if (root_.isEmpty() || term.isEmpty()) {
        status_->setText(root_.isEmpty() ? tr("Open a project folder first.") : tr("Enter some text to find."));
        return;
    }
    const auto casing = matchCase_->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    const QDir root(root_);
    QStringList folders{root_};
    constexpr int maxResults = 400;
    constexpr int maxEntries = 5000;
    constexpr qint64 maxTotal = 16 * 1024 * 1024;
    constexpr qint64 maxFile = 512 * 1024;
    qint64 bytesRead = 0;
    int visited = 0;
    bool capped = false;
    while (!folders.isEmpty() && !capped) {
        QDirIterator entries(folders.takeLast(), QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        while (entries.hasNext()) {
            entries.next();
            const auto entry = entries.fileInfo();
            if (++visited > maxEntries || bytesRead >= maxTotal || results_->count() >= maxResults) { capped = true; break; }
            if (entry.isDir()) {
                const auto name = entry.fileName().toLower();
                if (name != u"node_modules" && name != u"build" && !name.startsWith(u"build-") && name != u".bond-build")
                    folders.append(entry.absoluteFilePath());
                continue;
            }
            if (!entry.isFile() || entry.size() > maxFile) continue;
            QFile file(entry.absoluteFilePath());
            if (!file.open(QIODevice::ReadOnly)) continue;
            const auto bytes = file.read(qMin(maxFile + 1, maxTotal - bytesRead));
            bytesRead += bytes.size();
            if (bytes.size() > maxFile || !file.atEnd() || bytes.contains('\0')) continue;
            QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
            const QString text = decoder(bytes);
            if (decoder.hasError()) continue;
            const auto relative = root.relativeFilePath(entry.absoluteFilePath());
            qsizetype start = 0;
            for (int line = 1; start < text.size(); ++line) {
                const auto next = text.indexOf(u'\n', start);
                const auto row = QStringView(text).mid(start, next < 0 ? text.size() - start : next - start);
                const auto column = row.indexOf(term, 0, casing);
                if (column >= 0) {
                    auto *item = new QListWidgetItem(QStringLiteral("%1:%2  %3").arg(relative).arg(line)
                        .arg(row.mid(column, 100).trimmed().toString()), results_);
                    item->setToolTip(QStringLiteral("%1:%2  %3").arg(relative).arg(line).arg(row.left(250).trimmed().toString()));
                    item->setData(Qt::UserRole, entry.absoluteFilePath());
                    item->setData(Qt::UserRole + 1, line);
                    item->setData(Qt::UserRole + 2, column + 1);
                    if (results_->count() >= maxResults) { capped = true; break; }
                }
                if (next < 0) break;
                start = next + 1;
            }
            if (capped) break;
        }
    }
    status_->setText(capped ? tr("%1 matching lines (search limit reached).").arg(results_->count()) :
                              tr("%n matching line(s).", nullptr, results_->count()));
}

GitView::GitView(QWidget *parent) : QWidget(parent), process_(new QProcess(this)) {
    auto *layout = panel(this, tr("Source Control"));
    refresh_ = new QPushButton(tr("Refresh Changes"));
    layout->addWidget(refresh_);
    status_ = description(layout, tr("Open a Git project folder."));
    changes_ = list(layout);
    changes_->setObjectName(QStringLiteral("gitChanges"));
    auto *buttons = new QHBoxLayout;
    stage_ = new QPushButton(tr("Stage"));
    stage_->setObjectName(QStringLiteral("gitStage"));
    unstage_ = new QPushButton(tr("Unstage"));
    unstage_->setObjectName(QStringLiteral("gitUnstage"));
    buttons->addWidget(stage_);
    buttons->addWidget(unstage_);
    layout->addLayout(buttons);
    commit_ = new QPushButton(tr("Commit Staged…"));
    layout->addWidget(commit_);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    // Use locale-independent Git diagnostics when detecting a repository.
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process_->setProcessEnvironment(env);
    connect(refresh_, &QPushButton::clicked, this, &GitView::refresh);
    connect(changes_, &QListWidget::currentItemChanged, this, &GitView::updateButtons);
    connect(changes_, &QListWidget::itemActivated, this, &GitView::showDiff);
    connect(stage_, &QPushButton::clicked, this, [this] {
        if (auto *item = changes_->currentItem())
            git(Job::Stage, repository_, {QStringLiteral("add"), QStringLiteral("--"), item->data(Qt::UserRole).toString()});
    });
    connect(unstage_, &QPushButton::clicked, this, [this] {
        if (auto *item = changes_->currentItem())
            git(Job::Unstage, repository_, {QStringLiteral("reset"), QStringLiteral("--quiet"), QStringLiteral("--"),
                                           item->data(Qt::UserRole).toString()});
    });
    connect(commit_, &QPushButton::clicked, this, &GitView::commit);
    connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            if (!rootChanged_) status_->setText(process_->errorString());
            rootChanged_ = false;
            updateButtons();
        }
    });
    connect(process_, &QProcess::stateChanged, this, &GitView::updateButtons);
    connect(process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
        const auto out = process_->readAllStandardOutput();
        const auto error = QString::fromUtf8(process_->readAllStandardError()).trimmed();
        if (rootChanged_) {
            rootChanged_ = false;
            updateButtons();
            if (isVisible()) refresh();
            return;
        }
        if (exit != QProcess::NormalExit || code != 0) {
            if (job_ == Job::Locate) { repository_.clear(); changes_->clear(); }
            status_->setText(job_ == Job::Locate ? tr("This folder is not a Git repository.") : error.left(550));
        } else if (job_ == Job::Locate) {
            repository_ = QString::fromUtf8(out).trimmed();
            if (!repository_.isEmpty()) git(Job::Status, repository_, {QStringLiteral("status"), QStringLiteral("--porcelain=v1"),
                                              QStringLiteral("-z"), QStringLiteral("--untracked-files=all")});
        } else if (job_ == Job::Status) {
            showChanges(out);
        } else if (job_ == Job::Diff) {
            status_->setText(tr("Diff opened."));
            showDiffText(diffPath_, QString::fromUtf8(out.left(1024 * 1024)));
        } else {
            refresh();
        }
        updateButtons();
    });
    updateButtons();
}

void GitView::setRoot(const QString &path) {
    if (root_ == path) return;
    // Let any explicit stage or commit finish in its original repository.
    rootChanged_ = process_->state() != QProcess::NotRunning;
    root_ = path;
    repository_.clear();
    changes_->clear();
    status_->setText(root_.isEmpty() ? tr("Open a Git project folder.") : tr("Refresh to see changes."));
    updateButtons();
    if (isVisible()) refresh();
}

void GitView::refresh() {
    if (root_.isEmpty()) return;
    git(Job::Locate, root_, {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel")});
}

void GitView::git(Job job, const QString &directory, const QStringList &arguments) {
    if (process_->state() != QProcess::NotRunning) return;
    const auto executable = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (executable.isEmpty()) {
        status_->setText(tr("Git was not found. Install it and add it to PATH."));
        return;
    }
    job_ = job;
    status_->setText(tr("Running Git…"));
    process_->setWorkingDirectory(directory);
    process_->start(executable, QStringList{QStringLiteral("--literal-pathspecs"), QStringLiteral("--no-pager")} + arguments);
    updateButtons();
}

void GitView::showChanges(const QByteArray &data) {
    changes_->clear();
    const auto records = data.split('\0');
    int total = 0;
    for (qsizetype i = 0; i < records.size(); ++i) {
        const auto &record = records.at(i);
        if (record.size() < 4) continue;
        const auto state = QString::fromLatin1(record.left(2));
        const auto path = QString::fromUtf8(record.mid(3));
        QString oldPath;
        if ((state.contains(u'R') || state.contains(u'C')) && i + 1 < records.size()) oldPath = QString::fromUtf8(records.at(++i));
        ++total;
        if (total > 1000) continue;
        auto *item = new QListWidgetItem(QStringLiteral("%1  %2").arg(state, path), changes_);
        item->setToolTip(path);
        item->setData(Qt::UserRole, path);
        item->setData(Qt::UserRole + 1, state);
        item->setData(Qt::UserRole + 2, oldPath);
    }
    status_->setText(total == 0 ? tr("Working tree is clean.") : total > 1000 ? tr("Showing the first 1,000 changes.") :
                     tr("%n changed file(s). Double-click to view a diff.", nullptr, total));
}

void GitView::showDiff(QListWidgetItem *item) {
    if (!item || repository_.isEmpty()) return;
    const auto state = item->data(Qt::UserRole + 1).toString();
    const auto path = item->data(Qt::UserRole).toString();
    if (state == u"??") {
        showDiffText(path, tr("Untracked file. Stage it to view the changes Git would commit."));
        return;
    }
    if (process_->state() != QProcess::NotRunning) return;
    diffPath_ = path;
    QStringList args{QStringLiteral("diff"), QStringLiteral("--no-ext-diff"), QStringLiteral("--no-textconv")};
    if (state.size() == 2 && state.at(1) == u' ') args.append(QStringLiteral("--cached"));
    args << QStringLiteral("--") << path;
    const auto oldPath = item->data(Qt::UserRole + 2).toString();
    if (!oldPath.isEmpty()) args.append(oldPath);
    git(Job::Diff, repository_, args);
}

void GitView::showDiffText(const QString &path, const QString &text) {
    emit diffReady(tr("Git diff: %1\n\n%2").arg(path, text.isEmpty() ? tr("No changes in this diff.") : text));
}

void GitView::updateButtons() {
    const bool idle = process_->state() == QProcess::NotRunning;
    auto *item = changes_->currentItem();
    const auto state = item ? item->data(Qt::UserRole + 1).toString() : QString();
    const bool staged = state.size() == 2 && state.at(0) != u' ' && state.at(0) != u'?';
    stage_->setEnabled(idle && item && state.size() == 2 && (state.at(1) != u' ' || state == u"??"));
    unstage_->setEnabled(idle && staged);
    bool hasStaged = false;
    for (int index = 0; index < changes_->count(); ++index) {
        const auto state = changes_->item(index)->data(Qt::UserRole + 1).toString();
        if (state.size() == 2 && (QStringLiteral("AMDRCT").contains(state.at(0)))) { hasStaged = true; break; }
    }
    commit_->setEnabled(idle && !repository_.isEmpty() && hasStaged);
    refresh_->setEnabled(idle && !root_.isEmpty());
}

void GitView::commit() {
    if (repository_.isEmpty()) return;
    bool accepted = false;
    const auto message = QInputDialog::getText(this, tr("Commit Staged Changes"),
        tr("Commit all staged changes in this repository. Enter a commit message:"), QLineEdit::Normal, {}, &accepted).trimmed();
    if (accepted && !message.isEmpty()) git(Job::Commit, repository_, {QStringLiteral("commit"), QStringLiteral("-m"), message});
}

ExtensionsView::ExtensionsView(QWidget *parent) : QWidget(parent) {
    auto *layout = panel(this, tr("Extensions"));
    description(layout, tr("Manage Bond snippet packs. VS Code extensions are not supported."));
    auto *install = new QPushButton(tr("Install Snippet Pack…"));
    layout->addWidget(install);
    status_ = description(layout);
    packs_ = list(layout);
    packs_->setObjectName(QStringLiteral("extensionPacks"));
    snippets_ = new QComboBox;
    snippets_->setAccessibleName(tr("Available snippets"));
    layout->addWidget(snippets_);
    insert_ = new QPushButton(tr("Insert Snippet"));
    insert_->setObjectName(QStringLiteral("insertSnippet"));
    layout->addWidget(insert_);
    toggle_ = new QPushButton(tr("Disable"));
    remove_ = new QPushButton(tr("Remove"));
    auto *actions = new QHBoxLayout;
    actions->addWidget(toggle_);
    actions->addWidget(remove_);
    layout->addLayout(actions);
    connect(install, &QPushButton::clicked, this, &ExtensionsView::installPack);
    connect(packs_, &QListWidget::currentItemChanged, this, &ExtensionsView::updateSelection);
    connect(toggle_, &QPushButton::clicked, this, [this] { setEnabledPack(!currentPack().value(QStringLiteral("enabled")).toBool()); });
    connect(remove_, &QPushButton::clicked, this, &ExtensionsView::removePack);
    connect(insert_, &QPushButton::clicked, this, [this] { emit insertRequested(snippets_->currentData().toString()); });
    reload();
}

bool ExtensionsView::validPack(const QJsonObject &pack) {
    static const QRegularExpression namePattern(QStringLiteral("\\A[A-Za-z0-9][A-Za-z0-9_.-]{0,63}\\z"));
    if (!namePattern.match(pack.value(QStringLiteral("id")).toString()).hasMatch()) return false;
    const auto name = pack.value(QStringLiteral("name")).toString().trimmed();
    const auto values = pack.value(QStringLiteral("snippets")).toArray();
    if (name.isEmpty() || name.size() > 80 || values.isEmpty() || values.size() > 80) return false;
    for (const auto &value : values) {
        const auto snippet = value.toObject();
        const auto title = snippet.value(QStringLiteral("name")).toString().trimmed();
        const auto body = snippet.value(QStringLiteral("body")).toString();
        if (title.isEmpty() || title.size() > 80 || body.isEmpty() || body.size() > 12000) return false;
    }
    return true;
}

void ExtensionsView::reload(const QString &select) {
    QSettings settings;
    settings.beginGroup(QStringLiteral("snippetPacks"));
    const auto builtin = starterPack();
    const auto builtinId = builtin.value(QStringLiteral("id")).toString();
    packs_->clear();
    auto keys = settings.childKeys();
    if (!keys.contains(builtinId)) keys.prepend(builtinId);
    for (const auto &id : keys) {
        const auto pack = settings.contains(id) ? QJsonDocument::fromJson(settings.value(id).toByteArray()).object() : builtin;
        if (!validPack(pack)) continue;
        auto *item = new QListWidgetItem(pack.value(QStringLiteral("name")).toString() +
            (pack.value(QStringLiteral("enabled")).toBool() ? QString() : tr(" (disabled)")), packs_);
        item->setData(Qt::UserRole, pack);
        if (id == select) packs_->setCurrentItem(item);
    }
    if (!packs_->currentItem() && packs_->count() > 0) packs_->setCurrentRow(0);
    updateSelection();
}

QJsonObject ExtensionsView::currentPack() const {
    return packs_->currentItem() ? packs_->currentItem()->data(Qt::UserRole).toJsonObject() : QJsonObject{};
}

void ExtensionsView::updateSelection() {
    const auto pack = currentPack();
    const bool enabled = pack.value(QStringLiteral("enabled")).toBool();
    snippets_->clear();
    for (const auto value : pack.value(QStringLiteral("snippets")).toArray()) {
        const auto snippet = value.toObject();
        snippets_->addItem(snippet.value(QStringLiteral("name")).toString(), snippet.value(QStringLiteral("body")).toString());
    }
    snippets_->setEnabled(enabled);
    insert_->setEnabled(enabled && snippets_->count() > 0);
    toggle_->setEnabled(!pack.isEmpty());
    toggle_->setText(enabled ? tr("Disable") : tr("Enable"));
    remove_->setEnabled(!pack.isEmpty() && pack.value(QStringLiteral("id")).toString() != u"bond.cpp-basics");
}

void ExtensionsView::installPack() {
    const auto path = QFileDialog::getOpenFileName(this, tr("Install Bond Snippet Pack"), {}, tr("Bond snippet packs (*.json)"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 256 * 1024) {
        status_->setText(tr("Choose a readable JSON file under 256 KiB."));
        return;
    }
    auto pack = QJsonDocument::fromJson(file.read(256 * 1024 + 1)).object();
    if (!validPack(pack) || pack.value(QStringLiteral("id")).toString().compare(QStringLiteral("bond.cpp-basics"), Qt::CaseInsensitive) == 0) {
        status_->setText(tr("Invalid or reserved snippet pack ID or format."));
        return;
    }
    const auto id = pack.value(QStringLiteral("id")).toString().toLower();
    pack.insert(QStringLiteral("id"), id);
    QSettings settings;
    if (settings.contains(QStringLiteral("snippetPacks/") + id) && QMessageBox::question(this, tr("Update Snippet Pack"),
        tr("Replace the installed pack with this ID?")) != QMessageBox::Yes) return;
    pack.insert(QStringLiteral("enabled"), true);
    putPack(pack);
    reload(id);
    status_->setText(tr("Snippet pack installed."));
}

void ExtensionsView::setEnabledPack(bool enabled) {
    auto pack = currentPack();
    if (pack.isEmpty()) return;
    pack.insert(QStringLiteral("enabled"), enabled);
    putPack(pack);
    reload(pack.value(QStringLiteral("id")).toString());
}

void ExtensionsView::removePack() {
    const auto id = currentPack().value(QStringLiteral("id")).toString();
    if (id.isEmpty() || id == u"bond.cpp-basics") return;
    QSettings settings;
    settings.remove(QStringLiteral("snippetPacks/") + id);
    reload();
    status_->setText(tr("Snippet pack removed."));
}
