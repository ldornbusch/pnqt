#include "app/MainWindow.h"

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
#include <QMimeData>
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

const char kProjectUrl[] = "https://github.com/ldornbusch/pnqt";
const char kOriginalPnUrl[] = "https://github.com/simonsteele/pn";

QKeySequence keys(int k) { return QKeySequence(k); }

QIcon themedIcon(const char *name, QStyle::StandardPixmap fallback)
{
    return QIcon::fromTheme(QString::fromLatin1(name), QApplication::style()->standardIcon(fallback));
}

QIcon themedIcon(const char *name)
{
    return QIcon::fromTheme(QString::fromLatin1(name));
}

// Navigate Backward / Forward: an arrow leaving a place (the dot). Drawn
// here: the theme's plain arrows are already Copy Change to Left / Right.
QIcon navIcon(bool forward)
{
    QIcon icon;
    for (int size : {16, 22, 24, 32, 48, 64}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        if (forward) {
            p.translate(size, 0);
            p.scale(-1, 1);
        }
        p.scale(size, size);
        const QColor blue(0x3d, 0x8b, 0xdb);   // reads on light and dark toolbars
        p.setPen(QPen(blue, 0.14, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(0.16, 0.5), QPointF(0.62, 0.5));
        p.drawPolyline(QPolygonF{QPointF(0.40, 0.24), QPointF(0.14, 0.5), QPointF(0.40, 0.76)});
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        p.drawEllipse(QPointF(0.84, 0.5), 0.11, 0.11);
        icon.addPixmap(pm);
    }
    return icon;
}

QString milestoneNote(const QString &when)
{
    return QObject::tr("Not available yet: comes with %1").arg(when);
}

} // namespace

namespace {

// The mouse's back and forward buttons, anywhere in the main window.
class NavMouseButtons : public QObject {
public:
    explicit NavMouseButtons(MainWindow *mw) : QObject(mw), m_mw(mw) { qApp->installEventFilter(this); }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() != QEvent::MouseButtonPress)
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
    m_posLabel->setToolTip(tr("[line:column] : lines. Double-click: Go To Line"));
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
    m_recLabel->setStyleSheet(QStringLiteral("color: #d03030; font-weight: bold"));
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
    m_reloadTimer->setInterval(20000);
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
    QTimer::singleShot(200, this, &MainWindow::updateMcp);

    // The background picture follows the MDI area's size (debounced).
    m_backgroundTimer = new QTimer(this);
    m_backgroundTimer->setSingleShot(true);
    m_backgroundTimer->setInterval(60);
    connect(m_backgroundTimer, &QTimer::timeout, this, &MainWindow::updateMdiBackground);
    m_mdi->viewport()->installEventFilter(this);

