#include "window.h"
#include "glyphs.h"
#include "../C/7zVersion.h"

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QPainter>
#include <algorithm>

namespace {
constexpr auto accent = "#5a55df";
const QStringList verbs = {"压缩", "解压", "测试"};
const QStringList extensions = {"7z", "zip", "tar"};
enum Page { Empty, Selection, Status };

QLabel *label(const QString &text, const char *id)
{
    auto *l = new QLabel(text);
    l->setObjectName(id);
    l->setTextFormat(Qt::PlainText);
    return l;
}

QLabel *image(const QIcon &icon, int size)
{
    auto *l = new QLabel;
    l->setPixmap(icon.pixmap(QSize(size, size), qApp->devicePixelRatio()));
    return l;
}

QPushButton *button(const QString &text, const QIcon &icon, const char *id)
{
    auto *b = new QPushButton(icon, text);
    b->setObjectName(id);
    b->setCursor(Qt::PointingHandCursor);
    b->setIconSize({18, 18});
    return b;
}

QHBoxLayout *row(QWidget *parent = nullptr, int spacing = 8)
{
    auto *l = new QHBoxLayout(parent);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(spacing);
    return l;
}

QVBoxLayout *column(QWidget *parent, int margin = 0, int spacing = 0)
{
    auto *l = new QVBoxLayout(parent);
    l->setContentsMargins(margin, margin, margin, margin);
    l->setSpacing(spacing);
    return l;
}

QWidget *field(QLabel *title, QWidget *control)
{
    auto *w = new QWidget;
    auto *layout = column(w, 0, 6);
    title->setBuddy(control);
    layout->addWidget(title);
    layout->addWidget(control);
    return w;
}

// Keep the list virtualized, including the remove action, for large selections.
class FileDelegate final : public QStyledItemDelegate {
    const QIcon remove = Glyph::icon(Glyph::cross);
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return {100, 63}; }
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        const QRect r = opt.rect.adjusted(0, 2, 0, -2);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(opt.state & QStyle::State_Selected ? "#ededff" :
                          opt.state & QStyle::State_MouseOver ? "#f3f5fc" : "#f8f9fc"));
        p->drawRoundedRect(r, 9, 9);
        qvariant_cast<QIcon>(idx.data(Qt::DecorationRole)).paint(p, r.left()+14, r.top()+17, 25, 25);
        p->setPen(QColor("#27334a"));
        const auto text = r.adjusted(50, 6, -40, -7);
        p->drawText(text, Qt::AlignTop, opt.fontMetrics.elidedText(idx.data().toString(), Qt::ElideMiddle, text.width()));
        p->setPen(QColor("#6a7791"));
        auto font = opt.font;
        font.setPixelSize(12);
        p->setFont(font);
        p->drawText(text, Qt::AlignBottom, p->fontMetrics().elidedText(idx.data(Qt::UserRole).toString(), Qt::ElideMiddle, text.width()));
        remove.paint(p, r.right()-29, r.center().y()-8, 17, 17);
        p->restore();
    }
};
}

Window::Window()
{
    setObjectName("desktop");
    setWindowTitle("7-Zip 桌面版");
    setWindowIcon(QIcon(":/assets/7zip-desktop.svg"));
    setAcceptDrops(true);
    QFile sheet(":/assets/style.qss");
    sheet.open(QIODevice::ReadOnly);
    setStyleSheet(QString::fromUtf8(sheet.readAll()));

    auto *root = column(this);
    root->addWidget(makeHeader());
    auto *body = row(nullptr, 20);
    body->setContentsMargins(24, 22, 24, 23);
    body->addWidget(makeFiles(), 5);
    body->addWidget(makeOptions(), 3);
    root->addLayout(body, 1);
    setMode(Mode::Compress);
    resize(1000, 670);

    connect(&job, &ArchiveJob::progress, this, &Window::showProgress);
    connect(&job, &ArchiveJob::finished, this, &Window::finished);
    new QShortcut(QKeySequence::Open, this, [this] { if (!job.running()) chooseFiles(); });
    new QShortcut(QKeySequence("Ctrl+Return"), this, [this] { start->click(); });
    new QShortcut(QKeySequence::Delete, list, [this] { removeSelected(); }, Qt::WidgetShortcut);
}

