#include "buildrunner.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>

BuildRunner::BuildRunner(QObject *parent) : QObject(parent) {
    connect(&process_, &QProcess::readyReadStandardOutput, this, &BuildRunner::drain);
    connect(&process_, &QProcess::readyReadStandardError, this, &BuildRunner::drain);
    connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        drain();
        if (state_ == State::Stopping) {
            finish(false, tr("Stopped."));
        } else if (state_ == State::Building) {
            if (status != QProcess::NormalExit || code != 0) {
                finish(false, tr("Build failed."));
                return;
            }
            emit output(tr("\nBuild succeeded. Running…\n"), Stream::Info);
            launchingProgram_ = true;
            startProcess(executable_, {});
        } else if (state_ == State::Running) {
            if (status == QProcess::CrashExit)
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
        }
    });
}

BuildRunner::~BuildRunner() {
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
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

void BuildRunner::start(const QString &sourcePath) {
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
    startProcess(compiler, {QStringLiteral("-std=c++17"), QStringLiteral("-Wall"), QStringLiteral("-Wextra"),
                           QStringLiteral("-fdiagnostics-color=never"), QStringLiteral("-x"), QStringLiteral("c++"),
                           source.absoluteFilePath(), QStringLiteral("-o"), executable_});
}

void BuildRunner::startProcess(const QString &program, const QStringList &arguments) {
    stdout_.resetState();
    stderr_.resetState();
    process_.start(program, arguments);
}

void BuildRunner::drain() {
    const auto out = QString(stdout_(process_.readAllStandardOutput()));
    const auto err = QString(stderr_(process_.readAllStandardError()));
    if (!out.isEmpty()) emit output(out, Stream::Output);
    if (!err.isEmpty()) emit output(err, Stream::Error);
}

void BuildRunner::stop() {
    if (state_ == State::Building || state_ == State::Running) {
        setState(State::Stopping);
        process_.kill();
    }
}

void BuildRunner::sendLine(const QString &line) {
    if (state_ == State::Running && process_.state() == QProcess::Running)
        process_.write(line.toUtf8() + '\n');
}

void BuildRunner::closeInput() {
    if (state_ == State::Running)
        process_.closeWriteChannel();
}

void BuildRunner::setState(State state) {
    if (state_ == state) return;
    state_ = state;
    emit stateChanged(state_);
}

void BuildRunner::finish(bool success, const QString &summary) {
    buildDir_.reset();
    launchingProgram_ = false;
    setState(State::Idle);
    emit completed(success, summary);
}
