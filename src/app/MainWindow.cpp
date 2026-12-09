#include "app/MainWindow.h"
#include "schemes/StyleApplier.h"
#include "app/MainWindowParts.h"

#include "app/FileDialogs.h"
#include "schemes/FileAssoc.h"
#include "prefs/PairListPage.h"
#include "app/IntegrationPage.h"
#include "app/FileAssociations.h"
#include "prefs/SchemeOptionsPage.h"
#include "app/PageSetupDialog.h"
#include "editor/Exporter.h"
#include "editor/Printing.h"
#include <QMimeData>
#include <QSpinBox>
#include <QPrintDialog>
#include <QPrinter>
#include "app/AboutDialog.h"
#include "app/WindowArranger.h"
#include "session/SessionManager.h"
#include "session/SessionStore.h"

#include "clips/ClipsPane.h"
#include "app/FileBrowserPane.h"
#include "app/FocusMode.h"
#include "guidance/Guidance.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "app/OpenFilesPane.h"
#include "prefs/KeyboardPage.h"
#include "prefs/PreferencesDialog.h"
#include "prefs/StylesPage.h"
#include "prefs/Registry.h"
#include "projects/Project.h"
#include "projects/ProjectsPane.h"
#include "clips/ClipSession.h"

#include "app/DocumentTabBar.h"

#include "editor/EditorChild.h"
#include "editor/SciUtil.h"
#include "editor/CharInfo.h"
#include "features/EncodingFixes.h"
#include "editor/CommandBar.h"
#include "help/HelpContext.h"
#include "help/HelpWindow.h"
#include "editor/EditorCommands.h"
#include "editor/MiniToolBar.h"
#include "app/SaveModifiedDialog.h"
#include "app/ToolbarDialog.h"
#include "diff/CompareDialog.h"
#include "tools/ToolDialogs.h"
#include "tools/ToolRunner.h"
#include "diff/DiffWindow.h"
#include "editor/EditorView.h"
#include "features/FileReplace.h"
#include "features/FindResultsPane.h"
#include "features/Follow.h"
#include "features/OverlaySession.h"
#include "features/QuickFindBar.h"
#include "features/Regex.h"
#include "projects/ProjectTemplate.h"
#include "features/JumpToDialog.h"
#include <QPainter>
#include "features/TagsPane.h"
#include "tools/ScriptsPane.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QTimer>
#include <QAction>
#include <QActionGroup>
#include <functional>
#include <QApplication>
#include <QWidgetAction>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDataStream>
#include <QStyleOption>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QPushButton>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMdiArea>
#include <QWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QScrollBar>
#include <QStyle>
#include <QToolBar>
#include <QToolTip>
#include <QSaveFile>
#include <QHelpEvent>
#include <QRegularExpression>
#include <QCheckBox>
#include <QToolButton>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

namespace {

// Timings (ms).
constexpr int kReloadNoteMs = 20000;        // "Reloaded: n changes" stays in the status bar
constexpr int kMcpStartDelayMs = 200;       // MCP starts after the first paint
constexpr int kBackgroundDelayMs = 60;      // MDI background redrawn after resizing stops
constexpr int kTagsWhileTypingMs = 1200;    // Tags pane refreshed after typing stops
constexpr int kCtagsCheckDelayMs = 1500;    // whether ctags exists, asked once the window is up
constexpr int kDiskWatchSyncMs = 200;       // watched files brought up to date after opening/closing
constexpr int kDiskChangeMs = 150;          // changes on disk gathered before asking
constexpr int kMcpFlashMs = 1500;           // the MCP label lights up on a call
constexpr qint64 kArrangeAgainMs = 60000;   // Arrange pressed again: the next layout

// The mouse's back and forward buttons, anywhere in the main window.
class NavMouseButtons : public QObject {
public:
    explicit NavMouseButtons(MainWindow *mw) : QObject(mw), m_mw(mw) { qApp->installEventFilter(this); }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        // The second of two fast clicks arrives as a double click.
        if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonDblClick)
            return false;
        const Qt::MouseButton button = static_cast<QMouseEvent *>(event)->button();
        if (button != Qt::BackButton && button != Qt::ForwardButton)
            return false;
        auto *w = qobject_cast<QWidget *>(watched);
        if (!w || w->window() != m_mw)
            return false;
        if (button == Qt::BackButton)
            m_mw->navigateBack();
        else
            m_mw->navigateForward();
        return true;
    }

private:
    MainWindow *m_mw;
};

void installNavMouseButtons(MainWindow *mw)
{
    new NavMouseButtons(mw);
}

}   // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_mdi(new MdiBackground::Area(this)), m_quickFind(new QuickFindBar(this)),
      m_tabStrip(new DocumentTabStrip(this)), m_tabs(m_tabStrip->tabBar())
{
    m_workspace = new Projects::Workspace;   // first: command states look at it
    m_workspace->setParent(this);
    setWindowTitle(tr("Programmer's Notepad"));
    setAcceptDrops(true);
    m_mdi->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_mdi->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    m_centralLayout = layout;
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_tabStrip);
    layout->addWidget(m_mdi, 1);
    layout->addWidget(m_quickFind);
    connect(m_tabs, &DocumentTabBar::editorActivated, this, [this](QMdiSubWindow *w) {
        m_mdi->setActiveSubWindow(w);
        if (auto *e = qobject_cast<EditorChild *>(w))
            e->editor()->setFocus();
        else if (w->widget())
            w->widget()->setFocus();
    });
    connect(m_tabs, &DocumentTabBar::editorCloseRequested, this, [](QMdiSubWindow *w) { w->close(); });
    connect(m_tabs, &DocumentTabBar::newDocumentRequested, this, [this] { newDocument(); });
    connect(m_tabs, &DocumentTabBar::editorContextMenu, this, [this](QMdiSubWindow *, const QPoint &pos) {
        updateCommandStates();
        m_tabMenu->exec(pos);
    });
    m_quickFind->hide();
    setCentralWidget(central);
    connect(m_quickFind, &QuickFindBar::findRequested, this, &MainWindow::quickFind);
    connect(m_quickFind, &QuickFindBar::closed, this, [this] {
        if (EditorChild *e = activeEditor())
            e->editor()->setFocus();
    });

    m_posLabel = new QLabel(this);
    m_schemeLabel = new QLabel(this);
    m_encodingLabel = new QLabel(this);
    m_eolLabel = new QLabel(this);
    m_modLabel = new QLabel(this);
    m_insLabel = new QLabel(this);
    m_selLabel = new QLabel(this);
    m_charLabel = new QLabel(this);
    m_charLabel->setObjectName(QStringLiteral("status.character"));
    m_charLabel->setToolTip(tr("The character at the caret. Double-click: Byte View"));
    m_charLabel->installEventFilter(this);
    m_posLabel->setObjectName(QStringLiteral("status.position"));
    m_modLabel->setObjectName(QStringLiteral("status.modified"));
    m_schemeLabel->setObjectName(QStringLiteral("status.scheme"));
    m_encodingLabel->setObjectName(QStringLiteral("status.encoding"));
    m_eolLabel->setObjectName(QStringLiteral("status.lineEndings"));
    m_insLabel->setObjectName(QStringLiteral("status.overtype"));
    m_selLabel->setObjectName(QStringLiteral("status.selection"));
    // PN's panes and their double-clicks.
    m_posLabel->setToolTip(tr("[line:column] : lines. Double-click: Go to Line"));
    m_insLabel->setToolTip(tr("Insert or overtype mode (Insert key). Double-click to switch"));
    m_modLabel->setToolTip(tr("Shows Modified while the document has unsaved changes"));
    m_schemeLabel->setToolTip(tr("The document's scheme (View > Change Scheme)"));
    m_encodingLabel->setToolTip(tr("How the file is stored on disk (File > Encoding)"));
    m_eolLabel->setToolTip(tr("The document's line endings (Tools > Line Endings)"));
    m_selLabel->setToolTip(tr("The selection and messages from commands"));
    m_modLabel->setMinimumWidth(m_modLabel->fontMetrics().horizontalAdvance(tr("Modified")) + 12);
    m_insLabel->setMinimumWidth(m_insLabel->fontMetrics().horizontalAdvance(QStringLiteral("OVR")) + 12);
    m_posLabel->installEventFilter(this);
    m_insLabel->installEventFilter(this);
    statusBar()->addWidget(m_selLabel, 1);
    m_recLabel = new QLabel(tr("● REC"), this);
    m_recLabel->setObjectName(QStringLiteral("status.recording"));
    m_recLabel->setToolTip(tr("Recording a macro: Tools > Stop Recording saves it"));
    m_recLabel->hide();
    statusBar()->addPermanentWidget(m_recLabel);
    // "Reloaded: 4 changes (+12 −3)" after a file changed on disk was
    // reloaded; the link shows the old and the new text in a Diff window.
    m_followLabel = new QLabel(this);
    m_followLabel->setObjectName(QStringLiteral("status.following"));
    m_followLabel->setToolTip(tr("The file is followed: new lines appear as they are written; read-only (View > Follow File)"));
    m_followLabel->setContentsMargins(8, 0, 8, 0);
    m_followLabel->hide();
    statusBar()->addPermanentWidget(m_followLabel);
    m_reloadLabel = new QLabel(this);
    m_reloadLabel->setObjectName(QStringLiteral("status.reloaded"));
    m_reloadLabel->setToolTip(tr("Lines changed by the reload. Click to compare the text before and after it"));
    m_reloadLabel->setContentsMargins(8, 0, 8, 0);
    m_reloadLabel->hide();
    statusBar()->addPermanentWidget(m_reloadLabel);
    m_reloadTimer = new QTimer(this);
    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(kReloadNoteMs);
    connect(m_reloadTimer, &QTimer::timeout, m_reloadLabel, &QWidget::hide);
    connect(m_reloadLabel, &QLabel::linkActivated, this, [this] {
        if (!m_reloadEditor)
            return;
        openDiff(DiffWindow::Source(DiffWindow::fromText(tr("%1 before the reload").arg(m_reloadEditor->displayName()),
                                                         m_reloadBefore)),
                 DiffWindow::fromEditor(m_reloadEditor));
        m_reloadLabel->hide();
    });
    for (QLabel *l : {m_charLabel, m_posLabel, m_modLabel, m_schemeLabel, m_encodingLabel, m_eolLabel, m_insLabel}) {
        l->setContentsMargins(8, 0, 8, 0);
        statusBar()->addPermanentWidget(l);
    }
    // As thin as PN's: one line of text, no extra padding around it.
    statusBar()->setStyleSheet(QStringLiteral("QStatusBar::item { border: none; }"));
    statusBar()->setFixedHeight(statusBar()->fontMetrics().height() + 4);

    QSettings &ini = Settings::ini();
    m_recent.setMaxSize(Prefs::number(QStringLiteral("general.mruSize")));
    m_recent.load(ini, QStringLiteral("files/recent"));
    m_recentProjects.setMaxSize(m_recent.maxSize());
    m_recentProjects.load(ini, QStringLiteral("files/recent_projects"));

    createCommands();
    createMenus();
    {
        QString error;
        if (!m_tools.load(Tools::Store::defaultPath(), &error))
            qWarning("UserTools.xml: %s", qPrintable(error));
        updateToolActions(true);
    }
    // Keyboard mapping: the shortcuts above are the defaults; saved changes apply now.
    m_keymap = new Prefs::Keymap(this);
    {
        QList<QAction *> ordered;   // creation order (the menus' order)
        for (QAction *a : actions())
            if (!a->objectName().isEmpty() && m_commands.value(a->objectName()) == a)
                ordered << a;
        m_keymap->setCommands(ordered);
        for (QAction *a : std::as_const(ordered))
            updateToolTip(a);
    }
    connect(m_keymap, &Prefs::Keymap::changed, this, [this](const QString &id) {
        if (QAction *a = command(id)) {
            updateToolTip(a);
            if (MiniToolBar::commandIds().contains(id))
                for (EditorChild *e : editors())
                    e->miniToolBar()->setShortcut(id, a->shortcut());
        }
    });
    m_tabStrip->setCloseAction(command(QStringLiteral("file.close")));
    createToolbar();
    createOverlayToolbar();
    createEditorContextMenu();
    setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowNestedDocks | QMainWindow::AllowTabbedDocks);

    m_mdi->setActivationOrder(Prefs::flag(QStringLiteral("general.tabOrderRecent")) ? QMdiArea::ActivationHistoryOrder
                                                                                  : QMdiArea::CreationOrder);
    // MCP server: after the first paint (startup budget).
    QTimer::singleShot(kMcpStartDelayMs, this, &MainWindow::updateMcp);

    // The background picture follows the MDI area's size (debounced).
    m_backgroundTimer = new QTimer(this);
    m_backgroundTimer->setSingleShot(true);
    m_backgroundTimer->setInterval(kBackgroundDelayMs);
    connect(m_backgroundTimer, &QTimer::timeout, this, &MainWindow::updateMdiBackground);
    m_mdi->viewport()->installEventFilter(this);

    // Tags (ctags): results per document; the pane follows the active one.
    m_tagsManager = new Tags::Manager(this);
    m_tagsTimer = new QTimer(this);
    m_tagsTimer->setSingleShot(true);
    m_tagsTimer->setInterval(kTagsWhileTypingMs);
    connect(m_tagsTimer, &QTimer::timeout, this, [this] {
        if (EditorChild *e = activeEditor())
            refreshTags(e);
    });
    connect(m_tagsManager, &Tags::Manager::updated, this, [this](QObject *key) {
        if (m_tagsPane && Prefs::flag(QStringLiteral("classic.tagsAllFiles")))
            showAllFileTags();
        else if (m_tagsPane && key == activeEditor())
            m_tagsPane->setTags(m_tagsManager->tags(key));
    });
    connect(m_tagsManager, &Tags::Manager::failed, this, [this](QObject *, const QString &message) {
        m_tagsUnavailable = Tags::unavailableReason();
        if (m_tagsPane)
            m_tagsPane->setMessage(tr("No tags: %1").arg(message));
        updateCommandStates();
    });
    // The two hooks are process-wide and outlive this window (the tests
    // make several main windows): they hold it by a guarded pointer.
    CommandBar::setCompletionProvider([self = QPointer<MainWindow>(this)] {
        return self ? self->commandLineCompletions() : QStringList();
    });
    Help::Context::install();   // F1, Help buttons in dialogs, "?" on panes
    EditorChild::setAutocompleteWordsHook([self = QPointer<MainWindow>(this)](const EditorChild *e) {
        QStringList words;
        if (!self)
            return words;
        for (const Tags::Tag &t : self->m_tagsManager->tags(const_cast<EditorChild *>(e)))
            words << t.name;
        return words;
    });
    // Whether ctags exists is checked once the window is up (it runs a
    // process, in the background); the answer arrives later.
    QTimer::singleShot(kCtagsCheckDelayMs, this, [this] {
        m_tagsUnavailable = Tags::unavailableReason();
        updateCommandStates();
    });
    connect(Tags::checkNotifier(), &Tags::CheckNotifier::checked, this, [this] {
        m_tagsUnavailable = Tags::unavailableReason();
        if (m_tagsPane && !m_tagsUnavailable.isEmpty())
            m_tagsPane->setMessage(tr("No tags: %1").arg(m_tagsUnavailable));
        updateCommandStates();
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive)
            QTimer::singleShot(0, this, [this] { checkDiskChanges(); });
    });
    m_nav = new Nav::History(this);
    connect(m_nav, &Nav::History::changed, this, &MainWindow::updateNavCommands);
    installNavMouseButtons(this);
    connect(m_mdi, &QMdiArea::subWindowActivated, this, [this] {
        if (EditorChild *e = activeEditor())
            QTimer::singleShot(0, e, [this, e] { checkDiskChanges(e); });
        // A window switch is a jump: from the caret in the old window.
        if (EditorChild *e = activeEditor(); e && !e->isPending()) {
            auto *old = qobject_cast<EditorChild *>(m_navAt.doc);
            if (old && old != e && !old->isPending())
                navNote(old);
            navNote(e);
        }
        if (m_recording)
            recordInto(activeEditor());
        showActiveTags();
        m_tabs->setCurrentEditor(m_mdi->currentSubWindow());
        updateTabBar();
        updateStatus();
    });
    updateTabBar();
    connect(&Prefs::Registry::instance(), &Prefs::Registry::changed, this, &MainWindow::preferenceChanged);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        updateNightModeActions();
        updateMdiBackground();
        m_recLabel->setStyleSheet(StyleApplier::messageStyle(StyleApplier::Message::Error) + QStringLiteral(" font-weight: bold"));
    });
    updateMdiBackground();
    m_recLabel->setStyleSheet(StyleApplier::messageStyle(StyleApplier::Message::Error) + QStringLiteral(" font-weight: bold"));
    connect(&SchemeRegistry::instance(), &SchemeRegistry::reloaded, this, [this] {
        updateSchemeCombo();
        updateStatus();
        const QStringList errors = SchemeRegistry::instance().errors();
        statusBar()->showMessage(errors.isEmpty() ? tr("Schemes reloaded")
                                                  : tr("Scheme error: %1").arg(errors.first()),
                                 errors.isEmpty() ? 3000 : 15000);
    });

    connect(m_workspace, &Projects::Workspace::changed, this, [this] { updateCommandStates(); });
    connect(m_workspace, &Projects::Workspace::activeProjectChanged, this, [this] {
        updateToolActions(true);
        updateCommandStates();
    });
    // Clip variables ${PN_ProjectName} etc.
    EditorChild::setClipContextHook([ws = QPointer<Projects::Workspace>(m_workspace)](ClipContext *ctx) {
        if (!ws)
            return;
        if (Projects::Project *p = ws->activeProject()) {
            ctx->projectFile = p->fileName;
            ctx->projectName = p->name;
        }
        ctx->groupFile = ws->fileName;
        ctx->groupName = ws->name;
    });

    m_lastDir = ini.value(QStringLiteral("files/last_dir")).toString();
    if (!restoreGeometry(ini.value(QStringLiteral("window/geometry")).toByteArray()))
        resize(1000, 700);
    const QByteArray savedState = ini.value(QStringLiteral("window/state")).toByteArray();
    restoreState(savedState);
    setProperty("pnqtSavedState", savedState);   // placeDock: was a pane in it?
    updateStatus();
    m_session = new SessionManager(this);
    // Panes that were open last time come back after the first paint (a
    // restored session may replace the list before that).
    m_startPanes = ini.value(QStringLiteral("window/docks")).toStringList();
    QTimer::singleShot(0, this, [this] { createPanes(m_startPanes); });
}

