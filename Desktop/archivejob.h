#pragma once

#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>

enum class Mode { Compress, Extract, Test };

struct Request {
    Mode mode = Mode::Compress;
    QStringList inputs;
    QString directory;  // Empty means next to each input.
    QString name;       // Base name, without the format suffix.
    QString format = "7z";
    int level = 5;
    QString password;
};

bool isArchive(const QString &path);
QString defaultName(const QStringList &inputs);
QString enginePath();

class ArchiveJob final : public QObject {
    Q_OBJECT
public:
    enum class Result { Success, Failed, Cancelled };
    Q_ENUM(Result)

    explicit ArchiveJob(QObject *parent = nullptr);
    void start(Request request);
    void cancel();
    bool running() const { return active; }

signals:
    void progress(int current, int total, int percent);
    void finished(ArchiveJob::Result result, QString message, QStringList outputs);

private:
    QString validate() const;
    void next();
    void readProgress();
    void complete(int code, QProcess::ExitStatus status);
    QString publish();
    void finish(Result result, const QString &message);

    Request request;
    std::unique_ptr<QTemporaryDir> staging;
    QProcess process;
    QTimer killTimer;
    QByteArray errors, progressTail;
    QStringList outputs;
    int index = 0;
    bool active = false, cancelling = false;
};
