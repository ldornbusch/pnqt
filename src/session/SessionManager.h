#pragma once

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

    // Everything to save, as JSON.
    QJsonObject capture();
    // Saves the session now.
    bool save(QString *error = nullptr);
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
};
