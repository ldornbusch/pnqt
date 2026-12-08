#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>

// Navigate Backward / Forward (PN issue #211, as in Visual Studio): the
// places the caret jumped from and to, across all document windows, plus
// the places that were edited (Go to Last Edit).
//
// The history only knows documents as objects and places as byte position
// + line; MainWindow feeds it (caret moves, edits, window switches, closed
// windows) and does the jumping.
namespace Nav {

struct Location {
    QObject *doc = nullptr;
    qint64 pos = 0;
    qint64 line = 0;
    bool isValid() const { return doc != nullptr; }
};

class History : public QObject {
    Q_OBJECT
public:
    // Places this many lines apart (or less) in one document are one place.
    static constexpr int kNear = 5;
    static constexpr int kMaxEntries = 100;
    static constexpr int kMaxEdits = 20;

    explicit History(QObject *parent = nullptr);

    // ("near" is a macro in the Windows headers.)
    static bool nearby(const Location &a, const Location &b);

    // The caret went from `from` to `to` (also: to another window). Ordinary
    // movement (both near each other) is not recorded. A place the caret
    // only passed through (left again within transitMs, nothing edited:
    // held Page Down, a window switch followed by the jump in it) is
    // replaced by the next one.
    void jump(const Location &from, const Location &to);
    // Text was changed at `at`.
    void edited(const Location &at);

    // `current`: where the caret is now. Back from a place that is not in
    // the history yet stores it first, so Forward comes back to it.
    bool canGoBack(const Location &current) const;
    bool canGoForward() const;
    Location back(const Location &current);   // invalid: nowhere to go
    Location forward();
    // The latest edit; from there, the one before (round and round).
    Location lastEdit(const Location &current) const;
    bool hasEdits() const { return !m_edits.isEmpty(); }

    // Keeps the places where they are in the text: `length` bytes were
    // inserted at (or deleted from) `pos`, which is on `line`; linesAdded
    // is negative for a deletion.
    void textChanged(QObject *doc, qint64 pos, qint64 line, qint64 length, qint64 linesAdded, bool inserted);
    // The window was closed: its places are gone.
    void closed(QObject *doc);
    void clear();

    void setTransitMs(int ms) { m_transitMs = ms; }
    QList<Location> entries() const;
    int index() const { return m_index; }

signals:
    void changed();

private:
    struct Entry {
        Location at;
        qint64 landed = -1;   // when a jump ended here; -1: something was done here
    };
    bool passingThrough(const Entry &e) const;
    void tidy();

    QList<Entry> m_entries;
    int m_index = -1;
    QList<Location> m_edits;
    QElapsedTimer m_clock;
    int m_transitMs = 400;
};

}   // namespace Nav
