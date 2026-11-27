#include "buildrunner.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>
#include <string>

namespace {
int mockGdb() {
    std::string command;
    bool hasBreakpoint = false;
    bool stepped = false;
    const auto wrappedPath = QJsonDocument(QJsonArray{qEnvironmentVariable("BOND_TEST_SOURCE")}).toJson(QJsonDocument::Compact);
    const auto path = wrappedPath.mid(1, wrappedPath.size() - 2).toStdString();
    while (std::getline(std::cin, command)) {
        if (command.find("--source " + path + " --line 3") != std::string::npos) hasBreakpoint = true;
        if (command == "89-exec-run" || command == "88-exec-next") {
            if (!hasBreakpoint) return 2;
            std::cout << "*stopped,reason=\"breakpoint-hit\",frame={fullname=" << path << ",line=\""
                      << (command == "89-exec-run" ? 2 : 3) << "\"}\n";
            stepped |= command == "88-exec-next";
        } else if (command == "-interpreter-exec console \"info locals\"") {
            std::cout << "~\"answer = 42\\n\"\n";
        } else if (command == "88-exec-continue") {
            if (!stepped) return 3;
            std::cout << "*stopped,reason=\"exited-normally\"\n";
        } else if (command == "-gdb-exit") {
            return 0;
        }
        std::cout << std::flush;
    }
    return 4;
}
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (app.arguments().contains(QStringLiteral("--interpreter=mi2"))) return mockGdb();
    const bool native = app.arguments().contains(QStringLiteral("--native-gdb"));
    if (BuildRunner::findCompiler().isEmpty() || (native && QStandardPaths::findExecutable(QStringLiteral("gdb")).isEmpty())) return 77;
    QTemporaryDir folder;
    if (!folder.isValid()) return 1;
    const auto source = folder.filePath(QStringLiteral("debug with spaces.cpp"));
    QFile file(source);
    if (!file.open(QIODevice::WriteOnly)) return 1;
    file.write("int main() {\n    int answer = 42;\n    return answer - 42;\n}\n");
    file.close();
    qputenv("BOND_GDB", native ? QByteArray("gdb") : QCoreApplication::applicationFilePath().toUtf8());
    qputenv("BOND_TEST_SOURCE", source.toUtf8());
    BuildRunner runner;
    QEventLoop loop;
    QString output;
    bool ok = false;
    int stops = 0;
    bool sourceValid = true;
    QTimer::singleShot(22000, &loop, &QEventLoop::quit);
    QObject::connect(&runner, &BuildRunner::output, &loop, [&](const QString &text, BuildRunner::Stream) { output += text; });
    QObject::connect(&runner, &BuildRunner::debugLocation, &loop, [&](const QString &path, int line) {
        sourceValid &= QDir::fromNativeSeparators(path) == source && line >= 2;
        const auto command = ++stops == 1 ? BuildRunner::DebugCommand::Next : BuildRunner::DebugCommand::Continue;
        QTimer::singleShot(0, &runner, [&runner, command] { runner.debugCommand(command); });
    });
    QObject::connect(&runner, &BuildRunner::completed, &loop, [&](bool result, const QString &message) {
        output += message;
        ok = result;
        loop.quit();
    });
    runner.start(source, true, {{source, {3}}});
    loop.exec();
    if (!ok || !sourceValid || stops < 2 || !output.contains(QStringLiteral("answer = 42"))) {
        qCritical().noquote() << "Debug session did not stop, inspect and exit as expected:\n" << output;
        return 1;
    }
    return 0;
}
