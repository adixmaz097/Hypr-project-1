#pragma once

#include <QMap>
#include <QObject>
#include <QProcess>
#include <QSet>
#include <QStringConverter>
#include <memory>

class QTemporaryDir;

class BuildRunner final : public QObject {
    Q_OBJECT
public:
    enum class State { Idle, Configuring, ChoosingTarget, Building, Running, Stopping };
    using Breakpoints = QMap<QString, QSet<int>>;
    enum class DebugCommand { Continue, Next, StepIn, StepOut, Backtrace };
    enum class Stream { Info, Output, Error };

    explicit BuildRunner(QObject *parent = nullptr);
    ~BuildRunner() override;

    static QString findCompiler();
    State state() const { return state_; }
    void start(const QString &sourcePath, bool debug = false, const Breakpoints &breakpoints = {});
    void startProject(const QString &projectPath, bool debug = false, const Breakpoints &breakpoints = {});
    bool debugging() const { return !debugger_.isEmpty(); }
    void debugCommand(DebugCommand command);
    void selectProjectTarget(const QString &target);
    void stop();
    void sendLine(const QString &line);
    void closeInput();

signals:
    void stateChanged(BuildRunner::State state);
    void output(const QString &text, BuildRunner::Stream stream);
    void debugPauseChanged(bool paused);
    void debugLocation(const QString &path, int line);
    void projectTargetsAvailable(const QStringList &targets);
    void completed(bool success, const QString &summary);

private:
    void setState(State state);
    void startProcess(const QString &program, const QStringList &arguments);
    void drain();
    bool prepareDebugger(bool debug, const Breakpoints &breakpoints);
    void launchProgram();
    void initializeDebugger();
    void drainDebugger(const QByteArray &bytes, bool finalChunk = false);
    void debugRecord(const QByteArray &line);
    void setDebugPaused(bool paused);
    void sendDebug(const QByteArray &command);
    void finish(bool success, const QString &summary);

    std::unique_ptr<QTemporaryDir> buildDir_;
    QProcess process_;
    State state_ = State::Idle;
    bool launchingProgram_ = false;
    QString debugger_;
    Breakpoints breakpoints_;
    QByteArray debugBuffer_;
    bool debugPaused_ = false;
    bool debugSuccess_ = false;
    unsigned processGeneration_ = 0;
    QString executable_;
    QString cmake_;
    QString projectPath_;
    QString projectBuildPath_;
    QMap<QString, QString> projectTargets_;
    QStringDecoder stdout_{QStringDecoder::Utf8};
    QStringDecoder stderr_{QStringDecoder::Utf8};
};
