#pragma once

#include "editor/TextFile.h"
#include "tools/Output.h"

#include <QList>
#include <QMdiSubWindow>
#include <QPointer>
#include <QString>

#include <functional>
#include <future>
#include <optional>

struct ClipContext;
namespace TextClips { struct Clip; }
class CommandBar;
class MiniToolBar;
class OutputView;
class OverlaySession;
class FollowSession;
class QJsonObject;
class QMenu;
class QSplitter;
class ByteView;
class ScintillaEditBase;
struct Scheme;

// One document window in the MDI area: the file it came from (path,
// encoding, line endings, scheme) and one or two Scintilla views of it
// (Window > Split Horizontal / Split Vertical).
class QTimer;
class EditorChild : public QMdiSubWindow {
    Q_OBJECT
public:
    // Per-window view toggles from PN's View menu.
    struct ViewOptions {
        bool lineNumbers = true;
        bool whitespace = false;
        bool eolMarkers = false;
        bool wordWrap = false;
        bool highlighting = true;
    };

    explicit EditorChild(QWidget *parent = nullptr);
    ~EditorChild() override;

    // The view with focus (or the last one that had it). Commands go here.
    // Both load the text first if it is still pending (session restore).
    ScintillaEditBase *editor()
    {
        if (m_pendingLoad)   // the check inline: editor() is called often
            ensureLoaded();
        return m_active;
    }
    const QList<ScintillaEditBase *> &views()
    {
        if (m_pendingLoad)   // the check inline: editor() is called often
            ensureLoaded();
        return m_views;
    }

    // Lazy loading (session restore): the window exists, its text is
    // loaded on first use (activation, or anything asking for the editor).
    // `modified` is what isModified() says until then.
    void setPendingLoad(std::function<void(EditorChild *)> load, bool modified);
    bool isPending() const { return bool(m_pendingLoad); }
    // State getters call this, so a pending document answers as loaded.
    void loadIfPending()
    {
        if (m_pendingLoad)
            ensureLoaded();
    }
    void ensureLoaded();

    // Loads a file; picks the scheme from the file name.
    // `encoding`: decode as this instead of detecting (File > Open).
    bool load(const QString &path, QString *error, std::optional<TextFile::Encoding> encoding = std::nullopt);
    // Reloads from disk, keeping the scheme. Undo history is lost.
    bool revert(QString *error);
    // Writes to path, keeping encoding and line endings. On success the
    // document belongs to path and is unmodified.
    bool saveTo(const QString &path, QString *error);
    // File > Save / Save As with dialogs and error messages.
    // Return false if the user canceled or saving failed.
    bool save();
    bool saveAs();

    QString filePath() const { return m_path; }
    // The file was renamed or moved on disk (Projects pane): follow it.
    void setFilePath(const QString &path);
    bool isUntitled() const { return m_path.isEmpty(); }
    QString displayName() const;   // file name or "<new N>"
    bool isModified() const;

    // Stored by name: schemes are reloaded when their files change.
    QString schemeName() const { return m_schemeName; }
    const Scheme *scheme() const;
    void setScheme(const QString &name);

    TextFile::Encoding encoding() const { return m_encoding; }
    void setEncoding(TextFile::Encoding enc);   // takes effect on next save
    TextFile::Eol eol() const { return m_eol; }
    void setEol(TextFile::Eol eol, bool convertExisting);
    int tabWidth();
    void setTabWidth(int width);   // this document only (File > Properties)

    bool isReadOnly();
    void setReadOnly(bool on);       // File > Write protect

    bool useTabs();
    void setUseTabs(bool on);        // Tools > Use Tabs

    ViewOptions viewOptions() { loadIfPending(); return m_viewOptions; }
    void setViewOptions(const ViewOptions &opt);

    // Window > Split Horizontal (views above each other) / Split Vertical
    // (side by side). As in PN, splits nest: a split window splits its
    // active view again.
    void split(Qt::Orientation dividerOrientation);
    bool isSplit() { loadIfPending(); return m_views.size() > 1; }
    void closeView();                // Window > Close View

