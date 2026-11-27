#include "buildrunner.h"
#include "cmakeproject.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTimer>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace {
QByteArray quoteMi(const QString &text) {
    const auto array = QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact);
    return array.mid(1, array.size() - 2);
}

QString decodeMi(const QByteArray &quoted) {
    const auto value = QJsonDocument::fromJson('[' + quoted + ']');
    if (value.isArray() && !value.array().isEmpty()) return value.array().first().toString();
    return QString::fromUtf8(quoted);
}
} // namespace

BuildRunner::BuildRunner(QObject *parent) : QObject(parent) {
    connect(&process_, &QProcess::readyReadStandardOutput, this, &BuildRunner::drain);
    connect(&process_, &QProcess::readyReadStandardError, this, &BuildRunner::drain);
    connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        drain();
        if (state_ == State::Stopping) {
            finish(false, tr("Stopped."));
        } else if (state_ == State::Configuring) {
            if (status != QProcess::NormalExit || code != 0) {
                finish(false, tr("CMake configuration failed."));
                return;
            }
            QString error;
            projectTargets_ = CMakeProject::executableTargets(projectBuildPath_, error);
            if (projectTargets_.isEmpty()) {
                finish(false, error);
                return;
            }
            setState(State::ChoosingTarget);
            if (projectTargets_.size() == 1)
                selectProjectTarget(projectTargets_.firstKey());
            else
                emit projectTargetsAvailable(projectTargets_.keys());
        } else if (state_ == State::Building) {
            if (status != QProcess::NormalExit || code != 0) {
                finish(false, tr("Build failed."));
                return;
            }
            launchProgram();
        } else if (state_ == State::Running) {
            if (debugging()) {
                drainDebugger({}, true);
                finish(debugSuccess_ && status == QProcess::NormalExit && code == 0, tr("Debug session ended."));
            } else if (status == QProcess::CrashExit)
                finish(false, tr("Program crashed."));
            else
                finish(code == 0, tr("Program exited with code %1.").arg(code));
        }
    });
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            if (state_ == State::Stopping)
                finish(false, tr("Stopped."));
            else
                finish(false, tr("Could not start %1: %2")
                                  .arg(QDir::toNativeSeparators(process_.program()), process_.errorString()));
        }
    });
    connect(&process_, &QProcess::started, this, [this] {
        if (state_ == State::Stopping)
            process_.kill();
        else if (launchingProgram_) {
            launchingProgram_ = false;
            setState(State::Running);
            if (debugging()) initializeDebugger();
        }
    });
}

BuildRunner::~BuildRunner() {
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        if (debugging() && state_ == State::Stopping && process_.waitForFinished(500)) return;
        process_.kill();
        process_.waitForFinished(3000);
    }
}

QString BuildRunner::findCompiler() {
    const auto override = qEnvironmentVariable("BOND_CXX");
    if (!override.isEmpty())
        return QStandardPaths::findExecutable(override);
    for (const auto &name : {QStringLiteral("g++"), QStringLiteral("clang++")}) {
        const auto path = QStandardPaths::findExecutable(name);
        if (!path.isEmpty())
            return path;
    }
    return {};
}

void BuildRunner::start(const QString &sourcePath, bool debug, const Breakpoints &breakpoints) {
    if (state_ != State::Idle)
        return;
    const QFileInfo source(sourcePath);
    if (!source.isFile() || !source.isReadable()) {
        finish(false, tr("Source file is missing or unreadable."));
        return;
    }
    const auto compiler = findCompiler();
    if (compiler.isEmpty()) {
        finish(false, tr("No C++ compiler found. Add g++ or clang++ to PATH, or set BOND_CXX."));
        return;
    }
    if (!prepareDebugger(debug, breakpoints)) return;
    buildDir_ = std::make_unique<QTemporaryDir>(QDir::temp().filePath(QStringLiteral("bond-build-XXXXXX")));
    if (!buildDir_->isValid()) {
        finish(false, tr("Could not create a temporary build folder: %1").arg(buildDir_->errorString()));
        return;
    }
#ifdef Q_OS_WIN
    executable_ = buildDir_->filePath(QStringLiteral("program.exe"));
#else
    executable_ = buildDir_->filePath(QStringLiteral("program"));
#endif
    process_.setWorkingDirectory(source.absolutePath());
    emit output(tr("Building %1 with %2 (C++17)…\n\n").arg(source.fileName(), QFileInfo(compiler).fileName()), Stream::Info);
    setState(State::Building);
    QStringList arguments{QStringLiteral("-std=c++17"), QStringLiteral("-Wall"), QStringLiteral("-Wextra"),
                          QStringLiteral("-fdiagnostics-color=never"), QStringLiteral("-x"), QStringLiteral("c++")};
    if (debugging()) arguments.append(QStringLiteral("-g"));
    arguments << source.absoluteFilePath() << QStringLiteral("-o") << executable_;
    startProcess(compiler, arguments);
}

