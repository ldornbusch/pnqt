#pragma once

#include "editor/TextFile.h"

#include <QByteArray>
#include <QDateTime>
#include <QLabel>
#include <QToolButton>
#include <QObject>
#include <QPointer>

#include <memory>

class EditorChild;
class QFileSystemWatcher;
class QLineEdit;
class QTimer;
class ScintillaEditBase;

// View > Follow File (docs/follow-mode.md): a live view of a growing file,
// `tail -f` in the editor. Watches the file (notification plus polling for
// network and container mounts), reads only the new bytes and appends them;
// an unfinished last line is completed in place. New lines fade in (Fade).
// While following, the document is read-only and not saved; turning Follow
// off loads the whole file again.
//
// The view keeps scrolling while it shows the end; scrolled up, it stays and
// a marker at the bottom counts the new lines ("▼ 23 new lines": click or End
// to jump down). Pause (the Pause key or the bar's button) keeps reading but
// holds the lines back until Resume. A file that shrinks, is replaced
// (log rotation) or deleted gets a separator line and is read again from its
// start; options: clear instead of the separator, start with the last N
// lines, at most N lines in the window.
class FollowSession : public QObject {
    Q_OBJECT
public:
    explicit FollowSession(EditorChild *editor);   // loads the start and begins following
    ~FollowSession() override;

    EditorChild *editor() const { return m_editor; }
    bool isPaused() const { return m_paused; }
    void setPaused(bool on);
    // Lines that came in below the visible part (or while paused).
    int newLines() const { return m_newLines; }
    void jumpToEnd();
    // Reads what is new now (the timer and the watcher call it).
    void poll();
    qint64 offset() const { return m_offset; }
    // The follow bar above the text and the marker over it.
    QWidget *bar() const { return m_bar; }
    QToolButton *marker() const { return m_marker; }

signals:
    void stateChanged();   // paused, new lines

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void start();
    void append(const QByteArray &utf8);
    void separator(const QString &what);
    void capLines();
    void updateMarker();
    bool viewAtEnd(ScintillaEditBase *sci) const;
    QByteArray fileId() const;
    QString eolString() const;
    void insertAtEnd(const QByteArray &utf8);

    QPointer<EditorChild> m_editor;
    QString m_path;
    std::unique_ptr<TextFile::StreamDecoder> m_decoder;
    qint64 m_offset = 0;
    QByteArray m_id;        // which file (inode): replaced by rotation?
    bool m_gone = false;    // deleted, waiting for it to come back
    bool m_paused = false;
    QByteArray m_held;      // read while paused
    int m_newLines = 0;
    bool m_hasNote = false; // first line: "earlier lines not shown"
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_timer = nullptr;
    // Children of the window's widgets: may go first when the window closes.
    QPointer<QWidget> m_bar;
    QPointer<QLabel> m_label;
    QPointer<QToolButton> m_pause;
    QPointer<QToolButton> m_marker;
};
