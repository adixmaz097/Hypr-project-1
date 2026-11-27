#pragma once

#include <QJsonObject>
#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QComboBox;
class QCheckBox;
class QProcess;

class SearchView final : public QWidget {
    Q_OBJECT
public:
    explicit SearchView(QWidget *parent = nullptr);
    void setRoot(const QString &path);
signals:
    void resultActivated(const QString &path, int line, int column);
private:
    void search();
    QString root_;
    QLineEdit *query_;
    QCheckBox *matchCase_;
    QLabel *status_;
    QListWidget *results_;
};

class GitView final : public QWidget {
    Q_OBJECT
public:
    explicit GitView(QWidget *parent = nullptr);
    void setRoot(const QString &path);
    void refresh();
signals:
    void diffReady(const QString &text);
private:
    enum class Job { Locate, Status, Stage, Unstage, Diff, Commit };
    void git(Job job, const QString &directory, const QStringList &arguments);
    void updateButtons();
    void showChanges(const QByteArray &data);
    void showDiff(QListWidgetItem *item);
    void showDiffText(const QString &path, const QString &text);
    void commit();
    QProcess *process_;
    QString root_;
    QString repository_;
    QString diffPath_;
    Job job_ = Job::Locate;
    bool rootChanged_ = false;
    QLabel *status_;
    QListWidget *changes_;
    QPushButton *stage_;
    QPushButton *unstage_;
    QPushButton *commit_;
    QPushButton *refresh_;
};

class ExtensionsView final : public QWidget {
    Q_OBJECT
public:
    explicit ExtensionsView(QWidget *parent = nullptr);
    static bool validPack(const QJsonObject &pack);
signals:
    void insertRequested(const QString &text);
private:
    void reload(const QString &select = {});
    void updateSelection();
    void installPack();
    void setEnabledPack(bool enabled);
    void removePack();
    QJsonObject currentPack() const;
    QListWidget *packs_;
    QComboBox *snippets_;
    QPushButton *insert_;
    QPushButton *toggle_;
    QPushButton *remove_;
    QLabel *status_;
};
