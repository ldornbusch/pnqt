#pragma once

#include "app/CommandLine.h"
#include "app/MdiBackground.h"
#include "app/RecentFiles.h"
#include "app/WindowArranger.h"
#include "diff/DiffWindow.h"
#include "tools/Output.h"
#include "tools/Tool.h"
#include "editor/EditorChild.h"
#include "features/FileReplace.h"
#include "features/FindDialog.h"
#include "features/NavHistory.h"
#include "features/Search.h"
#include "features/Tags.h"
#include "tools/Scripts.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <QStringList>

#include <functional>

class QActionGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QMdiArea;
class QMenu;
class QVBoxLayout;
class DocumentTabBar;
class DocumentTabStrip;
class FindResultsPane;
class ClipsPane;
class FileBrowserPane;
class TagsPane;
class ScriptsPane;
class QTimer;
class OpenFilesPane;
class ProjectsPane;
namespace Projects { class Workspace; class Project; }
namespace Mcp { class Server; class HttpTransport; }
namespace Guidance { class Guide; }
class ToolRun;
namespace Prefs { class Keymap; }
class OverlaySession;
class SessionManager;
class QuickFindBar;
class QSlider;
class QToolBar;
class QWidgetAction;
class ScintillaEditBase;
struct Scheme;

// PN's main frame: MDI area with document windows, PN's menus, toolbar and
// status bar.
//
// Every command is a QAction with a stable id as its objectName (e.g.
// "edit.line.duplicate"): the keyboard mapping, macro recording and the MCP
// server address commands by these ids.
class MainWindow : public QMainWindow {
    Q_OBJECT
    friend class SessionManager;   // session/SessionManager: captures and restores the window
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    EditorChild *newDocument(const QString &schemeName = QString());
    // Files from the command line or another instance (line, column, scheme, read-only).
    void openRequested(const QVector<CommandLine::Open> &files);
    // Another instance was started (single-instance mode): open its files, come to the front.
    void handleOtherInstance(const QStringList &args, const QString &cwd);
    // Asks about files changed outside (PN: when the app or a window is
    // activated and after tools); `only` limits it to one window. Only the
    // active window asks; the others when they are activated (as PN).
    void checkDiskChanges(EditorChild *only = nullptr);
    void syncDiskWatch();
    // View > Follow File for a window (asks before dropping unsaved changes).
    void toggleFollow(EditorChild *e);
    // File Browser / Projects: Open and Follow.
    void openAndFollow(const QStringList &files);
    // PN's "Save Modified Items" for `docs` (and the projects): false if
    // canceled. Afterwards those windows close without asking again.
    bool saveModified(const QList<EditorChild *> &docs, bool projects);
    // The standard toolbar as ids ("-" = separator); Tools > Customize Toolbar.
    static QStringList defaultToolbarItems();
    QStringList toolbarItems() const;
    void setToolbarItems(const QStringList &ids);
    void customizeToolbar();
    // Right-click on toolbars/panes: QMainWindow's menu + Customize Toolbar.
    QMenu *createPopupMenu() override;
    // Window > Next / Previous Pane (F6 / Shift+F6).
    void focusPane(int step);
    // Opens files (or activates them if already open). Errors are shown.
    void openFiles(const QStringList &paths);
    // Find Next with these options in the active document, reported like F3.
    void findNextWith(const Search::Options &opt);
    // Reopens the files of the last session (Options > General); returns
    // how many were opened.
    int restoreSession();
    SessionManager *session() const { return m_session; }
    // File > Sessions (empty name: asks).
    void saveSessionAs();
    void openSession(const QString &name = {});
    void updateSessionsMenu();
    // Tools > Options, optionally at an option or page id.
    void optionsDialog(const QString &optionId = QString());
    QDialog *optionsDialogWindow() const { return m_optionsDialog; }   // while open (tests)
    Prefs::Keymap *keymap() const { return m_keymap; }
    EditorChild *activeEditor() const;
    QList<EditorChild *> editors() const;
    EditorChild *findEditor(const QString &path) const;   // the open document of a file
    DiffWindow *activeDiff() const;
    DiffWindow *openDiff(const DiffWindow::Source &left, const DiffWindow::Source &right);

