#include "archivejob.h"
#include "formats.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <stdio.h>
#endif

QString enginePath()
{
#ifdef Q_OS_WIN
    return QCoreApplication::applicationDirPath() + "/7zz.exe";
#else
    return QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../lib/7zip-desktop/7zz");
#endif
}

bool isArchive(const QString &path)
{
    const QFileInfo file(path);
    if (file.isDir())
        return false;
    const auto suffix = file.suffix().toLower();
    for (auto p = archive_suffixes; *p; ++p)
        if (suffix == *p)
            return true;
    return false;
}

QString defaultName(const QStringList &inputs)
{
    if (inputs.isEmpty())
        return {};
    const QFileInfo first(inputs.first());
    QString stem = inputs.size() > 1 ? first.dir().dirName()
                   : first.isDir() ? first.fileName() : first.completeBaseName();
#ifdef Q_OS_WIN
    // An input like "name .zip" must still produce a valid directory name.
    while (stem.endsWith('.') || stem.endsWith(' '))
        stem.chop(1);
    if (stem.contains(':'))
        stem.clear();
#endif
    if (stem.isEmpty() || stem == "." || stem == "..")
        return QStringLiteral("归档");
    return stem;
}

ArchiveJob::ArchiveJob(QObject *parent) : QObject(parent)
{
    killTimer.setSingleShot(true);
    connect(&killTimer, &QTimer::timeout, &process, &QProcess::kill);
    connect(&process, &QProcess::readyReadStandardOutput, this, &ArchiveJob::readProgress);
    connect(&process, &QProcess::readyReadStandardError, this, [this] {
        errors = (errors + process.readAllStandardError()).right(4096);
    });
    connect(&process, &QProcess::started, this, [this] {
        if (cancelling) {
            process.terminate();
        } else if (!request.password.isEmpty()) {
            // Never put secrets in argv. Creation may ask for confirmation.
            const auto line = request.password.toUtf8() + '\n';
            process.write(line);
            if (request.mode == Mode::Compress)
                process.write(line);
        }
        process.closeWriteChannel();
    });
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(Result::Failed, "无法启动 7zz，请检查安装是否完整。\n" + process.errorString());
    });
    connect(&process, &QProcess::finished, this, &ArchiveJob::complete);
}

QString ArchiveJob::validate() const
{
    if (request.inputs.isEmpty())
        return "请先添加文件。";
    if (request.name == "." || request.name == ".." || request.name.contains('/'))
        return "名称不能为 . 或 ..，也不能包含 /。";
#ifdef Q_OS_WIN
    static const QRegularExpression invalid(R"([\\:<>"|?*\x00-\x1F]|[. ]$|^(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$))",
                                             QRegularExpression::CaseInsensitiveOption);
    if (request.name.contains(invalid))
        return "名称含有 Windows 不允许的字符或保留名称。";
#endif
    if (request.password.contains('\n') || request.password.contains('\r'))
        return "密码不能包含换行符。";
    if (request.mode == Mode::Compress) {
        if (request.format != "7z" && request.format != "zip" && request.format != "tar")
            return "不支持该压缩格式。";
        if (request.format == "tar" && !request.password.isEmpty())
            return "TAR 不支持密码保护，请改用 7z 或 ZIP。";
        // ZipHandlerOut only accepts simple ASCII; the AES encoder caps it at 99 bytes.
        if (request.format == "zip" && (request.password.size() > 99 ||
            request.password.contains(QRegularExpression("[^ -~]"))))
            return "ZIP 密码最多 99 位，仅支持英文、数字、空格和半角符号。中文密码请用 7z。";
    }
    QSet<QString> names;
    const QString target = QFileInfo(request.directory.isEmpty()
        ? QFileInfo(request.inputs.first()).absolutePath() : request.directory).canonicalFilePath();
    for (const QString &path : request.inputs) {
        const QFileInfo file(path);
        if (!file.isFile() && !(request.mode == Mode::Compress && file.isDir()))
            return "文件不存在或类型不支持：\n" + path;
        if (request.mode != Mode::Compress)
            continue;
        auto key = file.fileName();
#ifdef Q_OS_WIN
        key = key.toCaseFolded();
        constexpr auto sensitivity = Qt::CaseInsensitive;
#else
        constexpr auto sensitivity = Qt::CaseSensitive;
#endif
        if (names.contains(key))
            return "有多个同名项目，请重命名后再添加：\n" + file.fileName();
        names.insert(key);
        if (file.isDir()) {
            const auto folder = file.canonicalFilePath();
            if (QDir(folder).isRoot() || target.compare(folder, sensitivity) == 0 ||
                target.startsWith(folder + '/', sensitivity))
                return "不能将压缩包保存在待压缩的文件夹内，请更改保存位置。";
        }
    }
    return {};
}

void ArchiveJob::start(Request options)
{
    if (active)
        return;
    active = true;
    cancelling = false;
    outputs.clear();
    index = 0;
    request = std::move(options);
    for (auto &path : request.inputs)
        path = QFileInfo(path).absoluteFilePath();
    const auto error = validate();
    if (!error.isEmpty())
        return finish(Result::Failed, error);
    next();
}