    // Tags (ctags): results per document; the pane follows the active one.
    m_tagsManager = new Tags::Manager(this);
    m_tagsTimer = new QTimer(this);
    m_tagsTimer->setSingleShot(true);
    m_tagsTimer->setInterval(1200);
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
    CommandBar::setCompletionProvider([this] { return commandLineCompletions(); });
    Help::Context::install();   // F1, Help buttons in dialogs, "?" on panes
    EditorChild::setAutocompleteWordsHook([this](const EditorChild *e) {
        QStringList words;
        for (const Tags::Tag &t : m_tagsManager->tags(const_cast<EditorChild *>(e)))
            words << t.name;
        return words;
    });
    // Whether ctags exists is checked once the window is up (it runs a process).
    QTimer::singleShot(1500, this, [this] {
        m_tagsUnavailable = Tags::unavailableReason();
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
    });
    updateMdiBackground();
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
    if (docks.contains(QStringLiteral("dock.textClips")))
        clipsPane();
    if (docks.contains(QStringLiteral("dock.projects")))
        projectsPane();
    if (docks.contains(QStringLiteral("dock.output")))
        outputPane();
    if (docks.contains(QStringLiteral("dock.findResults")))
        findResultsPane();
    if (docks.contains(QStringLiteral("dock.openFiles")))
        openFilesPane();
    if (docks.contains(QStringLiteral("dock.fileBrowser")))
        fileBrowserPane();
    if (docks.contains(QStringLiteral("dock.tags")))
        tagsPane();
    if (docks.contains(QStringLiteral("dock.scripts")))
        scriptsPane();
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

// ------------------------------------------------------------ Command table

QAction *MainWindow::cmd(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts, Fn fn)
{
    Q_ASSERT(!m_commands.contains(id));
    auto *a = new QAction(text, this);
    a->setObjectName(id);
    a->setShortcuts(shortcuts);
    if (fn)
        connect(a, &QAction::triggered, this, [this, id, fn = std::move(fn)] {
            // Record Script: the command id goes into the macro; the editing
            // it does itself is not recorded (it happens again on replay).
            const bool record = m_recording && !id.startsWith(QLatin1String("tools.recordScript"))
                                && id != QLatin1String("tools.stopRecording");
            if (!record) {
                fn();
                return;
            }
            Scripts::Step step;
            step.command = id;
            m_macro.steps << step;
            QPointer<EditorChild> e = m_recordingEditor;
            if (e)
                e->setRecording(false);
            fn();
            if (e && m_recording)
                e->setRecording(true);
        });
    addAction(a);   // shortcuts work even when the action is in no visible menu
    m_commands.insert(id, a);
    return a;
}

QAction *MainWindow::docCmd(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts,
                            EditorFn fn)
{
    QAction *a = cmd(id, text, shortcuts, [this, fn = std::move(fn)] {
        if (EditorChild *e = activeEditor())
            fn(e);
    });
    m_docActions << a;
    return a;
}

QAction *MainWindow::sciCmd(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts,
                            SciFn fn)
{
    return docCmd(id, text, shortcuts, [fn = std::move(fn)](EditorChild *e) { fn(e->editor()); });
}

QAction *MainWindow::sciMsg(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts,
                            unsigned msg)
{
    return sciCmd(id, text, shortcuts, [msg](ScintillaEditBase *sci) { sci->send(msg); });
}

QAction *MainWindow::later(const QString &id, const QString &text, const QString &when,
                           const QList<QKeySequence> &shortcuts)
{
    QAction *a = cmd(id, text, shortcuts, {});
    a->setEnabled(false);
    a->setProperty("pnqtReason", milestoneNote(when));
    a->setStatusTip(milestoneNote(when));
    return a;
}

QAction *MainWindow::checkable(QAction *a)
{
    a->setCheckable(true);
    return a;
}

void MainWindow::createCommands()
{
    using K = QList<QKeySequence>;
    const int C = Qt::CTRL, S = Qt::SHIFT, A = Qt::ALT;
    // Milestones 3 and 4 are done; these are what is left of them.
    const QString laterStr = tr("a later version");

    // ---- File
    cmd(QStringLiteral("file.new"), tr("&Default"), K{keys(C | Qt::Key_N)}, [this] { newDocument(); })
        ->setIcon(themedIcon("document-new", QStyle::SP_FileIcon));
    cmd(QStringLiteral("file.new.project"), tr("&Project"), {}, [this] { newProjectDialog(); })
        ->setProperty("pnqtDescription", tr("Create a new project"));
    cmd(QStringLiteral("file.new.projectGroup"), tr("Project &Group"), {}, [this] { newProjectGroup(); })
        ->setProperty("pnqtDescription", tr("Start a new, empty project group"));
    cmd(QStringLiteral("file.open"), tr("&Open..."), K{keys(C | Qt::Key_O)}, [this] { openDialog(); })
        ->setIcon(themedIcon("document-open", QStyle::SP_DialogOpenButton));
    cmd(QStringLiteral("file.openProject"), tr("Open Pro&ject(s)..."), {}, [this] { openProjectDialog(false); })
        ->setProperty("pnqtDescription", tr("Open projects or a project group"));
    cmd(QStringLiteral("file.openWorkspace"), tr("Open Wor&kspace..."), {}, [this] { openProjectDialog(true); })
        ->setProperty("pnqtDescription", tr("Open a project group (.ppg), replacing the current one"));
    docCmd(QStringLiteral("file.revert"), tr("Re&vert"), {}, [this](EditorChild *e) { revert(e); })
        ->setIcon(themedIcon("document-revert"));
    // In a Diff window, Save saves its changed side (diff.save).
    QAction *save = cmd(QStringLiteral("file.save"), tr("&Save"), K{keys(C | Qt::Key_S)}, [this] {
        if (activeDiff())
            command(QStringLiteral("diff.save"))->trigger();
        else if (EditorChild *e = activeEditor())
            e->save();
    });
    save->setIcon(themedIcon("document-save", QStyle::SP_DialogSaveButton));
    m_docActions << save;
    docCmd(QStringLiteral("file.saveAs"), tr("Save &As..."), {}, [](EditorChild *e) { e->saveAs(); })
        ->setIcon(themedIcon("document-save-as"));
    docCmd(QStringLiteral("file.saveAll"), tr("Save A&ll"), K{keys(C | S | Qt::Key_S)}, [this](EditorChild *) { saveAll(); })
        ->setIcon(themedIcon("document-save-all", QStyle::SP_DialogSaveAllButton));
    cmd(QStringLiteral("file.saveWorkspaceAs"), tr("Save &Workspace As..."), {}, [this] { saveWorkspaceAs(); })
        ->setProperty("pnqtDescription", tr("Save the open projects as a project group (.ppg)"));

    m_encodingGroup = new QActionGroup(this);
    const struct {
        const char *id;
        QString text;
        TextFile::Encoding enc;
    } encodings[] = {
        // The ids keep PN's names: "utf8" is the one with a BOM.
        {"file.encoding.utf8NoMark", tr("UTF-8"), TextFile::Encoding::Utf8},
        {"file.encoding.utf8", tr("UTF-8 with BOM"), TextFile::Encoding::Utf8Bom},
        {"file.encoding.utf16le", tr("UTF-16 Little Endian"), TextFile::Encoding::Utf16LE},
        {"file.encoding.utf16be", tr("UTF-16 Big Endian"), TextFile::Encoding::Utf16BE},
        {"file.encoding.ansi", tr("ANSI"), TextFile::Encoding::Ansi},
    };
    for (const auto &enc : encodings) {
        const TextFile::Encoding value = enc.enc;
        QAction *a = checkable(docCmd(QString::fromLatin1(enc.id), enc.text, {},
                                      [this, value](EditorChild *e) { changeEncoding(e, value); }));
        a->setData(int(value));
        m_encodingGroup->addAction(a);
    }
    docCmd(QStringLiteral("file.export.rtf"), tr("As &RTF..."), {}, [this](EditorChild *e) { exportDocument(e, false); })
        ->setProperty("pnqtDescription", tr("Save the document with its colours as Rich Text (RTF)"));
    docCmd(QStringLiteral("file.export.html"), tr("As HTML..."), {}, [this](EditorChild *e) { exportDocument(e, true); })
        ->setProperty("pnqtDescription", tr("Save the document with its colours as an HTML page"));
    checkable(docCmd(QStringLiteral("file.writeProtect"), tr("Write protect"), {},
                     [](EditorChild *e) { e->setReadOnly(!e->isReadOnly()); }));
    docCmd(QStringLiteral("file.properties"), tr("Proper&ties..."), K{keys(A | Qt::Key_Return)},
           [this](EditorChild *e) { showProperties(e); });
    docCmd(QStringLiteral("file.close"), tr("&Close"), K{keys(C | Qt::Key_W), keys(C | Qt::Key_F4)},
           [](EditorChild *e) { e->close(); })
        ->setIcon(themedIcon("document-close", QStyle::SP_DialogCloseButton));
    cmd(QStringLiteral("file.closeProject"), tr("Close P&roject(s)"), {}, [this] { closeProjects(); })
        ->setProperty("pnqtDescription", tr("Close all open projects"));
    docCmd(QStringLiteral("file.closeAll"), tr("Close All"), {}, [this](EditorChild *) {
        if (!saveModified(editors(), false))
            return;
        m_mdi->closeAllSubWindows();
        for (EditorChild *e : editors())   // something (a diff window) cancelled
            e->setSkipSavePrompt(false);
    });
    docCmd(QStringLiteral("file.print"), tr("&Print..."), K{keys(C | Qt::Key_P)}, [this](EditorChild *e) { printDocument(e); })
        ->setIcon(themedIcon("document-print"));
    cmd(QStringLiteral("file.printSetup"), tr("Print Set&up..."), {}, [this] { pageSetup(); })
        ->setProperty("pnqtDescription", tr("Paper, margins, header and footer for printing"));
    cmd(QStringLiteral("file.exit"), tr("E&xit"), K{keys(A | Qt::Key_F4)}, [this] { close(); });
    cmd(QStringLiteral("file.exit.discard"), tr("Exit and &Discard Unsaved"), {}, [this] { exitDiscardingUnsaved(); })
        ->setProperty("pnqtDescription", tr("Quit without keeping unsaved changes (asks once)"));
    // Named sessions (docs/session-restore.md).
    cmd(QStringLiteral("file.session.save_as"), tr("&Save Session As..."), {}, [this] { saveSessionAs(); })
        ->setProperty("pnqtDescription", tr("Save the open windows, layout and unsaved text as a named session"));
    cmd(QStringLiteral("file.session.open"), tr("&Open Session..."), {}, [this] { openSession(); })
        ->setProperty("pnqtDescription", tr("Save the current session, then open a saved one"));
    cmd(QStringLiteral("file.session.close"), tr("&Close Session"), {}, [this] {
        QString error;
        if (!m_session->close(&error) && error != tr("Cancelled"))
            QMessageBox::warning(this, tr("Close Session"), error);
        updateStatus();
    })->setProperty("pnqtDescription", tr("Save the session and close all windows; continue without a session"));
    docCmd(QStringLiteral("file.copyPath"), tr("Copy &File Path"), {}, [](EditorChild *e) {
        QGuiApplication::clipboard()->setText(e->isUntitled() ? e->displayName()
                                                              : QDir::toNativeSeparators(e->filePath()));
    });
    docCmd(QStringLiteral("file.openContainingFolder"), tr("Open Con&taining Folder"), {}, [](EditorChild *e) {
        if (e->isUntitled())
            return;
#ifdef Q_OS_WIN
        // The full path: a bare name is also looked up in the current folder.
        const QString explorer = QStandardPaths::findExecutable(QStringLiteral("explorer.exe"));
        if (!explorer.isEmpty())
            QProcess::startDetached(explorer,
                                    {QStringLiteral("/select,"), QDir::toNativeSeparators(e->filePath())});
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(e->filePath()).absolutePath()));
#endif
    });
    docCmd(QStringLiteral("file.openInDefaultProgram"), tr("&Open in Default Program"), {}, [](EditorChild *e) {
        if (!e->isUntitled())
            QDesktopServices::openUrl(QUrl::fromLocalFile(e->filePath()));
    });

    // ---- Edit
    sciMsg(QStringLiteral("edit.undo"), tr("&Undo"), K{keys(C | Qt::Key_Z), keys(A | Qt::Key_Backspace)}, SCI_UNDO)
        ->setIcon(themedIcon("edit-undo"));
    sciMsg(QStringLiteral("edit.redo"), tr("&Redo"), K{keys(C | Qt::Key_Y)}, SCI_REDO)->setIcon(themedIcon("edit-redo"));
    sciMsg(QStringLiteral("edit.cut"), tr("Cu&t"), K{keys(C | Qt::Key_X), keys(C | S | Qt::Key_X), keys(S | Qt::Key_Delete)}, SCI_CUT)
        ->setIcon(themedIcon("edit-cut"));
    sciMsg(QStringLiteral("edit.copy"), tr("&Copy"), K{keys(C | Qt::Key_C), keys(C | Qt::Key_Insert)}, SCI_COPY)
        ->setIcon(themedIcon("edit-copy"));
    docCmd(QStringLiteral("edit.copyRtf"), tr("Copy as RTF"), K{keys(C | A | Qt::Key_C)}, [this](EditorChild *e) { copyAsRtf(e); })
        ->setProperty("pnqtDescription", tr("Copy the selection with its colours (RTF and HTML), e.g. for a word processor"));
    sciMsg(QStringLiteral("edit.paste"), tr("&Paste"), K{keys(C | Qt::Key_V), keys(C | S | Qt::Key_V), keys(S | Qt::Key_Insert)}, SCI_PASTE)
        ->setIcon(themedIcon("edit-paste"));
    sciCmd(QStringLiteral("edit.clipboardSwap"), tr("Clip&board Swap"), K{keys(C | S | Qt::Key_C)}, EditorCommands::clipboardSwap);
    sciMsg(QStringLiteral("edit.delete"), tr("&Delete"), {}, SCI_CLEAR);
    sciMsg(QStringLiteral("edit.line.cut"), tr("Cu&t Line"), K{keys(C | Qt::Key_L)}, SCI_LINECUT);
    sciMsg(QStringLiteral("edit.line.copy"), tr("&Copy Line"), K{keys(C | S | Qt::Key_T)}, SCI_LINECOPY);
    sciMsg(QStringLiteral("edit.line.delete"), tr("De&lete Line"), K{keys(C | S | Qt::Key_L)}, SCI_LINEDELETE);
    sciMsg(QStringLiteral("edit.line.duplicate"), tr("&Duplicate Line"), K{keys(C | Qt::Key_D)}, SCI_LINEDUPLICATE);
    sciMsg(QStringLiteral("edit.line.transpose"), tr("Transp&ose Lines"), K{keys(C | Qt::Key_T)}, SCI_LINETRANSPOSE);
    sciMsg(QStringLiteral("edit.line.moveUp"), tr("Move Line &Up"), {}, SCI_MOVESELECTEDLINESUP);
    sciMsg(QStringLiteral("edit.line.moveDown"), tr("Move Line Do&wn"), {}, SCI_MOVESELECTEDLINESDOWN);
    sciCmd(QStringLiteral("edit.selection.compressWhitespace"), tr("&Compress Whitespace"), {}, EditorCommands::compressWhitespace);
    sciMsg(QStringLiteral("edit.selection.duplicate"), tr("&Duplicate"), K{keys(A | Qt::Key_D)}, SCI_SELECTIONDUPLICATE);
    sciCmd(QStringLiteral("edit.selection.stripTrailing"), tr("&Strip Trailing Blanks"), K{keys(A | S | Qt::Key_W)}, EditorCommands::stripTrailingBlanks);
    sciCmd(QStringLiteral("edit.selection.removeBlankLines"), tr("Remove Blank &Lines"), {}, EditorCommands::removeBlankLines);
    sciCmd(QStringLiteral("edit.selection.joinLines"), tr("&Join Lines"), {}, EditorCommands::joinLines);
    sciCmd(QStringLiteral("edit.selection.splitLines"), tr("Spli&t Lines"), {},
           [](ScintillaEditBase *sci) { EditorCommands::splitLines(sci, 0); });
    sciMsg(QStringLiteral("edit.lowercase"), tr("Lo&wercase"), K{keys(C | Qt::Key_U)}, SCI_LOWERCASE);
    sciMsg(QStringLiteral("edit.uppercase"), tr("Upp&ercase"), K{keys(C | S | Qt::Key_U)}, SCI_UPPERCASE);
    sciMsg(QStringLiteral("edit.selectAll"), tr("&Select All"), K{keys(C | Qt::Key_A)}, SCI_SELECTALL);
    docCmd(QStringLiteral("edit.comments.line"), tr("&Line"), K{keys(C | Qt::Key_Period)},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::commentLine); });
    docCmd(QStringLiteral("edit.comments.stream"), tr("&Stream"), {},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::commentStream); });
    docCmd(QStringLiteral("edit.comments.block"), tr("&Block"), {},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::commentBlock); });
    docCmd(QStringLiteral("edit.comments.uncomment"), tr("&Uncomment"), K{keys(C | Qt::Key_Comma)},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::uncomment); });
    sciCmd(QStringLiteral("edit.tabsToSpaces"), tr("Convert Tabs to Spaces"), {}, EditorCommands::tabsToSpaces);
    sciCmd(QStringLiteral("edit.spacesToTabs"), tr("Convert Spaces to Tabs"), {}, EditorCommands::spacesToTabs);
    docCmd(QStringLiteral("edit.goto"), tr("&Goto"), K{keys(C | Qt::Key_G)}, [this](EditorChild *e) { gotoLineDialog(e); });
    sciCmd(QStringLiteral("edit.gotoBrace"), tr("Goto Matching Brace"), K{keys(A | Qt::Key_BracketLeft)},
           EditorCommands::gotoMatchingBrace);
    docCmd(QStringLiteral("edit.jumpTo"), tr("&Jump To..."), K{keys(A | Qt::Key_G)}, [this](EditorChild *e) { jumpToDialog(e); })
        ->setProperty("pnqtDescription", tr("Jump to a function, class, ... of this document (from ctags)"));
    cmd(QStringLiteral("nav.back"), tr("Navigate Backward"), K{keys(A | Qt::Key_Left)}, [this] { navigateBack(); })
        ->setProperty("pnqtDescription", tr("Go back to where the caret was before the last jump, also in another window"));
    command(QStringLiteral("nav.back"))->setIcon(navIcon(false));
    cmd(QStringLiteral("nav.forward"), tr("Navigate Forward"), K{keys(A | Qt::Key_Right)}, [this] { navigateForward(); })
        ->setProperty("pnqtDescription", tr("Go forward again after Navigate Backward"));
    command(QStringLiteral("nav.forward"))->setIcon(navIcon(true));
    cmd(QStringLiteral("nav.lastEdit"), tr("Go to Last Edit"), K{keys(C | S | Qt::Key_Q)}, [this] { goToLastEdit(); })
        ->setProperty("pnqtDescription", tr("Go to where text was last changed; again: the change before"));
    docCmd(QStringLiteral("edit.headerSwitch"), tr("Switch Header/Source"), K{keys(C | S | Qt::Key_H)},
           [this](EditorChild *e) { switchHeader(e); });
    docCmd(QStringLiteral("edit.autocomplete"), tr("&Autocomplete"), K{keys(C | Qt::Key_Space)},
           [](EditorChild *e) { e->showAutocomplete(e->editor()); });
    docCmd(QStringLiteral("edit.insertClip"), tr("&Insert Text Clip"), K{keys(C | A | Qt::Key_Space)},
           [](EditorChild *e) { e->insertClipCommand(); })
        ->setProperty("pnqtDescription", tr("Insert the text clip whose shortcut is left of the caret, "
                                            "or pick one from a list"));
    sciCmd(QStringLiteral("edit.indent"), tr("&Indent"), {}, [](ScintillaEditBase *s) { EditorCommands::indentLines(s, false); });
    sciCmd(QStringLiteral("edit.unindent"), tr("&Unindent"), {}, [](ScintillaEditBase *s) { EditorCommands::indentLines(s, true); });
    docCmd(QStringLiteral("edit.gotoDefinition"), tr("Go to Definition"), K{keys(Qt::Key_F12)},
           [this](EditorChild *e) { gotoDefinition(e); })
        ->setProperty("pnqtDescription", tr("Jump to where the word at the caret is defined (ctags, open documents)"));
    docCmd(QStringLiteral("edit.useAsScript"), tr("Use As &Script"), {}, [this](EditorChild *e) {
        bool ok = false;
        const QString suggested = e->isUntitled() ? QString() : QFileInfo(e->filePath()).completeBaseName();
        const QString name = QInputDialog::getText(this, tr("Use As Script"),
                                                   tr("Script name (it reads the selection on stdin; its output replaces it):"),
                                                   QLineEdit::Normal, suggested, &ok);
        if (ok && !name.trimmed().isEmpty())
            useAsScript(e, name.trimmed());
    })->setProperty("pnqtDescription", tr("Save this document as a script in the Scripts pane"));
    sciCmd(QStringLiteral("edit.openUrl"), tr("Open URL in Default Browser"), {}, [this](ScintillaEditBase *sci) {
        const QString url = EditorCommands::urlAtCaret(sci);
        if (url.isEmpty())
            statusBar()->showMessage(tr("There is no URL at the caret"), 3000);
        else
            QDesktopServices::openUrl(QUrl(url));
    });

    // ---- Search
    docCmd(QStringLiteral("search.find"), tr("&Find"), K{keys(C | Qt::Key_F)},
           [this](EditorChild *) { showFind(FindDialog::Mode::Find); })
        ->setIcon(themedIcon("edit-find"));
    docCmd(QStringLiteral("search.findNext"), tr("Find &Next"), K{keys(Qt::Key_F3)}, [this](EditorChild *) { findAgain(false); });
    docCmd(QStringLiteral("search.findNextCurrentWord"), tr("Find Next Current &Word"), K{keys(C | Qt::Key_F3)},
           [this](EditorChild *) { findCurrentWord(false); });
    docCmd(QStringLiteral("search.findPreviousCurrentWord"), tr("Find Previous &Current Word"), K{keys(C | S | Qt::Key_F3)},
           [this](EditorChild *) { findCurrentWord(true); });
    docCmd(QStringLiteral("search.findPrevious"), tr("Find Pre&vious"), K{keys(S | Qt::Key_F3)}, [this](EditorChild *) { findAgain(true); });
    cmd(QStringLiteral("search.findInFiles"), tr("F&ind in Files"), K{keys(C | S | Qt::Key_F)},
        [this] { showFind(FindDialog::Mode::FindInFiles); })
        ->setIcon(themedIcon("system-search"));
    cmd(QStringLiteral("search.replaceInFiles"), tr("Replace in Fi&les"), K{keys(C | S | Qt::Key_R)},
        [this] { showFind(FindDialog::Mode::ReplaceInFiles); })
        ->setIcon(themedIcon("edit-find-replace"));
    cmd(QStringLiteral("search.undoReplaceInFiles"), tr("&Undo Replace in Files"), {}, [this] { undoReplaceInFiles(); })
        ->setProperty("pnqtDescription", tr("Restore the files changed by the last Replace in Files"));
    docCmd(QStringLiteral("search.replace"), tr("R&eplace"), K{keys(C | Qt::Key_R), keys(C | Qt::Key_H)},
           [this](EditorChild *) { showFind(FindDialog::Mode::Replace); })
        ->setIcon(themedIcon("edit-find-replace"));
    docCmd(QStringLiteral("search.quickFind"), tr("&Quick Find"), K{keys(C | Qt::Key_Slash)}, [this](EditorChild *e) {
        // Seed with the selection (single line only), like PN.
        const bool empty = e->editor()->send(SCI_GETSELECTIONEMPTY) != 0;
        m_quickFind->activate(empty ? QString() : Search::wordAtCaret(e->editor()));
    });

    // ---- View
    // Panes created on first use; the toggle shows or hides them.
    auto paneToggle = [this](const char *id, const QString &text, const QString &what, std::function<QDockWidget *()> pane) {
        QAction *a = checkable(cmd(QString::fromLatin1(id), text, {}, {}));
        a->setProperty("pnqtDescription", what);
        connect(a, &QAction::triggered, this, [pane](bool on) {
            QDockWidget *d = pane();
            d->setVisible(on);
            if (on)
                d->raise();
        });
    };
    paneToggle("view.windows.tags", tr("T&ags"), tr("Show or hide the Tags pane (functions, classes, ... from ctags)"),
               [this] { return tagsPane(); });
    paneToggle("view.windows.scripts", tr("&Scripts"), tr("Show or hide the Scripts pane"), [this] { return scriptsPane(); });
    paneToggle("view.windows.fileBrowser", tr("File &Browser"), tr("Show or hide the File Browser pane"),
               [this] { return fileBrowserPane(); });
    paneToggle("view.windows.openFiles", tr("Open Fi&les"), tr("Show or hide the Open Files pane"),
               [this] { return openFilesPane(); });
    QAction *projectsToggle = checkable(cmd(QStringLiteral("view.windows.project"), tr("&Project"),
                                            K{keys(A | Qt::Key_F6)}, {}));
    projectsToggle->setProperty("pnqtDescription", tr("Show or hide the Projects pane"));
    connect(projectsToggle, &QAction::triggered, this, [this](bool on) {
        projectsPane()->setVisible(on);
        if (on)
            projectsPane()->raise();
    });
    QAction *clipsToggle = checkable(cmd(QStringLiteral("view.windows.textClips"), tr("&Text Clips"),
                                         K{keys(A | Qt::Key_F7)}, {}));
    clipsToggle->setProperty("pnqtDescription", tr("Show or hide the Text Clips pane"));
    connect(clipsToggle, &QAction::triggered, this, [this](bool on) {
        clipsPane()->setVisible(on);
        if (on)
            clipsPane()->raise();
    });
    QAction *findResults = checkable(cmd(QStringLiteral("view.windows.findResults"), tr("&Find Results"),
                                         K{keys(A | Qt::Key_F8)}, {}));
    findResults->setProperty("pnqtDescription", tr("Show or hide the Find Results pane"));
    connect(findResults, &QAction::triggered, this, [this](bool on) { findResultsPane()->setVisible(on); });
    command(QStringLiteral("view.windows.tags"))->setShortcut(keys(A | Qt::Key_F9));
    command(QStringLiteral("view.windows.scripts"))->setShortcut(keys(A | Qt::Key_F10));
    docCmd(QStringLiteral("view.currentEditor"), tr("Current &Editor"), K{keys(S | Qt::Key_Escape)},
           [](EditorChild *e) { e->editor()->setFocus(); });
    // Focus mode: frameless full screen, panes and toolbars as panels.
    m_focusMode = new FocusMode(this);
    QAction *focusAct = checkable(cmd(QStringLiteral("view.focusMode"), tr("&Focus Mode"), K{keys(C | S | Qt::Key_F11)},
                                      [this] { m_focusMode->toggle(); }));
    focusAct->setProperty("pnqtDescription",
                          tr("Full screen without frame, menus and bars; Alt or the top edge shows the menu, Esc leaves"));
    connect(m_focusMode, &FocusMode::activeChanged, focusAct, &QAction::setChecked);
    QAction *statusAct = checkable(cmd(QStringLiteral("view.statusBar"), tr("&Status Bar"), {}, {}));
    statusAct->setChecked(Settings::ini().value(QStringLiteral("window/statusbar"), true).toBool());
    statusBar()->setVisible(statusAct->isChecked());
    connect(statusAct, &QAction::toggled, this, [this](bool on) {
        statusBar()->setVisible(on);
        Settings::ini().setValue(QStringLiteral("window/statusbar"), on);
    });
    using VO = EditorChild::ViewOptions;
    const struct {
        const char *id;
        QString text;
        bool VO::*member;
    } toggles[] = {
        {"view.eolMarkers", tr("Line &End Markers"), &VO::eolMarkers},
        {"view.lineNumbers", tr("&Line Numbers"), &VO::lineNumbers},
        {"view.whitespace", tr("&Mark WhiteSpace"), &VO::whitespace},
        {"view.syntaxHighlighting", tr("Syntax &Highlighting"), &VO::highlighting},
        {"view.wordWrap", tr("Word W&rap"), &VO::wordWrap},
    };
    for (const auto &t : toggles) {
        bool VO::*member = t.member;
        checkable(docCmd(QString::fromLatin1(t.id), t.text, {}, [this, member](EditorChild *e) {
            setViewOption(member, !(e->viewOptions().*member));
        }));
    }
    sciCmd(QStringLiteral("view.bookmarks.toggle"), tr("Toggle &Bookmark"), K{keys(C | Qt::Key_F2)}, EditorCommands::toggleBookmark);
    sciCmd(QStringLiteral("view.bookmarks.next"), tr("Next Boo&kmark"), K{keys(Qt::Key_F2)}, EditorCommands::nextBookmark);
    sciCmd(QStringLiteral("view.bookmarks.previous"), tr("&Previous Bookmark"), K{keys(S | Qt::Key_F2)}, EditorCommands::previousBookmark);
    sciCmd(QStringLiteral("view.bookmarks.clear"), tr("&Clear Bookmarks"), {}, EditorCommands::clearBookmarks);
    for (int n = 0; n < 10; ++n) {
        const int digit = Qt::Key_0 + n;
        sciCmd(QStringLiteral("view.bookmarks.set%1").arg(n), tr("Set Bookmark %1").arg(n),
               K{QKeySequence(C | Qt::Key_K, digit)}, [n](ScintillaEditBase *s) { EditorCommands::setNumberedBookmark(s, n); });
        sciCmd(QStringLiteral("view.bookmarks.jump%1").arg(n), tr("Jump to Bookmark %1").arg(n),
               K{QKeySequence(C | Qt::Key_Q, digit)}, [this, n](ScintillaEditBase *s) {
                   if (!EditorCommands::jumpToNumberedBookmark(s, n))
                       statusBar()->showMessage(tr("Bookmark %1 is not set").arg(n), 3000);
               });
    }
    // PN: Ctrl+NumPad+ / Ctrl+NumPad- (as well as the standard keys).
    sciMsg(QStringLiteral("view.zoomIn"), tr("&Zoom In"),
           K{QKeySequence(QKeySequence::ZoomIn), QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::KeypadModifier, Qt::Key_Plus))}, SCI_ZOOMIN)->setIcon(themedIcon("zoom-in"));
    sciMsg(QStringLiteral("view.zoomOut"), tr("Zoom O&ut"),
           K{QKeySequence(QKeySequence::ZoomOut), QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::KeypadModifier, Qt::Key_Minus))}, SCI_ZOOMOUT)->setIcon(themedIcon("zoom-out"));
    sciCmd(QStringLiteral("view.folding.toggle"), tr("Toggle Fold"),
           K{keys(C | Qt::Key_Asterisk), keys(C | Qt::KeypadModifier | Qt::Key_Asterisk)}, EditorCommands::toggleFoldAtCaret);
    sciCmd(QStringLiteral("view.folding.collapseAll"), tr("Collapse All Folds"),
           K{keys(C | A | Qt::Key_Minus), keys(C | A | Qt::KeypadModifier | Qt::Key_Minus)}, EditorCommands::collapseAllFolds);
    sciCmd(QStringLiteral("view.folding.expandAll"), tr("Expand All Folds"),
           K{keys(C | A | Qt::Key_Plus), keys(C | A | Qt::KeypadModifier | Qt::Key_Plus)}, EditorCommands::expandAllFolds);
    // PN-Qt addition: minimap beside the views of the active window (like
    // Line Numbers; Options > Minimap is the default for new windows).
    checkable(docCmd(QStringLiteral("view.minimap"), tr("Minim&ap"), {},
                     [](EditorChild *e) { e->setMinimapVisible(!e->minimapVisible()); }))
        ->setProperty("pnqtDescription", tr("Show an overview of the whole file beside this window's text"));
    // PN-Qt addition: a live view of a growing file (docs/follow-mode.md).
    // No Alt letter: every letter of it is taken in the View menu (also in German).
    checkable(docCmd(QStringLiteral("view.follow"), tr("Follow File"), K{keys(C | S | Qt::Key_F12)},
                     [this](EditorChild *e) { toggleFollow(e); }))
        ->setProperty("pnqtDescription", tr("Show new lines of the file as they are written, like tail -f"));
    // PN-Qt addition: the file's bytes below the text (docs/hex-view.md).
    // No Alt letter, like Follow File.
    checkable(docCmd(QStringLiteral("view.byteView"), tr("Byte View"), {},
                     [](EditorChild *e) { e->setByteViewVisible(!e->byteViewVisible()); }))
        ->setProperty("pnqtDescription", tr("Show the bytes of the file below the text, linked to it: offset, hex and characters"));
    checkable(docCmd(QStringLiteral("view.individualOutput"), tr("&Individual Output"), K{keys(S | Qt::Key_F8)},
                     [](EditorChild *e) { e->setIndividualOutputVisible(!e->individualOutputVisible()); }))
        ->setProperty("pnqtDescription", tr("Show this window's own tool output below the text"));
    QAction *outputToggle = checkable(cmd(QStringLiteral("view.output"), tr("&Output"), K{keys(Qt::Key_F8)}, [this] {
        OutputPane *o = outputPane();
        o->setVisible(!o->isVisible());
        if (o->isVisible())
            o->raise();
    }));
    outputToggle->setProperty("pnqtDescription", tr("Show or hide the Output pane (tool output)"));
    cmd(QStringLiteral("view.nightMode.toggle"), tr("&Toggle Night Mode"), K{keys(C | A | Qt::Key_N)}, [] {
        ThemeManager &tm = ThemeManager::instance();
        tm.setMode(tm.isNight() ? ThemeManager::Mode::Light : ThemeManager::Mode::Night);
    });

    // ---- Tools
    m_eolGroup = new QActionGroup(this);
    const struct {
        const char *id;
        QString text;
        TextFile::Eol eol;
    } eols[] = {
        {"tools.lineEndings.crlf", tr("&Windows (CRLF)"), TextFile::Eol::CrLf},
        {"tools.lineEndings.lf", tr("&Unix (LF)"), TextFile::Eol::Lf},
        {"tools.lineEndings.cr", tr("&Macintosh (CR)"), TextFile::Eol::Cr},
    };
    for (const auto &eol : eols) {
        const TextFile::Eol value = eol.eol;
        QAction *a = checkable(docCmd(QString::fromLatin1(eol.id), eol.text, {}, [this, value](EditorChild *e) {
            e->setEol(value, command(QStringLiteral("tools.lineEndings.convert"))->isChecked());
        }));
        a->setData(int(value));
        m_eolGroup->addAction(a);
    }
    // PN-Qt addition (docs/hex-view.md): fixes for characters you can't see
    // or can't tell apart, and for bytes that are not valid UTF-8; the
    // selection, or the whole document without one; one undo step each.
    const QString nothingToFix = tr("Nothing to fix: no %1 found");
    auto fixCmd = [this, nothingToFix](const char *id, const QString &text, EncodingFixes::Fix fix, const QString &description) {
        docCmd(QString::fromLatin1(id), text, {}, [this, fix, nothingToFix](EditorChild *e) {
            QString error;
            const int n = EncodingFixes::applyTo(e, fix, &error);
            statusBar()->showMessage(!error.isEmpty() ? error
                                     : n == 0       ? nothingToFix.arg(EncodingFixes::fixName(fix))
                                                    : tr("Fixed %n character(s)", nullptr, n),
                                     10000);
        })->setProperty("pnqtDescription", description);
    };
    fixCmd("tools.fix.spaces", tr("Replace Unusual &Spaces"), EncodingFixes::Fix::Spaces,
           tr("Make non-breaking and other unusual spaces plain spaces"));
    fixCmd("tools.fix.invisible", tr("Remove &Invisible Characters"), EncodingFixes::Fix::Invisible,
           tr("Remove zero-width characters, soft hyphens, byte order marks inside the text and direction controls"));
    fixCmd("tools.fix.lookAlikes", tr("Replace &Look-Alikes with ASCII"), EncodingFixes::Fix::LookAlikes,
           tr("Make curly quotes, dashes, ellipses, full-width letters and Cyrillic or Greek letters in Latin words plain ASCII"));
    fixCmd("tools.fix.invalidReplace", tr("Replace Invalid &Bytes with U+FFFD"), EncodingFixes::Fix::InvalidReplace,
           tr("Replace bytes that are not valid UTF-8 with the replacement character"));
    fixCmd("tools.fix.invalidRemove", tr("&Remove Invalid Bytes"), EncodingFixes::Fix::InvalidRemove,
           tr("Remove bytes that are not valid UTF-8"));
    fixCmd("tools.fix.invalidAnsi", tr("Read Invalid Bytes as &ANSI"), EncodingFixes::Fix::InvalidAnsi,
           tr("Read bytes that are not valid UTF-8 as ANSI (Windows-1252) characters, e.g. a Latin-1 \u00E9 in a UTF-8 file"));
    docCmd(QStringLiteral("tools.fix.lineEndings"), tr("&Normalize Line Endings"), {}, [this](EditorChild *e) {
        QString error;
        const int n = EncodingFixes::normalizeLineEndings(e, &error);
        statusBar()->showMessage(!error.isEmpty() ? error
                                 : n == 0       ? tr("All line endings are already %1").arg(TextFile::eolName(e->eol()))
                                                : tr("Changed %n line ending(s) to %1", nullptr, n).arg(TextFile::eolName(e->eol())),
                                 10000);
    })->setProperty("pnqtDescription", tr("Make every line ending the document's line ending (Tools > Line Endings)"));
    // File > Encoding > Reinterpret As: the same bytes read as another encoding.
    const struct {
        const char *id;
        QString text;
        TextFile::Encoding encoding;
    } reinterpret[] = {
        {"file.reinterpret.utf8", tr("Reinterpret as &UTF-8"), TextFile::Encoding::Utf8},
        {"file.reinterpret.utf16le", tr("Reinterpret as UTF-16 &Little Endian"), TextFile::Encoding::Utf16LE},
        {"file.reinterpret.utf16be", tr("Reinterpret as UTF-16 &Big Endian"), TextFile::Encoding::Utf16BE},
        {"file.reinterpret.ansi", tr("Reinterpret as &ANSI"), TextFile::Encoding::Ansi},
    };
    for (const auto &r : reinterpret) {
        const TextFile::Encoding to = r.encoding;
        docCmd(QString::fromLatin1(r.id), r.text, {}, [this, to](EditorChild *e) {
            QString error;
            if (!EncodingFixes::reinterpretAs(e, to, &error))
                statusBar()->showMessage(error, 10000);
        })->setProperty("pnqtDescription", tr("Read the file's bytes again as %1, e.g. to fix text that shows \u00C3\u00A9 "
                                              "instead of \u00E9").arg(TextFile::encodingName(to)));
    }
    QAction *convert = checkable(cmd(QStringLiteral("tools.lineEndings.convert"), tr("&Convert Automatically"), {}, {}));
    convert->setChecked(Settings::ini().value(QStringLiteral("editor/convert_line_endings"), true).toBool());
    connect(convert, &QAction::toggled, this,
            [](bool on) { Settings::ini().setValue(QStringLiteral("editor/convert_line_endings"), on); });
    checkable(docCmd(QStringLiteral("tools.useTabs"), tr("Use &Tabs"), {}, [](EditorChild *e) { e->setUseTabs(!e->useTabs()); }));
    cmd(QStringLiteral("tools.addTools"), tr("&Add Tools..."), {}, [this] { toolsDialog(); })
        ->setProperty("pnqtDescription", tr("Add, edit or remove the external tools of the Tools menu"));
    cmd(QStringLiteral("tools.stopTools"), tr("&Stop Tools"), K{keys(C | S | Qt::Key_K)}, [this] { stopTools(); })
        ->setProperty("pnqtDescription", tr("Stop all running tools"));
    docCmd(QStringLiteral("tools.recordScript"), tr("&Record Script"), {}, [this](EditorChild *) { startRecording(); })
        ->setProperty("pnqtDescription", tr("Record commands and typing as a replayable macro (Scripts pane)"));
    cmd(QStringLiteral("tools.stopRecording"), tr("Stop R&ecording"), {}, [this] {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Stop Recording"), tr("Save the macro as:"), QLineEdit::Normal,
                                                   tr("Macro %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh-mm"))),
                                                   &ok);
        if (ok && !name.trimmed().isEmpty()) {
            finishRecording(name.trimmed());
        } else {
            m_recording = false;
            if (m_recordingEditor)
                m_recordingEditor->setRecording(false);
            m_macro = {};
            updateRecordingState();
            statusBar()->showMessage(tr("Recording discarded"), 4000);
        }
    })->setProperty("pnqtDescription", tr("Stop recording and save the macro"));
    docCmd(QStringLiteral("tools.commandMode"), tr("Command &Mode"), K{keys(A | Qt::Key_X)},
           [](EditorChild *e) { e->activateCommandBar(); })
        ->setProperty("pnqtDescription", tr("Type a command: names with completion, :42, /find, s/old/new/g, w, q"));
    cmd(QStringLiteral("tools.customizeToolbar"), tr("&Customize Toolbar..."), {}, [this] { customizeToolbar(); })
        ->setProperty("pnqtDescription", tr("Choose the buttons on the toolbar and their order"));
    cmd(QStringLiteral("tools.options"), tr("&Options"), {}, [this] { optionsDialog(); })
        ->setProperty("pnqtDescription", tr("Change the settings (with a search box)"));

    // ---- Window
    cmd(QStringLiteral("window.cascade"), tr("&Cascade"), {}, [this] { m_mdi->cascadeSubWindows(); });
    // PN: Ctrl+F6 / Ctrl+Shift+F6 (Ctrl+Tab also works, handled by QMdiArea);
    // the order follows Options > General "Tab order controlled by recent use".
    cmd(QStringLiteral("window.next"), tr("Ne&xt Window"), K{keys(C | Qt::Key_F6)}, [this] { m_mdi->activateNextSubWindow(); })
        ->setProperty("pnqtDescription", tr("Switch to the next document window"));
    cmd(QStringLiteral("window.previous"), tr("Previo&us Window"), K{keys(C | S | Qt::Key_F6)},
        [this] { m_mdi->activatePreviousSubWindow(); })
        ->setProperty("pnqtDescription", tr("Switch to the previous document window"));
    // PN: F6 / Shift+F6 (ID_NEXT_PANE): the document's views and output, then the visible panes.
    cmd(QStringLiteral("window.nextPane"), tr("Nex&t Pane"), K{keys(Qt::Key_F6)}, [this] { focusPane(1); })
        ->setProperty("pnqtDescription", tr("Switch to the next window pane"));
    cmd(QStringLiteral("window.previousPane"), tr("Previous P&ane"), K{keys(S | Qt::Key_F6)}, [this] { focusPane(-1); })
        ->setProperty("pnqtDescription", tr("Switch to the previous window pane"));
    cmd(QStringLiteral("window.tileHorizontal"), tr("Tile &Horizontal"), {}, [this] { tile(Qt::Horizontal); });
    cmd(QStringLiteral("window.tileVertical"), tr("Tile Ve&rtical"), {}, [this] { tile(Qt::Vertical); });
    cmd(QStringLiteral("window.arrangeIcons"), tr("Arrange &Icons"), {}, [this] { arrangeIcons(); });
    cmd(QStringLiteral("window.arrangeNaturally"), tr("Arran&ge Naturally"), {}, [this] { arrangeNaturally(); })
        ->setProperty("pnqtDescription", tr("Size the windows by their content: as many as possible shown completely, "
                                            "the rest sharing the space"));
    docCmd(QStringLiteral("window.splitHorizontal"), tr("&Split Horizontal"), {}, [](EditorChild *e) { e->split(Qt::Horizontal); });
    docCmd(QStringLiteral("window.splitVertical"), tr("Split V&ertical"), {}, [](EditorChild *e) { e->split(Qt::Vertical); });
    docCmd(QStringLiteral("window.closeView"), tr("Close Vie&w"), {}, [](EditorChild *e) { e->closeView(); });
    docCmd(QStringLiteral("window.stopOverlay"), tr("Stop Overla&y"), {}, [](EditorChild *e) { e->stopOverlay(); })
        ->setIcon(themedIcon("window-close", QStyle::SP_DialogCloseButton));
    auto overlayCmd = [this](const char *id, const QString &text, const QList<QKeySequence> &k,
                             std::function<void(OverlaySession *)> fn) {
        return docCmd(QString::fromLatin1(id), text, k, [fn](EditorChild *e) {
            if (OverlaySession *s = e->overlaySession())
                fn(s);
        });
    };
    overlayCmd("window.overlay.swap", tr("Swap Over&lay Windows"), {}, [](OverlaySession *s) { s->swap(); })
        ->setIcon(themedIcon("object-flip-vertical", QStyle::SP_BrowserReload));
    // Next/previous difference: in the Diff window or the window overlay.
    auto difference = [this](bool next) {
        if (DiffWindow *d = activeDiff())
            next ? d->nextChange() : d->previousChange();
        else if (EditorChild *e = activeEditor(); e && e->overlaySession())
            next ? e->overlaySession()->nextDifference() : e->overlaySession()->previousDifference();
    };
    cmd(QStringLiteral("diff.next"), tr("&Next Difference"), K{keys(Qt::Key_F7)}, [difference] { difference(true); })
        ->setIcon(themedIcon("go-down", QStyle::SP_ArrowDown));
    cmd(QStringLiteral("diff.previous"), tr("&Previous Difference"), K{keys(S | Qt::Key_F7)},
        [difference] { difference(false); })
        ->setIcon(themedIcon("go-up", QStyle::SP_ArrowUp));
    QAction *colours = checkable(overlayCmd("window.overlay.diffColours", tr("&Diff Colours"), {},
                                            [](OverlaySession *s) { s->setDiffColours(!s->diffColours()); }));
    colours->setProperty("pnqtDescription", tr("Colour the differences: green = only in your file, red = only in the other"));
    command(QStringLiteral("window.overlay.swap"))->setProperty("pnqtDescription", tr("Swap: put the other window on top"));
    command(QStringLiteral("diff.next"))->setProperty("pnqtDescription", tr("Go to the next difference"));
    command(QStringLiteral("diff.previous"))->setProperty("pnqtDescription", tr("Go to the previous difference"));
    command(QStringLiteral("window.stopOverlay"))->setProperty("pnqtDescription", tr("Stop the overlay and move the windows apart"));
    // Transparency: of the window overlay, or of a Diff window's overlay view.
    auto transparency = [this](int delta) {
        if (DiffWindow *d = activeDiff()) {
            if (d->viewMode() == DiffWindow::ViewMode::Overlay)
                d->setTransparency(d->transparency() + delta);
        } else if (EditorChild *e = activeEditor(); e && e->overlaySession()) {
            e->overlaySession()->setTransparency(e->overlaySession()->transparency() + delta);
        }
    };
    cmd(QStringLiteral("window.overlay.moreTransparent"), tr("More Transparent"), K{keys(C | A | Qt::Key_Down)},
        [transparency] { transparency(10); });
    cmd(QStringLiteral("window.overlay.lessTransparent"), tr("Less Transparent"), K{keys(C | A | Qt::Key_Up)},
        [transparency] { transparency(-10); });
    cmd(QStringLiteral("window.closeAllOther"), tr("Close All &Other Windows"), {}, [this] { closeAllOther(); });

    // ---- Diff (PN-Qt addition)
    cmd(QStringLiteral("tools.compareFiles"), tr("Compare &Files..."), K{keys(C | A | Qt::Key_D)}, [this] { compareDialog(); })
        ->setProperty("pnqtDescription", tr("Compare two files or open windows side by side"));
    docCmd(QStringLiteral("tools.compareSaved"), tr("Compare with Saved &Version"), {}, [this](EditorChild *e) {
        compareWithSaved(e);
    })->setProperty("pnqtDescription", tr("What did I change? Compare the document with its file on disk"));
    docCmd(QStringLiteral("tools.compareClipboard"), tr("Compare &with Clipboard"), {}, [this](EditorChild *e) {
        openDiff(DiffWindow::fromText(tr("Clipboard"), QApplication::clipboard()->text().toUtf8()), DiffWindow::fromEditor(e));
    });
    auto diffCmd = [this](const char *id, const QString &text, const QList<QKeySequence> &k,
                          std::function<void(DiffWindow *)> fn) {
        return cmd(QString::fromLatin1(id), text, k, [this, fn] {
            if (DiffWindow *d = activeDiff())
                fn(d);
        });
    };
    diffCmd("diff.copyToLeft", tr("Copy Change to &Left"), K{keys(A | Qt::Key_Left)},
            [](DiffWindow *d) { d->copyChangeTo(DiffWindow::Left); })
        ->setIcon(themedIcon("go-previous", QStyle::SP_ArrowLeft));
    diffCmd("diff.copyToRight", tr("Copy Change to &Right"), K{keys(A | Qt::Key_Right)},
            [](DiffWindow *d) { d->copyChangeTo(DiffWindow::Right); })
        ->setIcon(themedIcon("go-next", QStyle::SP_ArrowRight));
    diffCmd("diff.copyAllToLeft", tr("Copy All to Left"), {}, [](DiffWindow *d) { d->copyAllTo(DiffWindow::Left); });
    diffCmd("diff.copyAllToRight", tr("Copy All to Right"), {}, [](DiffWindow *d) { d->copyAllTo(DiffWindow::Right); });
    checkable(diffCmd("diff.ignoreWhitespace", tr("&Ignore Whitespace"), {},
                      [](DiffWindow *d) { d->setIgnoreWhitespace(!d->ignoreWhitespace()); }))
        ->setProperty("pnqtDescription", tr("Ignore differences in spaces and tabs"));
    checkable(diffCmd("diff.ignoreCase", tr("Ignore &Case"), {}, [](DiffWindow *d) { d->setIgnoreCase(!d->ignoreCase()); }))
        ->setProperty("pnqtDescription", tr("Ignore differences between upper and lower case"));
    checkable(diffCmd("diff.viewOverlay", tr("&Overlay View"), {}, [](DiffWindow *d) {
        d->setViewMode(d->viewMode() == DiffWindow::ViewMode::Overlay ? DiffWindow::ViewMode::SideBySide
                                                                     : DiffWindow::ViewMode::Overlay);
    }))->setIcon(themedIcon("view-dual", QStyle::SP_TitleBarNormalButton));
    command(QStringLiteral("diff.viewOverlay"))
        ->setProperty("pnqtDescription", tr("Overlay view: lay the two sides on top of each other (off: side by side)"));
    diffCmd("diff.overlayFlip", tr("&Flip Overlay"), {}, [](DiffWindow *d) { d->flipOverlay(); })
        ->setIcon(themedIcon("object-flip-vertical", QStyle::SP_BrowserReload));
    command(QStringLiteral("diff.overlayFlip"))->setProperty("pnqtDescription", tr("Put the other side on top"));
    diffCmd("diff.swap", tr("S&wap Sides"), {}, [](DiffWindow *d) { d->swapSides(); })
        ->setIcon(themedIcon("object-flip-horizontal", QStyle::SP_BrowserReload));
    diffCmd("diff.exportPatch", tr("&Export Unified Diff..."), {}, [this](DiffWindow *d) { exportPatch(d); })
        ->setIcon(themedIcon("document-save-as", QStyle::SP_DialogSaveButton));
    command(QStringLiteral("diff.exportPatch"))->setProperty("pnqtDescription", tr("Save the differences as a unified diff (.patch)"));
    diffCmd("diff.copyPatch", tr("Copy as Unified Diff"), {},
            [](DiffWindow *d) { QApplication::clipboard()->setText(QString::fromUtf8(d->unifiedDiff())); });
    diffCmd("diff.save", tr("&Save Changed Side"), {}, [this](DiffWindow *d) {
        QString error;
        if (!d->save(d->saveTarget(), &error))
            QMessageBox::warning(this, tr("Save"), error);
    })->setIcon(themedIcon("document-save", QStyle::SP_DialogSaveButton));
    command(QStringLiteral("diff.save"))->setProperty("pnqtDescription", tr("Save the changed side back to its file (the side with the caret first)"));
    for (const char *id : {"window.cascade", "window.tileHorizontal", "window.tileVertical", "window.arrangeIcons",
                           "window.arrangeNaturally", "window.next", "window.previous"})
        m_docActions << command(QString::fromLatin1(id));

    // ---- Help
    {
        QAction *contents = cmd(QStringLiteral("help.contents"), tr("&Contents"), K{keys(Qt::Key_F1)}, [] { HelpWindow::open(); });
        contents->setProperty("pnqtDescription",
                              tr("Open the help. F1 shows the help for whatever you are working with"));
        // Plain F1 is context help (help/HelpContext takes it before the
        // shortcut); mapped to another key, this opens the contents.
    }
    auto url = [](const QString &u) { return [u] { QDesktopServices::openUrl(QUrl(u)); }; };
    const QString project = QString::fromLatin1(kProjectUrl);
    cmd(QStringLiteral("help.homePage"), tr("PN-Qt &Home Page"), {}, url(project));
    cmd(QStringLiteral("help.github"), tr("Original PN on &Github"), {}, url(QString::fromLatin1(kOriginalPnUrl)));
    cmd(QStringLiteral("help.onlineHelp"), tr("&Online Help"), {}, url(project + QStringLiteral("/wiki")))
        ->setProperty("pnqtDescription", tr("The help in the project wiki, in your browser"));
    cmd(QStringLiteral("help.checkForUpdates"), tr("Check for &Updates"), {}, url(project + QStringLiteral("/releases")));
    cmd(QStringLiteral("help.reportBug"), tr("Report a &bug..."), {}, url(project + QStringLiteral("/issues")));
    cmd(QStringLiteral("help.about"), tr("&About PN-Qt..."), {}, [this] { about(); });
    cmd(QStringLiteral("help.showMeHow"), tr("&Show Me How..."), K{keys(S | Qt::Key_F1)}, [this] {
        Guidance::ShowMeHowDialog dlg(guide(), this);
        dlg.exec();
    })->setProperty("pnqtDescription", tr("Find a command or setting and see step by step where it is"));

    // Tooltips for commands whose name alone says little (set where none was given).
    const QList<QPair<const char *, QString>> descriptions = {
        {"file.revert", tr("Reload the file from disk, discarding your changes")},
        {"file.saveAll", tr("Save every modified document")},
        {"file.writeProtect", tr("Protect this document from changes, or allow them again")},
        {"file.properties", tr("File name, size, scheme, encoding and line endings of this document")},
        {"file.closeAll", tr("Close every document window")},
        {"file.exit", tr("Quit; open documents, including unsaved changes, come back next time")},
        {"file.exit.discard", tr("Quit and throw away all unsaved changes")},
        {"search.findNext", tr("Find the next match of the last search")},
        {"search.findPrevious", tr("Find the previous match of the last search")},
        {"search.findNextCurrentWord", tr("Find the next occurrence of the word at the caret")},
        {"search.findPreviousCurrentWord", tr("Find the previous occurrence of the word at the caret")},
        {"search.quickFind", tr("Search as you type, in a bar at the bottom of the window")},
        {"window.cascade", tr("Arrange the windows overlapping, one behind the other")},
        {"window.tileHorizontal", tr("Arrange the windows one above the other")},
        {"window.tileVertical", tr("Arrange the windows side by side")},
        {"window.arrangeIcons", tr("Line up the minimized windows at the bottom")},
        {"window.splitHorizontal", tr("Show this document a second time, below")},
        {"window.splitVertical", tr("Show this document a second time, beside it")},
        {"window.closeView", tr("Close the active view of a split window")},
        {"window.closeAllOther", tr("Close every window except the active one")},
        {"window.stopOverlay", tr("End the overlay and move the windows apart")},
        {"window.overlay.moreTransparent", tr("Let more of the window underneath shine through")},
        {"window.overlay.lessTransparent", tr("Let less of the window underneath shine through")},
        {"diff.next", tr("Go to the next difference")},
        {"diff.previous", tr("Go to the previous difference")},
        {"tools.compareClipboard", tr("Compare this document with the text on the clipboard")},
        {"diff.copyToLeft", tr("Copy the change at the caret to the left side")},
        {"diff.copyToRight", tr("Copy the change at the caret to the right side")},
        {"diff.copyAllToLeft", tr("Copy every change to the left side")},
        {"diff.copyAllToRight", tr("Copy every change to the right side")},
        {"diff.swap", tr("Swap the left and right side")},
        {"diff.copyPatch", tr("Copy the differences as a patch (unified diff) to the clipboard")},
    };
    for (const auto &[id, text] : descriptions)
        if (QAction *a = command(QString::fromLatin1(id)); a && a->property("pnqtDescription").toString().isEmpty()) {
            a->setProperty("pnqtDescription", text);
            updateToolTip(a);
        }
}