    QAction *command(const QString &id) const { return m_commands.value(id); }
    QList<QAction *> commands() const { return m_commands.values(); }
    // The command bar (Alt+X): runs one line, returns what to show next to it.
    QString runCommandLine(EditorChild *e, const QString &line, bool *ok);
    QStringList commandLineCompletions() const;
    // Document windows' normal size (also while minimized or maximized).
    void trackNormalGeometry(QMdiSubWindow *w);
    // A new window that is not maximized: the size of the active window
    // (when that is not maximized either), else 3/4 of the area, cascaded
    // from it and inside the area (Qt's default is the tiny size hint).
    void placeNewWindow(QMdiSubWindow *w, QMdiSubWindow *prev);
    // Every document and Diff window goes through these two: added to the
    // MDI area, the tab bar and Open Files (and taken out again when it
    // closes); then shown like the window it follows (`prev`, the active
    // one before), or as Options > General says for the first. While a
    // session is restored it is only shown (the session places it).
    void addMdiWindow(QMdiSubWindow *w);
    void showMdiWindow(QMdiSubWindow *w, QMdiSubWindow *prev);
    QRect normalGeometryOf(QMdiSubWindow *w) const;
    static bool looksIconic(QMdiSubWindow *w, const QRect &r);

    FindResultsPane *findResultsPane();   // created on first use
    OutputPane *outputPane();             // created on first use
    ClipsPane *clipsPane();               // created on first use
    OpenFilesPane *openFilesPane();       // created on first use
    FileBrowserPane *fileBrowserPane();   // created on first use
    TagsPane *tagsPane();                 // created on first use
    ScriptsPane *scriptsPane();           // created on first use
    ProjectsPane *projectsPane();         // created on first use
    // The panes, in one table: the dock's object name, the command that
    // shows and hides it, where it goes the first time (size: width or
    // height in pixels, 0 = a quarter of the window's height) and its
    // getter, which creates it. Read by the getters, the start-up and
    // Show Me How.
    struct Pane {
        QString dock;
        QString command;
        Qt::DockWidgetArea area;
        int size;
        QDockWidget *(*get)(MainWindow *);
    };
    static const QList<Pane> &panes();
    // Scripts (tools/Scripts.h): filters run in the background; macros replay.
    void runScript(const Scripts::Script &script);
    void runMacro(const Scripts::Macro &macro);
    bool isScriptRunning() const;
    // Tools > Record Script / Stop Recording; finishRecording saves the
    // macro as <scripts>/Recorded/<name>.pnmacro and returns the path.
    void startRecording();
    QString finishRecording(const QString &name);
    bool isRecording() const { return m_recording; }
    // Edit > Use As Script: saves the document as a script; returns the path.
    QString useAsScript(EditorChild *e, const QString &name);
    Tags::Manager *tagsManager() const { return m_tagsManager; }
    // Runs ctags on `e` if its text or scheme changed (or `force`).
    void refreshTags(EditorChild *e, bool force = false);
    // Tags of `e`, running ctags and waiting for it if needed.
    QVector<Tags::Tag> currentTags(EditorChild *e);
    void jumpToTag(EditorChild *e, const Tags::Tag &tag);
    void gotoDefinition(EditorChild *e);
    void jumpToDialog(EditorChild *e);
    // Navigate Backward / Forward and Go to Last Edit (features/NavHistory):
    // the places the caret jumped between, across all document windows.
    Nav::History *navHistory() const { return m_nav; }
    // Where the caret was when the history last looked (tests wait for it).
    Nav::Location navSeenAt() const { return m_navAt; }
    void navigateBack();
    void navigateForward();
    void goToLastEdit();

