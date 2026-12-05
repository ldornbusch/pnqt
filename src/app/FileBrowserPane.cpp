#include "app/FileBrowserPane.h"

#include "settings/Settings.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QSettings>
#include <QStorageInfo>
#include <QToolButton>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>

FileBrowserPane::FileBrowserPane(QWidget *parent)
    : QDockWidget(tr("File Browser"), parent), m_model(new QFileSystemModel(this)), m_tree(new QTreeView(this)),
      m_root(new QComboBox(this)), m_up(new QToolButton(this)), m_current(new QToolButton(this))
{
    setObjectName(QStringLiteral("dock.fileBrowser"));
    auto *box = new QWidget(this);
    auto *layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(2, 2, 2, 0);
    m_root->setObjectName(QStringLiteral("fileBrowser.root"));
    m_root->setEditable(true);
    m_root->setInsertPolicy(QComboBox::NoInsert);
    m_root->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_root->setMinimumContentsLength(8);
    m_root->setToolTip(tr("Folder shown below: pick one or type a path and press Enter"));
    m_up->setObjectName(QStringLiteral("fileBrowser.up"));
    m_up->setIcon(QIcon::fromTheme(QStringLiteral("go-up"), style()->standardIcon(QStyle::SP_FileDialogToParent)));
    m_up->setToolTip(tr("Parent folder"));
    m_up->setAutoRaise(true);
    m_current->setObjectName(QStringLiteral("fileBrowser.current"));
    m_current->setIcon(QIcon::fromTheme(QStringLiteral("go-jump"), style()->standardIcon(QStyle::SP_FileLinkIcon)));
    m_current->setToolTip(tr("Show the folder of the active document"));
    m_current->setAutoRaise(true);
    bar->addWidget(m_root, 1);
    bar->addWidget(m_up);
    bar->addWidget(m_current);
    layout->addLayout(bar);
    layout->addWidget(m_tree, 1);
    setWidget(box);

    m_model->setReadOnly(true);
    QSettings &ini = Settings::ini();
    setShowHidden(ini.value(QStringLiteral("browser/show_hidden"), false).toBool());
    m_tree->setObjectName(QStringLiteral("fileBrowser.tree"));
    m_tree->setModel(m_model);
    for (int c = 1; c < m_model->columnCount(); ++c)
        m_tree->hideColumn(c);   // name only, like PN
    m_tree->header()->hide();
    m_tree->setSortingEnabled(true);
    m_tree->sortByColumn(0, Qt::AscendingOrder);
    m_tree->setUniformRowHeights(true);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setToolTip(tr("Double-click a file to open it; right-click for more"));

    fillRoots();
    setRootPath(ini.value(QStringLiteral("browser/root"), QDir::homePath()).toString());

    connect(m_tree, &QTreeView::activated, this, [this](const QModelIndex &index) {
        if (!m_model->isDir(index))
            emit openRequested({m_model->filePath(index)});
    });
    connect(m_tree, &QWidget::customContextMenuRequested, this, &FileBrowserPane::showMenu);
    connect(m_root, &QComboBox::activated, this, [this](int i) {
        const QString data = m_root->itemData(i).toString();
        setRootPath(data.isEmpty() ? m_root->itemText(i) : data);
    });
    connect(m_root->lineEdit(), &QLineEdit::returnPressed, this, [this] { setRootPath(m_root->currentText()); });
    connect(m_up, &QToolButton::clicked, this, [this] {
        QDir d(rootPath());
        if (d.cdUp())
            setRootPath(d.absolutePath());
    });
    connect(m_current, &QToolButton::clicked, this, &FileBrowserPane::currentFileRequested);
}

void FileBrowserPane::fillRoots()
{
    const QSignalBlocker block(m_root);
    m_root->clear();
    m_root->addItem(QIcon::fromTheme(QStringLiteral("user-home"), style()->standardIcon(QStyle::SP_DirHomeIcon)),
                    tr("Home"), QDir::homePath());
    for (const QStorageInfo &v : QStorageInfo::mountedVolumes()) {
        if (!v.isValid() || !v.isReady())
            continue;
        const QString root = v.rootPath();
#ifndef Q_OS_WIN
        // Only the root and mounted media, not /proc, /snap and the like.
        if (root != QLatin1String("/") && !root.startsWith(QLatin1String("/media"))
            && !root.startsWith(QLatin1String("/mnt")) && !root.startsWith(QLatin1String("/run/media")))
            continue;
#endif
        const QString name = v.displayName() == root ? QDir::toNativeSeparators(root)
                                                     : QStringLiteral("%1 (%2)").arg(v.displayName(), QDir::toNativeSeparators(root));
        m_root->addItem(style()->standardIcon(QStyle::SP_DriveHDIcon), name, root);
    }
}

