#include "window.h"
#include "../C/7zVersion.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QLibraryInfo>
#include <QStyle>
#include <QTranslator>
#include <algorithm>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("7zip-desktop");
    app.setApplicationVersion(MY_VERSION_NUMBERS);
    app.setDesktopFileName("7zip-desktop");
    app.setStyle("Fusion");
    auto palette = app.style()->standardPalette();
    palette.setColor(QPalette::PlaceholderText, QColor("#8793aa"));
    app.setPalette(palette);
    QTranslator translator;
    if (translator.load("qtbase_zh_CN", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription("7-Zip 桌面版");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOptions({{"compress", "添加到压缩包"}, {"extract", "解压到独立文件夹"},
                       {"test", "测试压缩包完整性"}, {"quick", "立即开始任务"}});
    parser.addPositionalArgument("路径", "本地文件或文件夹", "[--] [路径…]");
    parser.process(app);
    if (parser.isSet("compress") + parser.isSet("extract") + parser.isSet("test") > 1)
        parser.showHelp(2);
    const QStringList inputs = parser.positionalArguments();
    Mode mode = Mode::Compress;
    if (parser.isSet("test")) mode = Mode::Test;
    else if (parser.isSet("extract") || (!parser.isSet("compress") && !inputs.isEmpty()
             && std::all_of(inputs.cbegin(), inputs.cend(), isArchive))) mode = Mode::Extract;

    Window window;
    window.open(inputs, mode, parser.isSet("quick"));
    window.show();
    return app.exec();
}