void MainWindow::createMenus()
{
    auto add = [this](QMenu *menu, const char *id) { menu->addAction(command(QString::fromLatin1(id))); };
    auto addAll = [&](QMenu *menu, std::initializer_list<const char *> ids) {
        for (const char *id : ids) {
            if (!*id)
                menu->addSeparator();
            else
                add(menu, id);
        }
    };
    auto menu = [this](QMenu *parent, const char *source) {
        const QString title = tr(source);
        QMenu *m = parent ? parent->addMenu(title) : menuBar()->addMenu(title);
        m->installEventFilter(this);   // tooltips explaining disabled items, see eventFilter()
        // "menu.edit", "menu.edit.line": the help pages and F1 find menus by
        // it, so it comes from the English text, not the translated title.
        QString name = QString::fromUtf8(source).toLower();
        name.remove(QLatin1Char('&'));
        name.remove(QRegularExpression(QStringLiteral("[^a-z0-9]+")));
        m->setObjectName((parent ? parent->objectName() : QStringLiteral("menu")) + QLatin1Char('.') + name);
        return m;
    };

    // File
    QMenu *file = menu(nullptr, QT_TR_NOOP("&File"));
    m_newMenu = menu(file, QT_TR_NOOP("&New"));
    m_newMenu->setObjectName(QStringLiteral("menu.new"));
    connect(m_newMenu, &QMenu::aboutToShow, this, &MainWindow::updateNewMenu);
    updateNewMenu();
    addAll(file, {"file.open", "file.openProject", "file.openWorkspace", "file.revert", "",
                  "file.save", "file.saveAs", "file.saveAll", "file.saveWorkspaceAs"});
    QMenu *enc = menu(file, QT_TR_NOOP("Encodin&g"));
    m_docActions << enc->menuAction();
    addAll(enc, {"file.encoding.ansi", "file.encoding.utf8", "file.encoding.utf16be",
                 "file.encoding.utf16le", "file.encoding.utf8NoMark", ""});
    QMenu *reinterpretMenu = menu(enc, QT_TR_NOOP("&Reinterpret As"));
    addAll(reinterpretMenu, {"file.reinterpret.utf8", "file.reinterpret.utf16le", "file.reinterpret.utf16be",
                             "file.reinterpret.ansi"});
    QMenu *exp = menu(file, QT_TR_NOOP("&Export"));
    addAll(exp, {"file.export.rtf", "file.export.html"});
    addAll(file, {"file.writeProtect", "", "file.properties", "", "file.close", "file.closeProject",
                  "file.closeAll", "", "file.print", "file.printSetup", ""});
    m_recentMenu = menu(file, QT_TR_NOOP("Recent &Files"));
    updateRecentMenu();
    m_recentProjectsMenu = menu(file, QT_TR_NOOP("Recent Projects"));
    updateRecentProjectsMenu();
    m_sessionsMenu = menu(file, QT_TR_NOOP("Sess&ions"));
    connect(m_sessionsMenu, &QMenu::aboutToShow, this, &MainWindow::updateSessionsMenu);
    updateSessionsMenu();
    file->addSeparator();
    add(file, "file.exit");
    add(file, "file.exit.discard");

    // Edit
    QMenu *edit = menu(nullptr, QT_TR_NOOP("&Edit"));
    addAll(edit, {"edit.undo", "edit.redo", "", "edit.cut", "edit.copy", "edit.copyRtf", "edit.paste",
                  "edit.clipboardSwap", ""});
    QMenu *line = menu(edit, QT_TR_NOOP("&Line"));
    m_docActions << line->menuAction();
    addAll(line, {"edit.line.cut", "edit.line.copy", "edit.line.delete", "edit.line.duplicate", "",
                  "edit.line.transpose", "edit.line.moveUp", "edit.line.moveDown"});
    QMenu *sel = menu(edit, QT_TR_NOOP("Selecti&on"));
    m_docActions << sel->menuAction();
    addAll(sel, {"edit.selection.compressWhitespace", "edit.selection.duplicate", "edit.selection.stripTrailing",
                 "edit.selection.removeBlankLines", "edit.selection.joinLines", "edit.selection.splitLines"});
    addAll(edit, {"", "edit.lowercase", "edit.uppercase", "", "edit.selectAll", ""});
    QMenu *comments = menu(edit, QT_TR_NOOP("Com&ments"));
    m_docActions << comments->menuAction();
    addAll(comments, {"edit.comments.line", "edit.comments.stream", "edit.comments.block", "edit.comments.uncomment"});
    addAll(edit, {"", "edit.tabsToSpaces", "edit.spacesToTabs", "", "edit.goto", "edit.jumpTo",
                  "nav.back", "nav.forward", "nav.lastEdit", "", "edit.autocomplete", "edit.insertClip"});

    // Search
    QMenu *search = menu(nullptr, QT_TR_NOOP("&Search"));
    addAll(search, {"search.find", "search.findNext", "search.findNextCurrentWord", "search.findPreviousCurrentWord",
                    "search.findPrevious", "search.findInFiles", "", "search.replace", "search.replaceInFiles",
                    "search.undoReplaceInFiles", "", "search.quickFind"});

    // View
    QMenu *view = menu(nullptr, QT_TR_NOOP("&View"));
    m_toolbarSlot = view->addSeparator();   // "Toolbar" is inserted here by createToolbar()
    QMenu *panes = menu(view, QT_TR_NOOP("&Windows"));
    addAll(panes, {"view.windows.project", "view.windows.textClips", "view.windows.findResults", "view.windows.tags",
                   "view.windows.scripts", "view.windows.fileBrowser", "view.windows.openFiles", "",
                   "view.currentEditor"});
    addAll(view, {"view.statusBar", "view.focusMode", "", "view.eolMarkers", "view.lineNumbers", "view.whitespace",
                  "view.syntaxHighlighting", "view.wordWrap", "view.minimap", "view.follow", "view.byteView", "", "view.bookmarks.toggle", "view.bookmarks.next",
                  "view.bookmarks.previous", "view.bookmarks.clear", "", "view.zoomIn", "view.zoomOut"});
    QMenu *folding = menu(view, QT_TR_NOOP("Fol&ding"));
    m_docActions << folding->menuAction();
    addAll(folding, {"view.folding.toggle", "view.folding.collapseAll", "view.folding.expandAll"});
    view->addSeparator();
    m_schemeMenu = menu(view, QT_TR_NOOP("Chan&ge Scheme"));   // PN's name
    m_schemeMenu->setObjectName(QStringLiteral("menu.schemes"));
    connect(m_schemeMenu, &QMenu::aboutToShow, this, &MainWindow::updateSchemeMenu);
    m_docActions << m_schemeMenu->menuAction();
    // PN-Qt addition: night mode.
    QMenu *night = menu(view, QT_TR_NOOP("&Night Mode"));
    m_nightGroup = new QActionGroup(this);
    const struct {
        const char *id;
        QString text;
        ThemeManager::Mode mode;
    } modes[] = {
        {"view.nightMode.system", tr("Follow &System"), ThemeManager::Mode::FollowSystem},
        {"view.nightMode.light", tr("&Light"), ThemeManager::Mode::Light},
        {"view.nightMode.night", tr("&Night"), ThemeManager::Mode::Night},
    };
    for (const auto &m : modes) {
        const ThemeManager::Mode mode = m.mode;
        QAction *a = checkable(cmd(QString::fromLatin1(m.id), m.text, {}, [mode] { ThemeManager::instance().setMode(mode); }));
        a->setData(int(mode));
        m_nightGroup->addAction(a);
        night->addAction(a);
    }
    night->addSeparator();
    add(night, "view.nightMode.toggle");
    updateNightModeActions();
    addAll(view, {"", "view.individualOutput", "view.output"});

    // Tools
    QMenu *tools = m_toolsMenu = menu(nullptr, QT_TR_NOOP("&Tools"));
    QMenu *eol = menu(tools, QT_TR_NOOP("&Line Endings"));
    m_docActions << eol->menuAction();
    addAll(eol, {"tools.lineEndings.crlf", "tools.lineEndings.lf", "tools.lineEndings.cr", "", "tools.lineEndings.convert"});
    QMenu *fixes = menu(tools, QT_TR_NOOP("Fi&x Characters"));
    m_docActions << fixes->menuAction();
    addAll(fixes, {"tools.fix.spaces", "tools.fix.invisible", "tools.fix.lookAlikes", "", "tools.fix.invalidReplace",
                   "tools.fix.invalidRemove", "tools.fix.invalidAnsi", "", "tools.fix.lineEndings"});
    addAll(tools, {"tools.useTabs", "", "tools.addTools", "tools.stopTools", "", "tools.recordScript",
                   "tools.stopRecording"});
    // Scripts from <config>/scripts, read when the menu opens.
    QMenu *scriptsMenu = menu(tools, QT_TR_NOOP("Scri&pts"));
    scriptsMenu->setObjectName(QStringLiteral("menu.scripts"));
    m_docActions << scriptsMenu->menuAction();
    connect(scriptsMenu, &QMenu::aboutToShow, this, [this, scriptsMenu] {
        scriptsMenu->clear();
        QString group;
        const QVector<Scripts::Script> scripts = Scripts::scan();
        for (const Scripts::Script &s : scripts) {
            if (s.group != group) {
                scriptsMenu->addSection(s.group);
                group = s.group;
            }
            scriptsMenu->addAction(s.name, this, [this, s] { runScript(s); })->setToolTip(QDir::toNativeSeparators(s.path));
        }
        if (scripts.isEmpty())
            scriptsMenu->addAction(tr("(no scripts: see the Scripts pane)"))->setEnabled(false);
        scriptsMenu->addSeparator();
        scriptsMenu->addAction(command(QStringLiteral("view.windows.scripts")));
    });
    addAll(tools, {"", "tools.commandMode", ""});
    // PN-Qt addition: file diff.
    addAll(tools, {"tools.compareFiles", "tools.compareSaved", "tools.compareClipboard"});
    QMenu *diffMenu = menu(tools, QT_TR_NOOP("&Diff"));
    addAll(diffMenu, {"diff.next", "diff.previous", "", "diff.copyToLeft", "diff.copyToRight", "diff.copyAllToLeft",
                      "diff.copyAllToRight", "", "diff.ignoreWhitespace", "diff.ignoreCase", "diff.swap", "",
                      "diff.viewOverlay", "diff.overlayFlip", "window.overlay.lessTransparent",
                      "window.overlay.moreTransparent", "",
                      "diff.save", "diff.exportPatch", "diff.copyPatch"});
    addAll(tools, {"", "tools.customizeToolbar", "tools.options"});

    // Window
    m_windowMenu = menu(nullptr, QT_TR_NOOP("&Window"));
    addAll(m_windowMenu, {"window.cascade", "window.tileHorizontal", "window.tileVertical", "window.arrangeIcons",
                          "window.arrangeNaturally", "",
                          "window.splitHorizontal", "window.splitVertical", "window.closeView", "",
                          "window.next", "window.previous", "window.nextPane", "window.previousPane", "",
                          "window.closeAllOther"});
    // PN-Qt addition: overlay two windows to compare them visually.
    m_windowMenu->addSeparator();
    QMenu *overlay = menu(m_windowMenu, QT_TR_NOOP("O&verlay on"));
    m_docActions << overlay->menuAction();
    connect(overlay, &QMenu::aboutToShow, this, [this, overlay] {
        if (EditorChild *e = activeEditor())
            e->fillOverlayMenu(overlay);
    });
    addAll(m_windowMenu, {"window.overlay.swap", "diff.next", "diff.previous",
                          "window.overlay.diffColours", "window.stopOverlay"});
    m_windowListSeparator = m_windowMenu->addSeparator();
    connect(m_windowMenu, &QMenu::aboutToShow, this, &MainWindow::updateWindowList);

    // Help
    QMenu *help = menu(nullptr, QT_TR_NOOP("&Help"));
    addAll(help, {"help.showMeHow", "help.contents", "", "help.homePage", "help.github", "help.onlineHelp", "help.checkForUpdates", "",
                  "help.reportBug", "", "help.about"});
}