QWidget *Window::makeHeader()
{
    auto *header = new QFrame;
    header->setObjectName("header");
    auto *layout = row(header, 10);
    layout->setContentsMargins(26, 14, 26, 14);
    layout->addWidget(image(windowIcon(), 39));
    layout->addWidget(label("7-Zip", "brand"));
    layout->addWidget(label(MY_VERSION_NUMBERS, "version"), 0, Qt::AlignVCenter);
    layout->addStretch();

    modes = new QButtonGroup(this);
    auto *switcher = new QFrame;
    switcher->setObjectName("switcher");
    auto *nav = row(switcher, 3);
    nav->setContentsMargins(4, 4, 4, 4);
    const char *icons[] = {Glyph::box, Glyph::unpack, Glyph::shield};
    for (int i = 0; i < verbs.size(); ++i) {
        auto icon = Glyph::icon(icons[i]);
        icon.addPixmap(Glyph::icon(icons[i], accent).pixmap(72), QIcon::Normal, QIcon::On);
        auto *tab = button(verbs[i], icon, "mode");
        tab->setCheckable(true);
        tab->setShortcut(QKeySequence(QString("Ctrl+%1").arg(i + 1)));
        tab->setToolTip(verbs[i] + "  ·  " + tab->shortcut().toString());
        modes->addButton(tab, i);
        nav->addWidget(tab);
    }
    connect(modes, &QButtonGroup::idClicked, this, [this](int i) { setMode(Mode(i)); });
    layout->addWidget(switcher);
    layout->addStretch();

    auto *recent = button("任务记录", Glyph::icon(Glyph::history), "flat");
    history = new QMenu(recent);
    recent->setToolTip("本次会话中已完成的任务");
    connect(recent, &QPushButton::clicked, this, [this, recent] {
        if (history->isEmpty()) {
            auto *empty = history->addAction("本次会话暂无已完成任务");
            empty->setEnabled(false);
        }
        history->popup(recent->mapToGlobal(QPoint(recent->width() - history->sizeHint().width(), recent->height()+4)));
    });
    layout->addWidget(recent);
    auto *about = button({}, Glyph::icon(Glyph::info), "flat");
    about->setToolTip("关于 7-Zip 与快捷键");
    about->setAccessibleName(about->toolTip());
    connect(about, &QPushButton::clicked, this, [this] {
        QMessageBox::about(this, "关于 7-Zip 桌面版",
            "7-Zip 桌面版  " MY_VERSION_NUMBERS "\n\nCtrl+O\t添加文件\nCtrl+1/2/3\t切换操作\n"
            "Ctrl+Enter\t开始任务\nDelete\t移除选中项\n\n"
            "7-Zip 引擎：" MY_COPYRIGHT_CR "\n独立桌面界面 · LGPL 2.1+ 及其他许可\n"
#ifdef Q_OS_WIN
            "使用 Qt 6（LGPL 3.0）· 许可证见程序目录下的 licenses 文件夹。"
#else
            "许可证：/usr/share/doc/7zip-desktop/"
#endif
        );
    });
    layout->addWidget(about);
    return header;
}

QWidget *Window::addButtons()
{
    auto *buttons = new QWidget;
    auto *layout = row(buttons, 12);
    auto *add = button("添加文件", Glyph::icon(Glyph::plus, "#ffffff"), "primary");
    add->setToolTip("选择一个或多个文件  ·  Ctrl+O");
    connect(add, &QPushButton::clicked, this, &Window::chooseFiles);
    auto *folder = button("添加文件夹", Glyph::icon(Glyph::folder), "secondary");
    connect(folder, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getExistingDirectory(this, "添加文件夹");
        if (!path.isEmpty())
            addFiles({path});
    });
    folderButtons << folder;
    layout->addWidget(add);
    layout->addWidget(folder);
    return buttons;
}

