#pragma once

#include <QHash>
#include <QSet>
#include <QStringList>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>

class EditorChild;
class MainWindow;
class QMdiSubWindow;
class QThread;
class QTimer;

// Session restore (docs/session-restore.md): saves the main window, the
// MDI layout and every document's state to <config>/sessions/<name>/ and
// brings them back on the next start.
class SessionManager : public QObject {
    Q_OBJECT
public:
    explicit SessionManager(MainWindow *window);
    ~SessionManager() override;

    // Startup: takes the session's lock (another PN-Qt using it: no
    // session), detects a crash (lock left behind), restores it and starts
    // the periodic autosave. Returns the number of documents restored.
    int start(const QString &name);
    // Clean exit: stops autosaving, waits for a write in progress, unlocks.
    void finish();
    // The last start() found the lock of a run that did not exit cleanly.
    bool recoveredAfterCrash() const { return m_crashed; }
    // Periodic save (Options > General > Session > Autosave), for tests.
    void autosave();
    void waitForWriter();
    int autosaveCount() const { return m_autosaves; }

    // Named sessions (File > Sessions). saveAs: saves the current state
    // as `name` and continues in it. open: saves the current session,
    // closes everything (no prompts: it is all in the saved session) and
    // restores `name`. close: the same, but continues without a session
    // (nothing is saved until Save Session As/Open Session); the session
    // files are kept. All return false with `error` set if not possible.
    bool saveAs(const QString &name, QString *error = nullptr);
    bool open(const QString &name, QString *error = nullptr);
    bool close(QString *error = nullptr);
    // The last open() or close() failed because the user said Cancel (to
    // saving a project): nothing to report.
    bool wasCancelled() const { return m_cancelled; }
    // Most recent first (pnqt.ini sessions/recent).
    static QStringList recent();
    // --new-session: no restore, but saves to `name` from now on.
    bool startEmpty(const QString &name);

    // The session this window saves to ("default"; empty: none).
    QString name() const { return m_name; }
    void setName(const QString &name) { m_name = name; }

    // What happens to unsaved text when saving the session.
    enum class Unsaved {
        Keep,      // stored in buffers/ (hot exit, autosave)
        Discard,   // not stored: modified files come back as on disk, new documents are dropped
    };
    // Everything to save, as JSON; buffer files to write go to m_buffers.
    QJsonObject capture(Unsaved unsaved = Unsaved::Keep);
    // Saves the session now (buffers first, then session.json; buffer
    // files no longer used are deleted).
    bool save(QString *error = nullptr, Unsaved unsaved = Unsaved::Keep);
    // Documents restored with unsaved text by the last restore().
    int restoredUnsaved() const { return m_restoredUnsaved; }
    // Opens the windows of a session (adds to what is open). Returns the
    // number of documents restored.
    int restore(const QJsonObject &json);
    // Reads and restores session `name` (with migration from pnqt.ini for
    // the default session); 0 if there is none.
    int load(const QString &name);

    // Clean documents are restored without their text, which loads when the
    // window is first shown or used (on by default; off for tests).
    void setLazy(bool on) { m_lazy = on; }

    // A stable id for a window within the session.
    static QString windowId(QMdiSubWindow *w);

    // A placeholder for a missing file: loads it from `path` (Locate...,
    // or the same path once it is back) with the saved window state.
    bool loadMissing(EditorChild *e, const QString &path);

private:
    bool closeAllWindows(QString *error);
    void forgetWritten();
    static void addRecent(const QString &name);
    void offerConflict(EditorChild *e);
    EditorChild *restoreMissing(const QString &path, const QJsonObject &state);
    void retryMissing(QMdiSubWindow *w);
    QJsonObject captureWindow(QMdiSubWindow *w);
    QMdiSubWindow *restoreWindow(const QJsonObject &w, const QHash<QString, EditorChild *> &documents);
    EditorChild *restoreDocument(const QJsonObject &w);
    void restoreProjects(const QJsonObject &projects);
    QJsonObject captureProjects() const;

    // One save: what to write where (copied for the background thread).
    struct WriteJob {
        QString name;
        QHash<QString, QByteArray> buffers;
        QHash<QString, quint64> versions;
        QSet<QString> referenced;
        QJsonObject json;
    };
    static bool writeJob(const WriteJob &job, QString *error);
    void written(const WriteJob &job);
    void updateAutosaveInterval();

    MainWindow *m_window;
    bool m_cancelled = false;
    QString m_name;
    QTimer *m_autosaveTimer;
    QThread *m_writer = nullptr;
    QByteArray m_lastJson;                  // what was written last (unchanged: no write)
    QHash<QString, quint64> m_written;      // buffer file -> content version on disk
    QHash<QString, quint64> m_versions;     // filled by capture(): versions of m_buffers
    QSet<QString> m_referenced;             // filled by capture(): buffer files in use
    QSet<QString> m_largeNoted;             // large documents already mentioned
    QStringList m_notes;                    // status bar notes from capture()
    bool m_periodic = false;                // capture() for an autosave
    bool m_crashed = false;
    bool m_lazy = true;
    int m_autosaves = 0;
    QHash<QString, QByteArray> m_buffers;   // file name -> bytes, filled by capture()
    int m_restoredUnsaved = 0;
    Unsaved m_unsaved = Unsaved::Keep;   // during capture()
};