void MainWindow::createPanes(const QStringList &docks)
{
    for (const Pane &p : panes())
        if (docks.contains(p.dock))
            p.get(this);
}

MainWindow::~MainWindow()
{
    // Give panes and toolbars back to their docks while the window is whole.
    if (m_focusMode && m_focusMode->isActive())
        m_focusMode->leave();
    delete m_focusMode;
    m_focusMode = nullptr;
    // Windows still open (destroyed without closeEvent): their teardown
    // must not call back into this half-destroyed main window.
    m_mdi->disconnect(this);
    // Documents and Diff windows, also closed ones still waiting for
    // deleteLater (no longer in subWindowList()).
    for (QMdiSubWindow *w : m_mdi->findChildren<QMdiSubWindow *>())
        w->disconnect(this);
    // The projects go first: later teardown (docks hiding, tool runs ending)
    // may still update command states, which look at the workspace.
    delete m_projects;
    m_projects = nullptr;
    delete m_workspace;
    m_workspace = nullptr;
}

// ------------------------------------------------------------ Documents

void MainWindow::focusPane(int step)
{
    QList<QWidget *> stops;
    if (EditorChild *e = activeEditor()) {
        for (ScintillaEditBase *v : e->views())
            stops << v;
        if (e->individualOutputVisible())
            stops << e->individualOutput(false);
    }
    for (QDockWidget *d : findChildren<QDockWidget *>())
        if (d->isVisible() && d->widget())
            stops << d->widget();
    if (stops.isEmpty())
        return;
    int at = -1;
    for (QWidget *f = QApplication::focusWidget(); f && at < 0; f = f->parentWidget())
        at = int(stops.indexOf(f));
    const int n = int(stops.size());
    QWidget *next = stops.at(at < 0 ? 0 : ((at + step) % n + n) % n);
    if (auto *dock = qobject_cast<QDockWidget *>(next->parentWidget()))
        dock->raise();
    // A pane's container takes no focus: its first focusable control does.
    if (next->focusPolicy() == Qt::NoFocus)
        for (QWidget *c : next->findChildren<QWidget *>())
            if (c->isVisible() && c->isEnabled() && (c->focusPolicy() & Qt::TabFocus)) {
                next = c;
                break;
            }
    next->setFocus(Qt::OtherFocusReason);
}

// Open files are watched, so a file changed by another program (a
// generator, git, an AI agent) is noticed at once, not only when its
// window is activated: documents without unsaved changes reload by
// themselves if Options > General says so; otherwise the active window
// asks as before (the others ask when they are activated).
void MainWindow::syncDiskWatch()
{
    if (!m_diskWatchSync) {
        m_diskWatcher = new QFileSystemWatcher(this);
        m_diskWatchSync = new QTimer(this);
        m_diskWatchSync->setSingleShot(true);
        m_diskWatchSync->setInterval(kDiskWatchSyncMs);
        connect(m_diskWatchSync, &QTimer::timeout, this, [this] {
            QSet<QString> paths;
            for (EditorChild *e : editors())
                if (!e->isUntitled())
                    paths.insert(e->filePath());
            const QStringList watched = m_diskWatcher->files();
            for (const QString &p : watched)
                if (!paths.contains(p))
                    m_diskWatcher->removePath(p);
            for (const QString &p : std::as_const(paths))
                if (!watched.contains(p) && QFileInfo::exists(p))
                    m_diskWatcher->addPath(p);
        });
        // Programs write in pieces: wait until the file has been quiet a moment.
        m_diskChanged = new QTimer(this);
        m_diskChanged->setSingleShot(true);
        m_diskChanged->setInterval(kDiskChangeMs);
        connect(m_diskWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
            m_changedPaths.insert(path);
            m_diskChanged->start();
        });
        connect(m_diskChanged, &QTimer::timeout, this, [this] {
            const QSet<QString> changed = std::exchange(m_changedPaths, {});
            const bool appActive = qApp->applicationState() == Qt::ApplicationActive;
            for (EditorChild *e : editors()) {
                if (!changed.contains(e->filePath()) || e->isPending())
                    continue;
                const bool silent = !e->isModified() && Prefs::flag(QStringLiteral("general.autoReload"));
                if (silent || (appActive && e == activeEditor() && !QApplication::activeModalWidget()))
                    checkDiskChanges(e);
            }
            m_diskWatchSync->start();   // a replaced file (save via rename) is watched again
        });
    }
    m_diskWatchSync->start();
}

void MainWindow::toggleFollow(EditorChild *e)
{
    if (!e->isFollowing() && e->isModified()) {
        const QPointer<EditorChild> alive(e);   // closed while asking (MCP)?
        const auto answer = QMessageBox::question(
            this, tr("Follow File"),
            tr("Follow File shows %1 as it is on disk. Discard your unsaved changes?").arg(e->displayName()),
            QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Discard || !alive)
            return;
    }
    e->setFollowing(!e->isFollowing());
    updateCommandStates();
    updateStatus();
}

void MainWindow::openAndFollow(const QStringList &files)
{
    for (const QString &f : files) {
        openFiles({f});
        if (EditorChild *e = findEditor(f); e && !e->isFollowing() && !e->isModified())
            e->setFollowing(true);
    }
}

void MainWindow::checkDiskChanges(EditorChild *only)
{
    if (m_restoring || m_checkingDisk)
        return;
    m_checkingDisk = true;
    const QList<EditorChild *> list = only ? QList<EditorChild *>{only} : editors();
    EditorChild *const active = activeEditor();
    for (const QPointer<EditorChild> e : list)
        if (e)
            e->checkDisk(e == only || e == active);
    m_checkingDisk = false;
}