void MainWindow::createToolbar()
{
    // PN's default toolbar: New, Open | Save, Save All | Close | Undo, Redo |
    // Cut, Copy, Paste | scheme | Find in Files, find box, Find; and ours:
    // Navigate Backward, Forward after Paste.
    // Tools > Customize Toolbar changes the buttons (saved in the settings).
    QToolBar *tb = addToolBar(tr("Standard"));
    m_toolbar = tb;
    tb->setObjectName(QStringLiteral("toolbar.standard"));
    tb->setIconSize(QSize(16, 16));
    // The widgets on it are actions of their own, so they can be moved too.
    auto widgetAction = [this](const QString &id, QWidget *w, const QString &text) {
        auto *a = new QWidgetAction(this);
        a->setObjectName(id);
        a->setText(text);
        a->setDefaultWidget(w);
        m_toolbarWidgets.insert(id, a);
    };

    auto *newButton = new QToolButton;
    newButton->setObjectName(QStringLiteral("toolbar.new"));
    newButton->setDefaultAction(command(QStringLiteral("file.new")));
    newButton->setMenu(m_newMenu);
    newButton->setPopupMode(QToolButton::MenuButtonPopup);
    newButton->setToolTip(tr("New document (Ctrl+N)\nThe arrow picks the scheme"));
    newButton->setAutoRaise(true);
    widgetAction(QStringLiteral("file.new"), newButton, tr("New (with the scheme menu)"));

    m_schemeCombo = new QComboBox;
    m_schemeCombo->setObjectName(QStringLiteral("toolbar.scheme"));
    m_schemeCombo->setToolTip(tr("Scheme (syntax highlighting) of the current document"));
    m_schemeCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_schemeCombo, &QComboBox::activated, this, [this](int index) {
        if (EditorChild *e = activeEditor()) {
            e->setScheme(m_schemeCombo->itemData(index).toString());
            e->editor()->setFocus();
        }
    });
    widgetAction(QStringLiteral("toolbar.scheme"), m_schemeCombo, tr("Scheme Box"));
    updateSchemeCombo();

    m_findCombo = new QComboBox;
    m_findCombo->setObjectName(QStringLiteral("toolbar.find"));
    m_findCombo->setEditable(true);
    m_findCombo->setInsertPolicy(QComboBox::NoInsert);
    m_findCombo->setMinimumWidth(160);
    m_findCombo->lineEdit()->setPlaceholderText(tr("Find"));
    m_findCombo->setToolTip(tr("Text to find in the current document; Enter finds the next match"));
    connect(m_findCombo->lineEdit(), &QLineEdit::returnPressed, this, &MainWindow::toolbarFind);
    widgetAction(QStringLiteral("toolbar.find"), m_findCombo, tr("Find Box"));
    QAction *findGo = cmd(QStringLiteral("toolbar.findGo"), tr("Find"), {}, [this] { toolbarFind(); });
    findGo->setIcon(themedIcon("edit-find", QStyle::SP_ArrowRight));
    findGo->setProperty("pnqtDescription", tr("Find the text in the box; the arrow searches the web"));
    m_docActions << findGo;
    // PN's drop-down on the find button: search the web for the text.
    QAction *web = cmd(QStringLiteral("search.web"), tr("Search the &Web (Google)"), {}, [this] {
        QString text = m_findCombo->currentText().trimmed();
        if (text.isEmpty())
            if (EditorChild *e = activeEditor())
                text = Search::wordAtCaret(e->editor());
        QUrl url(QStringLiteral("https://www.google.com/search"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("q"), text);
        url.setQuery(q);
        QDesktopServices::openUrl(url);
    });
    web->setProperty("pnqtDescription", tr("Search the web for the text of the find box (or the word at the caret)"));
    auto *webMenu = new QMenu(this);
    webMenu->setObjectName(QStringLiteral("menu.findGo"));
    webMenu->addAction(web);
    findGo->setMenu(webMenu);
    const QStringList saved = Settings::ini().value(QStringLiteral("toolbar/standard")).toStringList();
    setToolbarItems(saved.isEmpty() ? defaultToolbarItems() : saved);

    QAction *tbAct = tb->toggleViewAction();
    tbAct->setText(tr("&Toolbar"));
    tbAct->setObjectName(QStringLiteral("view.toolbar"));
    m_commands.insert(tbAct->objectName(), tbAct);
    if (QMenu *view = qobject_cast<QMenu *>(m_toolbarSlot->parent())) {
        view->insertAction(m_toolbarSlot, tbAct);
        m_toolbarSlot->setVisible(false);
    }
}

QStringList MainWindow::defaultToolbarItems()
{
    // PN's default toolbar: New, Open | Save, Save All | Close | Undo, Redo |
    // Cut, Copy, Paste | scheme | Find in Files, find box, Find; and ours:
    // Navigate Backward, Forward after Paste.
    return {QStringLiteral("file.new"),   QStringLiteral("file.open"),   QStringLiteral("-"),
            QStringLiteral("file.save"),  QStringLiteral("file.saveAll"), QStringLiteral("-"),
            QStringLiteral("file.close"), QStringLiteral("-"),
            QStringLiteral("edit.undo"),  QStringLiteral("edit.redo"),   QStringLiteral("-"),
            QStringLiteral("edit.cut"),   QStringLiteral("edit.copy"),   QStringLiteral("edit.paste"),
            QStringLiteral("-"),          QStringLiteral("nav.back"),    QStringLiteral("nav.forward"),
            QStringLiteral("-"),          QStringLiteral("toolbar.scheme"), QStringLiteral("-"),
            QStringLiteral("search.findInFiles"), QStringLiteral("toolbar.find"), QStringLiteral("toolbar.findGo")};
}

QStringList MainWindow::toolbarItems() const
{
    QStringList out;
    for (QAction *a : m_toolbar->actions())
        out << (a->isSeparator() ? QStringLiteral("-") : a->objectName());
    return out;
}

void MainWindow::setToolbarItems(const QStringList &ids)
{
    for (QAction *a : m_toolbar->actions()) {
        m_toolbar->removeAction(a);
        if (a->isSeparator() && a->parent() == m_toolbar)
            delete a;
    }
    for (const QString &id : ids) {
        if (id == QLatin1String("-"))
            m_toolbar->addSeparator();
        else if (QWidgetAction *wa = m_toolbarWidgets.value(id))
            m_toolbar->addAction(wa);
        else if (QAction *a = command(id))
            m_toolbar->addAction(a);   // unknown ids (an old command) are left out
    }
    // Buttons with a drop-down (Find: search the web) click as usual; the arrow opens the menu.
    for (QAction *a : m_toolbar->actions())
        if (a->menu())
            if (auto *b = qobject_cast<QToolButton *>(m_toolbar->widgetForAction(a)))
                b->setPopupMode(QToolButton::MenuButtonPopup);
    QSettings &ini = Settings::ini();
    if (ids == defaultToolbarItems())
        ini.remove(QStringLiteral("toolbar/standard"));
    else
        ini.setValue(QStringLiteral("toolbar/standard"), ids);
}

void MainWindow::customizeToolbar()
{
    // PN's extra buttons first, then every other command in menu order.
    const QStringList pnExtras{QStringLiteral("file.new.project"), QStringLiteral("file.new.projectGroup"),
                               QStringLiteral("view.zoomIn"), QStringLiteral("view.zoomOut"),
                               QStringLiteral("tools.recordScript"), QStringLiteral("tools.stopRecording"),
                               QStringLiteral("file.revert")};
    // Names with their menu path ("File > New > Project"): one walk of the menus.
    const auto plain = &Prefs::Keymap::plainText;
    QHash<QAction *, QString> paths;
    std::function<void(QMenu *, const QString &)> walk = [&](QMenu *menu, const QString &prefix) {
        const QString here = prefix + plain(menu->title());
        for (QAction *a : menu->actions()) {
            if (a->menu())
                walk(a->menu(), here + QStringLiteral(" > "));
            else if (!a->isSeparator() && !paths.contains(a))
                paths.insert(a, here + QStringLiteral(" > ") + plain(a->text()));
        }
    };
    for (QAction *top : menuBar()->actions())
        if (top->menu())
            walk(top->menu(), QString());
    QList<ToolbarDialog::Item> all;
    QStringList seen;
    auto addItem = [&](const QString &id) {
        if (seen.contains(id))
            return;
        QString text;
        QIcon icon;
        if (QWidgetAction *wa = m_toolbarWidgets.value(id)) {
            text = wa->text();
        } else if (QAction *a = command(id)) {
            text = paths.value(a, plain(a->text()));
            icon = a->icon();
        } else {
            return;
        }
        seen << id;
        all << ToolbarDialog::Item{id, text, icon};
    };
    for (const QString &id : defaultToolbarItems())
        if (id != QLatin1String("-"))
            addItem(id);
    for (const QString &id : pnExtras)
        addItem(id);
    for (const QString &id : MiniToolBar::commandIds())   // PN's editor toggles
        addItem(id);
    for (QAction *a : m_keymap->commands())
        addItem(a->objectName());
    ToolbarDialog dlg(all, toolbarItems(), defaultToolbarItems(), this);
    connect(&dlg, &ToolbarDialog::changed, this, &MainWindow::setToolbarItems);
    m_toolbar->show();
    dlg.exec();
}

QMenu *MainWindow::createPopupMenu()
{
    // Right-click on a toolbar or pane title: the toolbars and panes, then
    // Customize Toolbar (as on Windows).
    QMenu *menu = QMainWindow::createPopupMenu();
    if (menu) {
        menu->addSeparator();
        menu->addAction(command(QStringLiteral("tools.customizeToolbar")));
    }
    return menu;
}

void MainWindow::createOverlayToolbar()
{
    // Window overlay controls (PN-Qt addition). A normal dockable toolbar,
    // shown only while the current window is overlaid on another one.
    m_overlayBar = new QToolBar(tr("Overlay"), this);
    m_overlayBar->setObjectName(QStringLiteral("toolbar.overlay"));
    m_overlayBar->setIconSize(QSize(16, 16));
    addToolBarBreak(Qt::TopToolBarArea);   // own row: it has a slider and several buttons
    addToolBar(Qt::TopToolBarArea, m_overlayBar);
    m_overlayTitle = new QLabel(m_overlayBar);
    m_overlayTitle->setObjectName(QStringLiteral("overlay.title"));
    m_overlayTitle->setContentsMargins(6, 0, 6, 0);
    m_overlayBar->addWidget(m_overlayTitle);
    m_overlayBar->addSeparator();
    auto *label = new QLabel(tr("Transparency"), m_overlayBar);
    label->setContentsMargins(4, 0, 4, 0);
    label->setToolTip(tr("Transparency of the top window (Ctrl+Alt+Up / Ctrl+Alt+Down)"));
    m_overlayBar->addWidget(label);
    m_overlaySlider = new QSlider(Qt::Horizontal, m_overlayBar);
    m_overlaySlider->setObjectName(QStringLiteral("overlay.transparency"));
    m_overlaySlider->setRange(0, 90);
    m_overlaySlider->setPageStep(10);
    m_overlaySlider->setFixedWidth(140);
    m_overlaySlider->setToolTip(tr("Transparency of the top window (Ctrl+Alt+Up / Ctrl+Alt+Down)"));
    m_overlayBar->addWidget(m_overlaySlider);
    m_overlayValue = new QLabel(m_overlayBar);
    m_overlayValue->setToolTip(label->toolTip());
    m_overlayValue->setMinimumWidth(QFontMetrics(m_overlayValue->font()).horizontalAdvance(QStringLiteral(" 100 % ")));
    m_overlayBar->addWidget(m_overlayValue);
    connect(m_overlaySlider, &QSlider::valueChanged, this, [this](int v) {
        if (EditorChild *e = activeEditor(); e && e->overlaySession())
            e->overlaySession()->setTransparency(v);
    });
    m_overlayBar->addSeparator();
    m_overlayBar->addAction(command(QStringLiteral("window.overlay.swap")));
    m_overlayBar->addAction(command(QStringLiteral("diff.previous")));
    m_overlayBar->addAction(command(QStringLiteral("diff.next")));
    m_overlayCount = new QLabel(m_overlayBar);
    m_overlayCount->setContentsMargins(6, 0, 6, 0);
    m_overlayCount->setToolTip(tr("Number of blocks of differing lines"));
    m_overlayBar->addWidget(m_overlayCount);
    m_overlayBar->addSeparator();
    m_overlayColours = new QCheckBox(tr("Diff colours"), m_overlayBar);
    m_overlayColours->setObjectName(QStringLiteral("overlay.diffColours"));
    m_overlayColours->setToolTip(command(QStringLiteral("window.overlay.diffColours"))->property("pnqtDescription").toString());
    connect(m_overlayColours, &QCheckBox::toggled, this, [this](bool on) {
        if (EditorChild *e = activeEditor(); e && e->overlaySession())
            e->overlaySession()->setDiffColours(on);
    });
    m_overlayBar->addWidget(m_overlayColours);
    m_overlayBar->addSeparator();
    m_overlayBar->addAction(command(QStringLiteral("window.stopOverlay")));
    m_overlayBar->toggleViewAction()->setVisible(false);   // shown and hidden with the overlay
    m_overlayBar->hide();
}

void MainWindow::updateOverlayToolbar()
{
    EditorChild *e = activeEditor();
    OverlaySession *session = e ? e->overlaySession() : nullptr;
    if (session != m_trackedOverlay) {
        if (m_trackedOverlay)
            disconnect(m_trackedOverlay, nullptr, this, nullptr);
        m_trackedOverlay = session;
        if (session)
            connect(session, &OverlaySession::changed, this, &MainWindow::updateStatus);
    }
    m_overlayBar->setVisible(session != nullptr);
    if (!session)
        return;
    // Top window first (Swap changes the order); each name keeps its colour:
    // green = your file (primary), red = the other file (secondary).
    EditorChild *top = session->top() ? session->top() : session->primary();
    EditorChild *bottom = session->partnerOf(top);
    auto name = [session](EditorChild *c) {
        const QString colour = c == session->primary() ? QStringLiteral("#2e9a3e") : QStringLiteral("#c83c3c");
        return QStringLiteral("<b><span style='color:%1'>%2</span></b>").arg(colour, c->displayName().toHtmlEscaped());
    };
    m_overlayTitle->setText(name(top) + QStringLiteral(" ⇄ ") + name(bottom));
    m_overlayTitle->setToolTip(tr("%1 lies on top of %2.\nGreen: lines only in %3 (your file). Red: lines only in %4.\n"
                                  "Changed lines are coloured on both sides and blend to yellow/orange.")
                                   .arg(top->displayName(), bottom->displayName(), session->primary()->displayName(),
                                        session->secondary()->displayName()));
    {
        const QSignalBlocker block(m_overlayColours);
        m_overlayColours->setChecked(session->diffColours());
    }
    command(QStringLiteral("window.overlay.diffColours"))->setChecked(session->diffColours());
    {
        const QSignalBlocker block(m_overlaySlider);
        m_overlaySlider->setValue(session->transparency());
    }
    m_overlayValue->setText(QStringLiteral(" %1 % ").arg(session->transparency()));
    const int n = session->differenceCount();
    m_overlayCount->setText(n == 0 ? tr("identical") : tr("%n difference(s)", nullptr, n));
}

void MainWindow::createEditorContextMenu()
{
    // PN's tab context menu (IDR_POPUP_TABS).
    m_tabMenu = new QMenu(this);
    m_tabMenu->installEventFilter(this);
    for (const char *id : {"file.close", "file.closeAll", "window.closeAllOther", "", "file.copyPath",
                           "file.openContainingFolder", "file.openInDefaultProgram", "", "view.follow", "file.properties"}) {
        if (!*id)
            m_tabMenu->addSeparator();
        else
            m_tabMenu->addAction(command(QString::fromLatin1(id)));
    }

    // PN's editor context menu (IDR_POPUP_EDITOR).
    m_editorMenu = new QMenu(this);
    m_editorMenu->installEventFilter(this);
    auto add = [this](QMenu *m, std::initializer_list<const char *> ids) {
        for (const char *id : ids) {
            if (!*id)
                m->addSeparator();
            else
                m->addAction(command(QString::fromLatin1(id)));
        }
    };
    add(m_editorMenu, {"edit.cut", "edit.copy", "edit.paste", "edit.delete", "edit.selectAll", ""});
    add(m_editorMenu->addMenu(tr("&Indentation")), {"edit.indent", "edit.unindent"});
    add(m_editorMenu->addMenu(tr("Trans&form")), {"edit.uppercase", "edit.lowercase"});
    add(m_editorMenu->addMenu(tr("Com&ments")),
        {"edit.comments.line", "edit.comments.stream", "edit.comments.block", "edit.comments.uncomment"});
    add(m_editorMenu, {"", "edit.gotoDefinition", "", "edit.useAsScript", "", "file.copyPath",
                       "file.openContainingFolder", "file.openInDefaultProgram", "edit.openUrl", "",
                       "file.properties", "", "file.close"});
}

// ------------------------------------------------------------ Menus that change

namespace {

// Adds schemes (sorted by title) to a menu. A letter with several schemes
// becomes a submenu "&C" (C / C++, C#, CMake, CSS); a letter with only one
// stays a plain entry, so the menu is short without hiding single entries.
// `add` creates the action for one scheme in the given (sub)menu.
void addSchemesByLetter(QMenu *menu, const QList<const Scheme *> &schemes,
                        const std::function<QAction *(QMenu *, const Scheme *)> &add)
{
    // Options > Classic or Modern: PN's one flat list.
    if (Prefs::flag(QStringLiteral("classic.flatSchemeMenus"))) {
        for (const Scheme *s : schemes)
            add(menu, s);
        return;
    }
    auto letterOf = [](const Scheme *s) {
        const QChar c = s->title.isEmpty() ? QChar() : s->title.at(0).toUpper();
        return c.isLetter() ? c : QLatin1Char('#');
    };
    for (int i = 0; i < schemes.size();) {
        const QChar letter = letterOf(schemes[i]);
        int end = i;
        while (end < schemes.size() && letterOf(schemes[end]) == letter)
            ++end;
        if (end - i == 1) {
            add(menu, schemes[i]);
        } else {
            QMenu *sub = menu->addMenu(QLatin1Char('&') + letter);
            sub->setObjectName(QStringLiteral("schemes.") + letter);
            QStringList titles;
            for (int k = i; k < end; ++k) {
                add(sub, schemes[k]);
                titles << schemes[k]->title;
            }
            sub->menuAction()->setToolTip(titles.join(QStringLiteral(", ")));
        }
        i = end;
    }
}

} // namespace

void MainWindow::updateNewMenu()
{
    // PN: Default (Ctrl+N), Project, Project Group, then one entry per scheme.
    qDeleteAll(m_newMenu->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly));
    m_newMenu->clear();
    m_newMenu->addAction(command(QStringLiteral("file.new")));
    m_newMenu->addAction(command(QStringLiteral("file.new.project")));
    m_newMenu->addAction(command(QStringLiteral("file.new.projectGroup")));
    m_newMenu->addSeparator();
    const SchemeRegistry &reg = SchemeRegistry::instance();
    QList<const Scheme *> list{reg.plainText()};
    for (const Scheme *s : reg.schemes())
        if (s != reg.plainText())
            list << s;
    // Plain text first (PN's "Default"), the rest grouped by letter.
    auto add = [this](QMenu *menu, const Scheme *s) {
        const QString name = s->name;
        return menu->addAction(s->title, this, [this, name] { newDocument(name); });
    };
    add(m_newMenu, list.takeFirst());
    addSchemesByLetter(m_newMenu, list, add);
}

void MainWindow::updateSchemeMenu()
{
    // clear() keeps the letter submenus (children): delete them too.
    qDeleteAll(m_schemeMenu->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly));
    m_schemeMenu->clear();
    EditorChild *e = activeEditor();
    if (!e)
        return;
    auto *group = new QActionGroup(m_schemeMenu);
    const std::vector<const Scheme *> all = SchemeRegistry::instance().schemes();
    addSchemesByLetter(m_schemeMenu, QList<const Scheme *>(all.begin(), all.end()),
                       [this, e, group](QMenu *menu, const Scheme *s) {
        QAction *a = menu->addAction(s->title);
        a->setCheckable(true);
        a->setChecked(s->name == e->schemeName());
        group->addAction(a);
        if (a->isChecked() && menu != m_schemeMenu) {
            // The current scheme's letter is marked too, so it can be found.
            menu->menuAction()->setCheckable(true);
            menu->menuAction()->setChecked(true);
        }
        const QString name = s->name;
        connect(a, &QAction::triggered, this, [this, name] {
            if (EditorChild *cur = activeEditor())
                cur->setScheme(name);
        });
        return a;
    });
}

void MainWindow::updateSchemeCombo()
{
    if (!m_schemeCombo)
        return;
    m_schemeCombo->blockSignals(true);
    m_schemeCombo->clear();
    for (const Scheme *s : SchemeRegistry::instance().schemes())
        m_schemeCombo->addItem(s->title, s->name);
    if (EditorChild *e = activeEditor())
        m_schemeCombo->setCurrentIndex(m_schemeCombo->findData(e->schemeName()));
    m_schemeCombo->blockSignals(false);
}

void MainWindow::updateWindowList()
{
    qDeleteAll(m_windowListActions);
    m_windowListActions.clear();
    setCommandEnabled(QStringLiteral("window.closeAllOther"), m_mdi->subWindowList().size() > 1,
                      tr("There is no other window"));
    const QList<QMdiSubWindow *> list = m_mdi->subWindowList(QMdiArea::CreationOrder);
    m_windowListSeparator->setVisible(!list.isEmpty());
    for (int i = 0; i < list.size(); ++i) {
        QMdiSubWindow *e = list[i];
        const QString text = i < 9 ? QStringLiteral("&%1 %2").arg(i + 1).arg(e->windowTitle()) : e->windowTitle();
        QAction *a = m_windowMenu->addAction(text, this, [this, e] { m_mdi->setActiveSubWindow(e); });
        a->setCheckable(true);
        a->setChecked(e == m_mdi->currentSubWindow());
        m_windowListActions << a;
    }
}