void ArchiveJob::next()
{
    errors.clear();
    progressTail.clear();
    const bool creating = request.mode == Mode::Compress;
    const auto &input = request.inputs.at(index);
    const auto parent = request.directory.isEmpty() ? QFileInfo(input).absolutePath() : request.directory;
    QStringList args = {"-bso0", "-bse2", "-bsp1", "-sccUTF-8", "-spd"};
    if (request.mode != Mode::Test) {
        // Stage on the same filesystem. Never merge with existing data or
        // expose partial results if the engine fails or the user cancels.
        staging = std::make_unique<QTemporaryDir>(QDir(parent).filePath(".7zip-XXXXXX"));
        if (!staging->isValid())
            return finish(Result::Failed, "无法写入保存位置，请检查权限和可用空间。\n" + parent);
    }
    // Windows can keep a child process's working directory locked during
    // teardown. Use explicit output paths so we can rename or clean staging.
    process.setWorkingDirectory(QCoreApplication::applicationDirPath());
    if (creating) {
        args.prepend("a");
        args << "-t" + request.format << "-sse" << "-snl";
        if (request.format != "tar")
            args << "-mx" + QString::number(request.level);
        if (!request.password.isEmpty())
            args << "-p" << (request.format == "7z" ? "-mhe=on" : "-mem=AES256");
        args << "--" << staging->filePath("data." + request.format) << request.inputs;
    } else {
        if (request.mode == Mode::Extract) {
            args.prepend("x");
            // -spod treats a literal '*' in a Linux directory name as data.
            args << "-spod" << "-o" + staging->path() << "-aou" << "-snl-" << "-snh-";
        } else {
            args.prepend("t");
        }
        args << "--" << input;
    }
    emit progress(index + 1, creating ? 1 : request.inputs.size(), -1);
    process.start(enginePath(), args);
}

void ArchiveJob::readProgress()
{
    // Console progress is rewritten using backspaces, not newline-delimited.
    static const QRegularExpression percent("(?:^|[\\x08\\r\\n]) *(\\d{1,3})%");
    const auto data = progressTail + process.readAllStandardOutput();
    auto matches = percent.globalMatch(QString::fromLatin1(data));
    int value = -1;
    while (matches.hasNext())
        value = matches.next().captured(1).toInt();
    progressTail = data.right(5);
    if (!cancelling && value >= 0 && value <= 100)
        emit progress(index + 1, request.mode == Mode::Compress ? 1 : request.inputs.size(), value);
}

QString ArchiveJob::publish()
{
    const bool creating = request.mode == Mode::Compress;
    const QString suffix = creating ? "." + request.format : "";
    const QString stem = !request.name.isEmpty() ? request.name
        : creating ? defaultName(request.inputs) : defaultName({request.inputs.at(index)});
    const auto source = creating ? staging->filePath("data" + suffix) : staging->path();
    const auto parent = QFileInfo(staging->path()).dir();
    for (int n = 1; n < 10000; ++n) {
        const auto name = stem + (n == 1 ? QString() : QString(" (%1)").arg(n)) + suffix;
        const auto path = parent.filePath(name);
        // Atomic even when quick actions race, including with dangling symlinks.
#ifdef Q_OS_WIN
        if (!MoveFileExW(QDir::toNativeSeparators(source).toStdWString().c_str(),
                         QDir::toNativeSeparators(path).toStdWString().c_str(), 0)) {
            const auto error = GetLastError();
            if (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS)
                continue;
            return QString("无法保存结果（Windows 错误 %1）：\n").arg(error) + path;
        }
#else
        if (::renameat2(AT_FDCWD, QFile::encodeName(source).constData(), AT_FDCWD,
                        QFile::encodeName(path).constData(), RENAME_NOREPLACE) != 0) {
            if (errno == EEXIST || errno == ENOTEMPTY)
                continue;
            return "无法保存结果：" + QString::fromLocal8Bit(strerror(errno)) + "\n" + path;
        }
#endif
        if (!creating)
            staging->setAutoRemove(false);
        outputs.append(path);
        return {};
    }
    return "同名文件过多，请更改保存位置或名称。";
}

void ArchiveJob::complete(int code, QProcess::ExitStatus status)
{
    killTimer.stop();
    if (cancelling)
        return finish(Result::Cancelled, "任务已取消");
    if (status != QProcess::NormalExit || code != 0) {
        QString reason = "处理失败，请检查文件和可用空间。";
        if (code == 255 && request.password.isEmpty())
            reason = "压缩包需要密码，请输入密码后重试。";
        else if (errors.toLower().contains("password"))
            reason = "请检查密码是否正确，以及压缩包是否完整。";
        else if (code == 1)
            reason = "部分文件无法处理，未保存不完整的结果。";
        else if (request.mode != Mode::Compress)
            reason = "无法读取压缩包，请检查格式和文件完整性。";
        return finish(Result::Failed, reason + "\n" + request.inputs.at(index) + "\n" +
                     QString::fromUtf8(errors).trimmed());
    }
    if (staging) {
        const auto error = publish();
        if (!error.isEmpty())
            return finish(Result::Failed, error);
        staging.reset();
    }
    if (request.mode != Mode::Compress && ++index < request.inputs.size())
        return next();
    finish(Result::Success, request.mode == Mode::Test ? "测试通过，压缩包完整" : "已完成");
}

void ArchiveJob::cancel()
{
    if (!active || cancelling)
        return;
    cancelling = true;
    if (process.state() == QProcess::Running)
        process.terminate();
    killTimer.start(2500);
}

void ArchiveJob::finish(Result result, const QString &message)
{
    killTimer.stop();
    staging.reset();
    request.password.clear();
    active = false;
    emit finished(result, message, outputs);
}