EditorChild *MainWindow::addChild(EditorChild *child)
{
    QMdiSubWindow *prev = m_mdi->currentSubWindow();
    addMdiWindow(child);
    connect(child, &EditorChild::stateChanged, this, [this, child] {
        if (m_tagsPane && m_tagsPane->isVisible() && child == activeEditor() && Prefs::flag(QStringLiteral("tags.whileTyping")))
            m_tagsTimer->start();
        m_tabs->updateEditor(child);
        if (child == activeEditor())
            updateStatus();
    });
    syncDiskWatch();
    connect(child, &QObject::destroyed, this, &MainWindow::syncDiskWatch);
    connect(child, &EditorChild::caretMoved, this, [this, child] {
        if (child == activeEditor())
            navNote(child);
    });
    connect(child, &EditorChild::textChanged, this,
            [this, child](qint64 pos, qint64 line, qint64 length, qint64 linesAdded, bool inserted) {
                m_nav->textChanged(child, pos, line, length, linesAdded, inserted);
                if (!m_navigating && child == activeEditor())
                    m_navEdited = child;
            });
    connect(child, &QObject::destroyed, this, [this, child] {
        if (m_navAt.doc == child)
            m_navAt = {};
        m_nav->closed(child);
    });
    connect(child, &EditorChild::saved, this, [this, child](const QString &path) {
        syncDiskWatch();
        m_lastDir = QFileInfo(path).absolutePath();
        addRecent(path);
        if ((m_tagsPane && m_tagsPane->isVisible()) || m_tagsManager->hasTags(child))
            refreshTags(child);
    });
    connect(child, &EditorChild::outputErrorActivated, this, &MainWindow::openOutputError);
    // PN: Esc in the text hides the window's output, then Output, then Find Results.
    child->setEscapeHandler([this] {
        for (QDockWidget *d : {static_cast<QDockWidget *>(m_output), static_cast<QDockWidget *>(m_findResults)})
            if (d && d->isVisible()) {
                d->hide();
                return true;
            }
        return false;
    });
    connect(child, &EditorChild::statusMessage, this, [this](const QString &text) { statusBar()->showMessage(text, kStatusError); });
    connect(child, &EditorChild::reloaded, this,
            [this, child](const QByteArray &before, int changes, int added, int removed) {
                m_reloadEditor = child;
                m_reloadBefore = before;
                m_reloadLabel->setText(QStringLiteral("<a href=\"diff\">%1</a>")
                                           .arg(tr("Reloaded: %n change(s) (+%1 −%2)", nullptr, changes)
                                                    .arg(added)
                                                    .arg(removed)
                                                    .toHtmlEscaped()));
                m_reloadLabel->show();
                m_reloadTimer->start();
            });
    // Mini toolbar: the same commands as the View/File menus, for that window.
    for (const QString &id : MiniToolBar::commandIds())
        if (QAction *a = command(id))
            child->miniToolBar()->setShortcut(id, a->shortcut());
    connect(child, &EditorChild::commandLineEntered, this, [this, child](const QString &line) {
        if (m_mdi->activeSubWindow() != child)
            m_mdi->setActiveSubWindow(child);
        QPointer<EditorChild> guard(child);
        CommandBar *bar = child->commandBar();
        bool ok = true;
        const QString message = runCommandLine(child, line, &ok);
        if (!guard)
            return;   // q closed it
        bar->setMessage(message, !ok);
        if (ok) {
            if (!Prefs::flag(QStringLiteral("interface.commandBar")))
                bar->hide();
            if (EditorChild *e = activeEditor())
                e->editor()->setFocus();
        }
    });
    connect(child, &EditorChild::compareWithDiskRequested, this, [this, child] { compareWithSaved(child); });
    connect(child, &EditorChild::commandRequested, this, [this, child](const QString &id) {
        if (m_mdi->activeSubWindow() != child)
            m_mdi->setActiveSubWindow(child);
        if (QAction *a = command(id); a && a->isEnabled())
            a->trigger();
    });
    connect(child, &EditorChild::contextMenuRequested, this, [this, child](const QPoint &pos) {
        updateCommandStates();
        // PN leaves Open URL out when there is no URL (classic switch).
        QAction *openUrl = command(QStringLiteral("edit.openUrl"));
        openUrl->setVisible(openUrl->isEnabled() || !Prefs::flag(QStringLiteral("classic.hideOpenUrl")));
        // PN: "Add to Project" with the open projects.
        QMenu addTo(tr("Add to Pro&ject"));
        addTo.setObjectName(QStringLiteral("menu.addToProject"));
        QAction *addToAction = nullptr;
        if (m_workspace && !child->isUntitled() && !m_workspace->projects().empty()) {
            for (const auto &p : m_workspace->projects()) {
                Projects::Project *project = p.get();
                QAction *a = addTo.addAction(project->displayName());
                a->setEnabled(!project->missing);
                connect(a, &QAction::triggered, this, [this, project, file = child->filePath()] {
                    projectsPane()->addFiles(project, {file});
                    statusBar()->showMessage(tr("Added %1 to %2").arg(QFileInfo(file).fileName(), project->displayName()), kStatusBrief);
                });
            }
            addToAction = m_editorMenu->insertMenu(command(QStringLiteral("file.properties")), &addTo);
            m_editorMenu->insertSeparator(command(QStringLiteral("file.properties")));
        }
        m_editorMenu->exec(pos);
        if (addToAction) {
            // Remove the submenu and the separator after it.
            const QList<QAction *> actions = m_editorMenu->actions();
            const int at = int(actions.indexOf(addToAction));
            m_editorMenu->removeAction(addToAction);
            if (at >= 0 && at < actions.size() - 1 && actions[at + 1]->isSeparator())
                m_editorMenu->removeAction(actions[at + 1]);
        }
        openUrl->setVisible(true);
    });
    for (ScintillaEditBase *view : child->views())
        connect(view, &ScintillaEditBase::uriDropped, this, [this](const QString &uri) {
            const QUrl url(uri);
            openFilesAs({url.isLocalFile() ? url.toLocalFile() : uri}, true);
        });
    showMdiWindow(child, prev);
    if (!m_restoring)
        child->editor()->setFocus();
    return child;
}

void MainWindow::addMdiWindow(QMdiSubWindow *w)
{
    m_mdi->addSubWindow(w);
    trackNormalGeometry(w);
    m_tabs->addEditor(w);
    if (m_openFiles)
        m_openFiles->addWindow(w);
    connect(w, &QMdiSubWindow::windowStateChanged, this, [this] { updateTabBar(); });
    connect(w, &QObject::destroyed, this, [this, w] {
        m_tabs->removeEditor(w);
        updateTabBar();
        updateStatus();
    });
}

void MainWindow::showMdiWindow(QMdiSubWindow *w, QMdiSubWindow *prev)
{
    if (m_restoring) {
        w->show();   // the session sets size, state and focus afterwards
        return;
    }
    // As PN: like the window they replace; the first one as the option says.
    if (prev ? prev->isMaximized() : Prefs::flag(QStringLiteral("general.maximizeNew"))) {
        w->showMaximized();
    } else {
        w->show();
        placeNewWindow(w, prev);
    }
}

void MainWindow::placeNewWindow(QMdiSubWindow *w, QMdiSubWindow *prev)
{
    const QRect area = m_mdi->viewport()->rect();
    if (area.width() < 100 || area.height() < 100)
        return;
    // One title bar further down and right, as Windows cascades MDI windows.
    const int step = std::max(16, w->style()->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, w));
    QSize size;
    QPoint pos;
    if (prev && prev != w && prev->isVisible() && !prev->isMaximized() && !prev->isMinimized()) {
        size = prev->size();
        pos = prev->pos() + QPoint(step, step);
    } else {
        size = area.size() * 3 / 4;
        int normal = 0;   // cascade the first windows from the top left
        for (QMdiSubWindow *s : m_mdi->subWindowList())
            if (s != w && s->isVisible() && !s->isMinimized())
                ++normal;
        pos = QPoint(step, step) * (normal % 8);
    }
    size = size.boundedTo(area.size()).expandedTo(w->minimumSizeHint().boundedTo(area.size()));
    // Off the bottom or the right: start again at that edge's beginning.
    if (pos.x() + size.width() > area.width())
        pos.setX(0);
    if (pos.y() + size.height() > area.height())
        pos.setY(0);
    w->setGeometry(QRect(pos, size));
}

EditorChild *MainWindow::newDocument(const QString &schemeName)
{
    auto *child = new EditorChild;
    // File > New > Default uses Options > Files > New Files.
    const QString scheme = schemeName.isEmpty() ? Prefs::text(QStringLiteral("files.defaultScheme")) : schemeName;
    if (SchemeRegistry::instance().scheme(scheme))
        child->setScheme(scheme);
    return addChild(child);
}

EditorChild *MainWindow::findEditor(const QString &path) const
{
    const QString abs = QFileInfo(path).absoluteFilePath();
    for (EditorChild *e : editors())
        if (!e->isUntitled() && e->filePath() == abs)
            return e;
    return nullptr;
}

void MainWindow::openRequested(const QVector<CommandLine::Open> &files)
{
    for (const CommandLine::Open &o : files) {
        openFiles({o.file});
        EditorChild *e = findEditor(o.file);
        if (!e)
            continue;
        if (!o.scheme.isEmpty()) {
            if (SchemeRegistry::instance().scheme(o.scheme))
                e->setScheme(o.scheme);
            else
                statusBar()->showMessage(tr("Unknown scheme \"%1\"").arg(o.scheme), kStatusNote);
        }
        if (o.readOnly)
            e->setReadOnly(true);
        if (o.follow && !e->isFollowing() && !e->isModified())
            e->setFollowing(true);
        if (o.line > 0) {
            ScintillaEditBase *sci = e->editor();
            const sptr_t line = o.line - 1;
            sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, line);
            sptr_t pos = sci->send(SCI_POSITIONFROMLINE, line);
            if (pos < 0)
                pos = sci->send(SCI_GETLENGTH);
            if (o.column > 1)
                pos = std::min(sci->send(SCI_GETLINEENDPOSITION, line),
                               sci->send(SCI_POSITIONRELATIVE, pos, o.column - 1));
            sci->send(SCI_GOTOPOS, pos);
            sci->send(SCI_VERTICALCENTRECARET);
        }
    }
}

void MainWindow::handleOtherInstance(const QStringList &args, const QString &cwd)
{
    const CommandLine::Args a = CommandLine::parse(args, cwd);
    if (!a.files.isEmpty())
        openRequested(a.files);
    else if (!activeEditor())
        newDocument();
    // Come to the front (best effort: Wayland compositors may only flash it).
    if (isMinimized())
        showNormal();
    raise();
    activateWindow();
    if (QWindow *wh = windowHandle())
        wh->requestActivate();
    QApplication::alert(this);
}

void MainWindow::openFiles(const QStringList &paths)
{
    openFilesAs(paths, false);
}