void MainWindow::updateRecentMenu()
{
    m_recentMenu->clear();
    const QStringList files = m_recent.files();
    m_recentMenu->setEnabled(!files.isEmpty());
    for (int i = 0; i < files.size(); ++i) {
        const QString path = files[i];
        QString label = QDir::toNativeSeparators(path);
        label.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction *a = m_recentMenu->addAction(i < 9 ? QStringLiteral("&%1 %2").arg(i + 1).arg(label) : label);
        connect(a, &QAction::triggered, this, [this, path] {
            if (!QFileInfo::exists(path)) {
                QMessageBox::warning(this, tr("Recent Files"),
                                     tr("%1 no longer exists and was removed from the list.")
                                         .arg(QDir::toNativeSeparators(path)));
                m_recent.remove(path);
                m_recent.save(Settings::ini(), QStringLiteral("files/recent"));
                updateRecentMenu();
                return;
            }
            openFiles({path});
        });
    }
}

void MainWindow::addRecent(const QString &path)
{
    m_recent.add(path);
    m_recent.save(Settings::ini(), QStringLiteral("files/recent"));
    updateRecentMenu();
}

void MainWindow::updateMdiBackground()
{
    // QMdiArea copies its background from the palette only once, when it is
    // created, so it has to be set again on every theme change. The picture
    // is rendered once per size and settings (MdiBackground::Cache).
    const QPalette pal = QApplication::palette();
    const MdiBackground::Settings s = MdiBackground::fromOptions(ThemeManager::instance().isNight(),
                                                                 pal.color(QPalette::Dark), pal.color(QPalette::Highlight));
    bool tiled = false;
    QString error;
    // For the area without scroll bars: they only crop the picture.
    const QPixmap px = m_background.get(s, m_mdi->maximumViewportSize(), &tiled, &error);
    m_backgroundSize = m_mdi->maximumViewportSize();
    m_mdi->setBackground(QBrush(px));   // for anything that reads it
    static_cast<MdiBackground::Area *>(m_mdi)->setPicture(px, tiled);
    if (!error.isEmpty() && error != m_backgroundError)
        statusBar()->showMessage(error, 8000);
    m_backgroundError = error;
}

void MainWindow::updateTabBar()
{
    // PN options (General page, milestone 4): show tabs, only when the
    // windows are maximised, tabs at the bottom.
    const bool show = Prefs::flag(QStringLiteral("general.tabs"));
    const bool onlyMaximized = Prefs::flag(QStringLiteral("general.tabsOnlyMaximized"));
    const bool bottom = Prefs::flag(QStringLiteral("general.tabsBottom"));
    QMdiSubWindow *cur = m_mdi->currentSubWindow();
    if (m_restoring) {
        m_tabStrip->hide();   // a hidden tab bar does not lay out every added tab
        return;
    }
    m_tabStrip->setVisible(show && m_tabs->count() > 0 && (!onlyMaximized || (cur && cur->isMaximized())));
    m_tabs->setShape(bottom ? QTabBar::RoundedSouth : QTabBar::RoundedNorth);
    const int wanted = bottom ? 1 : 0;   // above or below the MDI area
    if (m_centralLayout->indexOf(m_tabStrip) != wanted) {
        m_centralLayout->removeWidget(m_tabStrip);
        m_centralLayout->insertWidget(wanted, m_tabStrip);
    }
}

void MainWindow::preferenceChanged(const QString &id)
{
    if (id == QLatin1String("classic.tagsAllFiles")) {
        showActiveTags();
    } else if (id.startsWith(QLatin1String("mcp."))) {
        updateMcp();
    } else if (id.startsWith(QLatin1String("background."))) {
        updateMdiBackground();
    } else if (id == QLatin1String("tags.ctags")) {
        Tags::resetCheck();
        m_tagsUnavailable = Tags::unavailableReason();
        m_tagsSeen.clear();
        updateCommandStates();
        showActiveTags();
    } else if (id == QLatin1String("general.tabOrderRecent")) {
        m_mdi->setActivationOrder(Prefs::flag(id) ? QMdiArea::ActivationHistoryOrder : QMdiArea::CreationOrder);
    } else if (id.startsWith(QLatin1String("general.tabs"))) {
        updateTabBar();
    } else if (id == QLatin1String("general.mruSize")) {
        const int n = Prefs::number(id);
        m_recent.setMaxSize(n);
        m_recent.save(Settings::ini(), QStringLiteral("files/recent"));
        m_recentProjects.setMaxSize(n);
        m_recentProjects.save(Settings::ini(), QStringLiteral("files/recent_projects"));
        updateRecentMenu();
        if (m_recentProjectsMenu)
            updateRecentProjectsMenu();
    } else if (id == QLatin1String("view.nightMode")) {
        const QString m = Prefs::text(id);
        ThemeManager::instance().setMode(m == QLatin1String("light")   ? ThemeManager::Mode::Light
                                         : m == QLatin1String("night") ? ThemeManager::Mode::Night
                                                                       : ThemeManager::Mode::FollowSystem);
    } else if (id == QLatin1String("view.lightTheme") || id == QLatin1String("view.nightTheme")) {
        ThemeManager::instance().setThemeNames(Prefs::text(QStringLiteral("view.lightTheme")),
                                               Prefs::text(QStringLiteral("view.nightTheme")));
    } else if (id.startsWith(QLatin1String("autocomplete."))) {
        updateCommandStates();
    }
}

void MainWindow::updateNightModeActions()
{
    const int mode = int(ThemeManager::instance().mode());
    for (QAction *a : m_nightGroup->actions())
        a->setChecked(a->data().toInt() == mode);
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
        m_diskWatchSync->setInterval(200);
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
        m_diskChanged->setInterval(150);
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
        const auto answer = QMessageBox::question(
            this, tr("Follow File"),
            tr("Follow File shows %1 as it is on disk. Discard your unsaved changes?").arg(e->displayName()),
            QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Discard)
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
    for (const QPointer<EditorChild> e : list)
        if (e)
            e->checkDisk();
    m_checkingDisk = false;
}

EditorChild *MainWindow::addChild(EditorChild *child)
{
    // As PN: like the window they replace; the first one as the option says.
    QMdiSubWindow *prev = m_mdi->currentSubWindow();
    const bool maximize = prev ? prev->isMaximized() : Prefs::flag(QStringLiteral("general.maximizeNew"));
    m_mdi->addSubWindow(child);
    trackNormalGeometry(child);
    m_tabs->addEditor(child);
    if (m_openFiles)
        m_openFiles->addWindow(child);
    connect(child, &EditorChild::stateChanged, this, [this, child] {
        if (m_tagsPane && m_tagsPane->isVisible() && child == activeEditor() && Prefs::flag(QStringLiteral("tags.whileTyping")))
            m_tagsTimer->start();
        m_tabs->updateEditor(child);
        if (child == activeEditor())
            updateStatus();
    });
    connect(child, &QMdiSubWindow::windowStateChanged, this, [this] { updateTabBar(); });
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
    connect(child, &EditorChild::statusMessage, this, [this](const QString &text) { statusBar()->showMessage(text, 10000); });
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
                    statusBar()->showMessage(tr("Added %1 to %2").arg(QFileInfo(file).fileName(), project->displayName()), 3000);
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
    connect(child, &QObject::destroyed, this, [this, child] {
        m_tabs->removeEditor(child);
        updateTabBar();
        updateStatus();
    });
    for (ScintillaEditBase *view : child->views())
        connect(view, &ScintillaEditBase::uriDropped, this, [this](const QString &uri) {
            const QUrl url(uri);
            openFilesAs({url.isLocalFile() ? url.toLocalFile() : uri}, true);
        });
    if (m_restoring) {
        child->show();   // the session sets size, state and focus afterwards
        return child;
    }
    if (maximize) {
        child->showMaximized();
    } else {
        child->show();
        placeNewWindow(child, prev);
    }
    child->editor()->setFocus();
    return child;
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
                statusBar()->showMessage(tr("Unknown scheme \"%1\"").arg(o.scheme), 5000);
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
    if (action == QLatin1String("ask")) {
        const auto answer = QMessageBox::question(
            this, tr("Programmer's Notepad"),
            tr("%1 is already open.\n\nRe-open it from disk?").arg(existing->displayName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        action = answer == QMessageBox::Yes ? QStringLiteral("reopen") : QStringLiteral("switch");
    }
    if (action != QLatin1String("reopen"))
        return false;
    if (existing->isModified()
        && QMessageBox::question(this, tr("Programmer's Notepad"),
                                 tr("%1 has unsaved changes. Discard them and re-open the file?")
                                     .arg(existing->displayName()),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
               != QMessageBox::Yes)
        return false;
    QString error;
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
        const auto answer = QMessageBox::question(
            this, tr("Revert"), tr("Discard your changes to %1 and reload it from disk?").arg(e->displayName()));
        if (answer != QMessageBox::Yes)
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
        box.exec();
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
    // width; all but the scheme only when not write protected).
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
        const QString why = tr("The document is write protected (File > Write Protect)");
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
    const int line = QInputDialog::getInt(this, tr("Go To Line"), tr("Line number (1 - %1):").arg(lines), e->caretLine(),
                                          1, lines, 1, &ok);
    if (ok) {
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
    statusBar()->showMessage(tr("No matching header or source file for %1").arg(fi.fileName()), 3000);
}

void MainWindow::commentCommand(EditorChild *e, bool (*fn)(ScintillaEditBase *, const Scheme &))
{
    if (!fn(e->editor(), *e->scheme()))
        statusBar()->showMessage(tr("The %1 scheme has no suitable comment markers").arg(e->scheme()->title), 3000);
}

void MainWindow::setViewOption(bool EditorChild::ViewOptions::*member, bool on)
{
    if (EditorChild *e = activeEditor()) {
        EditorChild::ViewOptions opt = e->viewOptions();
        opt.*member = on;
        e->setViewOptions(opt);
    }
}

// ------------------------------------------------------------ Search

FindDialog *MainWindow::findDialog()
{
    if (!m_findDialog) {
        m_findDialog = new FindDialog(this);
        connect(m_findDialog, &FindDialog::findNextRequested, this, &MainWindow::dialogFindNext);
        connect(m_findDialog, &FindDialog::markAllRequested, this, &MainWindow::dialogMarkAll);
        connect(m_findDialog, &FindDialog::replaceRequested, this, &MainWindow::dialogReplace);
        connect(m_findDialog, &FindDialog::replaceAllRequested, this, &MainWindow::dialogReplaceAll);
        connect(m_findDialog, &FindDialog::findInFilesRequested, this, &MainWindow::dialogFindInFiles);
        connect(m_findDialog, &FindDialog::replaceInFilesRequested, this, &MainWindow::dialogReplaceInFiles);
    }
    return m_findDialog;
}

// PN's dock layout: Text Clips, Projects, Tags and File Browser tabbed on
// the left, Scripts and Open Files on the right, Output and Find Results
// tabbed at the bottom. A pane joins a visible one in its area as a tab;
// a saved position (restoreDockWidget) wins.
namespace {
void placeDock(QMainWindow *mw, QDockWidget *dock, Qt::DockWidgetArea area, int size)
{
    QDockWidget *buddy = nullptr;
    for (QDockWidget *d : mw->findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly))
        if (d != dock && !d->isFloating() && mw->dockWidgetArea(d) == area && d->isVisible())
            buddy = d;
    mw->addDockWidget(area, dock);
    // restoreDockWidget() also says true for panes the saved layout never
    // had; only trust it when the layout names this pane.
    QByteArray name;
    {
        QDataStream ds(&name, QIODevice::WriteOnly);
        ds << dock->objectName();   // length + UTF-16
    }
    const QByteArray state = mw->property("pnqtSavedState").toByteArray();
    if (state.contains(name.mid(4)) && mw->restoreDockWidget(dock))
        return;
    if (buddy)
        mw->tabifyDockWidget(buddy, dock);
    else
        mw->resizeDocks({dock}, {size}, area == Qt::BottomDockWidgetArea || area == Qt::TopDockWidgetArea
                                             ? Qt::Vertical : Qt::Horizontal);
}
} // namespace

ClipsPane *MainWindow::clipsPane()
{
    if (!m_clips) {
        m_clips = new ClipsPane(this);
        placeDock(this, m_clips, Qt::LeftDockWidgetArea, 260);
        QAction *toggle = command(QStringLiteral("view.windows.textClips"));
        connect(m_clips, &QDockWidget::visibilityChanged, toggle, [this, toggle] { toggle->setChecked(m_clips->isVisible()); });
        connect(m_clips, &ClipsPane::clipActivated, this, [this](const TextClips::Clip &clip) {
            if (EditorChild *e = activeEditor()) {
                e->insertClip(clip);
                e->editor()->setFocus();
            } else {
                statusBar()->showMessage(tr("Open a document to insert a clip into"), 4000);
            }
        });
        if (EditorChild *e = activeEditor())
            m_clips->setScheme(e->schemeName());
    }
    return m_clips;
}


OpenFilesPane *MainWindow::openFilesPane()
{
    if (!m_openFiles) {
        m_openFiles = new OpenFilesPane(m_mdi, this);
        placeDock(this, m_openFiles, Qt::RightDockWidgetArea, 200);
        QAction *toggle = command(QStringLiteral("view.windows.openFiles"));
        connect(m_openFiles, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_openFiles->isVisible()); });
        connect(m_openFiles, &OpenFilesPane::contextMenuRequested, this, [this](QMdiSubWindow *, const QPoint &pos) {
            updateCommandStates();
            m_tabMenu->exec(pos);
        });
    }
    return m_openFiles;
}

FileBrowserPane *MainWindow::fileBrowserPane()
{
    if (!m_fileBrowser) {
        m_fileBrowser = new FileBrowserPane(this);
        placeDock(this, m_fileBrowser, Qt::LeftDockWidgetArea, 260);
        QAction *toggle = command(QStringLiteral("view.windows.fileBrowser"));
        connect(m_fileBrowser, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_fileBrowser->isVisible()); });
        connect(m_fileBrowser, &FileBrowserPane::openRequested, this, &MainWindow::openFiles);
        connect(m_fileBrowser, &FileBrowserPane::followRequested, this, &MainWindow::openAndFollow);
        connect(m_fileBrowser, &FileBrowserPane::currentFileRequested, this, [this] {
            if (EditorChild *e = activeEditor(); e && !e->filePath().isEmpty())
                m_fileBrowser->reveal(e->filePath());
            else
                statusBar()->showMessage(tr("The active document has not been saved to a file yet"), 4000);
        });
    }
    return m_fileBrowser;
}

ScriptsPane *MainWindow::scriptsPane()
{
    if (!m_scriptsPane) {
        m_scriptsPane = new ScriptsPane(this);
        placeDock(this, m_scriptsPane, Qt::RightDockWidgetArea, 240);
        QAction *toggle = command(QStringLiteral("view.windows.scripts"));
        connect(m_scriptsPane, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_scriptsPane->isVisible()); });
        connect(m_scriptsPane, &ScriptsPane::runRequested, this, &MainWindow::runScript);
        connect(m_scriptsPane, &ScriptsPane::editRequested, this, [this](const QString &path) { openFiles({path}); });
        connect(m_scriptsPane, &ScriptsPane::newScriptRequested, this, &MainWindow::newScript);
    }
    return m_scriptsPane;
}

bool MainWindow::isScriptRunning() const
{
    return m_scriptRunner && m_scriptRunner->isRunning();
}

void MainWindow::runScript(const Scripts::Script &script)
{
    EditorChild *e = activeEditor();
    if (script.kind == Scripts::Script::Kind::Macro) {
        QFile f(script.path);
        Scripts::Macro m;
        QString error;
        if (!f.open(QIODevice::ReadOnly) || !Scripts::fromJson(f.readAll(), &m, &error)) {
            QMessageBox::warning(this, tr("Run Script"), tr("Cannot read %1: %2").arg(script.path, error.isEmpty() ? f.errorString() : error));
            return;
        }
        runMacro(m);
        return;
    }
    if (!e && script.input != QLatin1String("none") && script.output != QLatin1String("new")
        && script.output != QLatin1String("output")) {
        statusBar()->showMessage(tr("Open a document to run \"%1\" on").arg(script.name), 4000);
        return;
    }
    if (!m_scriptRunner)
        m_scriptRunner = new Scripts::Runner(this);
    // Input: the selection (the whole document if nothing is selected).
    sptr_t from = 0, to = 0;
    QByteArray input;
    if (e) {
        ScintillaEditBase *sci = e->editor();
        from = sci->send(SCI_GETSELECTIONSTART);
        to = sci->send(SCI_GETSELECTIONEND);
        if (script.input == QLatin1String("document") || from == to) {
            from = 0;
            to = sci->send(SCI_GETLENGTH);
        }
        if (script.input != QLatin1String("none"))
            input = QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, from, to - from)), int(to - from));
    }
    const QByteArray before = e ? EditorCommands::text(e->editor()) : QByteArray();
    QString error;
    const QString dir = e && !e->isUntitled() ? QFileInfo(e->filePath()).absolutePath() : QDir::homePath();
    // One script at a time: said here, before the handler below is connected
    // (it would otherwise take the running script's result away).
    if (m_scriptRunner->isRunning()) {
        statusBar()->showMessage(tr("Cannot run \"%1\": %2").arg(script.name, tr("another script is still running")), 6000);
        return;
    }
    connect(m_scriptRunner, &Scripts::Runner::finished, this,
            [this, script, doc = QPointer<EditorChild>(e), from, to, before, input](int code, const QByteArray &out, const QByteArray &err) {
                m_scriptRunner->disconnect(this);
                if (!err.isEmpty() || code != 0) {
                    OutputView *view = outputPane()->view();
                    outputPane()->show();
                    view->appendInfo(tr("> %1").arg(script.name));
                    view->append(QString::fromUtf8(err));
                    if (code != 0)
                        view->appendInfo(tr("> Exit code: %1").arg(code));
                }
                if (code != 0) {
                    statusBar()->showMessage(tr("Script \"%1\" failed (exit code %2); the document is unchanged")
                                                 .arg(script.name).arg(code), 6000);
                    return;
                }
                QByteArray result = out;
                // `sort`, `tr` & co. add a final newline the selection did not have.
                if (!input.isEmpty() && !input.endsWith('\n') && result.endsWith('\n'))
                    result.chop(result.endsWith("\r\n") ? 2 : 1);
                const QString mode = script.output;
                if (mode == QLatin1String("none"))
                    return;
                if (mode == QLatin1String("output")) {
                    outputPane()->show();
                    outputPane()->view()->appendInfo(tr("> %1").arg(script.name));
                    outputPane()->view()->append(QString::fromUtf8(out));
                    return;
                }
                if (mode == QLatin1String("new")) {
                    EditorChild *n = newDocument(doc ? doc->schemeName() : QString());
                    SciUtil::setText(n->editor(), result);
                    return;
                }
                if (!doc) {
                    statusBar()->showMessage(tr("The document of script \"%1\" was closed").arg(script.name), 5000);
                    return;
                }
                ScintillaEditBase *sci = doc->editor();
                if (EditorCommands::text(sci) != before) {
                    statusBar()->showMessage(tr("The document changed while \"%1\" ran; its output was not applied")
                                                 .arg(script.name), 6000);
                    return;
                }
                // Keep the document's line endings.
                const int eolMode = int(sci->send(SCI_GETEOLMODE));
                const QByteArray eol = eolMode == SC_EOL_CRLF ? "\r\n" : eolMode == SC_EOL_CR ? "\r" : "\n";
                result.replace("\r\n", "\n");
                if (eol != "\n")
                    result.replace("\n", eol);
                sci->send(SCI_BEGINUNDOACTION);
                if (mode == QLatin1String("insert")) {
                    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
                    sci->send(SCI_INSERTTEXT, pos, reinterpret_cast<sptr_t>(result.constData()));
                    sci->send(SCI_GOTOPOS, pos + result.size());
                } else {
                    sci->send(SCI_SETTARGETRANGE, from, to);
                    sci->send(SCI_REPLACETARGET, result.size(), reinterpret_cast<sptr_t>(result.constData()));
                    sci->send(SCI_SETSEL, from, from + result.size());
                }
                sci->send(SCI_ENDUNDOACTION);
                statusBar()->showMessage(tr("Ran \"%1\"").arg(script.name), 3000);
            });
    if (!m_scriptRunner->start(script, input, dir, &error)) {
        m_scriptRunner->disconnect(this);
        statusBar()->showMessage(tr("Cannot run \"%1\": %2").arg(script.name, error), 6000);
    }
}

void MainWindow::runMacro(const Scripts::Macro &macro)
{
    if (m_recording) {
        statusBar()->showMessage(tr("Stop recording before running a macro"), 4000);
        return;
    }
    EditorChild *start = activeEditor();
    if (start)
        start->editor()->send(SCI_BEGINUNDOACTION);
    int skipped = 0;
    for (const Scripts::Step &s : macro.steps) {
        if (!s.command.isEmpty()) {
            QAction *a = command(s.command);
            if (a && a->isEnabled())
                a->trigger();
            else
                ++skipped;
            continue;
        }
        EditorChild *e = activeEditor();
        if (!e) {
            ++skipped;
            continue;
        }
        if (!Scripts::replayable(s.message)) {
            ++skipped;
            continue;
        }
        ScintillaEditBase *sci = e->editor();
        if (s.hasText) {
            const QByteArray text = s.text;
            const sptr_t w = s.message == SCI_ADDTEXT || s.message == SCI_APPENDTEXT ? text.size() : s.wParam;
            sci->send(s.message, w, reinterpret_cast<sptr_t>(text.constData()));
        } else {
            sci->send(s.message, s.wParam, s.lParam);
        }
    }
    if (start)
        start->editor()->send(SCI_ENDUNDOACTION);
    statusBar()->showMessage(skipped ? tr("Ran \"%1\" (%2 steps skipped: command unknown or disabled)").arg(macro.name).arg(skipped)
                                     : tr("Ran \"%1\"").arg(macro.name),
                             4000);
}

void MainWindow::recordInto(EditorChild *e)
{
    if (m_recordingEditor == e)
        return;
    if (m_recordingEditor) {
        m_recordingEditor->setRecording(false);
        m_recordingEditor->disconnect(this, nullptr);
        disconnect(m_recordingEditor, &EditorChild::macroRecorded, this, nullptr);
    }
    m_recordingEditor = e;
    if (!e)
        return;
    connect(e, &EditorChild::macroRecorded, this, [this](int message, qint64 w, qint64 l) {
        if (m_recording)
            Scripts::appendMessage(m_macro, message, w, l,
                                   Scripts::messageHasText(message) ? reinterpret_cast<const char *>(l) : nullptr);
    });
    e->setRecording(true);
}

void MainWindow::startRecording()
{
    if (m_recording)
        return;
    m_macro = {};
    m_recording = true;
    recordInto(activeEditor());
    updateRecordingState();
    statusBar()->showMessage(tr("Recording: type and use commands, then Tools > Stop Recording"), 5000);
}

void MainWindow::updateRecordingState()
{
    m_recLabel->setVisible(m_recording);
    updateCommandStates();
}

