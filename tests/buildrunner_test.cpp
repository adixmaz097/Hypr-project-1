#include "buildrunner.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>

namespace {
bool scenario(const QString &source, const QByteArray &code, bool expectedSuccess,
              const QString &expectedOutput, const QString &expectedSummary,
              const std::function<void(BuildRunner &)> &onRun = {}) {
    QFile file(source);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(code) != code.size())
        return false;
    file.close();
    BuildRunner runner;
    QString log;
    QString summary;
    bool success = false;
    bool completed = false;
    bool sawBuild = false;
    bool sawRun = false;
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(&runner, &BuildRunner::output, &loop, [&](const QString &text, BuildRunner::Stream) { log += text; });
    QObject::connect(&runner, &BuildRunner::completed, &loop, [&](bool ok, const QString &text) {
        success = ok;
        summary = text;
        completed = true;
        loop.quit();
    });
    QObject::connect(&runner, &BuildRunner::stateChanged, &loop, [&](BuildRunner::State state) {
        if (state == BuildRunner::State::Building) sawBuild = true;
        if (state == BuildRunner::State::Running) {
            sawRun = true;
            if (onRun) onRun(runner);
        }
    });
    timeout.start(12000);
    runner.start(source);
    if (!completed) loop.exec();
    if (completed && success == expectedSuccess && sawBuild && (expectedSummary != QStringLiteral("Build failed.") || !sawRun) &&
        runner.state() == BuildRunner::State::Idle && log.contains(expectedOutput) && summary == expectedSummary)
        return true;
    qCritical().noquote() << "Scenario failed. Expected:" << expectedSummary << "Received:" << summary << "Output:" << log;
    return false;
}
} // namespace

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (BuildRunner::findCompiler().isEmpty()) {
        qWarning() << "No supported test compiler installed.";
        return 77;
    }
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    const QString source = dir.filePath(QStringLiteral("main with spaces.cpp"));
    const auto echo = "#include <iostream>\n#include <string>\n"
                      "int main() { std::string x; while (std::getline(std::cin, x)) std::cout << x << '\\n'; }";
    if (!scenario(source, echo, true, QStringLiteral("Hello from Bond!"), QStringLiteral("Program exited with code 0."),
                  [](BuildRunner &runner) {
                      runner.sendLine(QStringLiteral("Hello from Bond!"));
                      runner.closeInput();
                  })) return 1;
    if (!scenario(source, "#error BOND_TEST_DIAGNOSTIC\n", false, QStringLiteral("BOND_TEST_DIAGNOSTIC"),
                  QStringLiteral("Build failed."))) return 1;
    if (!scenario(source, "int main() { return 7; }", false, {}, QStringLiteral("Program exited with code 7."))) return 1;
    if (!scenario(source, echo, false, {}, QStringLiteral("Stopped."), [](BuildRunner &runner) {
        QTimer::singleShot(0, &runner, [&runner] { runner.stop(); });
    })) return 1;
    return 0;
}
