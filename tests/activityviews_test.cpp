#include "activityviews.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <functional>

namespace {
bool write(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

bool waitFor(const std::function<bool()> &done) {
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    return done();
}
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, temp.path());
    app.setOrganizationName(QStringLiteral("BondTest"));
    app.setApplicationName(QStringLiteral("Activities"));
    const auto path = temp.filePath(QStringLiteral("test file.cpp"));
    if (!write(path, "hello\n  Bond widget\n") || !QDir(temp.path()).mkdir(QStringLiteral("build")) ||
        !write(temp.filePath(QStringLiteral("build/generated.cpp")), "bond widget")) return 2;
    SearchView search;
    search.setRoot(temp.path());
    auto *query = search.findChild<QLineEdit *>(QStringLiteral("projectSearchQuery"));
    auto *results = search.findChild<QListWidget *>(QStringLiteral("projectSearchResults"));
    if (!query || !results) return 3;
    query->setText(QStringLiteral("bond"));
    QMetaObject::invokeMethod(query, "returnPressed", Qt::DirectConnection);
    if (results->count() != 1 || results->item(0)->data(Qt::UserRole).toString() != path ||
        results->item(0)->data(Qt::UserRole + 1).toInt() != 2 || results->item(0)->data(Qt::UserRole + 2).toInt() != 3) return 4;
    ExtensionsView extensions;
    QString snippet;
    QObject::connect(&extensions, &ExtensionsView::insertRequested, &app, [&](const QString &text) { snippet = text; });
    auto *insert = extensions.findChild<QPushButton *>(QStringLiteral("insertSnippet"));
    if (!insert) return 5;
    insert->click();
    if (!snippet.contains(QStringLiteral("int main()")) || ExtensionsView::validPack(QJsonObject{})) return 6;
    const auto git = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (!git.isEmpty()) {
        QProcess init;
        init.setWorkingDirectory(temp.path());
        init.start(git, {QStringLiteral("init"), QStringLiteral("-q")});
        if (!init.waitForFinished(5000) || init.exitCode() != 0) return 7;
        GitView view;
        view.setRoot(temp.path());
        view.refresh();
        auto *changes = view.findChild<QListWidget *>(QStringLiteral("gitChanges"));
        auto *stage = view.findChild<QPushButton *>(QStringLiteral("gitStage"));
        auto *unstage = view.findChild<QPushButton *>(QStringLiteral("gitUnstage"));
        const auto findFile = [&]() -> QListWidgetItem * {
            if (!changes) return nullptr;
            for (int index = 0; index < changes->count(); ++index)
                if (changes->item(index)->data(Qt::UserRole).toString() == u"test file.cpp") return changes->item(index);
            return nullptr;
        };
        const auto state = [&] { const auto *item = findFile(); return item ? item->data(Qt::UserRole + 1).toString() : QString(); };
        if (!stage || !unstage || !waitFor([&] { return state() == u"??"; })) return 8;
        changes->setCurrentItem(findFile());
        stage->click();
        if (!waitFor([&] { return state() == u"A "; })) return 9;
        QString diff;
        QObject::connect(&view, &GitView::diffReady, &app, [&](const QString &text) { diff = text; });
        QMetaObject::invokeMethod(changes, "itemActivated", Qt::DirectConnection, Q_ARG(QListWidgetItem *, findFile()));
        if (!waitFor([&] { return diff.contains(QStringLiteral("+  Bond widget")); })) return 10;
        changes->setCurrentItem(findFile());
        unstage->click();
        if (!waitFor([&] { return state() == u"??"; })) return 11;
    }
    return 0;
}
