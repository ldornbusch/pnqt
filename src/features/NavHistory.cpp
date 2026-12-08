#include "features/NavHistory.h"

#include <algorithm>
#include <cstdlib>

namespace Nav {

History::History(QObject *parent) : QObject(parent)
{
    m_clock.start();
}

bool History::nearby(const Location &a, const Location &b)
{
    return a.doc == b.doc && std::llabs(a.line - b.line) <= kNear;
}

bool History::passingThrough(const Entry &e) const
{
    return e.landed >= 0 && m_clock.elapsed() - e.landed < m_transitMs;
}

QList<Location> History::entries() const
{
    QList<Location> out;
    for (const Entry &e : m_entries)
        out << e.at;
    return out;
}

void History::jump(const Location &from, const Location &to)
{
    if (!to.isValid() || (from.isValid() && nearby(from, to)))
        return;
    // Where the caret left from: the current entry, or a new one after it.
    if (from.isValid()) {
        if (m_index >= 0 && nearby(m_entries[m_index].at, from)) {
            m_entries[m_index].at = from;
        } else {
            m_entries.erase(m_entries.begin() + (m_index + 1), m_entries.end());
            m_entries.append({from, -1});
            m_index = int(m_entries.size()) - 1;
        }
    }
    m_entries.erase(m_entries.begin() + (m_index + 1), m_entries.end());
    const Entry landing{to, m_clock.elapsed()};
    if (m_index >= 0 && passingThrough(m_entries[m_index])) {
        m_entries[m_index] = landing;
    } else {
        m_entries.append(landing);
        m_index = int(m_entries.size()) - 1;
    }
    tidy();
    emit changed();
}

void History::edited(const Location &at)
{
    if (!at.isValid())
        return;
    if (m_index >= 0 && nearby(m_entries[m_index].at, at)) {
        m_entries[m_index] = {at, -1};
    } else {
        m_entries.erase(m_entries.begin() + (m_index + 1), m_entries.end());
        m_entries.append({at, -1});
        m_index = int(m_entries.size()) - 1;
    }
    if (!m_edits.isEmpty() && nearby(m_edits.last(), at)) {
        m_edits.last() = at;
    } else {
        // An older edit at the same place moves to the end.
        for (int i = int(m_edits.size()) - 1; i >= 0; --i)
            if (nearby(m_edits[i], at))
                m_edits.removeAt(i);
        m_edits.append(at);
        while (m_edits.size() > kMaxEdits)
            m_edits.removeFirst();
    }
    tidy();
    emit changed();
}

bool History::canGoBack(const Location &current) const
{
    // From a window that has no place of its own (a Diff window): back to
    // the latest one.
    if (!current.isValid())
        return m_index >= 0;
    if (m_index > 0)
        return true;
    return m_index == 0 && m_entries.size() == 1 && current.isValid() && !nearby(m_entries[0].at, current);
}

bool History::canGoForward() const
{
    return m_index >= 0 && m_index < int(m_entries.size()) - 1;
}

Location History::back(const Location &current)
{
    if (!canGoBack(current))
        return {};
    if (!current.isValid()) {
        m_entries[m_index].landed = -1;
        emit changed();
        return m_entries[m_index].at;
    }
    const bool atEnd = m_index == int(m_entries.size()) - 1;
    if (atEnd && current.isValid() && !nearby(m_entries[m_index].at, current)) {
        // The caret wandered away from the last entry: keep where it is now.
        m_entries.append({current, -1});
    } else {
        if (current.isValid() && nearby(m_entries[m_index].at, current))
            m_entries[m_index].at = current;
        --m_index;
    }
    m_entries[m_index].landed = -1;
    emit changed();
    return m_entries[m_index].at;
}

Location History::forward()
{
    if (!canGoForward())
        return {};
    ++m_index;
    m_entries[m_index].landed = -1;
    emit changed();
    return m_entries[m_index].at;
}

Location History::lastEdit(const Location &current) const
{
    if (m_edits.isEmpty())
        return {};
    if (!current.isValid())
        return m_edits.last();
    const int count = int(m_edits.size());
    for (int i = count - 1; i >= 0; --i) {
        if (!nearby(m_edits[i], current))
            continue;
        // From here to the one before, round and round, passing over
        // edits that lie on this same place (text deleted between two
        // edits brings them together): else every press would stay here.
        for (int step = 1; step < count; ++step) {
            const Location &before = m_edits[(i - step + count) % count];
            if (!nearby(before, current))
                return before;
        }
        return m_edits[i];
    }
    return m_edits.last();
}

void History::textChanged(QObject *doc, qint64 pos, qint64 line, qint64 length, qint64 linesAdded, bool inserted)
{
    auto move = [&](Location &l) {
        if (l.doc != doc)
            return;
        if (inserted) {
            if (l.pos > pos) {
                l.pos += length;
                l.line += linesAdded;
            }
        } else if (l.pos >= pos + length) {
            l.pos -= length;
            l.line += linesAdded;
        } else if (l.pos > pos) {
            l.pos = pos;
            l.line = line;
        }
    };
    for (Entry &e : m_entries)
        move(e.at);
    for (Location &l : m_edits)
        move(l);
    // Entries that came to lie on one place stay until the next change of
    // the history: this runs for every single modification.
}

void History::closed(QObject *doc)
{
    int index = -1;
    QList<Entry> kept;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].at.doc == doc)
            continue;
        kept << m_entries[i];
        if (i <= m_index)
            index = int(kept.size()) - 1;
    }
    if (index < 0 && !kept.isEmpty())
        index = 0;
    m_entries = kept;
    m_index = index;
    for (int i = int(m_edits.size()) - 1; i >= 0; --i)
        if (m_edits[i].doc == doc)
            m_edits.removeAt(i);
    tidy();
    emit changed();
}

void History::clear()
{
    m_entries.clear();
    m_edits.clear();
    m_index = -1;
    emit changed();
}

// Neighbours on the same place become one; the oldest entries go.
void History::tidy()
{
    for (int i = int(m_entries.size()) - 1; i > 0; --i) {
        if (!nearby(m_entries[i].at, m_entries[i - 1].at))
            continue;
        // Keep the current one of the two.
        const int drop = i == m_index ? i - 1 : i;
        m_entries.removeAt(drop);
        if (m_index > drop)
            --m_index;
    }
    while (m_entries.size() > kMaxEntries) {
        m_entries.removeFirst();
        m_index = std::max(0, m_index - 1);
    }
}

}   // namespace Nav