    // Projects (PN's project groups / workspaces).
    Projects::Workspace *workspace() const { return m_workspace; }
    // Opens a .pnproj (added to the group) or a .ppg (replaces the group).
    bool openProjectFile(const QString &path);
    // New project file in `folder`; with a magic folder of that folder.
    Projects::Project *createProject(const QString &name, const QString &folder, bool magicFolder);
    // Asks to save modified projects (and the group); false if canceled.
    bool closeProjects();
    bool saveWorkspaceAs(const QString &file = QString());
    // Diff of two files (open documents as edited).
    void compareFiles(const QString &left, const QString &right);
    const Tools::Store &toolStore() const { return m_tools; }
    void setToolStore(const Tools::Store &store);   // saves and rebuilds the Tools menu
    QList<QAction *> toolActions() const { return m_toolActions; }
    // Runs a user tool for the active document. Returns the run (null if
    // canceled or not started).
    ToolRun *runTool(const Tools::Tool &tool);
    int runningTools() const;
    // MCP server: started, stopped or changed after Options > MCP Server.
    void updateMcp();
    Mcp::Server *mcpServer() const { return m_mcp; }
    QString mcpUrl() const;   // "" while not listening
    // "Show me how": highlights real UI elements step by step (Help > Show Me How...).
    Guidance::Guide *guide();
    // A Replace in Files done elsewhere (MCP): Search > Undo Replace in Files restores it.
    void recordReplaceInFiles(const FileReplace::Batch &batch);
    // The editor of an open file (path) or unsaved document (title), for Replace in Files.
    ScintillaEditBase *openDocumentEditor(const QString &file) const;
    // PN's startup question: extensions of Options > Integration that do
    // not open in PN-Qt (any more); offers to associate them again.
    // `force` (--checkassoc): ask even if "Do not ask again" was chosen.
    void checkAssociations(bool force);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    // How long status bar messages stay (ms), by what they say.
    static constexpr int kStatusBrief = 3000;     // done, as asked
    static constexpr int kStatusNote = 5000;      // why nothing happened
    static constexpr int kStatusWarning = 8000;   // something was refused or left unchanged
    static constexpr int kStatusError = 10000;    // an error to read

    using Fn = std::function<void()>;
    using EditorFn = std::function<void(EditorChild *)>;
    using SciFn = std::function<void(ScintillaEditBase *)>;

    // Command table
    QAction *cmd(const QString &id, const QString &text, const QList<QKeySequence> &keys, Fn fn);
    QAction *docCmd(const QString &id, const QString &text, const QList<QKeySequence> &keys, EditorFn fn);
    QAction *sciCmd(const QString &id, const QString &text, const QList<QKeySequence> &keys, SciFn fn);
    QAction *sciMsg(const QString &id, const QString &text, const QList<QKeySequence> &keys, unsigned msg);
    QAction *checkable(QAction *a);

    void createCommands();
    void createMenus();
    void createToolbar();
    void createEditorContextMenu();
    void createOverlayToolbar();
    void updateOverlayToolbar();

    EditorChild *addChild(EditorChild *child);
    void updateStatus();
    void updateCommandStates();
    void setCommandEnabled(const QString &id, bool enabled, const QString &reason);
    void updateToolTip(QAction *a);
    void updateDiffCommandStates();
    void updateSchemeMenu();
    void updateNewMenu();
    void updateWindowList();
    void updateRecentMenu();
    void updateSchemeCombo();
    void updateNightModeActions();
    void updateMdiBackground();
    void updateTabBar();   // visibility and position from the settings
    void preferenceChanged(const QString &id);
    // dropped: a file dropped on the window (Options > Confirmations).
    void openFilesAs(const QStringList &paths, bool dropped, std::optional<TextFile::Encoding> encoding = std::nullopt);
    bool reopenExisting(EditorChild *existing, bool dropped);
    void setViewOption(bool EditorChild::ViewOptions::*member, bool on);

    // File
    void openDialog();
    void saveAll();
    void revert(EditorChild *e);
    void showProperties(EditorChild *e);
    void addRecent(const QString &path);
    // Edit
    void gotoLineDialog(EditorChild *e);
    void switchHeader(EditorChild *e);
    void commentCommand(EditorChild *e, bool (*fn)(ScintillaEditBase *, const Scheme &));
    // Search
    void showFind(FindDialog::Mode mode);
    FindDialog *findDialog();
    void dialogFindNext();
    void dialogMarkAll();
    void dialogReplace();
    void dialogReplaceAll();
    void dialogFindInFiles();
    void dialogReplaceInFiles(bool withoutPreview);
    // Find/Replace in Files request from the dialog; false (with a message there) if incomplete.
    bool fileSearchRequest(FileSearch::Request &r);
    void replaceSelected(bool confirm);
    void undoReplaceInFiles();
    // Activates or opens `file` and selects from (line, column) to
    // (endLine, endColumn): 1-based lines, columns in UTF-16 units.
    void openAt(const QString &file, int line, int column, int endLine, int endColumn);
    void findAgain(bool backwards);
    void findCurrentWord(bool backwards);
    void quickFind(bool backwards, bool incremental);
    void toolbarFind();
    // Finds in the active document, or across all open documents.
    Search::Result find(const Search::Options &opt, bool allDocuments);
    void reportFind(Search::Result r, const QString &text);
    // Window
    void tile(Qt::Orientation orientation);
    void arrangeIcons();
    void arrangeNaturally();   // Window > Arrange Naturally (WindowArranger); again: next variant
    void applyArrangement();
    void createPanes(const QStringList &docks);   // panes by dock object name
    void closeAllOther();
    void exitDiscardingUnsaved();   // File > Exit and Discard Unsaved
    void about();
    // Tools (user tools, Output pane)
    void updateToolActions(bool force = false);
    void toolsDialog(const QString &group = QString());   // "" = the active scheme
    void registerOptionPages();
    void stopTools();
    void openOutputError(const Output::ErrorRef &ref);
    QString shortcutUser(const QKeySequence &seq) const;
    Tools::Context toolContext() const;
    // Diff
    void compareDialog();
    void compareWithSaved(EditorChild *e);   // Diff: the file on disk and the document as edited
    bool changeEncoding(EditorChild *e, TextFile::Encoding encoding);
    void pageSetup();
    void printDocument(EditorChild *e);
    void exportDocument(EditorChild *e, bool html);
    void copyAsRtf(EditorChild *e);
    void exportPatch(DiffWindow *d);