bool MainWindow::reopenExisting(EditorChild *existing, bool dropped)
{
    // Options > Confirmations: re-open, ask or just switch to it.
    QString action = Prefs::text(dropped ? QStringLiteral("confirm.dropped") : QStringLiteral("confirm.reopen"));
    m_mdi->setActiveSubWindow(existing);
    const QPointer<EditorChild> alive(existing);   // closed while asking (MCP)?
    if (action == QLatin1String("ask")) {
        const auto answer = QMessageBox::question(
            this, tr("Programmer's Notepad"),
            tr("%1 is already open.\n\nRe-open it from disk?").arg(existing->displayName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        action = answer == QMessageBox::Yes ? QStringLiteral("reopen") : QStringLiteral("switch");
    }
    if (action != QLatin1String("reopen") || !alive)
        return false;
    if (existing->isModified()
        && QMessageBox::question(this, tr("Programmer's Notepad"),
                                 tr("%1 has unsaved changes. Discard them and re-open the file?")
                                     .arg(existing->displayName()),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
               != QMessageBox::Yes)
        return false;
    QString error;
    if (!alive)
        return false;
    if (!existing->revert(&error)) {
        QMessageBox::critical(this, tr("Open"), tr("Could not re-open %1:\n%2").arg(existing->displayName(), error));
        return false;
    }
    return true;
}

void MainWindow::openFilesAs(const QStringList &paths, bool dropped, std::optional<TextFile::Encoding> encoding)
{
    for (const QString &path : paths) {
        // Projects and project groups open as such (as PN).
        const QString suffix = QFileInfo(path).suffix().toLower();
        if (suffix == QLatin1String("pnproj") || suffix == QLatin1String("ppg")) {
            openProjectFile(path);
            continue;
        }
        if (EditorChild *existing = findEditor(path)) {
            reopenExisting(existing, dropped);
            continue;
        }
        // Replace an untouched blank document, as PN does.
        EditorChild *blank = activeEditor();
        if (blank && !(blank->isUntitled() && !blank->isModified()
                       && blank->editor()->send(SCI_GETLENGTH) == 0))
            blank = nullptr;

        auto *child = new EditorChild;
        QString error;
        if (!child->load(path, &error, encoding)) {
            delete child;
            QMessageBox::critical(this, tr("Open"),
                                  tr("Could not open %1:\n%2").arg(QDir::toNativeSeparators(path), error));
            continue;
        }
        m_lastDir = QFileInfo(path).absolutePath();
        addRecent(child->filePath());
        addChild(child);
        if (blank)
            blank->close();
    }
}

void MainWindow::openDialog()
{
    QString dir = m_lastDir;
    if (EditorChild *e = activeEditor();
        e && !e->isUntitled() && Prefs::flag(QStringLiteral("interface.openInCurrentDir")))
        dir = QFileInfo(e->filePath()).absolutePath();
    const FileDialogs::OpenResult r = FileDialogs::open(this, dir);
    if (!r.files.isEmpty())
        openFilesAs(r.files, false, r.encoding);
}

void MainWindow::saveAll()
{
    for (EditorChild *e : editors())
        if (e->isModified() && !e->save())
            return;
}

void MainWindow::revert(EditorChild *e)
{
    if (e->isUntitled())
        return;
    if (e->isModified()) {
        const QPointer<EditorChild> alive(e);   // closed while asking (MCP)?
        const auto answer = QMessageBox::question(
            this, tr("Revert"), tr("Discard your changes to %1 and reload it from disk?").arg(e->displayName()));
        if (answer != QMessageBox::Yes || !alive)
            return;
    }
    QString error;
    if (!e->revert(&error))
        QMessageBox::critical(this, tr("Revert"),
                              tr("Could not reload %1:\n%2").arg(QDir::toNativeSeparators(e->filePath()), error));
}

bool MainWindow::changeEncoding(EditorChild *e, TextFile::Encoding encoding)
{
    // PN asks before converting between Unicode and ANSI. Here the text stays
    // Unicode while editing (undo is kept), so only a change to ANSI that
    // would lose characters is worth a question.
    if (encoding == TextFile::Encoding::Ansi && e->encoding() != encoding
        && Prefs::flag(QStringLiteral("confirm.encodingConversion"))
        && !TextFile::canEncode(EditorCommands::text(e->editor()), encoding)) {
        QMessageBox box(QMessageBox::Warning, tr("Encoding Conversion"),
                        tr("%1 contains characters that ANSI cannot represent; they will be saved as '?'.\n\n"
                           "Convert to ANSI anyway?").arg(e->displayName()),
                        QMessageBox::NoButton, this);
        box.setObjectName(QStringLiteral("dialog.encodingConversion"));
        QPushButton *convert = box.addButton(tr("&Convert"), QMessageBox::AcceptRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(QMessageBox::Cancel);
        auto *noAsk = new QCheckBox(tr("Do not ask me again."), &box);
        box.setCheckBox(noAsk);
        const QPointer<EditorChild> alive(e);   // closed while asking (MCP)?
        box.exec();
        if (!alive)
            return false;
        if (box.clickedButton() != convert) {
            updateCommandStates();   // the menu tick goes back
            return false;
        }
        if (noAsk->isChecked())
            Prefs::Registry::instance().setValue(QStringLiteral("confirm.encodingConversion"), false);
    }
    e->setEncoding(encoding);
    return true;
}

void MainWindow::showProperties(EditorChild *e)
{
    // PN's File Properties: counts at the top, then the settings of this
    // document that can be changed (scheme, line endings, encoding, tab
    // width; all but the scheme only when not write-protected).
    ScintillaEditBase *sci = e->editor();
    const QByteArray text = EditorCommands::text(sci);
    const QString s = QString::fromUtf8(text);
    int words = 0;
    bool inWord = false;
    for (const QChar c : s) {
        const bool w = !c.isSpace();
        if (w && !inWord)
            ++words;
        inWord = w;
    }
    QLocale loc;
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("dialog.fileProperties"));
    dlg.setWindowTitle(tr("%1 Properties").arg(e->displayName()));
    auto *form = new QFormLayout;
    auto row = [&](const QString &label, const QString &value) {
        auto *v = new QLabel(value, &dlg);
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow(label, v);
    };
    row(tr("File name:"), e->displayName());
    if (!e->isUntitled()) {
        const QFileInfo fi(e->filePath());
        row(tr("Location:"), QDir::toNativeSeparators(fi.absolutePath()));
        row(tr("Size on disk:"), loc.formattedDataSize(fi.size()));
        row(tr("Modified:"), loc.toString(fi.lastModified(), QLocale::LongFormat));
    }
    row(tr("Lines:"), loc.toString(qlonglong(sci->send(SCI_GETLINECOUNT))));
    row(tr("Characters:"), loc.toString(qlonglong(s.size())));
    row(tr("Words:"), loc.toString(words));
    auto *line = new QFrame(&dlg);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    form->addRow(line);

    auto *scheme = new QComboBox(&dlg);
    scheme->setObjectName(QStringLiteral("fileProperties.scheme"));
    std::vector<const Scheme *> schemes = SchemeRegistry::instance().schemes();
    std::sort(schemes.begin(), schemes.end(), [](const Scheme *a, const Scheme *b) {
        return a->title.compare(b->title, Qt::CaseInsensitive) < 0;
    });
    for (const Scheme *sc : std::as_const(schemes))
        scheme->addItem(sc->title, sc->name);
    scheme->setCurrentIndex(qMax(0, scheme->findData(e->schemeName())));
    form->addRow(tr("&Scheme:"), scheme);

    auto *eol = new QComboBox(&dlg);
    eol->setObjectName(QStringLiteral("fileProperties.lineEndings"));
    eol->addItem(tr("Windows (CRLF)"), int(TextFile::Eol::CrLf));
    eol->addItem(tr("Unix (LF)"), int(TextFile::Eol::Lf));
    eol->addItem(tr("Macintosh (CR)"), int(TextFile::Eol::Cr));
    eol->setCurrentIndex(eol->findData(int(e->eol())));
    form->addRow(tr("&Line Endings:"), eol);

    auto *enc = new QComboBox(&dlg);
    enc->setObjectName(QStringLiteral("fileProperties.encoding"));
    for (const TextFile::Encoding v : {TextFile::Encoding::Utf8, TextFile::Encoding::Utf8Bom, TextFile::Encoding::Utf16LE,
                                       TextFile::Encoding::Utf16BE, TextFile::Encoding::Ansi})
        enc->addItem(TextFile::encodingName(v), int(v));
    enc->setCurrentIndex(enc->findData(int(e->encoding())));
    form->addRow(tr("&Encoding:"), enc);

    auto *tabs = new QSpinBox(&dlg);
    tabs->setObjectName(QStringLiteral("fileProperties.tabWidth"));
    tabs->setRange(1, 64);
    tabs->setValue(e->tabWidth());
    form->addRow(tr("&Tab Width:"), tabs);

    if (e->isReadOnly()) {
        const QString why = tr("The document is write-protected (File > Write Protect)");
        for (QWidget *w : {static_cast<QWidget *>(eol), static_cast<QWidget *>(enc), static_cast<QWidget *>(tabs)}) {
            w->setEnabled(false);
            w->setToolTip(why);
        }
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto *layout = new QVBoxLayout(&dlg);
    layout->addLayout(form);
    layout->addWidget(buttons);
    if (dlg.exec() != QDialog::Accepted || !e)
        return;
    if (scheme->currentData().toString() != e->schemeName())
        e->setScheme(scheme->currentData().toString());
    if (e->isReadOnly())
        return;
    const auto newEol = TextFile::Eol(eol->currentData().toInt());
    if (newEol != e->eol())
        e->setEol(newEol, true);   // PN converts the existing line ends
    const auto newEnc = TextFile::Encoding(enc->currentData().toInt());
    if (newEnc != e->encoding())
        changeEncoding(e, newEnc);
    if (tabs->value() != e->tabWidth())
        e->setTabWidth(tabs->value());
}

// ------------------------------------------------------------ Edit

void MainWindow::gotoLineDialog(EditorChild *e)
{
    const int lines = int(e->editor()->send(SCI_GETLINECOUNT));
    bool ok = false;
    const QPointer<EditorChild> alive(e);   // closed while asking (MCP)?
    const int line = QInputDialog::getInt(this, tr("Go to Line"), tr("Line number (1 - %1):").arg(lines), e->caretLine(),
                                          1, lines, 1, &ok);
    if (ok && alive) {
        EditorCommands::gotoLine(e->editor(), line);
        e->editor()->setFocus();
    }
}

void MainWindow::switchHeader(EditorChild *e)
{
    if (e->isUntitled())
        return;
    // Options > Files > Alternate Files.
    const QFileInfo fi(e->filePath());
    const QStringList candidates = FileAssoc::alternateExtensions(fi.suffix());
    const QString base = fi.absolutePath() + QLatin1Char('/') + fi.completeBaseName() + QLatin1Char('.');
    for (const QString &c : candidates)
        for (const QString &variant : {c, c.toUpper()})
            if (QFileInfo::exists(base + variant)) {
                openFiles({base + variant});
                return;
            }
    statusBar()->showMessage(tr("No matching header or source file for %1").arg(fi.fileName()), kStatusBrief);
}

void MainWindow::commentCommand(EditorChild *e, bool (*fn)(ScintillaEditBase *, const Scheme &))
{
    if (!fn(e->editor(), *e->scheme()))
        statusBar()->showMessage(tr("The %1 scheme has no suitable comment markers").arg(e->scheme()->title), kStatusBrief);
}

void MainWindow::setViewOption(bool EditorChild::ViewOptions::*member, bool on)
{
    if (EditorChild *e = activeEditor()) {
        EditorChild::ViewOptions opt = e->viewOptions();
        opt.*member = on;
        e->setViewOptions(opt);
    }
}

// ------------------------------------------------------------ Window

void MainWindow::tile(Qt::Orientation orientation)
{
    // PN's Tile Horizontal / Tile Vertical: windows stacked in one column or
    // placed side by side in one row (QMdiArea::tileSubWindows only does a grid).
    QList<QMdiSubWindow *> windows;
    for (QMdiSubWindow *w : m_mdi->subWindowList())
        if (w->isVisible() && !w->isMinimized())
            windows << w;
    if (windows.isEmpty())
        return;
    const QRect area = m_mdi->viewport()->rect();
    const int n = int(windows.size());
    for (int i = 0; i < n; ++i) {
        QMdiSubWindow *w = windows[i];
        if (w->isMaximized())
            w->showNormal();
        QRect r;
        if (orientation == Qt::Horizontal) {
            const int h = area.height() / n;
            r = QRect(0, i * h, area.width(), i == n - 1 ? area.height() - i * h : h);
        } else {
            const int wdt = area.width() / n;
            r = QRect(i * wdt, 0, i == n - 1 ? area.width() - i * wdt : wdt, area.height());
        }
        w->setGeometry(r);
    }
}

void MainWindow::arrangeIcons()
{
    // Minimized windows in a row along the bottom edge, as in Windows MDI.
    const QRect area = m_mdi->viewport()->rect();
    int x = 0;
    int y = area.bottom();
    for (QMdiSubWindow *w : m_mdi->subWindowList()) {
        if (!w->isMinimized())
            continue;
        const QSize s = w->size();
        if (x + s.width() > area.width() && x > 0) {
            x = 0;
            y -= s.height();
        }
        w->move(x, y - s.height() + 1);
        x += s.width();
    }
}

void MainWindow::arrangeNaturally()
{
    // Pressed again within a minute, with the same windows where it put
    // them: the next algorithm.
    if (m_arrange.timer.isValid() && m_arrange.timer.elapsed() < kArrangeAgainMs && m_arrange.variants.size() > 1) {
        QList<QMdiSubWindow *> now;
        for (QMdiSubWindow *w : m_mdi->subWindowList())
            if (w->isVisible() && !w->isMinimized())
                now << w;
        bool same = now.size() == m_arrange.windows.size();
        for (int i = 0; same && i < m_arrange.windows.size(); ++i)
            same = m_arrange.windows[i] && now.contains(m_arrange.windows[i].data())
                   && m_arrange.windows[i]->geometry() == m_arrange.applied.value(i);
        if (same) {
            m_arrange.index = (m_arrange.index + 1) % int(m_arrange.variants.size());
            applyArrangement();
            return;
        }
    }
    // Each window is measured at its current zoom: lines, longest line and
    // the space around the text (title bar, frame, margins, minimap).
    QList<QMdiSubWindow *> windows;
    QList<WindowArranger::Item> items;
    QList<QRect> current;
    for (QMdiSubWindow *w : m_mdi->subWindowList()) {
        if (!w->isVisible() || w->isMinimized())
            continue;
        current << w->geometry();
        if (w->isMaximized())
            w->showNormal();
        WindowArranger::Item item;
        if (auto *e = qobject_cast<EditorChild *>(w)) {
            ScintillaEditBase *sci = e->editor();
            item.lineHeight = qMax(1, int(sci->send(SCI_TEXTHEIGHT, 0)));
            static const char sample[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
            item.charWidth = qMax(1, int((sci->sends(SCI_TEXTWIDTH, STYLE_DEFAULT, sample) + 51) / 52));
            const sptr_t lineCount = sci->send(SCI_GETLINECOUNT);
            item.lines = int(qMax<sptr_t>(1, sci->send(SCI_VISIBLEFROMDOCLINE, lineCount)));   // folds, wrapping
            // Width: what 98% of the lines need, so one or two very long
            // lines don't make the window huge.
            std::vector<sptr_t> widths;
            for (sptr_t l = 0; l < qMin<sptr_t>(lineCount, 20000); ++l)
                widths.push_back(sci->send(SCI_GETCOLUMN, sci->send(SCI_GETLINEENDPOSITION, l)));
            const auto nth = widths.begin() + std::ptrdiff_t(widths.size() * 98 / 100);
            std::nth_element(widths.begin(), nth, widths.end());
            sptr_t columns = qMax<sptr_t>(1, nth == widths.end() ? 1 : *nth);
            if (sci->send(SCI_GETWRAPMODE) != SC_WRAP_NONE)
                columns = qMin<sptr_t>(columns, 80);
            item.columns = int(columns) + 1;   // room for the caret
            int margins = int(sci->send(SCI_GETMARGINLEFT) + sci->send(SCI_GETMARGINRIGHT));
            for (int m = 0; m < int(sci->send(SCI_GETMARGINS)); ++m)
                margins += int(sci->send(SCI_GETMARGINWIDTHN, m));
            // Text area without scroll bars (they come and go with the size).
            QSize text(sci->viewport()->width() - margins, sci->viewport()->height());
            if (sci->horizontalScrollBar()->isVisible())
                text.rheight() += sci->horizontalScrollBar()->height();
            if (sci->verticalScrollBar()->isVisible())
                text.rwidth() += sci->verticalScrollBar()->width();
            item.chrome = w->size() - text + QSize(2, 2);
            item.scrollBar = sci->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, sci);
        } else {
            // Diff windows and the like: keep about their size.
            item.lineHeight = item.charWidth = 1;
            item.lines = w->height();
            item.columns = w->width();
            item.chrome = QSize();
        }
        windows << w;
        items << item;
    }
    if (windows.isEmpty())
        return;
    m_arrange.windows.clear();
    for (QMdiSubWindow *w : std::as_const(windows))
        m_arrange.windows << w;
    m_arrange.variants = WindowArranger::variants(items, m_mdi->viewport()->size(), current);
    m_arrange.index = 0;
    applyArrangement();
}

void MainWindow::applyArrangement()
{
    const WindowArranger::Variant &v = m_arrange.variants.at(m_arrange.index);
    m_arrange.applied.clear();
    for (int i = 0; i < m_arrange.windows.size(); ++i) {
        if (m_arrange.windows[i])
            m_arrange.windows[i]->setGeometry(v.rects[i]);
        m_arrange.applied << (m_arrange.windows[i] ? m_arrange.windows[i]->geometry() : QRect());
    }
    m_arrange.timer.restart();
    const int count = int(m_arrange.variants.size());
    statusBar()->showMessage(count > 1 ? tr("Arrange Naturally: %1 (%2 of %3); press again for another")
                                             .arg(v.name)
                                             .arg(m_arrange.index + 1)
                                             .arg(count)
                                       : tr("Arrange Naturally: %1").arg(v.name),
                             kStatusWarning);
}

void MainWindow::closeAllOther()
{
    QMdiSubWindow *keep = m_mdi->currentSubWindow();
    QList<EditorChild *> others = editors();
    others.removeAll(qobject_cast<EditorChild *>(keep));
    if (!saveModified(others, false))
        return;
    for (QMdiSubWindow *w : m_mdi->subWindowList())
        if (w != keep && !w->close()) {
            for (EditorChild *e : editors())
                e->setSkipSavePrompt(false);
            return;
        }
}

// ------------------------------------------------------------ Navigate Backward / Forward

Nav::Location MainWindow::navLocation(EditorChild *e) const
{
    if (!e || e->isPending())
        return {};
    ScintillaEditBase *sci = e->editor();
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    return {e, qint64(pos), qint64(sci->send(SCI_LINEFROMPOSITION, pos))};
}

// Every jump ends here, whatever made it (Goto, Find, a click in Find
// Results, a bookmark, Ctrl+End, ...): the history compares the caret with
// where it was last time and keeps both ends if they are far apart.
void MainWindow::navNote(EditorChild *e)
{
    if (m_restoring || !e || e->isPending())
        return;
    const Nav::Location now = navLocation(e);
    const bool edited = m_navEdited == e;
    if (edited)
        m_navEdited = nullptr;
    // A followed file moves the caret by itself.
    if (!m_navigating && !e->isFollowing()) {
        // Text that came from the file (loaded, reloaded) is not an edit,
        // nor is an Undo back to the saved state: but the caret may have
        // jumped with it.
        if (edited && e->isModified())
            m_nav->edited(now);
        else
            m_nav->jump(m_navAt, now);
    }
    m_navAt = now;
    updateNavCommands();
}

void MainWindow::navGo(const Nav::Location &to)
{
    auto *e = qobject_cast<EditorChild *>(to.doc);
    if (!e)
        return;
    m_navigating = true;
    if (m_mdi->currentSubWindow() != e)
        m_mdi->setActiveSubWindow(e);
    ScintillaEditBase *sci = e->editor();
    const sptr_t pos = std::min<sptr_t>(sptr_t(to.pos), sci->send(SCI_GETLENGTH));
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, sci->send(SCI_LINEFROMPOSITION, pos));
    sci->send(SCI_GOTOPOS, pos);
    sci->send(SCI_SCROLLCARET);
    sci->setFocus();
    m_navAt = navLocation(e);
    m_navEdited = nullptr;
    m_navigating = false;
    updateNavCommands();
}

void MainWindow::navigateBack()
{
    EditorChild *e = activeEditor();
    navNote(e);   // a jump the editor has not reported yet
    navGo(m_nav->back(navLocation(e)));
}

void MainWindow::navigateForward()
{
    navNote(activeEditor());
    navGo(m_nav->forward());
}

void MainWindow::goToLastEdit()
{
    EditorChild *e = activeEditor();
    navNote(e);
    const Nav::Location to = m_nav->lastEdit(navLocation(e));
    if (!to.isValid())
        return;
    // Unlike Back and Forward this is a jump of its own.
    const Nav::Location from = navLocation(e);
    navGo(to);
    m_nav->jump(from, m_navAt);
}

void MainWindow::updateNavCommands()
{
    if (!m_commands.contains(QStringLiteral("nav.back")))
        return;
    // Alt+Left and Alt+Right copy changes there.
    const bool diff = activeDiff() != nullptr;
    const QString inDiff = tr("Not in a Diff window (the mouse's back and forward buttons work there)");
    EditorChild *e = activeEditor();
    setCommandEnabled(QStringLiteral("nav.back"), !diff && m_nav->canGoBack(navLocation(e)),
                      diff ? inDiff : tr("There is no earlier position: nothing was jumped to yet"));
    setCommandEnabled(QStringLiteral("nav.forward"), !diff && m_nav->canGoForward(),
                      diff ? inDiff : tr("There is no later position (only after Navigate Backward)"));
    setCommandEnabled(QStringLiteral("nav.lastEdit"), m_nav->hasEdits(), tr("No text was changed yet"));
}

// ------------------------------------------------------------ State

EditorChild *MainWindow::activeEditor() const
{
    // currentSubWindow, not activeSubWindow: the latter is null whenever the
    // main window itself is inactive (e.g. while the Find dialog has focus).
    return qobject_cast<EditorChild *>(m_mdi->currentSubWindow());
}

QList<EditorChild *> MainWindow::editors() const
{
    QList<EditorChild *> out;
    for (QMdiSubWindow *w : m_mdi->subWindowList(QMdiArea::CreationOrder))
        if (auto *e = qobject_cast<EditorChild *>(w))
            out << e;
    return out;
}

void MainWindow::setCommandEnabled(const QString &id, bool enabled, const QString &reason)
{
    QAction *a = command(id);
    Q_ASSERT_X(a, "setCommandEnabled", qPrintable(id));
    a->setEnabled(enabled);
    a->setProperty("pnqtReason", enabled ? QString() : reason);
}

void MainWindow::compareWithSaved(EditorChild *e)
{
    QString error;
    const DiffWindow::Source saved = DiffWindow::fromSavedVersion(e, &error);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, tr("Compare"), error);
        return;
    }
    openDiff(saved, DiffWindow::fromEditor(e));
}

void MainWindow::updateToolTip(QAction *a)
{
    // Every command's tooltip names its function and shortcut; a disabled
    // command says why it is disabled.
    QString tip = a->property("pnqtDescription").toString();
    if (tip.isEmpty()) {
        tip = Prefs::Keymap::displayName(a);
    }
    if (!a->shortcut().isEmpty())
        tip += QStringLiteral(" (%1)").arg(a->shortcut().toString(QKeySequence::NativeText));
    if (!a->isEnabled()) {
        const QString reason = a->property("pnqtReason").toString();
        if (!reason.isEmpty())
            tip += QLatin1Char('\n') + reason;
    }
    if (a->toolTip() != tip)
        a->setToolTip(tip);
}

void MainWindow::updateCommandStates()
{
    EditorChild *e = activeEditor();
    if (m_clips && e)
        m_clips->setScheme(e->schemeName());
    const QString noDocument = tr("Open or create a document first");
    for (QAction *a : std::as_const(m_docActions)) {
        a->setEnabled(e != nullptr);
        a->setProperty("pnqtReason", e ? QString() : noDocument);
    }
    const int windows = int(m_mdi->subWindowList().size());
    setCommandEnabled(QStringLiteral("window.closeAllOther"), windows > 1, tr("There is no other window"));
    if (e && !Prefs::flag(QStringLiteral("autocomplete.enabled")))
        setCommandEnabled(QStringLiteral("edit.autocomplete"), false,
                          tr("Autocomplete is turned off (Tools > Options > General > Autocomplete)"));
    if (e) {
        setCommandEnabled(QStringLiteral("tools.recordScript"), !m_recording, tr("Already recording"));
    }
    setCommandEnabled(QStringLiteral("tools.stopRecording"), m_recording,
                      tr("Nothing is being recorded (start with Tools > Record Script)"));
    if (e && !m_tagsUnavailable.isEmpty())
        for (const char *id : {"edit.jumpTo", "edit.gotoDefinition"})
            setCommandEnabled(QString::fromLatin1(id), false, tr("Tags %1").arg(m_tagsUnavailable));
    setCommandEnabled(QStringLiteral("search.undoReplaceInFiles"), !m_lastReplace.isEmpty(),
                      tr("There is no Replace in Files to undo"));
    updateNavCommands();
    if (e) {
        ScintillaEditBase *sci = e->editor();
        const EditorChild::ViewOptions vo = e->viewOptions();
        command(QStringLiteral("view.eolMarkers"))->setChecked(vo.eolMarkers);
        command(QStringLiteral("view.lineNumbers"))->setChecked(vo.lineNumbers);
        command(QStringLiteral("view.whitespace"))->setChecked(vo.whitespace);
        command(QStringLiteral("view.syntaxHighlighting"))->setChecked(vo.highlighting);
        command(QStringLiteral("view.wordWrap"))->setChecked(vo.wordWrap);
        command(QStringLiteral("view.minimap"))->setChecked(e->minimapVisible());
        command(QStringLiteral("view.follow"))->setChecked(e->isFollowing());
        command(QStringLiteral("view.byteView"))->setChecked(e->byteViewVisible());
        {
            const QString writeProtected = tr("The document is write-protected (File > Write Protect)");
            for (const char *id : {"tools.fix.spaces", "tools.fix.invisible", "tools.fix.lookAlikes", "tools.fix.invalidReplace",
                                   "tools.fix.invalidRemove", "tools.fix.invalidAnsi", "tools.fix.lineEndings"})
                setCommandEnabled(QString::fromLatin1(id), !e->isReadOnly(), writeProtected);
            const struct {
                const char *id;
                TextFile::Encoding encoding;
            } reinterpret[] = {{"file.reinterpret.utf8", TextFile::Encoding::Utf8},
                               {"file.reinterpret.utf16le", TextFile::Encoding::Utf16LE},
                               {"file.reinterpret.utf16be", TextFile::Encoding::Utf16BE},
                               {"file.reinterpret.ansi", TextFile::Encoding::Ansi}};
            for (const auto &r : reinterpret) {
                const bool same = e->encoding() == r.encoding
                                  || (r.encoding == TextFile::Encoding::Utf8 && e->encoding() == TextFile::Encoding::Utf8Bom);
                setCommandEnabled(QString::fromLatin1(r.id), !e->isReadOnly() && !same,
                                  e->isReadOnly() ? writeProtected
                                                  : tr("The file is already read as %1").arg(TextFile::encodingName(e->encoding())));
            }
        }
        setCommandEnabled(QStringLiteral("view.follow"), !e->isUntitled(),
                          tr("Only a document saved as a file can be followed"));
        command(QStringLiteral("file.writeProtect"))->setChecked(e->isReadOnly());
        command(QStringLiteral("tools.useTabs"))->setChecked(e->useTabs());
        for (QAction *a : m_encodingGroup->actions())
            a->setChecked(a->data().toInt() == int(e->encoding()));
        for (QAction *a : m_eolGroup->actions())
            a->setChecked(a->data().toInt() == int(e->eol()));

        const bool hasSel = sci->send(SCI_GETSELECTIONEMPTY) == 0;
        const bool ro = e->isReadOnly();
        const QString noSelection = tr("Select some text first");
        const QString readOnly = e->isFollowing() ? tr("The file is being followed (View > Follow File)")
                                                  : tr("The document is write-protected (File > Write Protect)");
        const QString unsaved = tr("The document has not been saved to a file yet");
        setCommandEnabled(QStringLiteral("edit.undo"), sci->send(SCI_CANUNDO) != 0, tr("Nothing to undo"));
        setCommandEnabled(QStringLiteral("edit.redo"), sci->send(SCI_CANREDO) != 0, tr("Nothing to redo"));
        for (const char *id : {"edit.cut", "edit.delete", "edit.clipboardSwap"})
            setCommandEnabled(QString::fromLatin1(id), hasSel && !ro, ro ? readOnly : noSelection);
        setCommandEnabled(QStringLiteral("edit.copy"), hasSel, noSelection);
        for (const char *id : {"file.revert", "file.openContainingFolder", "file.openInDefaultProgram"})
            setCommandEnabled(QString::fromLatin1(id), !e->isUntitled(), unsaved);
        if (e->isFollowing())
            for (const char *id : {"file.revert", "file.writeProtect"})
                setCommandEnabled(QString::fromLatin1(id), false, readOnly);
        setCommandEnabled(QStringLiteral("window.closeView"), e->isSplit(),
                          tr("The window is not split (Window > Split Horizontal / Split Vertical)"));
        const bool overlaid = e->overlaySession() != nullptr;
        for (const char *id : {"window.stopOverlay", "window.overlay.swap", "window.overlay.diffColors"})
            setCommandEnabled(QString::fromLatin1(id), overlaid,
                              tr("This window is not overlaid (Window > Overlay on)"));
        const Scheme *s = e->scheme();
        setCommandEnabled(QStringLiteral("edit.comments.line"), !s->lineComment.isEmpty(),
                          tr("The %1 scheme has no line comment marker").arg(s->title));
        setCommandEnabled(QStringLiteral("edit.comments.stream"), !s->blockCommentStart.isEmpty() && hasSel,
                          s->blockCommentStart.isEmpty() ? tr("The %1 scheme has no block comment markers").arg(s->title)
                                                         : noSelection);
        setCommandEnabled(QStringLiteral("edit.comments.block"), !s->blockCommentStart.isEmpty(),
                          tr("The %1 scheme has no block comment markers").arg(s->title));
        setCommandEnabled(QStringLiteral("edit.comments.uncomment"),
                          !s->lineComment.isEmpty() || !s->blockCommentStart.isEmpty(),
                          tr("The %1 scheme has no comment markers").arg(s->title));
        // PN: Open URL only on a URL.
        setCommandEnabled(QStringLiteral("edit.openUrl"), !EditorCommands::urlAtCaret(e->editor()).isEmpty(),
                          tr("There is no URL at the caret"));
    }
    updateDiffCommandStates();
    setCommandEnabled(QStringLiteral("tools.stopTools"), runningTools() > 0, tr("No tool is running"));
    const bool projects = m_workspace && !m_workspace->isEmpty();   // null while closing
    setCommandEnabled(QStringLiteral("file.closeProject"), projects, tr("No project is open"));
    setCommandEnabled(QStringLiteral("file.session.close"), m_session && !m_session->name().isEmpty(),
                      tr("No session is open (File > Sessions > Open Session or Save Session As)"));
    setCommandEnabled(QStringLiteral("file.saveWorkspaceAs"), projects, tr("No project is open"));
    if (e)
        command(QStringLiteral("view.individualOutput"))->setChecked(e->individualOutputVisible());
    updateToolActions();
    for (QAction *a : std::as_const(m_commands))
        updateToolTip(a);
}

void MainWindow::updateDiffCommandStates()
{
    DiffWindow *d = activeDiff();
    EditorChild *e = activeEditor();
    OverlaySession *os = e ? e->overlaySession() : nullptr;
    const QString noDiff = tr("No Diff window or overlay is active (Tools > Compare Files, Window > Overlay on)");
    const int differences = d ? d->changeCount() : os ? os->differenceCount() : 0;
    for (const char *id : {"diff.next", "diff.previous"})
        setCommandEnabled(QString::fromLatin1(id), differences > 0,
                          d || os ? tr("The documents are identical") : noDiff);
    const QString notDiff = tr("The active window is not a Diff window (Tools > Compare Files)");
    for (const char *id : {"diff.copyToLeft", "diff.copyToRight", "diff.copyAllToLeft", "diff.copyAllToRight",
                           "diff.ignoreWhitespace", "diff.ignoreCase", "diff.swap", "diff.exportPatch", "diff.copyPatch",
                           "diff.save", "diff.viewOverlay", "diff.overlayFlip"})
        setCommandEnabled(QString::fromLatin1(id), d != nullptr, notDiff);
    // Transparency: the Diff window's overlay view, else the window overlay.
    const bool diffOverlay = d && d->viewMode() == DiffWindow::ViewMode::Overlay;
    const int level = diffOverlay ? d->transparency() : os ? os->transparency() : -1;
    const QString noOverlay = d ? tr("Only in the overlay view (Tools > Diff > Overlay View)")
                                : tr("This window is not overlaid (Window > Overlay on)");
    setCommandEnabled(QStringLiteral("window.overlay.moreTransparent"), level >= 0 && level < 90,
                      level < 0 ? noOverlay : tr("Already at the maximum transparency"));
    setCommandEnabled(QStringLiteral("window.overlay.lessTransparent"), level > 0,
                      level < 0 ? noOverlay : tr("The top side is already opaque"));
    if (!d)
        return;
    QString reason;
    for (int side : {int(DiffWindow::Left), int(DiffWindow::Right)}) {
        const bool ok = d->canCopyTo(side, &reason);
        setCommandEnabled(side == DiffWindow::Left ? QStringLiteral("diff.copyToLeft") : QStringLiteral("diff.copyToRight"),
                          ok, reason);
        QString allReason = d->source(side).readOnlyReason;
        if (allReason.isEmpty() && d->changeCount() == 0)
            allReason = tr("The documents are identical");
        setCommandEnabled(side == DiffWindow::Left ? QStringLiteral("diff.copyAllToLeft") : QStringLiteral("diff.copyAllToRight"),
                          allReason.isEmpty(), allReason);
    }
    for (const char *id : {"diff.exportPatch", "diff.copyPatch"})
        setCommandEnabled(QString::fromLatin1(id), d->changeCount() > 0, tr("The documents are identical"));
    setCommandEnabled(QStringLiteral("diff.save"), d->canSave(d->saveTarget(), &reason), reason);
    command(QStringLiteral("diff.viewOverlay"))->setChecked(diffOverlay);
    setCommandEnabled(QStringLiteral("diff.overlayFlip"), diffOverlay,
                      tr("Only in the overlay view (Tools > Diff > Overlay View)"));
    setCommandEnabled(QStringLiteral("file.save"), d->canSave(d->saveTarget(), &reason), reason);
    command(QStringLiteral("diff.ignoreWhitespace"))->setChecked(d->ignoreWhitespace());
    command(QStringLiteral("diff.ignoreCase"))->setChecked(d->ignoreCase());
}

DiffWindow *MainWindow::activeDiff() const
{
    return qobject_cast<DiffWindow *>(m_mdi->currentSubWindow());
}

DiffWindow *MainWindow::openDiff(const DiffWindow::Source &left, const DiffWindow::Source &right)
{
    QMdiSubWindow *prev = m_mdi->currentSubWindow();
    auto *d = new DiffWindow(left, right);
    for (const char *id : {"diff.previous", "diff.next", "", "diff.copyToLeft", "diff.copyToRight", "", "diff.ignoreWhitespace",
                           "diff.ignoreCase", "diff.swap", "", "diff.save", "diff.exportPatch", "", "diff.viewOverlay",
                           "diff.overlayFlip"}) {
        if (!*id)
            d->toolBar()->addSeparator();
        else
            d->toolBar()->addAction(command(QString::fromLatin1(id)));
    }
    d->addTransparencyControl();
    addMdiWindow(d);
    connect(d, &DiffWindow::stateChanged, this, [this, d] {
        m_tabs->updateEditor(d);
        if (d == activeDiff())
            updateCommandStates();
    });
    showMdiWindow(d, prev);
    m_mdi->setActiveSubWindow(d);
    d->view(d->activeSide())->setFocus();
    updateStatus();
    return d;
}

void MainWindow::compareDialog()
{
    CompareDialog dlg(editors(), activeEditor(), m_lastDir, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    DiffWindow::Source sides[2];
    for (int i : {0, 1}) {
        const CompareDialog::Choice c = dlg.choice(i);
        if (c.editor) {
            sides[i] = DiffWindow::fromEditor(c.editor);
        } else {
            QString error;
            sides[i] = DiffWindow::fromFile(c.path, &error);
            if (!error.isEmpty()) {
                QMessageBox::warning(this, tr("Compare Files"), error);
                return;
            }
            m_lastDir = QFileInfo(c.path).absolutePath();
        }
    }
    openDiff(sides[0], sides[1]);
}

void MainWindow::pageSetup()
{
    PageSetupDialog dlg(Printing::PageSetup::load(), this);
    if (dlg.exec() == QDialog::Accepted)
        dlg.setup().save();
}

void MainWindow::printDocument(EditorChild *e)
{
    const Printing::PageSetup setup = Printing::PageSetup::load();
    QPrinter printer(QPrinter::HighResolution);
    if (!setup.printer.isEmpty())
        printer.setPrinterName(setup.printer);
    printer.setPageLayout(setup.layout);
    printer.setDocName(e->displayName());
    ScintillaEditBase *sci = e->editor();
    const qint64 selStart = sci->send(SCI_GETSELECTIONSTART), selEnd = sci->send(SCI_GETSELECTIONEND);
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(tr("Print %1").arg(e->displayName()));
    dlg.setOption(QAbstractPrintDialog::PrintSelection, selEnd > selStart);
    dlg.setOption(QAbstractPrintDialog::PrintPageRange, true);
    dlg.setOption(QAbstractPrintDialog::PrintCurrentPage, false);
    if (selEnd > selStart)
        dlg.setPrintRange(QAbstractPrintDialog::Selection);
    const QPointer<EditorChild> alive(e);   // closed while the dialog was open (MCP)?
    if (dlg.exec() != QDialog::Accepted || !alive)
        return;
    // The dialog may change the page layout (paper, orientation); keep the
    // margins from Page Setup.
    printer.setPageMargins(setup.layout.margins(QPageLayout::Millimeter), QPageLayout::Millimeter);
    const bool selection = printer.printRange() == QPrinter::Selection && selEnd > selStart;
    if (printer.printRange() != QPrinter::PageRange)
        printer.setFromTo(0, 0);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto copy = Printing::styledCopy(e, e->viewOptions().lineNumbers);
    const int pages = Printing::print(&printer, copy.get(), selection ? selStart : 0,
                                      selection ? selEnd : copy->send(SCI_GETLENGTH), setup, e->filePath());
    QApplication::restoreOverrideCursor();
    if (pages < 0)
        QMessageBox::warning(this, tr("Print"), tr("Could not start printing on %1.").arg(printer.printerName()));
    else
        statusBar()->showMessage(tr("Printed %n page(s).", nullptr, pages), kStatusNote);
}

void MainWindow::exportDocument(EditorChild *e, bool html)
{
    const QString name = e->isUntitled() ? e->displayName().remove(QLatin1Char('<')).remove(QLatin1Char('>')).remove(QLatin1Char(' '))
                                         : QFileInfo(e->filePath()).completeBaseName();
    const QString dir = e->isUntitled() ? m_lastDir : QFileInfo(e->filePath()).absolutePath();
    const QString ext = html ? QStringLiteral(".html") : QStringLiteral(".rtf");
    const QPointer<EditorChild> alive(e);   // closed while the dialog was open (MCP)?
    const QString path = QFileDialog::getSaveFileName(
        this, html ? tr("Export As HTML") : tr("Export As RTF"), QDir(dir).filePath(name + ext),
        html ? tr("HTML files (*.html *.htm);;All files (*)") : tr("Rich Text Format (*.rtf);;All files (*)"));
    if (path.isEmpty() || !alive)
        return;
    const auto copy = Printing::styledCopy(e, false);
    const qint64 end = copy->send(SCI_GETLENGTH);
    const QByteArray bytes = html ? Exporter::toHtml(copy.get(), 0, end, e->displayName()).toUtf8()
                                  : Exporter::toRtf(copy.get(), 0, end);
    QString error;
    if (!TextFile::writeAtomic(path, bytes, &error))
        QMessageBox::warning(this, html ? tr("Export As HTML") : tr("Export As RTF"), error);
    else
        statusBar()->showMessage(tr("Exported to %1").arg(QDir::toNativeSeparators(path)), kStatusNote);
}

void MainWindow::copyAsRtf(EditorChild *e)
{
    ScintillaEditBase *sci = e->editor();
    qint64 start = sci->send(SCI_GETSELECTIONSTART), end = sci->send(SCI_GETSELECTIONEND);
    const bool all = end <= start;
    const auto copy = Printing::styledCopy(e, false);
    if (all) {
        start = 0;
        end = copy->send(SCI_GETLENGTH);
    }
    auto *mime = new QMimeData;
    const QByteArray rtf = Exporter::toRtf(copy.get(), start, end);
    mime->setData(QStringLiteral("text/rtf"), rtf);
    mime->setData(QStringLiteral("application/rtf"), rtf);
#ifdef Q_OS_WIN
    mime->setData(QStringLiteral("application/x-qt-windows-mime;value=\"Rich Text Format\""), rtf);
#endif
    mime->setHtml(Exporter::toHtmlFragment(copy.get(), start, end));
    QByteArray plain(int(end - start) + 1, '\0');
    Sci_TextRangeFull range{{start, end}, plain.data()};
    copy->send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&range));
    plain.truncate(int(end - start));
    mime->setText(QString::fromUtf8(plain));
    QGuiApplication::clipboard()->setMimeData(mime);
    statusBar()->showMessage(all ? tr("Copied the whole document as RTF (nothing was selected).") : tr("Copied as RTF."), kStatusNote);
}