QWidget *Window::makeFiles()
{
    auto *card = new QFrame;
    card->setObjectName("card");
    auto *layout = column(card, 22, 17);
    auto *title = row();
    title->addWidget(image(Glyph::icon(Glyph::files, accent), 21));
    title->addWidget(label("文件列表", "heading"));
    count = label("0", "count");
    count->setAlignment(Qt::AlignCenter);
    title->addWidget(count);
    title->addStretch();
    clear = button("清空", Glyph::icon(Glyph::trash), "clear");
    connect(clear, &QPushButton::clicked, this, &Window::reset);
    title->addWidget(clear);
    layout->addLayout(title);
    pages = new QStackedWidget;
    pages->setObjectName("pages");
    layout->addWidget(pages, 1);

    auto *drop = new QFrame;
    drop->setObjectName("drop");
    auto *center = column(drop, 12);
    center->addStretch(4);
    auto *art = image(QIcon(":/assets/drop.svg"), 238);
    art->setObjectName("illustration");
    center->addWidget(art, 0, Qt::AlignHCenter);
    center->addSpacing(12);
    emptyTitle = label({}, "intro");
    emptyHint = label({}, "muted");
    center->addWidget(emptyTitle, 0, Qt::AlignHCenter);
    center->addSpacing(5);
    center->addWidget(emptyHint, 0, Qt::AlignHCenter);
    center->addSpacing(25);
    center->addWidget(addButtons(), 0, Qt::AlignHCenter);
    center->addStretch(5);
    pages->addWidget(drop);

    auto *selection = new QWidget;
    auto *selected = column(selection, 0, 14);
    list = new QListWidget;
    list->setItemDelegate(new FileDelegate(list));
    list->setUniformItemSizes(true);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    list->setMouseTracking(true);
    connect(list, &QListWidget::customContextMenuRequested, this, [this](QPoint point) {
        auto *item = list->itemAt(point);
        if (!item) return;
        QMenu menu(this);
        menu.addAction("打开所在位置", this, [this, item] { reveal(inputs.at(list->row(item))); });
        menu.addAction("移除所选项目", this, &Window::removeSelected);
        menu.exec(list->viewport()->mapToGlobal(point));
    });
    connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (list->viewport()->mapFromGlobal(QCursor::pos()).x() >= list->viewport()->width()-38) {
            inputs.removeAt(list->row(item));
            delete list->takeItem(list->row(item));
            refresh();
        }
    });
    selected->addWidget(list, 1);
    selected->addWidget(addButtons(), 0, Qt::AlignHCenter);
    pages->addWidget(selection);
    pages->addWidget(makeStatus());
    auto *foot = row(nullptr, 6);
    foot->addWidget(image(Glyph::icon(Glyph::shield, "#3b9f85"), 16));
    foot->addWidget(label("仅在本机处理，不上传文件", "note"));
    foot->addStretch();
    foot->addWidget(label("同名结果自动重命名", "note"));
    layout->addLayout(foot);
    return card;
}