    // Window overlay (PN-Qt addition, see OverlaySession): transparency of
    // the whole window, 0 (opaque) .. 90 %.
    int transparency() const { return m_transparency; }
    void setTransparency(int percent);
    OverlaySession *overlaySession() const;
    void setOverlaySession(OverlaySession *session);   // called by OverlaySession
    EditorChild *overlayPartner() const;
    void stopOverlay();
    // "Overlay on" entries for the other windows.
    void fillOverlayMenu(QMenu *menu);

    // View > Individual Output (Shift+F8): this window's own tool output,
    // below the text. Created on first use.
    OutputView *individualOutput(bool create);
    bool individualOutputVisible();
    void setIndividualOutputVisible(bool on);

    // View > Minimap (PN-Qt addition): a minimap beside every view of this
    // window. New windows follow the "view/minimap" setting.
    bool minimapVisible() { loadIfPending(); return m_minimap; }
    void setMinimapVisible(bool on);
    // View > Byte View (docs/hex-view.md): the file's bytes below the text.
    bool byteViewVisible() const;
    void setByteViewVisible(bool on);
    ByteView *byteView() const;

    // View > Follow File (docs/follow-mode.md, FollowSession): a live view
    // of the growing file; read-only while on. Off loads the whole file
    // again. Only for documents with a file.
    bool isFollowing() const { return m_follow != nullptr; }
    FollowSession *followSession() const { return m_follow; }
    void setFollowing(bool on);
    // The text views (without bars), for widgets floating over them.
    QWidget *textArea() const;
    // A bar above the text (follow bar); below the info bar.
    void insertTopBar(QWidget *bar);

    // Session restore (docs/session-restore.md): everything about the
    // window except its text: scheme, encoding, line endings, read-only,
    // view options, minimap, transparency, splits, and per view caret,
    // selections, scroll position and zoom; folds and bookmarks.
    QJsonObject sessionState() const;
    // Applies a state from sessionState() after the text is in place.
    // Positions beyond the end of the text are clamped.
    void applySessionState(const QJsonObject &state);
    // The file on disk when the document was loaded or last saved (for
    // "changed on disk since your edits"): size, modification time, SHA-1.
    struct DiskState {
        qint64 size = -1;
        qint64 mtime = 0;   // ms since epoch
        QByteArray sha1;    // hex
        bool isValid() const { return size >= 0; }
    };
    // The checksum of a large file is computed in the background after
    // loading or saving; asking for the state waits for it if needed.
    DiskState diskState() const
    {
        takeChecksum();
        return m_diskState;
    }
    void setDiskState(const DiskState &state)
    {
        m_checksum = {};
        m_diskState = state;
    }
    static DiskState diskStateOf(const QString &path);   // the file as it is now
    // Whether the file's text differs from `base`: another size is another
    // text (no need to read it), the same size and time is the same text;
    // otherwise the checksums decide (no checksum in `base`: changed).
    static bool changedOnDisk(const QString &path, const DiskState &base);
    // Files above `large` bytes open without syntax highlighting, files
    // above `max` are refused (32 MB and 1 GB; the tests set small ones).
    static void setFileSizeLimits(qint64 large, qint64 max);
    // Replaces the text with unsaved text from a session: the document
    // counts as modified (undo goes back to what was loaded).
    void restoreUnsavedText(const QByteArray &utf8);
    // A bar above the text with a message and buttons (session restore:
    // "changed on disk since your edits", "file not found").
    struct InfoAction {
        QString text;
        QString toolTip;
        std::function<void()> run;
    };
    void showInfoBar(const QString &text, const QList<InfoAction> &actions);
    void hideInfoBar();
    bool infoBarVisible() const;
    QString infoBarText() const;
    QWidget *infoBar() const { return m_infoBar; }
    // PN's CheckAge (on activation and after tools): the file changed
    // outside -> "File Changed" (reload? / do not check this file again);
    // gone -> status message, the text counts as modified; its read-only
    // attribute changed -> write protection follows (unless Options >
    // General allows editing read-only files). With `mayAsk` false (a
    // window in the background) a change that needs the question is left
    // for when the window is activated; a reload without asking (option)
    // still happens.
    void checkDisk(bool mayAsk = true);
    // Esc in the text when nothing in the editor wants it (after hiding
    // the individual output): returns true if it did something.
    void setEscapeHandler(std::function<bool()> handler) { m_escapeHandler = std::move(handler); }
    // Replaces the text with the file as it is on disk, as one undo step
    // (undo brings the unsaved text back); the document is then unmodified.
    bool loadDiskVersion(QString *error);
    // A placeholder for a file that is missing or unreachable: no text,
    // write-protected, grayed tab; the path is kept.
    void setMissing(bool on);
    bool isMissing() const { return m_missing; }