void BuildRunner::startProject(const QString &projectPath, bool debug, const Breakpoints &breakpoints) {
    if (state_ != State::Idle) return;
    const QDir root(projectPath);
    if (!QFileInfo(root.filePath(QStringLiteral("CMakeLists.txt"))).isFile()) {
        finish(false, tr("Select a project folder containing CMakeLists.txt."));
        return;
    }
    cmake_ = QStandardPaths::findExecutable(QStringLiteral("cmake"));
    const auto ninja = QStandardPaths::findExecutable(QStringLiteral("ninja"));
    if (cmake_.isEmpty() || ninja.isEmpty()) {
        finish(false, tr("CMake project mode needs both cmake and ninja on PATH."));
        return;
    }
    const auto compiler = findCompiler();
    if (compiler.isEmpty()) {
        finish(false, tr("No C++ compiler found. Add g++ or clang++ to PATH, or set BOND_CXX."));
        return;
    }
    if (!prepareDebugger(debug, breakpoints)) return;
    projectPath_ = root.absolutePath();
    projectBuildPath_ = CMakeProject::buildDirectory(projectPath_);
    QString error;
    if (!CMakeProject::prepareQuery(projectBuildPath_, error)) {
        finish(false, error);
        return;
    }
    process_.setWorkingDirectory(projectPath_);
    emit output(tr("Configuring %1 with CMake + Ninja…\n\n").arg(root.dirName()), Stream::Info);
    setState(State::Configuring);
    startProcess(cmake_, {QStringLiteral("-S"), projectPath_, QStringLiteral("-B"), projectBuildPath_,
                          QStringLiteral("-G"), QStringLiteral("Ninja"), QStringLiteral("-DCMAKE_BUILD_TYPE=Debug"),
                          QStringLiteral("-DCMAKE_CXX_COMPILER:FILEPATH=") + compiler,
                          QStringLiteral("-DCMAKE_MAKE_PROGRAM:FILEPATH=") + ninja});
}

void BuildRunner::selectProjectTarget(const QString &target) {
    if (state_ != State::ChoosingTarget) return;
    if (target.isEmpty()) {
        finish(false, tr("Project run canceled."));
        return;
    }
    executable_ = projectTargets_.value(target);
    if (executable_.isEmpty()) {
        finish(false, tr("CMake target not found: %1").arg(target));
        return;
    }
    emit output(tr("\nBuilding CMake target %1…\n\n").arg(target), Stream::Info);
    setState(State::Building);
    startProcess(cmake_, {QStringLiteral("--build"), projectBuildPath_, QStringLiteral("--target"), target});
}

bool BuildRunner::prepareDebugger(bool debug, const Breakpoints &breakpoints) {
    if (!debug) return true;
    const auto name = qEnvironmentVariable("BOND_GDB", QStringLiteral("gdb"));
    debugger_ = QStandardPaths::findExecutable(name);
    if (debugger_.isEmpty()) {
        finish(false, tr("GDB was not found. Install gdb and add it to PATH, or set BOND_GDB."));
        return false;
    }
    breakpoints_ = breakpoints;
    debugBuffer_.clear();
    debugSuccess_ = false;
    return true;
}

void BuildRunner::launchProgram() {
    if (!QFileInfo(executable_).isFile()) {
        finish(false, tr("Build finished but the executable was not found: %1")
                          .arg(QDir::toNativeSeparators(executable_)));
        return;
    }
    emit output(debugging() ? tr("\nBuild succeeded. Starting GDB…\n") : tr("\nBuild succeeded. Running…\n"), Stream::Info);
    launchingProgram_ = true;
    if (debugging()) startProcess(debugger_, {QStringLiteral("-q"), QStringLiteral("-nx"),
        QStringLiteral("--interpreter=mi2"), QStringLiteral("--args"), executable_});
    else startProcess(executable_, {});
}

void BuildRunner::initializeDebugger() {
    sendDebug("-gdb-set confirm off");
    sendDebug("-gdb-set pagination off");
    sendDebug("-gdb-set mi-async on");
    sendDebug("-break-insert -t main");
    for (auto it = breakpoints_.cbegin(); it != breakpoints_.cend(); ++it) {
        for (const auto line : it.value())
            sendDebug("-break-insert -f --source " + quoteMi(QDir::fromNativeSeparators(it.key())) +
                      " --line " + QByteArray::number(line));
    }
    sendDebug("89-exec-run");
}

void BuildRunner::sendDebug(const QByteArray &command) {
    if (process_.state() == QProcess::Running) process_.write(command + '\n');
}

void BuildRunner::debugCommand(DebugCommand command) {
    if (!debugging() || !debugPaused_ || state_ != State::Running) return;
    if (command != DebugCommand::Backtrace) setDebugPaused(false);
    switch (command) {
    case DebugCommand::Continue: sendDebug("88-exec-continue"); break;
    case DebugCommand::Next: sendDebug("88-exec-next"); break;
    case DebugCommand::StepIn: sendDebug("88-exec-step"); break;
    case DebugCommand::StepOut: sendDebug("88-exec-finish"); break;
    case DebugCommand::Backtrace: sendDebug("-interpreter-exec console \"backtrace\""); break;
    }
}