QString FileBrowserPane::rootPath() const
{
    return m_model->rootPath();
}

void FileBrowserPane::setRootPath(const QString &dir)
{
    const QString path = QDir(QDir::fromNativeSeparators(dir)).absolutePath();
    if (!QFileInfo(path).isDir())
        return;
    m_model->setRootPath(path);
    m_tree->setRootIndex(m_model->index(path));
    {
        const QSignalBlocker block(m_root);
        const int known = m_root->findData(path);
        if (known >= 0)
            m_root->setCurrentIndex(known);
        else
            m_root->setEditText(QDir::toNativeSeparators(path));
    }
    m_up->setEnabled(!QDir(path).isRoot());
    m_up->setToolTip(m_up->isEnabled() ? tr("Parent folder") : tr("Parent folder (this is the top of the drive)"));
    Settings::ini().setValue(QStringLiteral("browser/root"), path);
}

void FileBrowserPane::reveal(const QString &file)
{
    const QFileInfo fi(file);
    if (!fi.exists())
        return;
    const QString dir = fi.absolutePath();
    // Stay in the current folder when the file can be shown in it: it is
    // inside, and no hidden folder on the way keeps it out of the tree
    // (e.g. AppData on Windows).
    const QString root = rootPath();
    bool shown = !root.isEmpty()
                 && (dir == root || dir.startsWith(root.endsWith(QLatin1Char('/')) ? root : root + QLatin1Char('/')));
    if (shown && !(m_model->filter() & QDir::Hidden))
        for (QString p = dir; shown && p.size() > root.size(); p = QFileInfo(p).absolutePath())
            shown = !QFileInfo(p).isHidden();
    if (!shown)
        setRootPath(dir);
    const QModelIndex index = m_model->index(fi.absoluteFilePath());
    m_tree->setCurrentIndex(index);
    m_tree->scrollTo(index);
}

void FileBrowserPane::setShowHidden(bool on)
{
    QDir::Filters f = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs;
    if (on)
        f |= QDir::Hidden;
    m_model->setFilter(f);
    Settings::ini().setValue(QStringLiteral("browser/show_hidden"), on);
}

void FileBrowserPane::showMenu(const QPoint &pos)
{
    const QModelIndex at = m_tree->indexAt(pos);
    QStringList files;
    for (const QModelIndex &i : m_tree->selectionModel()->selectedRows())
        if (!m_model->isDir(i))
            files << m_model->filePath(i);
    const QString path = at.isValid() ? m_model->filePath(at) : rootPath();
    const bool isDir = !at.isValid() || m_model->isDir(at);

    QMenu menu(this);
    QAction *open = menu.addAction(tr("&Open"), this, [this, files] { emit openRequested(files); });
    open->setEnabled(!files.isEmpty());
    QAction *follow = menu.addAction(tr("Open and &Follow"), this, [this, files] { emit followRequested(files); });
    follow->setObjectName(QStringLiteral("fileBrowser.follow"));
    follow->setEnabled(!files.isEmpty());
    if (isDir && at.isValid())
        menu.addAction(tr("&Show This Folder Only"), this, [this, path] { setRootPath(path); });
    menu.addAction(tr("Open Con&taining Folder"), this, [path, isDir] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(isDir ? path : QFileInfo(path).absolutePath()));
    });
    menu.addAction(tr("Copy &Path"), this, [path] { QApplication::clipboard()->setText(QDir::toNativeSeparators(path)); });
    menu.addSeparator();
    QAction *hidden = menu.addAction(tr("Show &Hidden Files"));
    hidden->setCheckable(true);
    hidden->setChecked(m_model->filter().testFlag(QDir::Hidden));
    connect(hidden, &QAction::toggled, this, &FileBrowserPane::setShowHidden);
    menu.addAction(tr("&Refresh"), this, [this] {
        // QFileSystemModel watches the disk; this also rereads folders
        // whose watcher failed (network shares).
        const QString root = rootPath();
        m_model->setRootPath(QString());
        m_model->setRootPath(root);
        m_tree->setRootIndex(m_model->index(root));
    });
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}