QString MainWindow::finishRecording(const QString &name)
{
    if (!m_recording)
        return {};
    m_recording = false;
    if (m_recordingEditor) {
        m_recordingEditor->setRecording(false);
        disconnect(m_recordingEditor, &EditorChild::macroRecorded, this, nullptr);
    }
    m_recordingEditor = nullptr;
    m_macro.name = name;
    const QString file = Scripts::safeFileName(name);
    const QString dir = Scripts::directory() + QStringLiteral("/Recorded");
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/') + file + QStringLiteral(".pnmacro");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(Scripts::toJson(m_macro)) < 0) {
        QMessageBox::warning(this, tr("Stop Recording"), tr("Cannot save %1: %2").arg(path, f.errorString()));
        updateRecordingState();
        return {};
    }
    f.close();
    statusBar()->showMessage(tr("Saved macro \"%1\" (%2 steps) in the Scripts pane").arg(name).arg(m_macro.steps.size()), 5000);
    m_macro = {};
    updateRecordingState();
    if (m_scriptsPane)
        m_scriptsPane->refresh();
    return path;
}

QString MainWindow::useAsScript(EditorChild *e, const QString &name)
{
    const QByteArray text = EditorCommands::text(e->editor());
    // The file's extension, or the scheme's; a #! line needs none.
    QString suffix = e->isUntitled() ? QString() : QFileInfo(e->filePath()).suffix();
    if (suffix.isEmpty() && !text.startsWith("#!") && e->scheme() && !e->scheme()->extensions.isEmpty())
        suffix = e->scheme()->extensions.first();
    QString file = Scripts::safeFileName(name);
    if (!suffix.isEmpty() && !file.endsWith(QLatin1Char('.') + suffix))
        file += QLatin1Char('.') + suffix;
    const QString path = Scripts::directory() + QLatin1Char('/') + file;
    if (QFileInfo::exists(path)
        && QMessageBox::question(this, tr("Use As Script"), tr("%1 exists. Replace it?").arg(QDir::toNativeSeparators(path)))
               != QMessageBox::Yes)
        return {};
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(text) < 0) {
        QMessageBox::warning(this, tr("Use As Script"), tr("Cannot save %1: %2").arg(path, f.errorString()));
        return {};
    }
    f.close();
    if (text.startsWith("#!"))
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
    QString why;
    QStringList args;
    if (Scripts::program(path, &args, &why).isEmpty())
        statusBar()->showMessage(tr("Saved as script, but: %1").arg(why), 8000);
    else
        statusBar()->showMessage(tr("Saved as script \"%1\" (Scripts pane, Tools > Scripts)").arg(name), 5000);
    if (m_scriptsPane)
        m_scriptsPane->refresh();
    return path;
}

void MainWindow::newScript()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, tr("New Script"),
                                         tr("File name (.py, .sh, .pl, .rb, .js, .lua; a subfolder/ makes a group):"),
                                         QLineEdit::Normal, QStringLiteral("my-filter.py"), &ok)
                       .trimmed();
    if (!ok || name.isEmpty())
        return;
    if (QFileInfo(name).suffix().isEmpty())
        name += QStringLiteral(".py");
    // A subfolder is fine, a way out of the scripts folder ("../") is not.
    const QString root = QDir(Scripts::directory()).absolutePath();
    const QString path = QDir::cleanPath(root + QLatin1Char('/') + name);
    if (!path.startsWith(root + QLatin1Char('/'))) {
        QMessageBox::warning(this, tr("New Script"),
                             tr("A script belongs into the scripts folder %1.").arg(QDir::toNativeSeparators(root)));
        return;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!QFileInfo::exists(path)) {
        const QString base = QFileInfo(path).completeBaseName();
        const QString ext = QFileInfo(path).suffix().toLower();
        QString body;
        const QString header = QStringLiteral("pnqt-name: %1\n%2 pnqt-input: selection\n%2 pnqt-output: replace\n");
        if (ext == QLatin1String("sh") || ext == QLatin1String("bash"))
            body = QStringLiteral("#!/bin/sh\n# ") + header.arg(base, QStringLiteral("#"))
                   + QStringLiteral("# The selection (or the document) is on stdin; stdout replaces it.\ntr '[:lower:]' '[:upper:]'\n");
        else if (ext == QLatin1String("py"))
            body = QStringLiteral("#!/usr/bin/env python3\n# ") + header.arg(base, QStringLiteral("#"))
                   + QStringLiteral("# The selection (or the document) is on stdin; stdout replaces it.\nimport sys\n\n"
                                    "text = sys.stdin.read()\nsys.stdout.write(text.upper())\n");
        else
            body = QStringLiteral("# ") + header.arg(base, QStringLiteral("#"));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(body.toUtf8());
            f.close();
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
        }
    }
    openFiles({path});
    if (m_scriptsPane)
        m_scriptsPane->refresh();
}

TagsPane *MainWindow::tagsPane()
{
    if (!m_tagsPane) {
        m_tagsPane = new TagsPane(this);
        placeDock(this, m_tagsPane, Qt::LeftDockWidgetArea, 240);
        QAction *toggle = command(QStringLiteral("view.windows.tags"));
        connect(m_tagsPane, &QDockWidget::visibilityChanged, toggle, [this, toggle](bool visible) {
            toggle->setChecked(m_tagsPane->isVisible());
            if (visible)
                showActiveTags();
        });
        connect(m_tagsPane, &TagsPane::tagActivated, this, [this](const Tags::Tag &t) {
            // All-files mode: the tag's own document.
            if (!t.file.isEmpty())
                for (EditorChild *e : editors())
                    if (e->filePath() == t.file) {
                        jumpToTag(e, t);
                        return;
                    }
            if (EditorChild *e = activeEditor())
                jumpToTag(e, t);
        });
        connect(m_tagsPane, &TagsPane::refreshRequested, this, [this] {
            Tags::resetCheck();
            m_tagsUnavailable = Tags::unavailableReason();
            updateCommandStates();
            if (EditorChild *e = activeEditor())
                refreshTags(e, true);
        });
        showActiveTags();
    }
    return m_tagsPane;
}

void MainWindow::showAllFileTags()
{
    // PN: every open saved file with its tags.
    QList<TagsPane::FileTags> files;
    for (EditorChild *e : editors()) {
        if (e->isUntitled())
            continue;
        files.append({QFileInfo(e->filePath()).fileName(), m_tagsManager->tags(e)});
    }
    m_tagsPane->setFiles(files);
}

void MainWindow::showActiveTags()
{
    if (!m_tagsPane)
        return;
    if (Prefs::flag(QStringLiteral("classic.tagsAllFiles"))) {
        if (!m_tagsPane->isVisible())
            return;
        showAllFileTags();
        for (EditorChild *e : editors())
            if (!e->isUntitled())
                refreshTags(e);
        return;
    }
    EditorChild *e = activeEditor();
    if (!e) {
        m_tagsPane->setMessage(tr("No document"));
        return;
    }
    if (!m_tagsPane->isVisible())
        return;
    if (m_tagsManager->hasTags(e))
        m_tagsPane->setTags(m_tagsManager->tags(e));
    else
        m_tagsPane->setTags({});
    refreshTags(e);
}

void MainWindow::refreshTags(EditorChild *e, bool force)
{
    if (!e)
        return;
    const QByteArray text = EditorCommands::text(e->editor());
    const size_t hash = qHash(text) ^ qHash(e->schemeName()) ^ qHash(e->filePath());
    if (!force && m_tagsSeen.value(e) == hash && (m_tagsManager->hasTags(e) || m_tagsManager->isRunning(e)))
        return;
    if (!m_tagsSeen.contains(e))
        connect(e, &QObject::destroyed, this, [this, e] { m_tagsSeen.remove(e); });
    m_tagsSeen[e] = hash;
    const Scheme *s = e->scheme();
    m_tagsManager->update(e, text, e->filePath(), s && !s->extensions.isEmpty() ? s->extensions.first() : QString());
}

QVector<Tags::Tag> MainWindow::currentTags(EditorChild *e)
{
    refreshTags(e);
    m_tagsManager->waitFor(e, 5000);
    return m_tagsManager->tags(e);
}

void MainWindow::jumpToTag(EditorChild *e, const Tags::Tag &tag)
{
    if (!e || tag.line <= 0)
        return;
    if (e->isMinimized())
        e->showNormal();
    m_mdi->setActiveSubWindow(e);
    ScintillaEditBase *sci = e->editor();
    const sptr_t line = tag.line - 1;
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, line);
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, line);
    const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, line);
    // Select the name on its line (the caret goes to the line start otherwise).
    const QByteArray text(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, start, end - start)), int(end - start));
    const QByteArray name = tag.name.toUtf8();
    int at = -1;
    for (int from = 0; (at = text.indexOf(name, from)) >= 0; from = at + 1) {
        const auto isWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
        if ((at == 0 || !isWord(text[at - 1])) && (at + name.size() >= text.size() || !isWord(text[at + name.size()])))
            break;
    }
    // Put the line a few lines below the top, like PN.
    sci->send(SCI_SETFIRSTVISIBLELINE, std::max<sptr_t>(0, sci->send(SCI_VISIBLEFROMDOCLINE, line) - 3));
    if (at >= 0)
        sci->send(SCI_SETSEL, start + at, start + at + name.size());
    else
        sci->send(SCI_GOTOLINE, line);
    sci->setFocus();
}

void MainWindow::gotoDefinition(EditorChild *e)
{
    const QString word = Search::wordAtCaret(e->editor()).trimmed();
    if (word.isEmpty()) {
        statusBar()->showMessage(tr("Put the caret on a name first"), 4000);
        return;
    }
    // The active document first, then the other open documents.
    QList<std::pair<EditorChild *, Tags::Tag>> hits;
    QList<EditorChild *> docs{e};
    for (EditorChild *other : editors())
        if (other != e)
            docs << other;
    for (EditorChild *d : std::as_const(docs))
        refreshTags(d);
    for (EditorChild *d : std::as_const(docs)) {
        m_tagsManager->waitFor(d, 3000);
        for (const Tags::Tag &t : m_tagsManager->tags(d))
            if (t.name == word)
                hits.append({d, t});
    }
    if (hits.isEmpty()) {
        statusBar()->showMessage(m_tagsUnavailable.isEmpty()
                                     ? tr("No definition of \"%1\" in the open documents").arg(word)
                                     : tr("Tags %1").arg(m_tagsUnavailable),
                                 5000);
        return;
    }
    // Definitions before declarations (prototypes, extern variables).
    auto isDeclaration = [](const Tags::Tag &t) {
        return t.kind == QLatin1String("prototype") || t.kind == QLatin1String("externvar");
    };
    std::stable_partition(hits.begin(), hits.end(), [&](const auto &h) { return !isDeclaration(h.second); });
    const qsizetype definitions = std::count_if(hits.cbegin(), hits.cend(), [&](const auto &h) { return !isDeclaration(h.second); });
    if (hits.size() == 1 || definitions == 1) {
        jumpToTag(hits.first().first, hits.first().second);
        return;
    }
    // Several: pick one (PN shows a list at the caret).
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("menu.definitions"));
    for (const auto &[doc, t] : std::as_const(hits)) {
        const QString where = doc == e ? tr("line %1").arg(t.line) : tr("%1, line %2").arg(doc->displayName()).arg(t.line);
        QAction *a = menu.addAction(tr("%1 (%2) — %3").arg(Tags::qualifiedName(t) + t.signature, t.kind, where));
        connect(a, &QAction::triggered, this, [this, doc = QPointer<EditorChild>(doc), t = t] {
            if (doc)
                jumpToTag(doc, t);
        });
    }
    ScintillaEditBase *sci = e->editor();
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const QPoint at(int(sci->send(SCI_POINTXFROMPOSITION, 0, pos)),
                    int(sci->send(SCI_POINTYFROMPOSITION, 0, pos) + sci->send(SCI_TEXTHEIGHT, 0)));
    menu.exec(sci->mapToGlobal(at));
}

void MainWindow::jumpToDialog(EditorChild *e)
{
    const QVector<Tags::Tag> tags = currentTags(e);
    if (tags.isEmpty()) {
        statusBar()->showMessage(m_tagsUnavailable.isEmpty() ? tr("No tags in this document")
                                                             : tr("Tags %1").arg(m_tagsUnavailable),
                                 5000);
        return;
    }
    auto *dlg = new JumpToDialog(tags, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    connect(dlg, &QDialog::accepted, this, [this, dlg, doc = QPointer<EditorChild>(e)] {
        if (doc)
            jumpToTag(doc, dlg->selected());
    });
    dlg->open();
    dlg->filter()->setFocus();
}

FindResultsPane *MainWindow::findResultsPane()
{
    // Created on first use (startup budget); placed where it was last time.
    if (!m_findResults) {
        m_findResults = new FindResultsPane(this);
        placeDock(this, m_findResults, Qt::BottomDockWidgetArea, height() / 4);
        QAction *toggle = command(QStringLiteral("view.windows.findResults"));
        connect(m_findResults, &QDockWidget::visibilityChanged, toggle, [this, toggle] {
            toggle->setChecked(m_findResults->isVisible());
        });
        connect(m_findResults, &FindResultsPane::openRequested, this, &MainWindow::openAt);
        connect(m_findResults, &FindResultsPane::compareRequested, this, &MainWindow::compareFiles);
        connect(m_findResults, &FindResultsPane::replaceSelectedRequested, this, [this] { replaceSelected(true); });
        connect(m_findResults->searcher(), &FileSearch::Searcher::finished, this, [this](const FileSearch::Summary &s) {
            // Replace All without preview: the preview is complete, apply all of it.
            if (m_replaceWithoutPreview && m_findResults->isPreview() && !s.cancelled)
                replaceSelected(false);   // already confirmed in the dialog
            m_replaceWithoutPreview = false;
        });
        connect(m_findResults, &FindResultsPane::message, this, [this](const QString &text) {
            statusBar()->showMessage(text, 10000);
        });
    }
    return m_findResults;
}

bool MainWindow::fileSearchRequest(FileSearch::Request &r)
{
    FindDialog *d = findDialog();
    const Search::Options o = d->options();
    r.findText = o.findText;
    r.matchCase = o.matchCase;
    r.wholeWord = o.wholeWord;
    r.regex = o.regex;
    r.backslashes = o.backslashes;
    r.subfolders = d->subfolders();
    r.includeHidden = d->includeHidden();
    r.masks = d->fileTypes();

    EditorChild *e = activeEditor();
    switch (d->where()) {
    case FindDialog::Where::CurrentFile:
        if (!e) {
            d->setStatus(tr("There is no current file"), true);
            return false;
        }
        r.files << (e->isUntitled() ? e->displayName() : e->filePath());
        r.masks.clear();
        break;
    case FindDialog::Where::CurrentFolder: {
        const QString dir = e && !e->isUntitled() ? QFileInfo(e->filePath()).absolutePath()
                                                  : (m_lastDir.isEmpty() ? QDir::currentPath() : m_lastDir);
        r.folders << dir;
        break;
    }
    case FindDialog::Where::CurrentProject: {
        Projects::Project *p = m_workspace->activeProject();
        if (!p) {
            d->setStatus(tr("There is no active project: open one with File > Open Project(s)"), true);
            return false;
        }
        r.files = Projects::allFiles(p);
        if (r.files.isEmpty()) {
            d->setStatus(tr("The project %1 has no files").arg(p->name), true);
            return false;
        }
        break;
    }
    case FindDialog::Where::OpenFiles:
        for (EditorChild *ed : editors())
            r.files << (ed->isUntitled() ? ed->displayName() : ed->filePath());
        r.masks.clear();
        break;
    case FindDialog::Where::Path: {
        const QFileInfo fi(d->wherePath());
        if (d->wherePath().isEmpty() || !fi.exists()) {
            d->setStatus(tr("The folder \"%1\" does not exist").arg(QDir::toNativeSeparators(d->wherePath())), true);
            return false;
        }
        if (fi.isDir())
            r.folders << fi.absoluteFilePath();
        else
            r.files << fi.absoluteFilePath();
        break;
    }
    }
    if (const QString error = FileSearch::validate(r); !error.isEmpty()) {
        d->setStatus(error, true);
        return false;
    }
    // Open documents are searched as they are in the editor, saved or not.
    for (EditorChild *ed : editors())
        r.openDocuments.insert(ed->isUntitled() ? ed->displayName() : ed->filePath(),
                               EditorCommands::text(ed->editor()));
    return true;
}

void MainWindow::dialogFindInFiles()
{
    FileSearch::Request r;
    if (!fileSearchRequest(r))
        return;
    findDialog()->hide();   // PN: the results go to the Find Results pane
    findResultsPane()->start(r);
}

void MainWindow::dialogReplaceInFiles(bool withoutPreview)
{
    FindDialog *d = findDialog();
    FileSearch::Request r;
    if (!fileSearchRequest(r))
        return;
    r.replaceText = d->options().replaceText;
    r.preview = true;
    m_replaceBackups = d->backups();
    if (withoutPreview) {
        const auto answer = QMessageBox::question(
            d, tr("Replace in Files"),
            tr("Replace every match of \"%1\" with \"%2\" without a preview?\n\n"
               "Open documents are changed in the editor; other files are written to disk. "
               "Search > Undo Replace in Files can restore them.")
                .arg(r.findText, r.replaceText));
        if (answer != QMessageBox::Yes)
            return;
    }
    m_replaceWithoutPreview = withoutPreview;
    d->hide();
    findResultsPane()->start(r);
}

ScintillaEditBase *MainWindow::openDocumentEditor(const QString &file) const
{
    if (EditorChild *e = findEditor(file))
        return e->editor();
    for (EditorChild *e : editors())
        if (e->isUntitled() && e->displayName() == file)
            return e->editor();
    return nullptr;
}

void MainWindow::recordReplaceInFiles(const FileReplace::Batch &batch)
{
    if (!batch.isEmpty())
        m_lastReplace = batch;
    updateCommandStates();
}

void MainWindow::replaceSelected(bool confirm)
{
    FindResultsPane *pane = findResultsPane();
    FileReplace::Options opt;
    opt.backups = m_replaceBackups;
    opt.openDocument = [this](const QString &file) { return openDocumentEditor(file); };
    const QVector<FileReplace::Selection> selections = pane->previewModel()->selections();
    if (confirm) {
        int changes = 0, disk = 0, open = 0;
        for (const FileReplace::Selection &sel : selections) {
            changes += int(sel.changes.size());
            (opt.openDocument(sel.file) ? open : disk) += 1;
        }
        QString where;
        if (disk > 0)
            where += QLatin1Char('\n') + (disk == 1 ? tr("1 file will be written to disk.")
                                                     : tr("%1 files will be written to disk.").arg(disk));
        if (open > 0)
            where += QLatin1Char('\n') + (open == 1 ? tr("1 open document will be changed in the editor (not saved).")
                                                     : tr("%1 open documents will be changed in the editor (not saved).").arg(open));
        const QString what = (changes == 1 ? tr("Replace 1 change") : tr("Replace %1 changes").arg(changes))
                             + QLatin1Char(' ')
                             + (selections.size() == 1 ? tr("in 1 file?") : tr("in %1 files?").arg(selections.size()));
        const auto answer = QMessageBox::question(this, tr("Replace in Files"),
                                                  what + QLatin1Char('\n') + where + QLatin1Char('\n') + QLatin1Char('\n')
                                                      + tr("Search > Undo Replace in Files can restore them."));
        if (answer != QMessageBox::Yes)
            return;
    }
    const FileReplace::Outcome o = FileReplace::apply(pane->previewRequest(), selections, opt);
    if (!o.batch.isEmpty())
        m_lastReplace = o.batch;
    QString text = (o.replaced == 1 ? tr("Replaced 1 match") : tr("Replaced %1 matches").arg(o.replaced))
                   + QLatin1Char(' ') + (o.files == 1 ? tr("in 1 file.") : tr("in %1 files.").arg(o.files));
    if (o.openDocuments > 0)
        text += QLatin1Char(' ')
                + (o.openDocuments == 1 ? tr("1 open document was changed in the editor; save it to keep the change.")
                                        : tr("%1 open documents were changed in the editor; save them to keep the changes.")
                                              .arg(o.openDocuments));
    if (!o.skipped.isEmpty())
        text += QLatin1Char(' ') + tr("Skipped: %1 (hover for details).").arg(o.skipped.size());
    pane->showReplaceOutcome(text, o.skipped);
    statusBar()->showMessage(text, 10000);
    updateCommandStates();
}

void MainWindow::undoReplaceInFiles()
{
    const FileReplace::UndoOutcome u = FileReplace::undo(m_lastReplace, {});
    m_lastReplace = {};
    QString text = u.restored == 1 ? tr("Undo Replace in Files: 1 file restored.")
                                   : tr("Undo Replace in Files: %1 files restored.").arg(u.restored);
    if (!u.skipped.isEmpty())
        text += QLatin1Char(' ') + tr("Not restored because they changed since: %1 (hover for details).").arg(u.skipped.size());
    findResultsPane()->showReplaceOutcome(text, u.skipped);
    statusBar()->showMessage(text, 10000);
    updateCommandStates();
}

void MainWindow::openAt(const QString &file, int line, int column, int endLine, int endColumn)
{
    EditorChild *e = findEditor(file);
    if (!e)
        for (EditorChild *ed : editors())
            if (ed->isUntitled() && ed->displayName() == file)
                e = ed;
    if (!e) {
        openFiles({file});
        e = findEditor(file);
    }
    if (!e)
        return;
    m_mdi->setActiveSubWindow(e);
    ScintillaEditBase *sci = e->editor();
    // Columns are UTF-16 units of the line (QString), Scintilla positions bytes.
    auto position = [sci](int line1, int col) {
        const sptr_t index = std::max(0, line1 - 1);
        const sptr_t lineStart = sci->send(SCI_POSITIONFROMLINE, index);
        if (lineStart < 0)
            return sci->send(SCI_GETLENGTH);
        return std::min(sci->send(SCI_GETLINEENDPOSITION, index),
                        sci->send(SCI_POSITIONRELATIVECODEUNITS, lineStart, col));
    };
    const sptr_t lineIndex = std::max(0, line - 1);
    const sptr_t start = position(line, column);
    // A match that ends with a line break ends at the start of the next line.
    const sptr_t end = endColumn == 0 && endLine > line ? sci->send(SCI_POSITIONFROMLINE, endLine - 1) < 0
                                                              ? sci->send(SCI_GETLENGTH)
                                                              : sci->send(SCI_POSITIONFROMLINE, endLine - 1)
                                                        : position(endLine, endColumn);
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, lineIndex);
    sci->send(SCI_SETSEL, start, end);
    sci->send(SCI_SCROLLCARET);
    sci->setFocus();
}

void MainWindow::showFind(FindDialog::Mode mode)
{
    EditorChild *e = activeEditor();
    QString text;
    bool multiLine = false;
    if (e) {
        ScintillaEditBase *sci = e->editor();
        const sptr_t s = sci->send(SCI_GETSELECTIONSTART), end = sci->send(SCI_GETSELECTIONEND);
        multiLine = sci->send(SCI_LINEFROMPOSITION, s) != sci->send(SCI_LINEFROMPOSITION, end);
        if (!multiLine)
            text = Search::wordAtCaret(sci);
    }
    findDialog()->setProjectAvailable(m_workspace->activeProject() != nullptr,
                                      tr("No active project: open one with File > Open Project(s)"));
    findDialog()->showMode(mode, text, multiLine);
}