void MainWindow::exportPatch(DiffWindow *d)
{
    const QString base = d->source(DiffWindow::Right).path.isEmpty() ? m_lastDir : d->source(DiffWindow::Right).path;
    const QPointer<DiffWindow> alive(d);   // closed while the dialog was open (MCP)?
    const QString path = QFileDialog::getSaveFileName(this, tr("Export Unified Diff"), base + QStringLiteral(".patch"),
                                                      tr("Patch files (*.patch *.diff);;All files (*)"));
    if (path.isEmpty() || !alive)
        return;
    QString error;
    if (!TextFile::writeAtomic(path, d->unifiedDiff(), &error))
        QMessageBox::warning(this, tr("Export Unified Diff"), error);
}

void MainWindow::updateStatus()
{
    if (m_restoring)
        return;   // once at the end of the restore
    // A document not loaded yet (session restore) becoming active: showing
    // the main window activates every window in turn, so update once
    // afterwards (then only the one that stays active loads).
    if (EditorChild *e = activeEditor(); e && e->isPending()) {
        if (!m_statusPending) {
            m_statusPending = true;
            QTimer::singleShot(0, this, [this] {
                m_statusPending = false;
                if (EditorChild *a = activeEditor())
                    a->ensureLoaded();
                updateStatus();
            });
        }
        return;
    }
    updateCommandStates();
    if (m_overlayBar)
        updateOverlayToolbar();
    EditorChild *e = activeEditor();
    if (m_followLabel) {
        FollowSession *f = e ? e->followSession() : nullptr;
        m_followLabel->setVisible(f);
        if (f)
            m_followLabel->setText(QStringLiteral("\U0001F512 ")
                                   + (f->isPaused() ? tr("Following (paused)") : tr("Following")));
    }
    if (m_schemeCombo) {
        m_schemeCombo->setEnabled(e != nullptr);
        if (e) {
            const int idx = m_schemeCombo->findData(e->schemeName());
            if (idx != m_schemeCombo->currentIndex())
                m_schemeCombo->setCurrentIndex(idx);
        }
    }
    if (!e) {
        for (QLabel *l : {m_posLabel, m_modLabel, m_schemeLabel, m_encodingLabel, m_eolLabel, m_insLabel, m_selLabel, m_charLabel})
            l->clear();
        setWindowTitle(tr("Programmer's Notepad"));
        return;
    }
    ScintillaEditBase *sci = e->editor();
    m_posLabel->setText(tr("[%1:%2] : %3").arg(e->caretLine()).arg(e->caretColumn()).arg(sci->send(SCI_GETLINECOUNT)));
    m_modLabel->setText(e->isModified() ? tr("Modified") : QString());
    // The byte view always overwrites.
    const bool byteView = e->byteView() && e->byteView()->hasFocus();
    m_insLabel->setText(sci->send(SCI_GETOVERTYPE) || byteView ? tr("OVR") : tr("INS"));
    // The character at the caret; its name and bytes in the tooltip (the
    // name table loads when it is first needed).
    {
        const CharInfo::Info ci = CharInfo::at(e, sci->send(SCI_GETCURRENTPOS));
        QString text;
        if (ci.codePoint == -1)
            text = tr("Invalid byte");
        else if (ci.codePoint >= 0)
            text = CharInfo::codePointText(ci.codePoint);
        if (!ci.warning.isEmpty())
            text += QStringLiteral(" \u26A0");
        m_charLabel->setText(text);
        m_charLabel->setStyleSheet(ci.warning.isEmpty() ? QString() : StyleApplier::messageStyle(StyleApplier::Message::Warning));
    }
    // PN: the selection length in the message pane.
    QString sel;
    if (sci->send(SCI_GETSELECTIONMODE) != SC_SEL_STREAM && !sci->send(SCI_GETSELECTIONEMPTY))
        sel = tr("Rectangular Selection.");
    else if (const sptr_t n = sci->send(SCI_COUNTCHARACTERS, sci->send(SCI_GETSELECTIONSTART), sci->send(SCI_GETSELECTIONEND)); n > 0)
        sel = tr("%n character(s) selected.", nullptr, int(n));
    m_selLabel->setText(sel);
    m_schemeLabel->setText(e->scheme()->title);
    m_encodingLabel->setText(TextFile::encodingName(e->encoding()));
    m_eolLabel->setText(TextFile::eolName(e->eol()));
    setWindowTitle(tr("%1 - Programmer's Notepad").arg(e->windowTitle()));
}

