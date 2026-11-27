#include "buildrunner.h"
#include "cmakeproject.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

namespace {
bool writeFile(const QString &path, const QByteArray &text, QIODevice::OpenMode mode = QIODevice::Truncate) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly | mode) && file.write(text) == text.size() && file.flush();
}

bool runProject(const QString &project, const QString &target, const QString &expectedOutput,
                const QString &expectedSummary, bool expectedSuccess, bool buildFails = false) {
    BuildRunner runner;
    QEventLoop loop;
    QTimer deadline;
    deadline.setSingleShot(true);
    QObject::connect(&deadline, &QTimer::timeout, &loop, &QEventLoop::quit);
    QString log;
    QString summary;
    QStringList foundTargets;
    bool completed = false;
    bool success = false;
    bool configured = false;
    bool built = false;
    bool ran = false;
    QObject::connect(&runner, &BuildRunner::output, &loop, [&](const QString &text, BuildRunner::Stream) { log += text; });
    QObject::connect(&runner, &BuildRunner::projectTargetsAvailable, &loop, [&](const QStringList &targets) {
        foundTargets = targets;
        runner.selectProjectTarget(target);
    });
    QObject::connect(&runner, &BuildRunner::stateChanged, &loop, [&](BuildRunner::State state) {
        configured |= state == BuildRunner::State::Configuring;
        built |= state == BuildRunner::State::Building;
        ran |= state == BuildRunner::State::Running;
    });
    QObject::connect(&runner, &BuildRunner::completed, &loop, [&](bool ok, const QString &message) {
        success = ok;
        summary = message;
        completed = true;
        loop.quit();
    });
    deadline.start(20000);
    runner.startProject(project);
    if (!completed) loop.exec();
    const bool selectionOk = !foundTargets.isEmpty() ?
        foundTargets == QStringList{QStringLiteral("app_BondDemo"), QStringLiteral("extra")} : target.isEmpty();
    if (completed && configured && built == (expectedSuccess || buildFails) && ran == expectedSuccess &&
        success == expectedSuccess && selectionOk && runner.state() == BuildRunner::State::Idle &&
        summary == expectedSummary && log.contains(expectedOutput)) return true;
    qCritical().noquote() << "Expected" << expectedSummary << "but got" << summary << "\n" << log;
    return false;
}
} // namespace

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (BuildRunner::findCompiler().isEmpty() || QStandardPaths::findExecutable(QStringLiteral("cmake")).isEmpty() ||
        QStandardPaths::findExecutable(QStringLiteral("ninja")).isEmpty()) {
        qWarning() << "Project integration test needs cmake, ninja and g++ or clang++.";
        return 77;
    }
    QTemporaryDir temp;
    if (!temp.isValid() || !QDir(temp.path()).mkdir(QStringLiteral("parent with spaces"))) return 1;
    const auto parent = temp.filePath(QStringLiteral("parent with spaces"));
    QString error;
    if (!CMakeProject::create(parent, QStringLiteral("../escape"), error).isEmpty() || error.isEmpty()) return 1;
    const auto project = CMakeProject::create(parent, QStringLiteral("BondDemo"), error);
    if (project.isEmpty()) {
        qCritical().noquote() << error;
        return 1;
    }
    if (!CMakeProject::create(parent, QStringLiteral("BondDemo"), error).isEmpty() || error.isEmpty()) return 1;
    const auto exited = QStringLiteral("Program exited with code 0.");
    if (!runProject(project, {}, QStringLiteral("Hello from a Bond CMake project!"), exited, true)) return 1;
    if (!QFileInfo(QDir(CMakeProject::buildDirectory(project)).filePath(QStringLiteral("CMakeCache.txt"))).isFile()) return 1;

    const QDir root(project);
    const auto cmakeFile = root.filePath(QStringLiteral("CMakeLists.txt"));
    if (!writeFile(root.filePath(QStringLiteral("extra.cpp")), "#include <cstdio>\nint main() { std::puts(\"Second target\"); }\n") ||
        !writeFile(cmakeFile, "\nadd_executable(extra extra.cpp)\nset_target_properties(extra PROPERTIES "
                            "OUTPUT_NAME renamed RUNTIME_OUTPUT_DIRECTORY \"${CMAKE_BINARY_DIR}/other bin\")\n",
                   QIODevice::Append)) return 1;
    if (!runProject(project, QStringLiteral("extra"), QStringLiteral("Second target"), exited, true)) return 1;
    if (!runProject(project, {}, {}, QStringLiteral("Project run canceled."), false)) return 1;

    if (!writeFile(root.filePath(QStringLiteral("greeting.cpp")), "#error BOND_PROJECT_COMPILE_ERROR\n")) return 1;
    if (!runProject(project, QStringLiteral("app_BondDemo"), QStringLiteral("BOND_PROJECT_COMPILE_ERROR"),
                    QStringLiteral("Build failed."), false, true)) return 1;

    if (!writeFile(cmakeFile, "\nmessage(FATAL_ERROR \"BOND_CMAKE_FAILURE\")\n", QIODevice::Append)) return 1;
    if (!runProject(project, {}, QStringLiteral("BOND_CMAKE_FAILURE"), QStringLiteral("CMake configuration failed."), false)) return 1;
    return 0;
}