    QMdiArea *m_mdi;
    QStringList m_startPanes;   // panes to create after the first paint
    SessionManager *m_session = nullptr;
    bool m_discardOnExit = false;
    bool m_restoring = false;       // session restore in progress: no status updates (lazy loading)
    bool m_statusPending = false;   // a deferred updateStatus() is queued
    QuickFindBar *m_quickFind;
    DocumentTabStrip *m_tabStrip;   // m_tabs + PN's scroll/close buttons
    DocumentTabBar *m_tabs;
    bool m_checkingDisk = false;
    struct {
        QList<QPointer<QMdiSubWindow>> windows;
        QList<WindowArranger::Variant> variants;
        QList<QRect> applied;   // where the windows ended up
        int index = 0;
        QElapsedTimer timer;   // pressed again within a minute: next variant
    } m_arrange;
    QVBoxLayout *m_centralLayout = nullptr;
    QMenu *m_tabMenu = nullptr;
    FindDialog *m_findDialog = nullptr;   // created on first use
    FindResultsPane *m_findResults = nullptr;
    OutputPane *m_output = nullptr;
    QPointer<QDialog> m_optionsDialog;
    Prefs::Keymap *m_keymap = nullptr;
    ClipsPane *m_clips = nullptr;
    OpenFilesPane *m_openFiles = nullptr;
    FileBrowserPane *m_fileBrowser = nullptr;
    TagsPane *m_tagsPane = nullptr;
    class FocusMode *m_focusMode = nullptr;   // View > Focus Mode
    // MCP server (Options > MCP Server), started after the first paint.
    Guidance::Guide *m_guide = nullptr;   // created on first use
    Mcp::Server *m_mcp = nullptr;
    Mcp::HttpTransport *m_mcpHttp = nullptr;
    QLabel *m_mcpLabel = nullptr;
    QLabel *m_followLabel = nullptr;     // "Following" / "Following (paused)"
    QLabel *m_reloadLabel = nullptr;     // "Reloaded: n changes", links to a diff
    QTimer *m_reloadTimer = nullptr;
    QPointer<EditorChild> m_reloadEditor;
    QByteArray m_reloadBefore;
    class QFileSystemWatcher *m_diskWatcher = nullptr;   // open files (syncDiskWatch)
    QTimer *m_diskWatchSync = nullptr;
    QTimer *m_diskChanged = nullptr;
    QSet<QString> m_changedPaths;
    QString m_mcpError;
    MdiBackground::Cache m_background;     // Options > Fonts and Colors > Window Background
    QTimer *m_backgroundTimer = nullptr;   // re-render after a resize (debounced)
    QSize m_backgroundSize;                // the area the picture was made for
    QString m_backgroundError;
    ScriptsPane *m_scriptsPane = nullptr;
    Scripts::Runner *m_scriptRunner = nullptr;
    bool m_recording = false;
    Scripts::Macro m_macro;
    QPointer<EditorChild> m_recordingEditor;
    QLabel *m_recLabel = nullptr;
    void recordInto(EditorChild *e);
    void updateRecordingState();
    void newScript();
    Tags::Manager *m_tagsManager = nullptr;
    Nav::History *m_nav = nullptr;
    Nav::Location m_navAt;                 // the caret as the history last saw it
    QPointer<EditorChild> m_navEdited;     // its text changed since then
    bool m_navigating = false;             // Back/Forward is moving the caret: not a jump
    Nav::Location navLocation(EditorChild *e) const;
    void navNote(EditorChild *e);          // the caret of `e` may have moved
    void navGo(const Nav::Location &to);
    void updateNavCommands();
    QTimer *m_tagsTimer = nullptr;
    QString m_tagsUnavailable;              // why ctags cannot be used ("" = fine / not checked)
    QHash<QObject *, size_t> m_tagsSeen;    // text+scheme hash of the last ctags run
    void showActiveTags();
    void showAllFileTags();
    ProjectsPane *m_projects = nullptr;
    Projects::Workspace *m_workspace = nullptr;
    QMenu *m_recentProjectsMenu = nullptr;
    QMenu *m_sessionsMenu = nullptr;
    void updateRecentProjectsMenu();
    // Fills a recent-files menu from `list` (File > Recent Files, Recent
    // Projects): numbered entries; one that no longer exists is removed
    // with a message. Empty: grayed out with `emptyReason`, or hidden when
    // `mayHide` (classic.hideEmptyRecent).
    void fillRecentMenu(QMenu *menu, RecentFiles &list, const QString &iniKey, const QString &title,
                        const QString &emptyReason, bool mayHide, const std::function<void(const QString &)> &open,
                        const std::function<void()> &refresh);
    void addRecentProject(const QString &path);
    void newProjectDialog();
    void newProjectGroup();
    void openProjectDialog(bool workspaceOnly);
    bool askSaveProjects();
    void filesRenamed(const QString &from, const QString &to);
    QList<EditorChild *> projectEditors() const;   // open documents of the active project
    Tools::Store m_tools;
    QList<QAction *> m_toolActions;       // the current Tools menu entries
    QString m_toolActionsKey;             // scheme/project they were built for
    QMenu *m_toolsMenu = nullptr;
    QList<QPointer<ToolRun>> m_runs;
    FileReplace::Batch m_lastReplace;     // for Undo Replace in Files
    bool m_replaceBackups = false;
    bool m_replaceWithoutPreview = false;
    QHash<QString, QAction *> m_commands;
    QList<QAction *> m_docActions;        // enabled only with an active document
    QAction *m_toolbarSlot = nullptr;
    QMenu *m_newMenu = nullptr;
    QMenu *m_recentMenu = nullptr;
    QMenu *m_schemeMenu = nullptr;
    QMenu *m_windowMenu = nullptr;
    QAction *m_windowListSeparator = nullptr;
    QList<QAction *> m_windowListActions;
    QMenu *m_editorMenu = nullptr;
    QActionGroup *m_nightGroup = nullptr;
    QActionGroup *m_encodingGroup = nullptr;
    QActionGroup *m_eolGroup = nullptr;
    QToolBar *m_overlayBar = nullptr;
    QLabel *m_overlayTitle = nullptr;
    QSlider *m_overlaySlider = nullptr;
    QLabel *m_overlayValue = nullptr;
    QLabel *m_overlayCount = nullptr;
    QCheckBox *m_overlayColors = nullptr;
    QPointer<OverlaySession> m_trackedOverlay;
    QComboBox *m_schemeCombo = nullptr;
    QComboBox *m_findCombo = nullptr;
    QToolBar *m_toolbar = nullptr;   // the standard toolbar
    QHash<QString, QWidgetAction *> m_toolbarWidgets;   // New button, scheme box, find box
    QLabel *m_posLabel;
    QLabel *m_schemeLabel;
    QLabel *m_encodingLabel;
    QLabel *m_eolLabel;
    QLabel *m_modLabel = nullptr;   // PN: "Modified"
    QLabel *m_insLabel = nullptr;   // INS / OVR
    QLabel *m_charLabel = nullptr;   // the character at the caret: U+00E9
    QLabel *m_selLabel = nullptr;   // selection length (left, under messages)
    QString m_lastDir;
    RecentFiles m_recent;
    RecentFiles m_recentProjects;
    Search::Options m_lastSearch;
    bool m_lastSearchAllDocs = false;
    bool m_lastSearchProject = false;   // with m_lastSearchAllDocs: only the project's documents
    QList<EditorChild *> scopeEditors(FindDialog::Scope scope) const;
};