void MainWindow::about()
{
    // The legend scrolls on a parchment above the version information.
    AboutDialog dlg(this);
    dlg.exec();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_charLabel && event->type() == QEvent::MouseButtonDblClick) {
        if (activeEditor())
            command(QStringLiteral("view.byteView"))->trigger();
        return true;
    }
    if (watched == m_charLabel && event->type() == QEvent::ToolTip) {
        QString tip = tr("The character at the caret. Double-click: Byte View");
        if (EditorChild *e = activeEditor()) {
            const CharInfo::Info ci = CharInfo::at(e, e->editor()->send(SCI_GETCURRENTPOS));
            if (ci.codePoint != -2) {
                tip = CharInfo::summary(ci);
                if (!ci.warning.isEmpty())
                    tip += QLatin1Char('\n') + ci.warning;
                tip += QLatin1Char('\n') + tr("Double-click: Byte View");
            }
        }
        QToolTip::showText(static_cast<QHelpEvent *>(event)->globalPos(), tip, m_charLabel);
        return true;
    }
    if (event->type() == QEvent::MouseButtonDblClick && (watched == m_posLabel || watched == m_insLabel)) {
        if (EditorChild *e = activeEditor()) {
            if (watched == m_posLabel) {
                command(QStringLiteral("edit.goto"))->trigger();
            } else {
                e->editor()->send(SCI_EDITTOGGLEOVERTYPE);
                updateStatus();
            }
        }
        return true;
    }
    // Not for scroll bars coming and going: the picture covers the whole area.
    if (watched == m_mdi->viewport() && event->type() == QEvent::Resize && m_backgroundTimer
        && m_mdi->maximumViewportSize() != m_backgroundSize)
        m_backgroundTimer->start();
    // PN: double-click on the empty MDI area opens a file.
    if (watched == m_mdi->viewport() && event->type() == QEvent::MouseButtonDblClick
        && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
        command(QStringLiteral("file.open"))->trigger();
        return true;
    }
    // Menus: the shortcut is already shown next to each item, so only
    // disabled items get a tooltip, saying why they are disabled.
    if (event->type() == QEvent::ToolTip) {
        if (auto *menu = qobject_cast<QMenu *>(watched)) {
            auto *he = static_cast<QHelpEvent *>(event);
            QAction *a = menu->actionAt(he->pos());
            const QString reason = a && !a->isEnabled() ? a->property("pnqtReason").toString() : QString();
            if (reason.isEmpty())
                QToolTip::hideText();
            else
                QToolTip::showText(he->globalPos(), reason, menu, menu->actionGeometry(a));
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::exitDiscardingUnsaved()
{
    // File > Exit and Discard Unsaved: one question, then quit; unsaved
    // changes are not kept in the session (files come back as on disk).
    QStringList unsaved;
    for (EditorChild *e : editors())
        if (e->isModified())
            unsaved << e->displayName();
    if (!unsaved.isEmpty()) {
        const auto answer = QMessageBox::warning(
            this, tr("Exit and Discard Unsaved"),
            tr("Discard the unsaved changes in %n document(s) and quit?", nullptr, int(unsaved.size()))
                + QStringLiteral("\n\n") + unsaved.mid(0, 15).join(QLatin1Char('\n'))
                + (unsaved.size() > 15 ? QStringLiteral("\n...") : QString()),
            QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Discard)
            return;
    }
    m_discardOnExit = true;
    if (!close())
        m_discardOnExit = false;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // The session for the next start (Options > General > Session). With
    // "Keep unsaved changes" ("hot exit") unsaved and new documents are
    // stored in it and nothing is asked; otherwise PN's question per file.
    if (m_focusMode->isActive())
        m_focusMode->leave();   // save the normal layout, not the focus one
    const bool discard = m_discardOnExit;
    m_discardOnExit = false;
    bool hotExit = false;
    if (Prefs::flag(QStringLiteral("general.rememberSession"))) {
        const bool keep = Prefs::flag(QStringLiteral("general.keepUnsaved")) && !discard;
        QString error;
        if (m_session->save(&error, keep ? SessionManager::Unsaved::Keep : SessionManager::Unsaved::Discard)) {
            hotExit = keep;
        } else if (keep) {
            QMessageBox::warning(this, tr("Programmer's Notepad"),
                                 tr("The session could not be saved, so unsaved changes cannot be kept:\n%1\n\n"
                                    "You will be asked about each unsaved document.")
                                     .arg(error));
        }
    }
    for (EditorChild *e : editors())
        e->setSkipSavePrompt(hotExit || discard);
    // PN: one "Save Modified Items" list for the documents and projects.
    bool projectsAsked = false;
    if (!hotExit && !discard) {
        if (!saveModified(editors(), true)) {
            event->ignore();
            return;
        }
        projectsAsked = true;
    }
    m_mdi->closeAllSubWindows();
    if (m_mdi->currentSubWindow()) {   // the user canceled a save prompt
        for (EditorChild *e : editors())
            e->setSkipSavePrompt(false);
        event->ignore();
        return;
    }
    if (!projectsAsked && !askSaveProjects()) {
        event->ignore();
        return;
    }
    QSettings &ini = Settings::ini();
    // Version 0 of the session lived here; it is in sessions/ now.
    ini.remove(QStringLiteral("session"));
    ini.remove(QStringLiteral("projects"));
    ini.setValue(QStringLiteral("window/geometry"), saveGeometry());
    ini.setValue(QStringLiteral("window/state"), saveState());
    // Panes are created on first use: remember which ones to create next time.
    QStringList docks;
    for (QDockWidget *d : findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly))
        if (d->isVisible())
            docks << d->objectName();
    ini.setValue(QStringLiteral("window/docks"), docks);
    ini.setValue(QStringLiteral("files/last_dir"), m_lastDir);
    m_session->finish();
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls())
        if (url.isLocalFile())
            paths << url.toLocalFile();
    openFilesAs(paths, true);
    event->acceptProposedAction();
}

