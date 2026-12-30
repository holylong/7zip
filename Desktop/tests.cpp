#include "window.h"
#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QStyle>
#include <QtTest>

namespace {
using Result = ArchiveJob::Result;

QString writeFile(const QDir &dir, const QString &name, const QByteArray &content = "test data")
{
    QFile file(dir.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
        return {};
    return file.fileName();
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}

void run(const Request &request, Result expected = Result::Success, int outputCount = 1)
{
    ArchiveJob job;
    QSignalSpy done(&job, &ArchiveJob::finished);
    job.start(request);
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 10000);
    const auto result = done.first();
    QVERIFY2(result[0].value<Result>() == expected, qPrintable(result[1].toString()));
    QCOMPARE(result[2].toStringList().size(), outputCount);
    QVERIFY(!job.running());
}

void capture(Window &window, const QString &name)
{
    if (qEnvironmentVariableIsSet("DESKTOP_SCREENSHOTS")) {
        QCoreApplication::processEvents();
        QVERIFY(window.grab().save(name + ".png"));
    }
}
}

class DesktopTest final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QApplication::setStyle("Fusion");
        auto palette = qApp->style()->standardPalette();
        palette.setColor(QPalette::PlaceholderText, QColor("#8793aa"));
        QApplication::setPalette(palette);
        QVERIFY(QFileInfo(enginePath()).isExecutable());
    }

    void roundTrip_data()
    {
        QTest::addColumn<QString>("format");
        QTest::addColumn<bool>("encrypted");
        for (const char *type : {"7z", "zip", "tar"}) {
            QTest::newRow(type) << QString(type) << false;
            if (QString(type) != "tar")
                QTest::newRow(qPrintable(QString(type) + "-encrypted")) << QString(type) << true;
        }
    }

    void roundTrip()
    {
        QFETCH(QString, format);
        QFETCH(bool, encrypted);
        QTemporaryDir tmp;
        QDir root(tmp.path());
        QVERIFY(root.mkdir("子目录"));
#ifdef Q_OS_WIN
        const QString output = "保存 & 归档";
        const auto file = writeFile(root, "-@原文 % &.txt");
#else
        const QString output = "保存 *";
        const auto file = writeFile(root, "-@原文 ?*.txt");
#endif
        QVERIFY(root.mkdir(output));
        QVERIFY(!file.isEmpty());
        QVERIFY(!writeFile(root, "-@原文 ab.txt").isEmpty());
        QVERIFY(!writeFile(root, "子目录/数据.bin", QByteArray("\0\1", 2)).isEmpty());
        Request req;
        req.inputs = {file, root.filePath("子目录")};
        req.directory = root.filePath(output);
        req.name = "一起打包";
        req.format = format;
        if (encrypted) {
            req.password = QStringLiteral("示例! test");
            if (format == "zip") {
                run(req, Result::Failed, 0);
                req.password = QStringLiteral("Example! test");
            }
        }
        run(req);
        const QString archive = req.directory + "/一起打包." + format;
        QVERIFY(QFileInfo::exists(archive));
        QVERIFY(isArchive(archive));
        req.mode = Mode::Test;
        req.inputs = {archive};
        run(req, Result::Success, 0);
        req.mode = Mode::Extract;
        req.name.clear();
        if (encrypted) {
            Request wrong = req;
            wrong.password.clear();
            run(wrong, Result::Failed, 0);
            wrong.password = QStringLiteral("not the example");
            run(wrong, Result::Failed, 0);
            QVERIFY(!root.exists(output + "/一起打包"));
        }
        run(req);
        QDir extracted(root.filePath(output + "/一起打包"));
        QCOMPARE(contents(extracted.filePath(QFileInfo(file).fileName())), QByteArray("test data"));
        QCOMPARE(contents(extracted.filePath("子目录/数据.bin")), QByteArray("\0\1", 2));
        QVERIFY(!extracted.exists("-@原文 ab.txt"));
    }

    void noOverwriteAndBatch()
    {
        QTemporaryDir tmp;
        QDir root(tmp.path());
        Request req;
        req.inputs = {writeFile(root, "文档.txt")};
        const auto original = writeFile(root, "文档.7z", "keep");
        run(req);
        run(req);
        QCOMPARE(contents(original), QByteArray("keep"));
        req.inputs = {root.filePath("文档 (2).7z"), root.filePath("文档 (3).7z")};
        req.mode = Mode::Extract;
        QVERIFY(root.mkdir("文档 (2)"));
        run(req, Result::Success, 2);
        QVERIFY(!root.exists("文档 (2)/文档.txt"));
        QVERIFY(root.exists("文档 (2) (2)/文档.txt"));
        QVERIFY(root.exists("文档 (3)/文档.txt"));
        req.inputs << original;
        run(req, Result::Failed, 2);
        QVERIFY(!root.exists("文档"));
        QVERIFY(root.entryList({".7zip-*"}, QDir::Hidden | QDir::Dirs).isEmpty());
    }

    void invalidInput()
    {
        QTemporaryDir tmp;
        QDir root(tmp.path());
        Request req;
        run(req, Result::Failed, 0);
        req.inputs = {tmp.path()};
        req.directory = tmp.path();
        run(req, Result::Failed, 0);
        req.inputs = {writeFile(root, "file.txt")};
        req.name = "../outside";
        run(req, Result::Failed, 0);
#ifdef Q_OS_WIN
        for (auto bad : {"..\\outside", "C:outside", "file:stream", "NUL", "aux.zip", "end.", "a?b"}) {
            req.name = bad;
            run(req, Result::Failed, 0);
        }
#endif
        req.name.clear();
        req.inputs << req.inputs.first();
        run(req, Result::Failed, 0);
        req.inputs = {root.filePath("missing")};
        run(req, Result::Failed, 0);
    }

    void cancelAndClean()
    {
        QTemporaryDir tmp;
        QDir root(tmp.path());
        Request req;
        req.inputs = {writeFile(root, "big.bin", QByteArray(8000000, 'x'))};
        ArchiveJob job;
        QSignalSpy done(&job, &ArchiveJob::finished);
        job.start(req);
        job.cancel();
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 5000);
        QCOMPARE(done.first()[0].value<Result>(), Result::Cancelled);
        QVERIFY(!root.exists("big.7z"));
        QVERIFY(root.entryList({".7zip-*"}, QDir::Hidden | QDir::Dirs).isEmpty());
    }

    void gui()
    {
        QTemporaryDir tmp;
        QDir root(tmp.path());
        Window window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *start = window.findChild<QPushButton *>("start");
        auto *list = window.findChild<QListWidget *>();
        QVERIFY(!start->isEnabled());
        QVERIFY(!window.findChild<QLabel *>("illustration")->pixmap().isNull());
        capture(window, "desktop");
        const auto file = writeFile(root, "会议纪要.txt");
        window.open({file, file}, Mode::Compress);
        QCOMPARE(list->count(), 1);
        QVERIFY(start->isEnabled());
        capture(window, "selection");
        QTest::mouseClick(start, Qt::LeftButton);
        QTRY_COMPARE(start->text(), QString("新建任务"));
        const auto archive = root.filePath("会议纪要.7z");
        QVERIFY(root.exists(archive));
        capture(window, "success");
        start->click();
        QMimeData data;
        data.setUrls({QUrl::fromLocalFile(archive)});
        QDragEnterEvent enter({150, 190}, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(QPointF(150, 190), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &drop);
        QCOMPARE(start->text(), QString("开始解压"));
        capture(window, "extract");
        start->click();
        QTRY_COMPARE(start->text(), QString("新建任务"));
        QCOMPARE(contents(root.filePath("会议纪要/会议纪要.txt")), QByteArray("test data"));
        start->click();
        window.open({archive}, Mode::Test, true);
        QTRY_COMPARE(start->text(), QString("新建任务"));
        QVERIFY(window.findChild<QFrame *>("status")->isVisible());
        capture(window, "test");
    }
};

QTEST_MAIN(DesktopTest)
#include "tests.moc"