QList<EditorChild *> MainWindow::scopeEditors(FindDialog::Scope scope) const
{
    if (scope == FindDialog::Scope::AllDocuments)
        return editors();
    if (scope == FindDialog::Scope::CurrentProject)
        return projectEditors();
    if (EditorChild *e = activeEditor())
        return {e};
    return {};
}

Search::Result MainWindow::find(const Search::Options &opt, bool allDocuments)
{
    EditorChild *start = activeEditor();
    if (!start)
        return Search::Result::NotFound;
    if (!allDocuments)
        return Search::findNext(start->editor(), opt);
    if (m_lastSearchProject && !projectEditors().contains(start)) {
        // Not in the project: the project's documents from their start.
        for (EditorChild *e : projectEditors()) {
            ScintillaEditBase *sci = e->editor();
            const sptr_t from = opt.searchUp ? sci->send(SCI_GETLENGTH) : 0;
            sci->send(SCI_SETSEL, from, from);
            Search::Options noWrap = opt;
            noWrap.wrap = false;
            if (Search::findNext(sci, noWrap) == Search::Result::Found) {
                m_mdi->setActiveSubWindow(e);
                return Search::Result::Found;
            }
        }
        return Search::Result::NotFound;
    }

    // All open documents: the rest of this one, then the others in window
    // order, then wrap around to the start of this one.
    Search::Options noWrap = opt;
    noWrap.wrap = false;
    Search::Result r = Search::findNext(start->editor(), noWrap);
    if (r != Search::Result::NotFound)
        return r;
    QList<EditorChild *> list = m_lastSearchProject ? projectEditors() : editors();
    int i = int(list.indexOf(start));
    const int n = int(list.size());
    for (int step = 1; step < n; ++step) {
        EditorChild *e = list[(((opt.searchUp ? i - step : i + step) % n) + n) % n];
        ScintillaEditBase *sci = e->editor();
        const sptr_t from = opt.searchUp ? sci->send(SCI_GETLENGTH) : 0;
        sci->send(SCI_SETSEL, from, from);
        if (Search::findNext(sci, noWrap) == Search::Result::Found) {
            m_mdi->setActiveSubWindow(e);
            return Search::Result::FoundAfterWrap;
        }
    }
    r = Search::findNext(start->editor(), opt);
    return r == Search::Result::Found ? Search::Result::FoundAfterWrap : r;
}

void MainWindow::reportFind(Search::Result r, const QString &text)
{
    QString msg;
    bool error = false;
    switch (r) {
    case Search::Result::Found:
        break;
    case Search::Result::FoundAfterWrap:
        msg = tr("Passed the end of the document");
        break;
    case Search::Result::NotFound:
        msg = tr("Cannot find \"%1\"").arg(text);
        error = true;
        QApplication::beep();
        break;
    case Search::Result::BadPattern:
        msg = tr("Invalid regular expression \"%1\": %2").arg(text, Regex::errorText(Regex::compile(text, true, false)));
        error = true;
        break;
    }
    if (msg.isEmpty())
        statusBar()->clearMessage();
    else
        statusBar()->showMessage(msg, 4000);
    if (m_findDialog && m_findDialog->isVisible())
        m_findDialog->setStatus(msg, error);
    if (r == Search::Result::NotFound && Prefs::flag(QStringLiteral("classic.findMessageBox"))) {
        QWidget *parent = m_findDialog && m_findDialog->isVisible() ? static_cast<QWidget *>(m_findDialog) : this;
        QMessageBox box(QMessageBox::Information, tr("Programmer's Notepad"),
                        tr("The specified text '%1' was not found.").arg(text), QMessageBox::Ok, parent);
        box.setObjectName(QStringLiteral("dialog.findNotFound"));
        box.exec();
    }
}

void MainWindow::findNextWith(const Search::Options &opt)
{
    m_lastSearch = opt;
    m_lastSearchAllDocs = false;
    m_lastSearchProject = false;
    reportFind(find(opt, false), opt.findText);
}

void MainWindow::dialogFindNext()
{
    m_lastSearch = m_findDialog->options();
    m_lastSearchProject = m_findDialog->scope() == FindDialog::Scope::CurrentProject;
    m_lastSearchAllDocs = m_findDialog->scope() == FindDialog::Scope::AllDocuments || m_lastSearchProject;
    reportFind(find(m_lastSearch, m_lastSearchAllDocs), m_lastSearch.findText);
}

void MainWindow::dialogMarkAll()
{
    const Search::Options opt = m_findDialog->options();
    const QList<EditorChild *> targets = scopeEditors(m_findDialog->scope());
    int total = 0;
    for (EditorChild *e : targets) {
        const int n = Search::markAll(e->editor(), opt);
        if (n < 0) {
            reportFind(Search::Result::BadPattern, opt.findText);
            return;
        }
        total += n;
    }
    const QString msg = tr("Marked %n occurrence(s)", nullptr, total);
    statusBar()->showMessage(msg, 4000);
    m_findDialog->setStatus(msg, total == 0);
}

void MainWindow::dialogReplace()
{
    EditorChild *e = activeEditor();
    if (!e)
        return;
    m_lastSearch = m_findDialog->options();
    m_lastSearchAllDocs = false;
    reportFind(Search::replace(e->editor(), m_lastSearch), m_lastSearch.findText);
}

void MainWindow::dialogReplaceAll()
{
    const Search::Options opt = m_findDialog->options();
    const QList<EditorChild *> targets = scopeEditors(m_findDialog->scope());
    int total = 0, docs = 0;
    for (EditorChild *e : targets) {
        if (e->isReadOnly())
            continue;
        const int n = Search::replaceAll(e->editor(), opt);
        if (n < 0) {
            reportFind(Search::Result::BadPattern, opt.findText);
            return;
        }
        total += n;
        docs += n > 0;
    }
    const QString msg = targets.size() > 1
                            ? tr("Replaced %n occurrence(s)", nullptr, total) + tr(" in %n document(s)", nullptr, docs)
                            : tr("Replaced %n occurrence(s)", nullptr, total);
    statusBar()->showMessage(msg, 4000);
    m_findDialog->setStatus(msg, total == 0);
}

void MainWindow::findAgain(bool backwards)
{
    if (m_lastSearch.findText.isEmpty()) {
        showFind(FindDialog::Mode::Find);
        return;
    }
    Search::Options opt = m_lastSearch;
    if (backwards)
        opt.searchUp = !opt.searchUp;
    reportFind(find(opt, m_lastSearchAllDocs), opt.findText);
}

void MainWindow::findCurrentWord(bool backwards)
{
    EditorChild *e = activeEditor();
    if (!e)
        return;
    ScintillaEditBase *sci = e->editor();
    const QString word = Search::wordAtCaret(sci);
    if (word.isEmpty())
        return;
    if (sci->send(SCI_GETSELECTIONEMPTY)) {   // search from the word, not from inside it
        const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
        sci->send(SCI_SETSEL, sci->send(SCI_WORDSTARTPOSITION, pos, 1), sci->send(SCI_WORDENDPOSITION, pos, 1));
    }
    m_lastSearch.findText = word;
    m_lastSearch.regex = false;
    m_lastSearch.backslashes = false;
    m_lastSearch.searchUp = false;
    m_lastSearchAllDocs = false;
    Search::Options opt = m_lastSearch;
    opt.searchUp = backwards;
    reportFind(find(opt, false), word);
}

void MainWindow::quickFind(bool backwards, bool incremental)
{
    EditorChild *e = activeEditor();
    if (!e)
        return;
    ScintillaEditBase *sci = e->editor();
    Search::Options opt;
    opt.findText = m_quickFind->text();
    opt.matchCase = m_quickFind->matchCase();
    opt.wholeWord = m_quickFind->wholeWord();
    opt.searchUp = backwards;
    if (opt.findText.isEmpty()) {
        m_quickFind->setNotFound(false);
        return;
    }
    if (incremental) {   // grow the current match as the user types
        const sptr_t s = sci->send(SCI_GETSELECTIONSTART);
        sci->send(SCI_SETSEL, s, s);
    }
    const Search::Result r = Search::findNext(sci, opt);
    m_quickFind->setNotFound(r == Search::Result::NotFound);
    // PN: the note in the bar itself (and the status bar).
    m_quickFind->setMessage(r == Search::Result::FoundAfterWrap ? tr("Passed the end of the document")
                            : r == Search::Result::NotFound    ? tr("Not found")
                                                               : QString());
    if (r == Search::Result::FoundAfterWrap)
        statusBar()->showMessage(tr("Passed the end of the document"), 3000);
    m_lastSearch = opt;
    m_lastSearch.searchUp = false;
    m_lastSearchAllDocs = false;
}

void MainWindow::toolbarFind()
{
    const QString text = m_findCombo->currentText();
    if (text.isEmpty() || !activeEditor())
        return;
    const int existing = m_findCombo->findText(text);
    if (existing != 0) {
        if (existing > 0)
            m_findCombo->removeItem(existing);
        m_findCombo->insertItem(0, text);
        m_findCombo->setCurrentIndex(0);
    }
    Search::Options opt = m_findDialog ? m_findDialog->options() : m_lastSearch;
    opt.findText = text;
    opt.searchUp = false;
    m_lastSearch = opt;
    m_lastSearchAllDocs = false;
    reportFind(find(opt, false), text);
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
    // Minimised windows in a row along the bottom edge, as in Windows MDI.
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
    if (m_arrange.timer.isValid() && m_arrange.timer.elapsed() < 60000 && m_arrange.variants.size() > 1) {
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
                             8000);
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

// ------------------------------------------------------------ State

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
        // Text that came from the file (loaded, reloaded) is not an edit.
        if (edited && e->isModified())
            m_nav->edited(now);
        else if (!edited)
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
    // UI rule (CLAUDE.md): every command's tooltip names its function and
    // shortcut; a disabled command says why it is disabled.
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
                          tr("AutoComplete is turned off (Tools > Options > General > Autocomplete)"));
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
            const QString writeProtected = tr("The document is write protected (File > Write Protect)");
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
                                                  : tr("The document is write-protected (File > Write protect)");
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
        for (const char *id : {"window.stopOverlay", "window.overlay.swap", "window.overlay.diffColours"})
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
    const bool maximize = !prev || prev->isMaximized();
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
    m_mdi->addSubWindow(d);
    trackNormalGeometry(d);
    m_tabs->addEditor(d);
    if (m_openFiles)
        m_openFiles->addWindow(d);
    connect(d, &DiffWindow::stateChanged, this, [this, d] {
        m_tabs->updateEditor(d);
        if (d == activeDiff())
            updateCommandStates();
    });
    connect(d, &QObject::destroyed, this, [this, d] {
        m_tabs->removeEditor(d);
        updateTabBar();
        updateStatus();
    });
    if (maximize) {
        d->showMaximized();
    } else {
        d->show();
        placeNewWindow(d, prev);
    }
    m_mdi->setActiveSubWindow(d);
    d->view(d->activeSide())->setFocus();
    updateStatus();
    return d;
}

// ------------------------------------------------------------ Tools

OutputPane *MainWindow::outputPane()
{
    if (!m_output) {
        m_output = new OutputPane(this);
        placeDock(this, m_output, Qt::BottomDockWidgetArea, height() / 4);
        QAction *toggle = command(QStringLiteral("view.output"));
        connect(m_output, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_output->isVisible()); });
        connect(m_output->view(), &OutputView::errorActivated, this, &MainWindow::openOutputError);
    }
    return m_output;
}

void MainWindow::setToolStore(const Tools::Store &store)
{
    m_tools = store;
    QString error;
    if (!m_tools.save(Tools::Store::defaultPath(), &error))
        QMessageBox::warning(this, tr("Tools"), tr("The tools could not be saved: %1").arg(error));
    updateToolActions(true);
}

void MainWindow::updateToolActions(bool force)
{
    EditorChild *e = activeEditor();
    const QString scheme = e ? e->schemeName() : QString();
    const bool projectOpen = m_workspace && m_workspace->activeProject() != nullptr;
    const QString projectTemplate = projectOpen ? m_workspace->activeProject()->typeId : QString();
    const QString key = scheme + QLatin1Char('|') + QString::number(projectOpen) + QLatin1Char('|') + projectTemplate;
    if (!force && key == m_toolActionsKey)
        return;
    m_toolActionsKey = key;
    qDeleteAll(m_toolActions);
    m_toolActions.clear();
    QAction *before = command(QStringLiteral("tools.addTools"));
    const QList<Tools::Tool> list = m_tools.menuTools(scheme, projectOpen, projectTemplate);
    for (int i = 0; i < list.size(); ++i) {
        const Tools::Tool t = list.at(i);
        auto *a = new QAction(t.name, this);
        a->setObjectName(QStringLiteral("tools.user.%1").arg(i));
        a->setShortcut(t.shortcut);
        QString line = t.command;
        if (!t.params.isEmpty())
            line += QLatin1Char(' ') + t.params;
        a->setStatusTip(line);
        a->setToolTip(t.shortcut.isEmpty() ? QStringLiteral("%1\n%2").arg(t.name, line)
                                           : QStringLiteral("%1 (%2)\n%3")
                                                 .arg(t.name, t.shortcut.toString(QKeySequence::NativeText), line));
        connect(a, &QAction::triggered, this, [this, t] { runTool(t); });
        m_toolsMenu->insertAction(before, a);
        addAction(a);   // shortcuts work without opening the menu
        m_toolActions << a;
    }
    if (!m_toolActions.isEmpty()) {
        auto *sep = new QAction(this);
        sep->setSeparator(true);
        m_toolsMenu->insertAction(before, sep);
        m_toolActions << sep;
    }
}

void MainWindow::registerOptionPages()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    // Pages that are not lists of options.
    const auto note = [](QWidget *parent, const QString &text) {
        auto *w = new QWidget(parent);
        auto *l = new QVBoxLayout(w);
        auto *label = new QLabel(text, w);
        label->setWordWrap(true);
        label->setTextFormat(Qt::RichText);
        l->addWidget(label);
        return std::pair{w, l};
    };
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("general.keyboard"),
                                            Prefs::KeyboardPage::customPage(m_keymap));
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("styles.edit"), Prefs::StylesPage::customPage());
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("styles.advanced"), Prefs::SchemeOptionsPage::customPage());
    // PN's lists on the Files pages.
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("files"),
        Prefs::pairListPage({QStringLiteral("prefs.fileTypes"), tr("File Types"),
                             tr("Which scheme a file gets, before the schemes' own extensions. Match: an extension "
                                "(.inc), a file name (SConstruct) or a wildcard (*.conf)."),
                             tr("Match"), tr("Scheme"), tr("&Match:"), tr("&Scheme:"), true, &FileAssoc::fileTypes,
                             &FileAssoc::setFileTypes, {},
                             {tr("file types"), tr("extension"), tr("association"), tr("language"), tr("scheme")}}));
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("files.newFiles"),
        Prefs::pairListPage({QStringLiteral("prefs.smartStart"), tr("SmartStart Phrases"), {},
                             tr("Starting Phrase"), tr("Scheme"), tr("Starting &phrase:"), tr("&Scheme:"), true,
                             &FileAssoc::smartStart, &FileAssoc::setSmartStart, &FileAssoc::defaultSmartStart,
                             {tr("smart start"), tr("phrase"), tr("shebang"), tr("detect language")}}));
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("files.alternate"),
        Prefs::pairListPage({QStringLiteral("prefs.alternateFiles"), tr("Alternate Files"),
                             tr("Edit > Switch Header/Source (Ctrl+Shift+H) opens the file "
                                "with the same name and an extension from the other list. Lists: extensions with "
                                "dots, separated by semicolons."),
                             tr("Files"), tr("Alternates"), tr("&Files:"), tr("&Alternates:"), false,
                             &FileAssoc::alternates, &FileAssoc::setAlternates, &FileAssoc::defaultAlternates,
                             {tr("header"), tr("source"), tr("switch"), tr("alternate")}}));
    // PN edits the tools on the Tools page itself; applied with OK.
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("tools"),
        {[this](QWidget *parent) -> QWidget * {
             EditorChild *e = activeEditor();
             auto *tools = new ToolsDialog(m_tools, e ? e->schemeName() : Tools::kGlobal,
                                           [this](const QKeySequence &k) { return shortcutUser(k); }, parent);
             tools->setObjectName(QStringLiteral("prefs.tools"));
             tools->embed();
             if (auto *dlg = qobject_cast<QDialog *>(parent->window()))
                 connect(dlg, &QDialog::accepted, this, [this, tools = QPointer<ToolsDialog>(tools)] {
                     if (tools && !(tools->store().groups == m_tools.groups))
                         setToolStore(tools->store());
                 });
             return tools;
         },
         [this] {
             return QList<Prefs::SearchEntry>{
                 {{}, QStringLiteral("tools.list"), tr("External tools"),
                  tr("edit tools add tools external tools compiler build run scheme tools")}};
         },
         {}});
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("tools.projectTools"),
        {[this, note](QWidget *parent) {
             auto [w, l] = note(parent, tr("Project tools appear in the Tools menu while a project is open: the "
                                           "tools for all projects, and those for projects of the active "
                                           "project's template (Project Properties > Template)."));
             auto *edit = new QPushButton(tr("&Edit Project Tools..."), w);
             edit->setObjectName(QStringLiteral("prefs.projectTools.edit"));
             edit->setToolTip(tr("Add, edit or remove project tools (PN: Tools > Project Tools)"));
             connect(edit, &QPushButton::clicked, this, [this] {
                 const Projects::Project *p = m_workspace ? m_workspace->activeProject() : nullptr;
                 toolsDialog(p && !p->typeId.isEmpty() ? Tools::projectGroup(p->typeId) : Tools::kAllProjects);
             });
             l->addWidget(edit, 0, Qt::AlignLeft);
             l->addStretch();
             return w;
         },
         [this] {
             return QList<Prefs::SearchEntry>{{{}, QStringLiteral("prefs.projectTools.edit"), tr("Edit Project Tools"),
                                               tr("project tools template build external tools")}};
         },
         {}});
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("integration"), IntegrationPage::customPage());
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("extensions"),
        {[note](QWidget *parent) {
             auto [w, l] = note(parent, tr("<p>PN-Qt has no extensions (PN's plugins and PyPN are not carried "
                                           "over).</p><p>Instead: tools with text filters (Tools > Add Tools), "
                                           "script hooks, and the built-in MCP server for AI assistants "
                                           "(Options > MCP Server).</p>"));
             l->addStretch();
             return w;
         },
         {},
         {}});
}

void MainWindow::optionsDialog(const QString &optionId)
{
    registerOptionPages();
    Prefs::PreferencesDialog dlg(this);
    if (!optionId.isEmpty() && !dlg.showOption(optionId))
        dlg.showPage(optionId);
    m_optionsDialog = &dlg;
    dlg.exec();
    m_optionsDialog = nullptr;
}

void MainWindow::checkAssociations(bool force)
{
    const QList<FileAssociations::Entry> list = FileAssociations::load();
    if (list.isEmpty() || (!force && !Prefs::flag(QStringLiteral("integration.checkOnStart"))))
        return;
    const QList<FileAssociations::Entry> missing = FileAssociations::conflicts(list);
    if (missing.isEmpty())
        return;
    // PN's IDD_FILEASSOC_INFO.
    QStringList names;
    for (const auto &e : missing)
        names << QStringLiteral(".") + e.extension;
    QMessageBox box(QMessageBox::Question, tr("PN-Qt File Associations"),
                    tr("PN-Qt is not the handler for these extensions:\n\n%1\n\n"
                       "Do you want to associate these extensions with PN-Qt now?")
                        .arg(names.join(QStringLiteral("  "))),
                    QMessageBox::Yes | QMessageBox::No, this);
    box.setObjectName(QStringLiteral("dialog.fileAssociations"));
    auto *dontAsk = new QCheckBox(tr("Do not &ask me again"), &box);
    box.setCheckBox(dontAsk);
    const int answer = box.exec();
    if (dontAsk->isChecked())
        Prefs::Registry::instance().setValue(QStringLiteral("integration.checkOnStart"), false);
    if (answer != QMessageBox::Yes)
        return;
    QString error;
    if (!FileAssociations::apply(list, &error))
        QMessageBox::warning(this, tr("PN-Qt File Associations"), error);
}

void MainWindow::toolsDialog(const QString &group)
{
    EditorChild *e = activeEditor();
    ToolsDialog dlg(m_tools, !group.isEmpty() ? group : e ? e->schemeName() : Tools::kGlobal,
                    [this](const QKeySequence &k) { return shortcutUser(k); }, this);
    if (dlg.exec() == QDialog::Accepted)
        setToolStore(dlg.store());
}

QString MainWindow::shortcutUser(const QKeySequence &seq) const
{
    for (QAction *a : m_commands)
        if (a->shortcuts().contains(seq))
            return Prefs::Keymap::displayName(a);
    return QString();
}

Tools::Context MainWindow::toolContext() const
{
    Tools::Context ctx;
    if (EditorChild *e = activeEditor()) {
        ctx.filePath = e->filePath();
        ctx.line = e->caretLine();
        ctx.column = e->caretColumn();
        ctx.word = Search::wordAtCaret(e->editor());
    }
    if (Projects::Project *p = m_workspace ? m_workspace->activeProject() : nullptr) {
        ctx.projectFile = p->fileName;
        ctx.projectName = p->name;
        const QString file = ctx.filePath;
        ctx.templateProperty = [p, file](bool fileProp, const QString &key, bool *known) -> QString {
            *known = false;
            const Projects::ProjectTemplate *t = Projects::templateById(p->typeId);
            if (!t)
                return {};
            if (!fileProp)
                return Projects::propertyValue(*p, *t, false, key, known);
            Projects::Node *n = file.isEmpty() ? nullptr : Projects::findFile(p, file);
            if (!n) {
                // Not in the project: the template's default.
                bool k = false;
                Projects::Node empty;
                const QString v = Projects::propertyValue(empty, *t, true, key, &k);
                *known = k;
                return v;
            }
            return Projects::propertyValue(*n, *t, true, key, known);
        };
    }
    if (m_workspace && !m_workspace->fileName.isEmpty()) {
        ctx.groupFile = m_workspace->fileName;
        ctx.groupName = m_workspace->name;
    }
    ctx.askParameters = [this](QString *out) {
        bool ok = false;
        *out = QInputDialog::getText(const_cast<MainWindow *>(this), tr("Tool Parameters"), tr("Parameters:"),
                                     QLineEdit::Normal, QString(), &ok);
        return ok;
    };
    return ctx;
}

int MainWindow::runningTools() const
{
    int n = 0;
    for (const QPointer<ToolRun> &r : m_runs)
        if (r && r->isRunning())
            ++n;
    return n;
}