// ------------------------------------------------------------ MCP server

QString MainWindow::mcpUrl() const
{
    return m_mcpHttp && m_mcpHttp->isListening() ? m_mcpHttp->url() : QString();
}

void MainWindow::updateMcp()
{
    const Mcp::Access access = Mcp::accessFromText(Prefs::text(QStringLiteral("mcp.access")));
    const quint16 port = quint16(Prefs::number(QStringLiteral("mcp.port")));
    if (access == Mcp::Access::Off) {
        if (m_mcpHttp)
            m_mcpHttp->close();
        if (m_mcpLabel)
            m_mcpLabel->hide();
        return;
    }
    if (!m_mcp) {
        m_mcp = new Mcp::Server(this);
        m_mcp->setInstructions(tr(
            "PN-Qt (Programmer's Notepad) is a text editor with document windows, projects and tools. "
            "Documents are addressed by the id from list_documents (or a file path); lines and columns are 1-based. "
            "Read tools see unsaved changes. Commands use stable ids (list_commands); settings use option ids "
            "(list_settings). With full control, each edit is one undo step in the editor; prefer replace_text or "
            "apply_patch for small changes and read the document again after editing. Edits are not saved until "
            "save_document."));
        Mcp::registerReadTools(*m_mcp, this);
        Mcp::registerHelpTools(*m_mcp);
        Mcp::registerWriteTools(*m_mcp, this);
        m_mcpHttp = new Mcp::HttpTransport(m_mcp, this);
        m_mcpLabel = new QLabel(this);
        m_mcpLabel->setObjectName(QStringLiteral("status.mcp"));
        statusBar()->addPermanentWidget(m_mcpLabel);
        auto *flash = new QTimer(this);
        flash->setSingleShot(true);
        flash->setInterval(kMcpFlashMs);
        connect(flash, &QTimer::timeout, this, [this] { m_mcpLabel->setStyleSheet(QString()); });
        connect(m_mcp, &Mcp::Server::toolCalled, this, [this, flash](const QString &name, bool ok) {
            // A short highlight on every tool call, so the user sees the AI at work.
            m_mcpLabel->setStyleSheet(ok ? QStringLiteral("color: palette(highlighted-text); background: palette(highlight);")
                                         : StyleApplier::messageStyle(StyleApplier::Message::ErrorBackground));
            m_mcpLabel->setProperty("lastTool", name);
            flash->start();
        });
    }
    m_mcp->setAccess(access);
    m_mcpError.clear();
    if (!m_mcpHttp->isListening() || m_mcpHttp->port() != port) {
        QString error;
        m_mcpHttp->setToken(Mcp::loadOrCreateToken());
        if (!m_mcpHttp->listen(port, &error)) {
            m_mcpError = tr("MCP server: port %1 is not available (%2). Choose another port in Tools > Options > MCP Server.")
                             .arg(port)
                             .arg(error);
            statusBar()->showMessage(m_mcpError, kStatusError);
        }
    }
    m_mcpLabel->setText(m_mcpError.isEmpty() ? QStringLiteral(" MCP ") : QStringLiteral(" MCP ⚠ "));
    m_mcpLabel->setToolTip(m_mcpError.isEmpty()
                               ? tr("MCP server (%1) at %2\nAI clients that start a program: pnqt --mcp\n"
                                    "Change in Tools > Options > MCP Server")
                                     .arg(Mcp::accessText(access), m_mcpHttp->url())
                               : m_mcpError);
    m_mcpLabel->show();
}