    // Grows with every change of the text (session autosave: what to write).
    quint64 contentVersion() const { return m_contentVersion; }
    // Quitting with the session keeping unsaved text: close without asking.
    void setSkipSavePrompt(bool on) { m_skipSavePrompt = on; }
    int untitledNumber() const { return m_untitledNumber; }
    void setUntitledNumber(int n);   // "<new n>"; later new windows count on from it

    // Re-applies scheme and theme; recomputes margin widths.
    void applyStyles();
    void refreshMargins() { updateAllMargins(true); }
    // Margin widths this window needs on its own (line numbers, bookmarks).
    QPair<int, int> neededMarginWidths(ScintillaEditBase *sci) const;

    // Line/column (1-based) of the caret in the active view.
    int caretLine() const;
    int caretColumn() const;

    // Text clips (PN). Tab after a clip shortcut expands it (only at the end
    // of a word, no selection); returns true if a clip was inserted.
    bool expandClipAtCaret();
    // Edit > Insert Text Clip: the clip whose shortcut is the word at the
    // caret, else a list of all clips of the scheme to pick from.
    void insertClipCommand();
    // Inserts a clip in place of the selection (Text Clips pane).
    void insertClip(const TextClips::Clip &clip);
    // What clip variables refer to; MainWindow adds the project part.
    ClipContext clipContext() const;
    static void setClipContextHook(std::function<void(ClipContext *)> hook);
    // Extra autocomplete words for this document (tag names); MainWindow sets it.
    static void setAutocompleteWordsHook(std::function<QStringList(const EditorChild *)> hook);
    // Tools > Record Script: Scintilla records editing in every view and
    // reports it through macroRecorded().
    void setRecording(bool on);
    bool isRecording() const { return m_recording; }
    // PN's mini editor toolbar at the bottom (Options > Interface).
    MiniToolBar *miniToolBar() const { return m_miniBar; }
    // PN's command bar (created on first use or when the option is on).
    CommandBar *commandBar();
    // Alt+X: shows the bar (also with the option off) and focuses it.
    void activateCommandBar();
    // Edit > Autocomplete with the Options > Autocomplete settings.
    bool showAutocomplete(ScintillaEditBase *sci);