ToolRun *MainWindow::runTool(const Tools::Tool &tool)
{
    EditorChild *e = activeEditor();
    // Save first, as the tool asks.
    if (tool.has(Tools::SaveAll) || tool.has(Tools::SaveProjectGroup)) {
        for (EditorChild *ed : editors())
            if (ed->isModified() && !ed->save())
                return nullptr;
    } else if (tool.has(Tools::SaveOne) && e && e->isModified() && !e->save()) {
        return nullptr;
    }
    ToolRun::Spec spec;
    QStringList unknown;
    if (!ToolRun::prepare(tool, toolContext(), &spec, &unknown))
        return nullptr;   // %? cancelled
    if (!unknown.isEmpty())
        statusBar()->showMessage(tr("Unknown constant: $(%1).").arg(unknown.first()), 8000);

    // Where the output goes.
    const bool filter = tool.has(Tools::IsTextFilter);
    OutputView *out = nullptr;
    if (tool.has(Tools::Capture) || filter) {
        if (filter || tool.has(Tools::GlobalOutput) || !e) {
            out = outputPane()->view();
            if (!filter) {
                outputPane()->show();
                outputPane()->raise();
            }
        } else {
            out = e->individualOutput(true);
            e->setIndividualOutputVisible(true);
        }
        if (tool.has(Tools::ClearOutput) && !filter)
            out->clear();
    }
    spec.output = out;

    // Standard input: the selection, or the whole document.
    sptr_t selStart = 0, selEnd = 0;
    QByteArray fingerprint;
    if (e) {
        ScintillaEditBase *sci = e->editor();
        selStart = sci->send(SCI_GETSELECTIONSTART);
        selEnd = sci->send(SCI_GETSELECTIONEND);
        if (selStart == selEnd) {
            selStart = 0;
            selEnd = sci->send(SCI_GETLENGTH);
        }
        if (tool.has(Tools::WantStdin) || filter) {
            const QByteArray text = EditorCommands::text(sci).mid(int(selStart), int(selEnd - selStart));
            if (tool.has(Tools::WantStdin))
                spec.input = text;
            fingerprint = FileSearch::fingerprint(EditorCommands::text(sci));
        }
    }

    auto *run = new ToolRun(spec, this);
    m_runs << run;
    QPointer<EditorChild> target = e;
    connect(run, &ToolRun::finished, this, [=](int exitCode, bool ok) {
        // PN: a tool may have changed the files.
        QTimer::singleShot(0, this, [this] { checkDiskChanges(); });
        if (filter && target) {
            ScintillaEditBase *sci = target->editor();
            if (!ok || exitCode != 0) {
                outputPane()->view()->appendInfo(QStringLiteral("> ")
                                                 + tr("%1 failed (exit code %2): the text was not changed")
                                                       .arg(tool.name)
                                                       .arg(exitCode));
                outputPane()->show();
            } else if (FileSearch::fingerprint(EditorCommands::text(sci)) != fingerprint) {
                outputPane()->view()->appendInfo(QStringLiteral("> ")
                                                 + tr("%1: the document changed while it ran; the result was not inserted")
                                                       .arg(tool.name));
                outputPane()->show();
            } else {
                const QByteArray result = run->standardOutput();
                sci->send(SCI_BEGINUNDOACTION);
                sci->send(SCI_SETTARGETRANGE, selStart, selEnd);
                sci->send(SCI_REPLACETARGET, result.size(), reinterpret_cast<sptr_t>(result.constData()));
                sci->send(SCI_ENDUNDOACTION);
                sci->send(SCI_SETSEL, selStart, selStart + result.size());
            }
        } else if (tool.has(Tools::IsFilter) && target && !target->isUntitled()) {
            // The tool changed the file: reload it (unless there are unsaved edits).
            QString error;
            if (target->isModified()) {
                if (out)
                    out->appendInfo(QStringLiteral("> ") + tr("%1 has unsaved changes and was not reloaded")
                                                               .arg(target->displayName()));
            } else if (!target->revert(&error) && out) {
                out->appendInfo(QStringLiteral("> ") + error);
            }
        }
        run->deleteLater();
        updateCommandStates();
    });
    run->start();
    updateCommandStates();
    return run;
}

void MainWindow::stopTools()
{
    for (const QPointer<ToolRun> &r : std::as_const(m_runs))
        if (r)
            r->stop();
}

void MainWindow::openOutputError(const Output::ErrorRef &ref)
{
    // Relative names: the tool's folder, then the active document's folder.
    QStringList candidates;
    if (QFileInfo(ref.file).isAbsolute()) {
        candidates << ref.file;
    } else {
        if (!ref.baseDir.isEmpty())
            candidates << QDir(ref.baseDir).filePath(ref.file);
        if (EditorChild *e = activeEditor(); e && !e->isUntitled())
            candidates << QFileInfo(e->filePath()).dir().filePath(ref.file);
        candidates << QDir::current().filePath(ref.file);
    }
    for (const QString &c : std::as_const(candidates)) {
        if (QFileInfo(c).isFile()) {
            const int col = std::max(0, ref.column - 1);
            openAt(QFileInfo(c).absoluteFilePath(), ref.line, col, ref.line, col);
            return;
        }
    }
    statusBar()->showMessage(tr("Could not locate %1. If the file exists, see help under \"Output\" to fix this.")
                                 .arg(ref.file),
                             10000);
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
    if (dlg.exec() != QDialog::Accepted)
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
        statusBar()->showMessage(tr("Printed %n page(s).", nullptr, pages), 5000);
}

void MainWindow::exportDocument(EditorChild *e, bool html)
{
    const QString name = e->isUntitled() ? e->displayName().remove(QLatin1Char('<')).remove(QLatin1Char('>')).remove(QLatin1Char(' '))
                                         : QFileInfo(e->filePath()).completeBaseName();
    const QString dir = e->isUntitled() ? m_lastDir : QFileInfo(e->filePath()).absolutePath();
    const QString ext = html ? QStringLiteral(".html") : QStringLiteral(".rtf");
    const QString path = QFileDialog::getSaveFileName(
        this, html ? tr("Export As HTML") : tr("Export As RTF"), QDir(dir).filePath(name + ext),
        html ? tr("HTML files (*.html *.htm);;All files (*)") : tr("Rich Text Format (*.rtf);;All files (*)"));
    if (path.isEmpty())
        return;
    const auto copy = Printing::styledCopy(e, false);
    const qint64 end = copy->send(SCI_GETLENGTH);
    const QByteArray bytes = html ? Exporter::toHtml(copy.get(), 0, end, e->displayName()).toUtf8()
                                  : Exporter::toRtf(copy.get(), 0, end);
    QString error;
    if (!TextFile::writeAtomic(path, bytes, &error))
        QMessageBox::warning(this, html ? tr("Export As HTML") : tr("Export As RTF"), error);
    else
        statusBar()->showMessage(tr("Exported to %1").arg(QDir::toNativeSeparators(path)), 5000);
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
    statusBar()->showMessage(all ? tr("Copied the whole document as RTF (nothing was selected).") : tr("Copied as RTF."), 5000);
}

void MainWindow::exportPatch(DiffWindow *d)
{
    const QString base = d->source(DiffWindow::Right).path.isEmpty() ? m_lastDir : d->source(DiffWindow::Right).path;
    const QString path = QFileDialog::getSaveFileName(this, tr("Export Unified Diff"), base + QStringLiteral(".patch"),
                                                      tr("Patch files (*.patch *.diff);;All files (*)"));
    if (path.isEmpty())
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
        m_charLabel->setStyleSheet(ci.warning.isEmpty() ? QString() : QStringLiteral("color: #d07000"));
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

// ------------------------------------------------------------ projects

ProjectsPane *MainWindow::projectsPane()
{
    if (!m_projects) {
        m_projects = new ProjectsPane(m_workspace, this);
        placeDock(this, m_projects, Qt::LeftDockWidgetArea, 260);
        QAction *toggle = command(QStringLiteral("view.windows.project"));
        connect(m_projects, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_projects->isVisible()); });
        connect(m_projects, &ProjectsPane::openFiles, this, &MainWindow::openFiles);
        connect(m_projects, &ProjectsPane::followFiles, this, &MainWindow::openAndFollow);
        connect(m_projects, &ProjectsPane::compareFiles, this, &MainWindow::compareFiles);
        connect(m_projects, &ProjectsPane::fileRenamed, this, &MainWindow::filesRenamed);
        connect(m_projects, &ProjectsPane::newProjectRequested, this, &MainWindow::newProjectDialog);
        connect(m_projects, &ProjectsPane::addExistingProjectRequested, this, [this] { openProjectDialog(false); });
    }
    return m_projects;
}

void MainWindow::compareFiles(const QString &a, const QString &b)
{
    // Open documents are compared as they are in the editor (unsaved edits too).
    QString error;
    auto source = [this, &error](const QString &path) {
        if (EditorChild *e = findEditor(path))
            return DiffWindow::fromEditor(e);
        return DiffWindow::fromFile(path, &error);
    };
    const DiffWindow::Source left = source(a);
    const DiffWindow::Source right = error.isEmpty() ? source(b) : DiffWindow::Source{};
    if (!error.isEmpty()) {
        QMessageBox::warning(this, tr("Compare"), error);
        return;
    }
    openDiff(left, right);
}

void MainWindow::filesRenamed(const QString &from, const QString &to)
{
    // Open documents follow (also files inside a renamed folder).
    for (EditorChild *e : editors()) {
        const QString path = e->filePath();
        if (path == from)
            e->setFilePath(to);
        else if (path.startsWith(from + QLatin1Char('/')))
            e->setFilePath(to + path.mid(from.size()));
    }
}

QList<EditorChild *> MainWindow::projectEditors() const
{
    QList<EditorChild *> out;
    if (Projects::Project *p = m_workspace ? m_workspace->activeProject() : nullptr)
        for (EditorChild *e : editors())
            if (!e->isUntitled() && Projects::findFile(p, e->filePath()))
                out << e;
    return out;
}

bool MainWindow::openProjectFile(const QString &path)
{
    const QString abs = QFileInfo(path).absoluteFilePath();
    QString error;
    if (QFileInfo(abs).suffix().compare(QLatin1String("ppg"), Qt::CaseInsensitive) == 0) {
        if (!askSaveProjects())
            return false;
        if (!m_workspace->load(abs, &error)) {
            QMessageBox::warning(this, tr("Open Project Group"),
                                 tr("Could not open %1:\n%2").arg(QDir::toNativeSeparators(abs), error));
            return false;
        }
    } else {
        Projects::Project *p = m_workspace->openProject(abs, &error);
        if (p->missing) {
            QMessageBox::warning(this, tr("Open Project"),
                                 tr("Could not open %1:\n%2").arg(QDir::toNativeSeparators(abs), error));
            m_workspace->removeProject(p);
            return false;
        }
        if (m_workspace->name.isEmpty())
            m_workspace->name = tr("New Project Group");
    }
    addRecentProject(abs);
    projectsPane()->show();
    projectsPane()->raise();
    return true;
}

Projects::Project *MainWindow::createProject(const QString &name, const QString &folder, bool magicFolder)
{
    QDir().mkpath(folder);
    auto p = std::make_unique<Projects::Project>();
    p->name = name;
    p->fileName = QDir(folder).absoluteFilePath(name + QStringLiteral(".pnproj"));
    if (magicFolder) {
        auto m = std::make_unique<Projects::Node>();
        m->kind = Projects::Node::MagicFolderNode;
        m->path = QDir::cleanPath(QDir(folder).absolutePath());
        m->name = QFileInfo(m->path).fileName();
        m->excludeFolders = QStringLiteral("CVS;.svn;.hg;.git");
        p->add(std::move(m));
    }
    QString error;
    if (!p->save(&error)) {
        QMessageBox::warning(this, tr("New Project"), tr("The project could not be created: %1").arg(error));
        return nullptr;
    }
    const QString file = p->fileName;
    if (m_workspace->name.isEmpty())
        m_workspace->name = tr("New Project Group");
    Projects::Project *raw = m_workspace->addProject(std::move(p));
    addRecentProject(file);
    return raw;
}

void MainWindow::newProjectDialog()
{
    EditorChild *e = activeEditor();
    const QString folder = e && !e->isUntitled() ? QFileInfo(e->filePath()).absolutePath()
                                                 : (m_lastDir.isEmpty() ? QDir::homePath() : m_lastDir);
    NewProjectDialog dlg(folder, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (Projects::Project *p = createProject(dlg.name(), dlg.folder(), dlg.magicFolder())) {
        if (!dlg.templateId().isEmpty()) {
            p->typeId = dlg.templateId();
            QString error;
            if (!p->save(&error))
                QMessageBox::warning(this, tr("New Project"), error);
        }
        projectsPane()->show();
        projectsPane()->raise();
    }
}

void MainWindow::newProjectGroup()
{
    if (!closeProjects())
        return;
    m_workspace->name = tr("New Project Group");
    projectsPane()->show();
    projectsPane()->raise();
    statusBar()->showMessage(tr("New project group: add projects with File > New > Project or File > Open Project(s)"), 6000);
}

void MainWindow::openProjectDialog(bool workspaceOnly)
{
    const QString filter = workspaceOnly
                               ? tr("Project Group Files (*.ppg);;All Files (*)")
                               : tr("Projects and Project Groups (*.pnproj *.ppg);;Project Files (*.pnproj);;"
                                    "Project Group Files (*.ppg);;All Files (*)");
    const QString title = workspaceOnly ? tr("Open Project Group") : tr("Open Project/Project Group");
    const QStringList files = workspaceOnly
                                  ? QStringList{QFileDialog::getOpenFileName(this, title, m_lastDir, filter)}
                                  : QFileDialog::getOpenFileNames(this, title, m_lastDir, filter);
    for (const QString &f : files)
        if (!f.isEmpty()) {
            m_lastDir = QFileInfo(f).absolutePath();
            openProjectFile(f);
        }
}

bool MainWindow::saveWorkspaceAs(const QString &fileArg)
{
    if (m_workspace->isEmpty())
        return false;
    QString file = fileArg;
    if (file.isEmpty()) {
        QString start = m_workspace->fileName;
        if (start.isEmpty() && m_workspace->activeProject())
            start = QFileInfo(m_workspace->activeProject()->fileName).absolutePath() + QLatin1Char('/')
                    + (m_workspace->name.isEmpty() ? tr("New Project Group") : m_workspace->name) + QStringLiteral(".ppg");
        file = QFileDialog::getSaveFileName(this, tr("Save Workspace As"), start, tr("Project Group Files (*.ppg)"));
        if (file.isEmpty())
            return false;
        if (QFileInfo(file).suffix().isEmpty())
            file += QStringLiteral(".ppg");
    }
    if (m_workspace->name.isEmpty() || m_workspace->name == tr("New Project Group"))
        m_workspace->name = QFileInfo(file).completeBaseName();
    QString error;
    if (!m_workspace->save(file, &error)) {
        QMessageBox::warning(this, tr("Save Workspace"), tr("Could not save %1:\n%2").arg(QDir::toNativeSeparators(file), error));
        return false;
    }
    addRecentProject(m_workspace->fileName);
    m_workspace->notifyChanged();
    return true;
}

bool MainWindow::saveModified(const QList<EditorChild *> &docs, bool projects)
{
    QList<EditorChild *> modifiedDocs;
    for (EditorChild *e : docs)
        if (e->isModified())
            modifiedDocs << e;
    const QList<Projects::Project *> modifiedProjects = projects ? m_workspace->modifiedProjects()
                                                                 : QList<Projects::Project *>();
    const bool group = projects && m_workspace->modified && !m_workspace->fileName.isEmpty() && !m_workspace->isEmpty();
    if (modifiedDocs.isEmpty() && modifiedProjects.isEmpty() && !group)
        return true;
    QList<SaveModifiedDialog::Item> items;
    const QIcon docIcon = style()->standardIcon(QStyle::SP_FileIcon);
    for (EditorChild *e : std::as_const(modifiedDocs)) {
        SaveModifiedDialog::Item it{e->displayName(), {}, {}, docIcon};
        if (e->isUntitled()) {
            it.description = tr("New File: %1").arg(e->scheme()->title);
        } else {
            it.description = QDir::toNativeSeparators(e->filePath());
            it.modified = QFileInfo(e->filePath()).lastModified();
        }
        items << it;
    }
    const QIcon projectIcon = style()->standardIcon(QStyle::SP_DirIcon);
    for (Projects::Project *p : modifiedProjects)
        items << SaveModifiedDialog::Item{p->name, tr("Project: %1").arg(QDir::toNativeSeparators(p->fileName)),
                                          QFileInfo(p->fileName).lastModified(), projectIcon};
    if (group)
        items << SaveModifiedDialog::Item{m_workspace->name,
                                          tr("Project Group: %1").arg(QDir::toNativeSeparators(m_workspace->fileName)),
                                          QFileInfo(m_workspace->fileName).lastModified(), projectIcon};
    SaveModifiedDialog dlg(items, this);
    const SaveModifiedDialog::Answer answer = dlg.ask();
    if (answer == SaveModifiedDialog::Cancel)
        return false;
    if (answer == SaveModifiedDialog::Yes) {
        const QList<int> ticked = dlg.ticked();
        for (int i : ticked) {
            if (i < modifiedDocs.size()) {
                EditorChild *e = modifiedDocs.at(i);
                e->ensureLoaded();
                if (!e->save())   // Save As cancelled or an error (already shown)
                    return false;
            } else if (i < modifiedDocs.size() + modifiedProjects.size()) {
                QString error;
                if (!modifiedProjects.at(i - modifiedDocs.size())->save(&error)) {
                    QMessageBox::warning(this, tr("Projects"), tr("The project could not be saved: %1").arg(error));
                    return false;
                }
            } else if (!saveWorkspaceAs(m_workspace->fileName)) {
                return false;
            }
        }
    }
    // Asked once: the windows close without their own question.
    for (EditorChild *e : std::as_const(modifiedDocs))
        e->setSkipSavePrompt(true);
    return true;
}

bool MainWindow::askSaveProjects()
{
    for (Projects::Project *p : m_workspace->modifiedProjects()) {
        const auto answer = QMessageBox::question(
            this, tr("Projects"), tr("The project \"%1\" has unsaved changes. Save them?").arg(p->name),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
        if (answer == QMessageBox::Cancel)
            return false;
        if (answer == QMessageBox::Yes) {
            QString error;
            if (!p->save(&error)) {
                QMessageBox::warning(this, tr("Projects"), tr("The project could not be saved: %1").arg(error));
                return false;
            }
        }
    }
    // A saved group whose project list changed: save it too.
    if (m_workspace->modified && !m_workspace->fileName.isEmpty() && !m_workspace->isEmpty()) {
        const auto answer = QMessageBox::question(
            this, tr("Projects"), tr("The project group \"%1\" has changed. Save it?").arg(m_workspace->name),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
        if (answer == QMessageBox::Cancel)
            return false;
        if (answer == QMessageBox::Yes && !saveWorkspaceAs(m_workspace->fileName))
            return false;
    }
    return true;
}

bool MainWindow::closeProjects()
{
    if (!askSaveProjects())
        return false;
    m_workspace->clear();
    return true;
}

void MainWindow::updateSessionsMenu()
{
    m_sessionsMenu->clear();
    for (const char *id : {"file.session.save_as", "file.session.open", "file.session.close"})
        m_sessionsMenu->addAction(command(QString::fromLatin1(id)));
    const QStringList recent = SessionManager::recent();
    if (!recent.isEmpty())
        m_sessionsMenu->addSection(tr("Recent Sessions"));
    for (int i = 0; i < recent.size(); ++i) {
        const QString name = recent.at(i);
        QAction *a = m_sessionsMenu->addAction(QStringLiteral("&%1 %2").arg(i + 1).arg(name));
        a->setCheckable(true);
        a->setChecked(m_session && name == m_session->name());
        connect(a, &QAction::triggered, this, [this, name] { openSession(name); });
    }
}

void MainWindow::saveSessionAs()
{
    const QString current = m_session->name();
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Save Session As"), tr("Session name:"), QLineEdit::Normal,
                                               current.isEmpty() || current == QLatin1String("default") ? QString() : current,
                                               &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    if (name != current && SessionStore::exists(name)
        && QMessageBox::question(this, tr("Save Session As"), tr("Replace the session \"%1\"?").arg(name))
               != QMessageBox::Yes)
        return;
    QString error;
    if (!m_session->saveAs(name, &error))
        QMessageBox::warning(this, tr("Save Session As"), error);
    else
        statusBar()->showMessage(tr("Session saved as \"%1\"").arg(name), 5000);
    updateStatus();
}

void MainWindow::openSession(const QString &given)
{
    QString name = given;
    if (name.isEmpty()) {
        const QStringList names = SessionStore::names();
        if (names.isEmpty()) {
            QMessageBox::information(this, tr("Open Session"), tr("No sessions have been saved yet."));
            return;
        }
        bool ok = false;
        name = QInputDialog::getItem(this, tr("Open Session"), tr("Session:"), names,
                                     std::max(0, int(names.indexOf(m_session->name()))), false, &ok);
        if (!ok)
            return;
    }
    if (name == m_session->name())
        return;
    QString error;
    if (!m_session->open(name, &error) && error != tr("Cancelled"))
        QMessageBox::warning(this, tr("Open Session"), error);
    updateStatus();
}

int MainWindow::restoreSession()
{
    // The last session (docs/session-restore.md): windows, layout, documents.
    if (!Prefs::flag(QStringLiteral("general.rememberSession")))
        return 0;
    return m_session->start(m_session->name());
}

void MainWindow::updateRecentProjectsMenu()
{
    m_recentProjectsMenu->clear();
    const QStringList files = m_recentProjects.files();
    m_recentProjectsMenu->setEnabled(!files.isEmpty());
    m_recentProjectsMenu->menuAction()->setVisible(!files.isEmpty() || !Prefs::flag(QStringLiteral("classic.hideEmptyRecent")));
    m_recentProjectsMenu->menuAction()->setToolTip(files.isEmpty() ? tr("No projects opened yet") : QString());
    for (int i = 0; i < files.size(); ++i) {
        const QString path = files[i];
        QString label = QDir::toNativeSeparators(path);
        label.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction *a = m_recentProjectsMenu->addAction(i < 9 ? QStringLiteral("&%1 %2").arg(i + 1).arg(label) : label);
        connect(a, &QAction::triggered, this, [this, path] {
            if (!QFileInfo::exists(path)) {
                QMessageBox::warning(this, tr("Recent Projects"),
                                     tr("%1 no longer exists and was removed from the list.")
                                         .arg(QDir::toNativeSeparators(path)));
                m_recentProjects.remove(path);
                m_recentProjects.save(Settings::ini(), QStringLiteral("files/recent_projects"));
                updateRecentProjectsMenu();
                return;
            }
            openProjectFile(path);
        });
    }
}

void MainWindow::addRecentProject(const QString &path)
{
    m_recentProjects.add(path);
    m_recentProjects.save(Settings::ini(), QStringLiteral("files/recent_projects"));
    if (m_recentProjectsMenu)
        updateRecentProjectsMenu();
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
    if (m_mdi->currentSubWindow()) {   // the user cancelled a save prompt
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
        flash->setInterval(1500);
        connect(flash, &QTimer::timeout, this, [this] { m_mcpLabel->setStyleSheet(QString()); });
        connect(m_mcp, &Mcp::Server::toolCalled, this, [this, flash](const QString &name, bool ok) {
            // A short highlight on every tool call, so the user sees the AI at work.
            m_mcpLabel->setStyleSheet(ok ? QStringLiteral("color: palette(highlighted-text); background: palette(highlight);")
                                         : QStringLiteral("color: white; background: #b03030;"));
            m_mcpLabel->setProperty("lastTool", name);
            flash->start();
        });
    }
    m_mcp->setAccess(access);
    m_mcpError.clear();
    if (!m_mcpHttp->isListening() || m_mcpHttp->port() != port) {
        QString error;
        if (!m_mcpHttp->listen(port, &error)) {
            m_mcpError = tr("MCP server: port %1 is not available (%2). Choose another port in Tools > Options > MCP Server.")
                             .arg(port)
                             .arg(error);
            statusBar()->showMessage(m_mcpError, 10000);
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