Guidance::Guide *MainWindow::guide()
{
    if (!m_guide)
        m_guide = new Guidance::Guide(this);
    return m_guide;
}

// ------------------------------------------------------------ Command bar

QStringList MainWindow::commandLineCompletions() const
{
    QStringList out;
    auto add = [&out](const QAction *a) {
        const QString text = Prefs::Keymap::displayName(a);
        if (text.isEmpty() || a->objectName().isEmpty() || a->menu())
            return;
        out << QStringLiteral("%1 (%2)").arg(text, a->objectName());
    };
    for (const QAction *a : m_commands)
        if (!a->objectName().startsWith(QLatin1String("toolbar.")) && a->objectName() != QLatin1String("tools.commandMode"))
            add(a);
    for (const QAction *a : m_toolActions)
        add(a);
    for (const Scripts::Script &s : Scripts::scan())
        out << tr("Script: %1").arg(s.name);
    out.sort(Qt::CaseInsensitive);
    return out;
}

namespace {

// "s/old/new/gi" (any delimiter after the s; "\/" escapes it).
bool parseSubstitute(const QString &line, QString *find, QString *replace, QString *flags)
{
    int i = line.startsWith(QLatin1Char('%')) ? 1 : 0;
    if (line.size() < i + 2 || line[i] != QLatin1Char('s') || line[i + 1].isLetterOrNumber() || line[i + 1].isSpace())
        return false;
    const QChar delim = line[i + 1];
    QStringList parts{QString()};
    for (int p = i + 2; p < line.size(); ++p) {
        const QChar c = line[p];
        if (c == QLatin1Char('\\') && p + 1 < line.size() && line[p + 1] == delim) {
            parts.last() += delim;
            ++p;
        } else if (c == delim && parts.size() < 3) {
            parts << QString();
        } else {
            parts.last() += c;
        }
    }
    if (parts.size() < 2)
        return false;
    *find = parts.at(0);
    *replace = parts.at(1);
    *flags = parts.value(2);
    return !find->isEmpty();
}

} // namespace

QString MainWindow::runCommandLine(EditorChild *e, const QString &input, bool *ok)
{
    *ok = true;
    const QString line = input.trimmed();
    auto fail = [ok](const QString &m) {
        *ok = false;
        return m;
    };
    if (line.isEmpty())
        return QString();
    // Commands work on the active window: make it `e`.
    if (e && m_mdi->activeSubWindow() != e)
        m_mdi->setActiveSubWindow(e);
    ScintillaEditBase *sci = e ? e->editor() : nullptr;

    // :42 / :$  go to line.
    if (line.startsWith(QLatin1Char(':')) && sci) {
        const QString arg = line.mid(1).trimmed();
        const sptr_t lines = sci->send(SCI_GETLINECOUNT);
        bool num = false;
        const int n = arg == QLatin1String("$") ? int(lines) : arg.toInt(&num);
        if (arg != QLatin1String("$") && !num)
            return fail(tr("Not a line number: %1").arg(arg));
        const sptr_t target = std::clamp<sptr_t>(sptr_t(n) - 1, 0, lines - 1);
        sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, target);
        sci->send(SCI_GOTOLINE, target);
        return tr("Line %1").arg(target + 1);
    }
    // /text  ?text  find (regular expression).
    if ((line.startsWith(QLatin1Char('/')) || line.startsWith(QLatin1Char('?'))) && sci) {
        Search::Options opt;
        opt.findText = line.mid(1);
        opt.regex = true;
        opt.matchCase = true;
        opt.searchUp = line.startsWith(QLatin1Char('?'));
        if (opt.findText.isEmpty())
            opt = m_lastSearch;
        const Search::Result r = Search::findNext(sci, opt);
        m_lastSearch = opt;
        m_lastSearch.searchUp = false;
        m_lastSearchAllDocs = false;
        switch (r) {
        case Search::Result::Found: return tr("Found");
        case Search::Result::FoundAfterWrap: return tr("Found (passed the end of the document)");
        case Search::Result::NotFound: return fail(tr("Not found: %1").arg(opt.findText));
        case Search::Result::BadPattern:
            return fail(tr("Invalid regular expression: %1").arg(Regex::errorText(Regex::compile(opt.findText, true, false))));
        }
    }
    // s/old/new/gi  replace (regular expression) in the selection or the document.
    QString find, replace, flags;
    if (sci && parseSubstitute(line, &find, &replace, &flags)) {
        Search::Options opt;
        opt.findText = find;
        opt.replaceText = replace;
        opt.regex = true;
        opt.matchCase = !flags.contains(QLatin1Char('i'));
        opt.inSelection = !line.startsWith(QLatin1Char('%')) && sci->send(SCI_GETSELECTIONEMPTY) == 0;
        if (flags.contains(QLatin1Char('g'))) {
            const int n = Search::replaceAll(sci, opt);
            if (n < 0)
                return fail(tr("Invalid regular expression: %1").arg(Regex::errorText(Regex::compile(find, true, false))));
            return n == 0 ? fail(tr("Not found: %1").arg(find)) : tr("%n replacement(s)", nullptr, n);
        }
        // Without g: the next match from the caret.
        const sptr_t caret = sci->send(SCI_GETCURRENTPOS);
        sci->send(SCI_SETSEL, caret, caret);
        if (Search::findNext(sci, opt) == Search::Result::BadPattern)
            return fail(tr("Invalid regular expression: %1").arg(Regex::errorText(Regex::compile(find, true, false))));
        if (sci->send(SCI_GETSELECTIONEMPTY))
            return fail(tr("Not found: %1").arg(find));
        Search::replace(sci, opt);
        return tr("1 replacement");
    }
    // ex-style file commands.
    const QString word = line.section(QLatin1Char(' '), 0, 0);
    const QString rest = line.section(QLatin1Char(' '), 1).trimmed();
    if (e && (word == QLatin1String("w") || word == QLatin1String("wq") || word == QLatin1String("x"))) {
        command(QStringLiteral("file.save"))->trigger();
        if (e->isModified())
            return fail(tr("Not saved"));
        if (word != QLatin1String("w"))
            command(QStringLiteral("file.close"))->trigger();
        return tr("Saved");
    }
    if (e && word == QLatin1String("q")) {
        command(QStringLiteral("file.close"))->trigger();
        return QString();
    }
    if (word == QLatin1String("e") && !rest.isEmpty()) {
        QString path = rest;
        if (QFileInfo(path).isRelative() && e && !e->filePath().isEmpty())
            path = QFileInfo(e->filePath()).dir().filePath(path);
        openFiles({path});
        return tr("Opened %1").arg(QFileInfo(path).fileName());
    }

    // A command: "Text (id)" from the completion, the id, or the menu text.
    QString id = line;
    static const QRegularExpression tail(QStringLiteral("\\(([\\w.:-]+)\\)$"));
    if (const QRegularExpressionMatch m = tail.match(line); m.hasMatch())
        id = m.captured(1);
    const auto plain = &Prefs::Keymap::plainText;
    QList<QAction *> all = m_commands.values();
    all += m_toolActions;
    QAction *found = nullptr;
    for (QAction *a : std::as_const(all))
        if (a->objectName() == id) {
            found = a;
            break;
        }
    if (!found)
        for (QAction *a : std::as_const(all))
            if (plain(a->text()).compare(line, Qt::CaseInsensitive) == 0 && !a->menu()) {
                found = a;
                break;
            }
    if (!found && line.startsWith(tr("Script: "))) {
        const QString name = line.mid(tr("Script: ").size());
        for (const Scripts::Script &s : Scripts::scan())
            if (s.name == name) {
                runScript(s);
                return tr("Ran %1").arg(name);
            }
    }
    if (!found) {
        // A unique partial match runs; else say what fits.
        QList<QAction *> partial;
        for (QAction *a : std::as_const(all))
            if (!a->menu() && !plain(a->text()).isEmpty() && plain(a->text()).contains(line, Qt::CaseInsensitive))
                partial << a;
        if (partial.size() == 1)
            found = partial.first();
        else if (partial.isEmpty())
            return fail(tr("Unknown command: %1").arg(line));
        else {
            QStringList names;
            for (int i = 0; i < qMin(4, int(partial.size())); ++i)
                names << plain(partial[i]->text());
            return fail(tr("Which one? %1%2").arg(names.join(QStringLiteral(", ")),
                                                   partial.size() > 4 ? QStringLiteral(", ...") : QString()));
        }
    }
    updateCommandStates();
    if (!found->isEnabled()) {
        const QString why = found->property("pnqtReason").toString();
        return fail(why.isEmpty() ? tr("%1 is not available now").arg(plain(found->text()))
                                  : tr("%1: %2").arg(plain(found->text()), why));
    }
    found->trigger();
    return plain(found->text());
}

// ------------------------------------------------------------ Normal window size

namespace {

// QWidget::normalGeometry() only works for top-level windows; a document
// window remembers its normal size itself ("pnqtNormalGeometry"), so that
// Restore after minimize/maximize (and the session) never land on the
// icon size.
class NormalGeometryTracker : public QObject {
public:
    NormalGeometryTracker(MainWindow *mw, QMdiSubWindow *w) : QObject(w), m_mw(mw), m_w(w) { w->installEventFilter(this); }

    bool eventFilter(QObject *, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::Resize:
        case QEvent::Move:
            if (!(m_w->windowState() & (Qt::WindowMinimized | Qt::WindowMaximized)) && m_w->isVisible()
                && !MainWindow::looksIconic(m_w, m_w->geometry()))
                m_w->setProperty("pnqtNormalGeometry", m_w->geometry());
            break;
        case QEvent::WindowStateChange:
            // Restored to the icon's size (the window started minimized, or
            // was maximized from the icon): give it its normal size back.
            QTimer::singleShot(0, m_w, [mw = m_mw, w = m_w] {
                if (w->windowState() & (Qt::WindowMinimized | Qt::WindowMaximized))
                    return;
                if (MainWindow::looksIconic(w, w->geometry()))
                    w->setGeometry(mw->normalGeometryOf(w));
            });
            break;
        default:
            break;
        }
        return false;
    }

private:
    MainWindow *m_mw;
    QMdiSubWindow *m_w;
};

} // namespace

void MainWindow::trackNormalGeometry(QMdiSubWindow *w)
{
    new NormalGeometryTracker(this, w);
}

bool MainWindow::looksIconic(QMdiSubWindow *w, const QRect &r)
{
    // Not more than a title bar (plus a little): the size of a minimized window.
    QStyleOptionTitleBar opt;
    opt.initFrom(w);
    const int title = w->style()->pixelMetric(QStyle::PM_TitleBarHeight, &opt, w);
    return r.height() <= title + 16;
}

QRect MainWindow::normalGeometryOf(QMdiSubWindow *w) const
{
    const QRect saved = w->property("pnqtNormalGeometry").toRect();
    if (saved.isValid() && !looksIconic(w, saved))
        return saved;
    // Never known (an old session): 60 % of the area, a little cascaded.
    const QSize area = m_mdi->viewport()->size();
    const QSize size(qMax(300, area.width() * 3 / 5), qMax(200, area.height() * 3 / 5));
    const int step = 24 * (m_mdi->subWindowList().indexOf(w) % 8);
    return QRect(QPoint(qMin(step, qMax(0, area.width() - size.width())), qMin(step, qMax(0, area.height() - size.height()))),
                 size);
}