void BuildRunner::drainDebugger(const QByteArray &bytes, bool finalChunk) {
    debugBuffer_.append(bytes);
    qsizetype start = 0;
    while (true) {
        const auto newline = debugBuffer_.indexOf('\n', start);
        if (newline < 0) break;
        debugRecord(debugBuffer_.mid(start, newline - start));
        start = newline + 1;
    }
    debugBuffer_.remove(0, start);
    if (finalChunk || debugBuffer_.size() > 128 * 1024) {
        if (!debugBuffer_.isEmpty()) debugRecord(debugBuffer_);
        debugBuffer_.clear();
    }
}

void BuildRunner::debugRecord(const QByteArray &record) {
    const auto line = record.endsWith('\r') ? record.chopped(1) : record;
    if (line.startsWith("*stopped")) {
        if (line.contains("reason=\"exited")) {
            debugSuccess_ = line.contains("reason=\"exited-normally\"") || line.contains("exit-code=\"0\"");
            setDebugPaused(false);
            sendDebug("-gdb-exit");
            return;
        }
        setDebugPaused(true);
        static const QRegularExpression source(QStringLiteral(R"re(fullname=("(?:\\.|[^"\\])*"))re"));
        static const QRegularExpression location(QStringLiteral(R"re(,line="([0-9]+)")re"));
        const auto text = QString::fromUtf8(line);
        const auto file = source.match(text).captured(1);
        const auto row = location.match(text).captured(1).toInt();
        if (!file.isEmpty() && row > 0) {
            const auto path = decodeMi(file.toUtf8());
            emit output(tr("\nPaused at %1:%2\n").arg(path).arg(row), Stream::Info);
            emit debugLocation(path, row);
        } else {
            emit output(tr("\nDebugger paused.\n"), Stream::Info);
        }
        sendDebug("-interpreter-exec console \"info locals\"");
    } else if (line.startsWith('~') || line.startsWith('@') || line.startsWith('&')) {
        if (!line.startsWith('&')) emit output(decodeMi(line.mid(1)), Stream::Output);
    } else if (line.startsWith("^error,msg=") || line.startsWith("88^error,msg=") || line.startsWith("89^error,msg=")) {
        const auto message = line.indexOf("msg=") + 4;
        emit output(decodeMi(line.mid(message)) + u'\n', Stream::Error);
        if (line.startsWith("89")) sendDebug("-gdb-exit");
        else if (line.startsWith("88")) setDebugPaused(true);
    } else if (!line.startsWith('^') && !line.startsWith('=') && !line.startsWith('*') &&
               !line.startsWith('+') && !line.startsWith("(gdb)") && !line.startsWith("88^") && !line.startsWith("89^")) {
        emit output(QString::fromUtf8(line) + u'\n', Stream::Output);
    }
}

void BuildRunner::setDebugPaused(bool paused) {
    if (debugPaused_ == paused) return;
    debugPaused_ = paused;
    emit debugPauseChanged(paused);
}

void BuildRunner::startProcess(const QString &program, const QStringList &arguments) {
    ++processGeneration_;
    stdout_.resetState();
    stderr_.resetState();
    process_.start(program, arguments);
}

void BuildRunner::drain() {
    const auto bytes = process_.readAllStandardOutput();
    if (debugging() && (state_ == State::Running || launchingProgram_) && process_.program() == debugger_)
        drainDebugger(bytes);
    else if (const auto out = QString(stdout_(bytes)); !out.isEmpty()) emit output(out, Stream::Output);
    const auto err = QString(stderr_(process_.readAllStandardError()));
    if (!err.isEmpty()) emit output(err, Stream::Error);
}

void BuildRunner::stop() {
    if (state_ == State::ChoosingTarget) {
        finish(false, tr("Project run canceled."));
    } else if (state_ == State::Configuring || state_ == State::Building || state_ == State::Running) {
        const bool graceful = debugging() && state_ == State::Running;
        setState(State::Stopping);
        if (graceful) {
            sendDebug("-gdb-exit");
            const auto generation = processGeneration_;
            QTimer::singleShot(1500, this, [this, generation] {
                if (state_ == State::Stopping && processGeneration_ == generation) process_.kill();
            });
        } else {
            process_.kill();
        }
    }
}

void BuildRunner::sendLine(const QString &line) {
    if (!debugging() && state_ == State::Running && process_.state() == QProcess::Running)
        process_.write(line.toUtf8() + '\n');
}

void BuildRunner::closeInput() {
    if (!debugging() && state_ == State::Running)
        process_.closeWriteChannel();
}

void BuildRunner::setState(State state) {
    if (state_ == state) return;
    state_ = state;
    emit stateChanged(state_);
}

void BuildRunner::finish(bool success, const QString &summary) {
    buildDir_.reset();
    debugger_.clear();
    breakpoints_.clear();
    debugBuffer_.clear();
    setDebugPaused(false);
    cmake_.clear();
    projectPath_.clear();
    projectBuildPath_.clear();
    projectTargets_.clear();
    executable_.clear();
    launchingProgram_ = false;
    setState(State::Idle);
    emit completed(success, summary);
}