QWidget *Window::makeOptions()
{
    auto *card = new QFrame;
    card->setObjectName("card");
    card->setMinimumWidth(316);
    card->setMaximumWidth(430);
    auto *layout = column(card, 22, 16);
    auto *title = row();
    title->addWidget(image(Glyph::icon(Glyph::sliders, accent), 21));
    settingsTitle = label({}, "heading");
    title->addWidget(settingsTitle);
    title->addStretch();
    layout->addLayout(title);
    editor = new QWidget;
    auto *form = column(editor, 0, 13);
    auto *choices = new QWidget;
    auto *buttons = row(choices);
    formats = new QButtonGroup(this);
    for (int i = 0; i < extensions.size(); ++i) {
        auto *b = button(i == 0 ? "7z" : extensions[i].toUpper(), {}, "format");
        b->setCheckable(true);
        formats->addButton(b, i);
        buttons->addWidget(b, 1);
    }
    formats->button(0)->setChecked(true);
    connect(formats, &QButtonGroup::idClicked, this, &Window::setFormat);
    formatRow = field(label("压缩格式", "field"), choices);
    form->addWidget(formatRow);
    name = new QLineEdit;
    name->setObjectName("name");
    name->setAcceptDrops(false);
    nameLabel = label({}, "field");
    auto *suffix = row(name);
    suffix->setContentsMargins(0, 0, 12, 0);
    suffix->addStretch();
    suffix->addWidget(label({}, "extension"));
    nameRow = field(nameLabel, name);
    form->addWidget(nameRow);
    level = new QComboBox;
    level->addItem("仅存储", 0);
    level->addItem("快速", 1);
    level->addItem("标准（推荐）", 5);
    level->addItem("最大压缩", 7);
    level->addItem("极限压缩", 9);
    level->setCurrentIndex(2);
    levelRow = field(label("压缩级别", "field"), level);
    form->addWidget(levelRow);
    destination = new QLineEdit;
    destination->setPlaceholderText("与源文件相同");
    destination->setObjectName("destination");
    destination->setAcceptDrops(false);
    destination->setClearButtonEnabled(true);
    auto *browse = destination->addAction(Glyph::icon(Glyph::folder, accent), QLineEdit::TrailingPosition);
    browse->setToolTip("选择保存位置");
    connect(browse, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getExistingDirectory(this, "选择保存位置", destination->text());
        if (!path.isEmpty()) destination->setText(path);
    });
    locationRow = field(label("保存位置", "field"), destination);
    form->addWidget(locationRow);
    password = new QLineEdit;
    password->setObjectName("password");
    password->setEchoMode(QLineEdit::Password);
    password->setMaxLength(255);
    password->setAcceptDrops(false);
    auto *reveal = password->addAction(Glyph::icon(Glyph::eye), QLineEdit::TrailingPosition);
    reveal->setToolTip("显示或隐藏密码");
    connect(reveal, &QAction::triggered, this, [this, reveal] {
        bool hidden = password->echoMode() == QLineEdit::Password;
        password->setEchoMode(hidden ? QLineEdit::Normal : QLineEdit::Password);
        reveal->setIcon(Glyph::icon(hidden ? Glyph::hidden : Glyph::eye));
    });
    form->addWidget(field(label("密码保护", "field"), password));
    tip = label({}, "muted");
    tip->setWordWrap(true);
    form->addWidget(tip);
    form->addStretch(1);
    layout->addWidget(editor, 1);
    start = button({}, {}, "start");
    start->setToolTip("Ctrl+Enter");
    connect(start, &QPushButton::clicked, this, [this] {
        if (pages->currentIndex() == Status) reset();
        else run();
    });
    layout->addWidget(start);
    return card;
}

