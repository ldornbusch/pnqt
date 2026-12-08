#pragma once

#include "editor/TextFile.h"
#include "features/HighlightPatterns.h"

#include <QByteArray>
#include <QDateTime>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <QToolButton>
#include <QObject>
#include <QPointer>

#include <memory>

class EditorChild;
class QFile;
class QFileSystemWatcher;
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
    // Filter (the bar's field): only matching lines are shown (the others
    // are hidden, not removed); plain text, or a regular expression with
    // the .* button; case is ignored. Empty: all lines.
    void setFilter(const QString &text, bool regex = false);
    int shownLines() const { return m_shownLines; }
    // Highlight patterns of this file (saved per path).
    QList<HighlightPatterns::Pattern> patterns() const { return m_patterns; }
    void setPatterns(const QList<HighlightPatterns::Pattern> &patterns);
    void editPatterns();   // the Highlights... dialog

signals:
    void stateChanged();   // paused, new lines

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void start();
    void append(const QByteArray &utf8);
    void append(const QByteArray &utf8, bool note);
    // A line of our own (marked FollowNoteMarker): always shown, never counted.
    void addNote(const QString &text);
    void separator(const QString &what);
    bool isNote(int line) const;
    void trimHeld();
    // The file being read (Unix: kept open, so the lines written to it just
    // before it is renamed away or deleted can still be read).
    bool openFile();
    void readRest();
    void capLines();
    void updateMarker();
    bool viewAtEnd(ScintillaEditBase *sci) const;
    QByteArray fileId() const;
    QString eolString() const;
    void insertAtEnd(const QByteArray &utf8);
    // Hides the lines from firstLine on that don't match; returns how many match.
    int applyFilter(int firstLine);
    bool lineMatches(const QString &line) const;
    void updateCount();

    QPointer<EditorChild> m_editor;
    QString m_path;
    std::unique_ptr<TextFile::StreamDecoder> m_decoder;
    qint64 m_offset = 0;
    QByteArray m_id;        // which file (inode): replaced by rotation?
    bool m_gone = false;    // deleted, waiting for it to come back
    bool m_paused = false;
    struct Held {
        QByteArray text;
        bool note = false;
    };
    QList<Held> m_held;     // read while paused
    int m_heldLines = 0;
    int m_heldDropped = 0;  // held lines dropped (at most follow.maxLines are held)
    std::unique_ptr<QFile> m_file;
    int m_newLines = 0;
    bool m_hasNote = false; // first line: "earlier lines not shown"
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_timer = nullptr;
    // Children of the window's widgets: may go first when the window closes.
    QPointer<QWidget> m_bar;
    QPointer<QLabel> m_label;
    QPointer<QToolButton> m_pause;
    QPointer<QToolButton> m_marker;
    QPointer<QLineEdit> m_filterEdit;
    QPointer<QToolButton> m_regexButton;
    QPointer<QLabel> m_count;
    QString m_filter;
    bool m_filterRegex = false;
    QRegularExpression m_filterRe;
    int m_shownLines = 0;
    QList<HighlightPatterns::Pattern> m_patterns;
};
