#include "tools/ScriptsPane.h"

#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileSystemWatcher>
#include <QMenu>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>

namespace {
constexpr int kScriptRole = Qt::UserRole;   // index into m_scripts, -1 for groups
}

ScriptsPane::ScriptsPane(QWidget *parent)
    : QDockWidget(tr("Scripts"), parent), m_tree(new QTreeWidget(this)), m_watcher(new QFileSystemWatcher(this)),
      m_reload(new QTimer(this))
{
    setObjectName(QStringLiteral("dock.scripts"));
    m_tree->setObjectName(QStringLiteral("scripts.tree"));
    m_tree->setHeaderHidden(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setToolTip(tr("Double-click runs a script on the active document; right-click for more.\n"
                          "Scripts are files in %1 (subfolders are groups)")
                           .arg(QDir::toNativeSeparators(Scripts::directory())));
    setWidget(m_tree);
    m_reload->setSingleShot(true);
    m_reload->setInterval(300);
    connect(m_reload, &QTimer::timeout, this, &ScriptsPane::refresh);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, m_reload, qOverload<>(&QTimer::start));
    connect(m_watcher, &QFileSystemWatcher::fileChanged, m_reload, qOverload<>(&QTimer::start));
    auto run = [this](QTreeWidgetItem *item) {
        const int i = item ? item->data(0, kScriptRole).toInt() : -1;
        if (i >= 0 && i < m_scripts.size())
            emit runRequested(m_scripts.at(i));
    };
    connect(m_tree, &QTreeWidget::itemActivated, this, run);
    connect(m_tree, &QWidget::customContextMenuRequested, this, &ScriptsPane::showMenu);
    refresh();
}

void ScriptsPane::watch()
{
    if (!m_watcher->directories().isEmpty())
        m_watcher->removePaths(m_watcher->directories());
    if (!m_watcher->files().isEmpty())
        m_watcher->removePaths(m_watcher->files());
    QStringList dirs{Scripts::directory()};
    QDirIterator it(Scripts::directory(), QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext())
        dirs << it.next();
    m_watcher->addPaths(dirs);
    QStringList files;
    for (const Scripts::Script &s : std::as_const(m_scripts))
        files << s.path;   // header changes (name, input, output)
    if (!files.isEmpty())
        m_watcher->addPaths(files);
}

void ScriptsPane::refresh()
{
    m_scripts = Scripts::scan();
    m_tree->clear();
    QHash<QString, QTreeWidgetItem *> groups;
    for (int i = 0; i < m_scripts.size(); ++i) {
        const Scripts::Script &s = m_scripts.at(i);
        const QString group = s.group.isEmpty() ? tr("Scripts") : s.group;
        QTreeWidgetItem *&g = groups[group];
        if (!g) {
            g = new QTreeWidgetItem(m_tree, {group});
            g->setData(0, kScriptRole, -1);
            QFont f = g->font(0);
            f.setBold(true);
            g->setFont(0, f);
            g->setExpanded(true);
        }
        auto *item = new QTreeWidgetItem(g, {s.name});
        item->setData(0, kScriptRole, i);
        const bool macro = s.kind == Scripts::Script::Kind::Macro;
        item->setIcon(0, QIcon::fromTheme(macro ? QStringLiteral("media-record") : QStringLiteral("text-x-script"),
                                          style()->standardIcon(macro ? QStyle::SP_MediaPlay : QStyle::SP_FileIcon)));
        item->setToolTip(0, macro ? tr("Recorded macro\n%1").arg(QDir::toNativeSeparators(s.path))
                                  : tr("Input: %1, output: %2\n%3")
                                        .arg(s.input, s.output, QDir::toNativeSeparators(s.path)));
    }
    if (m_scripts.isEmpty()) {
        auto *hint = new QTreeWidgetItem(m_tree, {tr("No scripts yet")});
        hint->setData(0, kScriptRole, -1);
        hint->setToolTip(0, tr("Right-click > New Script, Tools > Record Script, or Use As Script in the editor's right-click menu"));
        hint->setFlags(Qt::ItemIsEnabled);
    }
    m_tree->expandAll();
    watch();
}

void ScriptsPane::showMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    const int i = item ? item->data(0, kScriptRole).toInt() : -1;
    QMenu menu(this);
    if (i >= 0 && i < m_scripts.size()) {
        const Scripts::Script s = m_scripts.at(i);
        menu.addAction(tr("&Run"), this, [this, s] { emit runRequested(s); });
        menu.addAction(tr("&Edit"), this, [this, s] { emit editRequested(s.path); });
        menu.addSeparator();
    }
    menu.addAction(tr("&New Script..."), this, &ScriptsPane::newScriptRequested);
    menu.addAction(tr("Open Scripts &Folder"), this,
                   [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Scripts::directory())); });
    menu.addAction(tr("Re&fresh"), this, &ScriptsPane::refresh);
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}