QWidget *Window::makeStatus()
{
    auto *page = new QFrame;
    page->setObjectName("status");
    auto *layout = column(page, 24, 15);
    layout->addStretch();
    statusIcon = new QLabel;
    layout->addWidget(statusIcon, 0, Qt::AlignHCenter);
    statusTitle = label({}, "intro");
    layout->addWidget(statusTitle, 0, Qt::AlignHCenter);
    statusMessage = label({}, "muted");
    statusMessage->setAlignment(Qt::AlignCenter);
    statusMessage->setWordWrap(true);
    statusMessage->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(statusMessage);
    bar = new QProgressBar;
    bar->setTextVisible(false);
    layout->addWidget(bar);
    auto *actions = row(nullptr, 10);
    cancel = button("取消任务", {}, "secondary");
    back = button("返回列表", {}, "secondary");
    openResult = button("打开文件夹", Glyph::icon(Glyph::folder, "white"), "primary");
    details = button("查看详情", {}, "secondary");
    connect(cancel, &QPushButton::clicked, this, [this] {
        cancel->setEnabled(false);
        statusTitle->setText("正在取消…");
        job.cancel();
    });
    connect(back, &QPushButton::clicked, this, &Window::refresh);
    connect(openResult, &QPushButton::clicked, this, [this] { reveal(lastOutput); });
    connect(details, &QPushButton::clicked, this, [this] {
        QMessageBox box(QMessageBox::Warning, "任务详情", "7-Zip 未能完成操作", QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        box.setInformativeText(details->property("reason").toString().left(800));
        box.exec();
    });
    actions->addStretch();
    for (auto *b : {cancel, back, details, openResult}) actions->addWidget(b);
    actions->addStretch();
    layout->addLayout(actions);
    layout->addStretch();
    return page;
}

void Window::open(const QStringList &paths, Mode initial, bool quick)
{
    setMode(initial);
    addFiles(paths);
    if (quick && !inputs.isEmpty())
        QTimer::singleShot(0, this, &Window::run);
}

void Window::setMode(Mode next)
{
    if (job.running()) return;
    if (next != mode) {
        name->clear();
        clearPassword();
    }
    mode = next;
    modes->button(int(mode))->setChecked(true);
    const bool creating = mode == Mode::Compress;
    settingsTitle->setText(verbs.at(int(mode)) + "设置");
    emptyTitle->setText(creating ? "拖放文件或文件夹到这里" : "拖放压缩包到这里");
    emptyHint->setText(creating ? "支持同时添加多个文件和文件夹" : "支持 7z、ZIP、RAR、TAR 等格式");
    for (auto *b : folderButtons) b->setVisible(creating);
    formatRow->setVisible(creating);
    levelRow->setVisible(creating);
    locationRow->setVisible(mode != Mode::Test);
    nameLabel->setText(creating ? "压缩包名称" : "新建文件夹名称");
    name->setTextMargins(0, 0, creating ? 50 : 0, 0);
    tip->setVisible(!creating);
    tip->setText(mode == Mode::Extract ? "每个压缩包解压到独立文件夹，不会合并或覆盖已有文件。"
                                      : "检查压缩包中的文件是否完整，不会解压或写入文件。");
    setFormat(formats->checkedId());
    refresh();
}

void Window::setFormat(int id)
{
    const bool tar = mode == Mode::Compress && extensions.at(id) == "tar";
    auto *ext = name->findChild<QLabel *>("extension");
    ext->setText("." + extensions.at(id));
    ext->setVisible(mode == Mode::Compress);
    level->setEnabled(!tar);
    password->setEnabled(!tar);
    password->setPlaceholderText(mode != Mode::Compress ? "加密压缩包需填写"
        : tar ? "TAR 不支持密码保护" : extensions.at(id) == "zip"
        ? "可选，最多 99 位半角字符" : "可选，留空不加密");
    if (tar) clearPassword();
    if (mode == Mode::Compress) {
        tip->setVisible(tar);
        tip->setText(tar ? "TAR 只打包，不压缩。" : "");
    }
}

void Window::chooseFiles()
{
    QString filters = "所有文件 (*)";
    if (mode != Mode::Compress)
        filters.prepend("常用压缩包 (*.7z *.zip *.rar *.tar *.gz *.xz *.bz2 *.zst *.tgz *.001);;");
    addFiles(QFileDialog::getOpenFileNames(this, "添加文件", {}, filters));
}

void Window::addFiles(const QStringList &paths)
{
    if (paths.isEmpty() || job.running()) return;
    if (pages->currentIndex() == Status) reset();
    QSet<QString> seen(inputs.cbegin(), inputs.cend());
    const auto folderIcon = Glyph::icon(Glyph::folder, "#dc9728");
    const auto packageIcon = Glyph::icon(Glyph::box, accent);
    const auto fileIcon = Glyph::icon(Glyph::files, "#5089dc");
    for (const auto &path : paths) {
        const QFileInfo file(path);
        const auto full = file.absoluteFilePath();
        if (seen.contains(full)) continue;
        seen.insert(full);
        inputs << full;
        auto *item = new QListWidgetItem(file.isDir() ? folderIcon : isArchive(full) ? packageIcon : fileIcon,
                                         file.fileName(), list);
        const QString size = file.isDir() ? QStringLiteral("文件夹") : QLocale().formattedDataSize(file.size(), 1);
        item->setData(Qt::UserRole, size + "  ·  " + file.absolutePath());
        item->setToolTip(full.toHtmlEscaped());
    }
    refresh();
}

void Window::removeSelected()
{
    if (job.running()) return;
    for (auto *item : list->selectedItems()) {
        inputs.removeAt(list->row(item));
        delete list->takeItem(list->row(item));
    }
    refresh();
}

void Window::refresh()
{
    pages->setCurrentIndex(inputs.isEmpty() ? Empty : Selection);
    count->setText(QString::number(inputs.size()));
    clear->setVisible(!inputs.isEmpty());
    nameRow->setVisible(mode == Mode::Compress || (mode == Mode::Extract && inputs.size() <= 1));
    name->setPlaceholderText(inputs.isEmpty() ? "根据文件名自动生成" : defaultName(inputs));
    editor->setEnabled(true);
    start->setText("开始" + verbs.at(int(mode)));
    start->setIcon(Glyph::icon(Glyph::arrow, "white"));
    start->setEnabled(!inputs.isEmpty());
}

void Window::clearPassword()
{
    password->clear();
    password->setEchoMode(QLineEdit::Password);
    password->actions().first()->setIcon(Glyph::icon(Glyph::eye));
}

void Window::reset()
{
    list->clear();
    inputs.clear();
    name->clear();
    clearPassword();
    destination->clear();
    refresh();
}

void Window::run()
{
    if (job.running() || inputs.isEmpty()) return;
    Request request;
    request.mode = mode;
    request.inputs = inputs;
    request.format = extensions.at(formats->checkedId());
    request.level = level->currentData().toInt();
    request.password = password->text();
    if (mode != Mode::Test) {
        request.directory = destination->text();
        if (!nameRow->isHidden()) request.name = name->text().trimmed();
        if (mode == Mode::Compress && request.name.endsWith("." + request.format, Qt::CaseInsensitive))
            request.name.chop(request.format.size()+1);
    }
    pages->setCurrentIndex(Status);
    for (auto *b : modes->buttons()) b->setEnabled(false);
    editor->setEnabled(false);
    start->setEnabled(false);
    clear->hide();
    cancel->setEnabled(true);
    cancel->show();
    bar->show();
    openResult->hide();
    back->hide();
    details->hide();
    statusIcon->setPixmap(windowIcon().pixmap(68));
    clearPassword();
    job.start(std::move(request));
}

void Window::showProgress(int current, int total, int percent)
{
    const auto operation = "正在" + verbs.at(int(mode));
    statusTitle->setText(operation + (percent < 0 ? "…" : QString("  %1%").arg(percent)));
    const auto file = QFileInfo(inputs.at(current - 1)).fileName();
    statusMessage->setText((total > 1 ? QString("%1 / %2   ·   ").arg(current).arg(total) : "") +
                           fontMetrics().elidedText(file, Qt::ElideMiddle, 230));
    bar->setRange(0, percent < 0 ? 0 : total * 100);
    bar->setValue((current - 1) * 100 + qMax(percent, 0));
}

void Window::finished(ArchiveJob::Result result, const QString &message, const QStringList &outputs)
{
    if (closing) {
        close();
        return;
    }
    const bool ok = result == ArchiveJob::Result::Success;
    const bool error = result == ArchiveJob::Result::Failed;
    for (auto *b : modes->buttons()) b->setEnabled(true);
    bar->hide();
    cancel->hide();
    back->show();
    details->setVisible(error);
    details->setProperty("reason", message);
    openResult->setVisible(ok && !outputs.isEmpty());
    start->setEnabled(true);
    start->setText("新建任务");
    start->setIcon(Glyph::icon(Glyph::plus, "white"));
    statusIcon->setPixmap(Glyph::icon(ok ? Glyph::check : error ? Glyph::info : Glyph::cross,
                                      ok ? "#209778" : error ? "#d66545" : "#68728b").pixmap(54));
    const auto verb = verbs.at(int(mode));
    statusTitle->setText(ok ? verb + "完成" : error ? verb + "失败" : "任务已取消");
    QString summary = message.section('\n', 0, 0);
    if (!outputs.isEmpty()) {
        lastOutput = outputs.first();
        if (!ok) summary += QString("\n已保留 %1 个完成的结果，可从任务记录打开。").arg(outputs.size());
        else if (outputs.size() > 1) summary = QString("已生成 %1 个文件夹，可从任务记录分别打开。").arg(outputs.size());
        else summary = fontMetrics().elidedText(QFileInfo(lastOutput).fileName(), Qt::ElideMiddle, 280);
    }
    statusMessage->setText(summary);
    const auto completed = (ok && mode == Mode::Test) ? inputs : outputs;
    for (const auto &path : completed) {
        if (!history->isEmpty() && !history->actions().first()->isEnabled()) history->clear();
        auto *action = new QAction(verb + "   ·   " + fontMetrics().elidedText(QFileInfo(path).fileName(),
                                   Qt::ElideMiddle, 300).replace("&", "&&"), history);
        connect(action, &QAction::triggered, this, [this, path] { reveal(path); });
        history->insertAction(history->isEmpty() ? nullptr : history->actions().first(), action);
        if (history->actions().size() > 20) delete history->actions().last();
    }
}

void Window::reveal(const QString &path)
{
    const QFileInfo file(path);
    const auto location = file.isDir() ? file.absoluteFilePath() : file.absolutePath();
    if (!file.exists() || !QDesktopServices::openUrl(QUrl::fromLocalFile(location)))
        QMessageBox::warning(this, "打开失败", "找不到结果，或无法打开文件管理器。");
}

void Window::setDragging(bool value)
{
    pages->setProperty("dragging", value);
    pages->style()->unpolish(pages);
    pages->style()->polish(pages);
    pages->update();
}

void Window::dragEnterEvent(QDragEnterEvent *event)
{
    if (job.running() || !event->mimeData()->hasUrls()) return;
    for (const auto &url : event->mimeData()->urls())
        if (!url.isLocalFile()) return;
    event->acceptProposedAction();
    setDragging(true);
}

void Window::dragLeaveEvent(QDragLeaveEvent *)
{
    setDragging(false);
}

void Window::dropEvent(QDropEvent *event)
{
    setDragging(false);
    if (job.running()) return;
    QStringList paths;
    for (const auto &url : event->mimeData()->urls())
        if (url.isLocalFile()) paths << url.toLocalFile();
    if (paths.isEmpty()) return;
    if (pages->currentIndex() == Status) reset();
    if (mode == Mode::Compress && inputs.isEmpty() && std::all_of(paths.cbegin(), paths.cend(), isArchive))
        setMode(Mode::Extract);
    addFiles(paths);
    event->setDropAction(Qt::CopyAction);
    event->accept();
}

void Window::closeEvent(QCloseEvent *event)
{
    if (!job.running()) return;
    event->ignore();
    if (closing) return;
    const auto answer = QMessageBox::question(this, "任务仍在运行", "要取消当前任务并关闭窗口吗？",
                                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        if (!job.running()) return event->accept();
        closing = true;
        job.cancel();
    }
}
