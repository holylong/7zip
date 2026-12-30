#pragma once

#include "archivejob.h"
#include <QWidget>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QProgressBar;
class QPushButton;
class QStackedWidget;

class Window final : public QWidget {
public:
    Window();
    void open(const QStringList &paths, Mode mode, bool quick = false);

protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragLeaveEvent(QDragLeaveEvent *) override;
    void dropEvent(QDropEvent *) override;
    void closeEvent(QCloseEvent *) override;

private:
    QWidget *makeHeader();
    QWidget *makeFiles();
    QWidget *makeOptions();
    QWidget *makeStatus();
    QWidget *addButtons();
    void chooseFiles();
    void addFiles(const QStringList &paths);
    void removeSelected();
    void clearPassword();
    void refresh();
    void reset();
    void run();
    void showProgress(int current, int total, int percent);
    void finished(ArchiveJob::Result result, const QString &message, const QStringList &outputs);
    void setMode(Mode mode);
    void setFormat(int id);
    void setDragging(bool value);
    void reveal(const QString &path);

    ArchiveJob job;
    Mode mode = Mode::Compress;
    QStringList inputs;
    QString lastOutput;
    bool closing = false;
    QButtonGroup *modes, *formats;
    QMenu *history;
    QListWidget *list;
    QStackedWidget *pages;
    QLabel *count, *emptyTitle, *emptyHint, *settingsTitle, *tip, *nameLabel;
    QLabel *statusIcon, *statusTitle, *statusMessage;
    QLineEdit *name, *destination, *password;
    QComboBox *level;
    QProgressBar *bar;
    QPushButton *clear, *start, *cancel, *back, *openResult, *details;
    QWidget *editor, *nameRow, *locationRow, *formatRow, *levelRow;
    QList<QPushButton *> folderButtons;
};
