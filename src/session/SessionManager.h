#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>

class EditorChild;
class MainWindow;
class QMdiSubWindow;

// Session restore (docs/session-restore.md): saves the main window, the
// MDI layout and every document's state to <config>/sessions/<name>/ and
// brings them back on the next start.
class SessionManager : public QObject {
    Q_OBJECT
public:
    explicit SessionManager(MainWindow *window);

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

    // A stable id for a window within the session.
    static QString windowId(QMdiSubWindow *w);

private:
    QJsonObject captureWindow(QMdiSubWindow *w);
    QMdiSubWindow *restoreWindow(const QJsonObject &w, const QHash<QString, EditorChild *> &documents);
    EditorChild *restoreDocument(const QJsonObject &w);
    void restoreProjects(const QJsonObject &projects);
    QJsonObject captureProjects() const;

    MainWindow *m_window;
    QString m_name;
    QHash<QString, QByteArray> m_buffers;   // file name -> bytes, filled by capture()
    int m_restoredUnsaved = 0;
    Unsaved m_unsaved = Unsaved::Keep;   // during capture()
};
