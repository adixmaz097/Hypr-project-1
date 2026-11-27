#pragma once

#include <QMap>
#include <QObject>
#include <QProcess>
#include <QStringConverter>
#include <memory>

class QTemporaryDir;

class BuildRunner final : public QObject {
    Q_OBJECT
public:
    enum class State { Idle, Configuring, ChoosingTarget, Building, Running, Stopping };
    enum class Stream { Info, Output, Error };

    explicit BuildRunner(QObject *parent = nullptr);
    ~BuildRunner() override;

    static QString findCompiler();
    State state() const { return state_; }
    void start(const QString &sourcePath);
    void startProject(const QString &projectPath);
    void selectProjectTarget(const QString &target);
    void stop();
    void sendLine(const QString &line);
    void closeInput();

signals:
    void stateChanged(BuildRunner::State state);
    void output(const QString &text, BuildRunner::Stream stream);
    void projectTargetsAvailable(const QStringList &targets);
    void completed(bool success, const QString &summary);

private:
    void setState(State state);
    void startProcess(const QString &program, const QStringList &arguments);
    void drain();
    void launchProgram();
    void finish(bool success, const QString &summary);

    std::unique_ptr<QTemporaryDir> buildDir_;
    QProcess process_;
    State state_ = State::Idle;
    bool launchingProgram_ = false;
    QString executable_;
    QString cmake_;
    QString projectPath_;
    QString projectBuildPath_;
    QMap<QString, QString> projectTargets_;
    QStringDecoder stdout_{QStringDecoder::Utf8};
    QStringDecoder stderr_{QStringDecoder::Utf8};
};