    // Asks to save if modified. Returns false if the user canceled.
    bool maybeSave();

signals:
    // A line from the command bar (MainWindow::runCommandLine runs it).
    void commandLineEntered(const QString &line);
    // Title, modified flag, caret, scheme, encoding or view options changed.
    void stateChanged();
    // The caret or the text of the active view changed (Scintilla's
    // updateUi: comes when the editor is idle, not for every step).
    void caretMoved();
    // `length` bytes were inserted at (or deleted from) byte position `pos`
    // on `line`; linesAdded is negative for a deletion.
    void textChanged(qint64 pos, qint64 line, qint64 length, qint64 linesAdded, bool inserted);
    // The document was saved under a (possibly new) path.
    void saved(const QString &path);
    // Right-click in a view; global position.
    void contextMenuRequested(const QPoint &globalPos);
    // A recordable Scintilla message while recording (lParam may point to
    // text that is only valid during the call).
    void macroRecorded(int message, qint64 wParam, qint64 lParam);
    // A file position clicked in the individual output.
    void outputErrorActivated(const Output::ErrorRef &ref);
    // For the main window's status bar.
    void statusMessage(const QString &text);
    // A mini toolbar button: run this command for this window.
    void commandRequested(const QString &id);
    // The text was replaced by the file on disk (only the lines that
    // differ): `before` is the old text, for "show what changed".
    void reloaded(const QByteArray &before, int changes, int added, int removed);
    // File Changed > Compare: the file on disk against the text.
    void compareWithDiskRequested();

protected:
    void closeEvent(QCloseEvent *event) override;
    void moveEvent(QMoveEvent *event) override;
    void paintEvent(QPaintEvent *event) override;   // a pending window that becomes visible loads
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    static bool readWhole(const QString &path, QByteArray *raw, QString *error);
    // The file is `bytes` now (just read or written): size, time and checksum.
    void rememberDiskState(const QByteArray &bytes);
    void takeChecksum() const;   // waits for a background checksum
    static qint64 s_largeFileBytes;
    static qint64 s_maxFileBytes;
    ScintillaEditBase *createView(QSplitter *into = nullptr);
    QJsonObject splitLayout(QWidget *w) const;            // session: the split tree
    void buildSplit(const QJsonObject &node, QSplitter *into, QHash<int, ScintillaEditBase *> *views);
    void insertClipRange(const TextClips::Clip &clip, sptr_t start, sptr_t end);
    void setupView(ScintillaEditBase *sci);
    void applyViewOptions(ScintillaEditBase *sci);
    // Options > Editing / Visual Help, after the theme (applyStyles).
    void applyPreferences(ScintillaEditBase *sci);
    void preferenceChanged(const QString &id);
    void charAdded(ScintillaEditBase *sci, int ch);   // auto-indent, autocomplete, closing tags
    void autoIndent(ScintillaEditBase *sci, int ch);  // Enter and "}" (Options > Editing)
    void updateTitle();
    void updateMargins(ScintillaEditBase *sci, bool force = false);
    void updateAllMargins(bool force = false);
    void braceMatch(ScintillaEditBase *sci);
    void setActiveView(ScintillaEditBase *sci);
    void setupSystemMenu();
    void updateMiniToolBar();

    QSplitter *m_outer;      // text views above, individual output below
    QSplitter *m_splitter;   // the text views (Window > Split)
    OutputView *m_output = nullptr;
    QList<ScintillaEditBase *> m_views;
    ScintillaEditBase *m_active = nullptr;
    QString m_path;
    QString m_schemeName;
    bool m_recording = false;
    TextFile::Encoding m_encoding = TextFile::Encoding::Utf8;
    // The encoding the user chose when opening the file (File > Open,
    // Reinterpret As): reading the file again keeps it, it is not guessed anew.
    std::optional<TextFile::Encoding> m_chosenEncoding;
    // A UTF-16 file with an odd number of bytes: its last byte, which is not
    // in the text and which saving leaves out (asked first); else -1.
    int m_oddByte = -1;
    TextFile::Eol m_eol = TextFile::platformEol();
    ViewOptions m_viewOptions;
    int m_untitledNumber = 0;
    int m_transparency = 0;
    bool m_minimap = false;
    QPointer<ByteView> m_byteView;
    bool m_smartStart = true;   // still watching the first characters typed (PN SmartStart)
    // SmartStart: picks the scheme from the start of the text; true if it did.
    bool smartStartScan();
    bool m_skipSavePrompt = false;
    bool m_missing = false;
    std::function<void(EditorChild *)> m_pendingLoad;
    bool m_pendingModified = false;
    QWidget *m_infoBar = nullptr;
    QWidget *m_box = nullptr;   // info bar + m_outer + mini toolbar
    MiniToolBar *m_miniBar = nullptr;
    CommandBar *m_commandBar = nullptr;
    quint64 m_contentVersion = 0;
    mutable DiskState m_diskState;
    mutable std::shared_future<QByteArray> m_checksum;   // still being computed
    bool m_ignoreDiskChanges = false;   // "Do not check for updates to this file"
    bool m_missingNoticed = false;
    int m_diskWritable = -1;            // last seen; -1 = not yet
    bool m_checkingDisk = false;
    std::function<bool()> m_escapeHandler;
    QPointer<OverlaySession> m_session;
    FollowSession *m_follow = nullptr;
    bool m_readOnlyBeforeFollow = false;
};
