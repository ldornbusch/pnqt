#include "editor/Fade.h"

#include "features/LineDiff.h"
#include "prefs/Registry.h"
#include "schemes/StyleApplier.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QHash>
#include <QPointer>
#include <QTimer>

#include <algorithm>

namespace Fade {
namespace {

struct Engine {
    struct Group {
        qint64 start;      // ms since epoch
        qint64 duration;   // ms; 0: the option
    };
    QHash<int, Group> started;   // group id -> when it started, how long it fades
    QList<QPointer<ScintillaEditBase>> documents;
    QTimer *timer = nullptr;
    int nextId = 1;
};

Engine &engine()
{
    static Engine e;
    return e;
}

bool enabled() { return Prefs::flag(QStringLiteral("editor.fade")); }
qint64 optionDurationMs() { return qint64(std::max(1, Prefs::number(QStringLiteral("editor.fadeSeconds")))) * 1000; }

bool dark()
{
    const Theme *t = ThemeManager::instance().currentTheme();
    return t && t->dark;
}

QColor highlightColour()
{
    return StyleApplier::editorColour("change_new", dark() ? QColor(0x8a, 0x70, 0x10) : QColor(0xff, 0xd8, 0x40));
}

QColor removedColour()
{
    return StyleApplier::editorColour("change_removed", dark() ? QColor(0xff, 0x50, 0x50) : QColor(0xd0, 0x20, 0x20));
}

QColor fromSci(sptr_t c) { return QColor(int(c & 0xff), int((c >> 8) & 0xff), int((c >> 16) & 0xff)); }
int toValue(const QColor &c) { return (c.red() | (c.green() << 8) | (c.blue() << 16)) | SC_INDICVALUEBIT; }

// The colour of a range `age` ms old: the highlight blended into the
// background, from the starting intensity down to nothing.
int valueFor(ScintillaEditBase *sci, const QColor &colour, qint64 age, qint64 duration)
{
    const double intensity = std::clamp(Prefs::number(QStringLiteral("editor.fadeIntensity")), 5, 100) / 100.0;
    const bool smooth = Prefs::flag(QStringLiteral("editor.fadeSmooth"));
    const double t = std::clamp(double(age) / double(duration), 0.0, 1.0);
    // Ease out: stays bright a moment, then fades faster.
    const double s = smooth ? intensity * (1.0 - t * t) : intensity;
    const QColor bg = fromSci(sci->send(SCI_STYLEGETBACK, STYLE_DEFAULT));
    return toValue(QColor(int(bg.red() + (colour.red() - bg.red()) * s), int(bg.green() + (colour.green() - bg.green()) * s),
                          int(bg.blue() + (colour.blue() - bg.blue()) * s)));
}

void fill(ScintillaEditBase *sci, int indicator, sptr_t start, sptr_t end, int value)
{
    sci->send(SCI_SETINDICATORCURRENT, indicator);
    if (value) {
        sci->send(SCI_SETINDICATORVALUE, value);
        sci->send(SCI_INDICATORFILLRANGE, start, end - start);
    } else {
        sci->send(SCI_INDICATORCLEARRANGE, start, end - start);
    }
}

void tick();

void ensureRunning(ScintillaEditBase *sci)
{
    Engine &e = engine();
    if (!e.documents.contains(sci))
        e.documents.append(sci);
    if (!e.timer) {
        e.timer = new QTimer(QCoreApplication::instance());
        e.timer->setInterval(33);   // about 30 frames a second while something fades
        QObject::connect(e.timer, &QTimer::timeout, e.timer, &tick);
    }
    if (!e.timer->isActive())
        e.timer->start();
}

// One frame: every range gets the colour of its age; old ones go.
// Returns whether the document still has highlights.
bool tickDocument(ScintillaEditBase *sci, qint64 now, qint64 duration)
{
    Engine &e = engine();
    const QColor line = highlightColour();
    const QColor gone = removedColour();
    const sptr_t length = sci->send(SCI_GETLENGTH);
    bool alive = false;
    sptr_t pos = 0;
    while (pos < length) {
        const sptr_t end = std::min(length, sptr_t(sci->send(SCI_INDICATOREND, kIdIndicator, pos)));
        if (end <= pos)
            break;
        const int id = int(sci->send(SCI_INDICATORVALUEAT, kIdIndicator, pos));
        if (id) {
            const Engine::Group g = e.started.value(id, {0, 0});
            const qint64 age = now - g.start;
            const qint64 length = g.duration > 0 ? g.duration : duration;
            const bool removedMark = sci->send(SCI_INDICATORVALUEAT, kRemovedIndicator, pos) != 0;
            if (!e.started.contains(id) || age >= length) {
                fill(sci, kIdIndicator, pos, end, 0);
                fill(sci, kLineIndicator, pos, end, 0);
                fill(sci, kRemovedIndicator, pos, end, 0);
            } else {
                alive = true;
                fill(sci, removedMark ? kRemovedIndicator : kLineIndicator, pos, end,
                     valueFor(sci, removedMark ? gone : line, age, length));
            }
        }
        pos = end;
    }
    return alive;
}

void tick()
{
    Engine &e = engine();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 duration = optionDurationMs();
    bool any = false;
    for (int i = e.documents.size() - 1; i >= 0; --i) {
        ScintillaEditBase *sci = e.documents.at(i);
        if (!sci || !tickDocument(sci, now, duration))
            e.documents.removeAt(i);
        else
            any = true;
    }
    for (auto it = e.started.begin(); it != e.started.end();)
        it = now - it.value().start >= (it.value().duration > 0 ? it.value().duration : duration) ? e.started.erase(it)
                                                                                                    : std::next(it);
    if (!any)
        e.timer->stop();
}

// Range of lines [first, last] including the line end of the last.
std::pair<sptr_t, sptr_t> lineRange(ScintillaEditBase *sci, int first, int last)
{
    const sptr_t count = sci->send(SCI_GETLINECOUNT);
    first = std::clamp<int>(first, 0, int(count - 1));
    last = std::clamp<int>(last, first, int(count - 1));
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, first);
    const sptr_t end = last + 1 < count ? sci->send(SCI_POSITIONFROMLINE, last + 1) : sci->send(SCI_GETLENGTH);
    return {start, end};
}

void mark(ScintillaEditBase *sci, sptr_t start, sptr_t end, int paintIndicator, const QColor &colour, int durationMs = 0)
{
    if (!enabled() || end <= start)
        return;
    Engine &e = engine();
    const int id = e.nextId++;
    if (e.nextId <= 0)
        e.nextId = 1;
    e.started.insert(id, {QDateTime::currentMSecsSinceEpoch(), qint64(std::max(0, durationMs))});
    fill(sci, kIdIndicator, start, end, id);
    fill(sci, paintIndicator, start, end, valueFor(sci, colour, 0, durationMs > 0 ? durationMs : optionDurationMs()));
    ensureRunning(sci);
}

} // namespace

void setupView(ScintillaEditBase *sci)
{
    sci->send(SCI_INDICSETSTYLE, kIdIndicator, INDIC_HIDDEN);
    sci->send(SCI_INDICSETSTYLE, kLineIndicator, INDIC_FULLBOX);
    sci->send(SCI_INDICSETFLAGS, kLineIndicator, SC_INDICFLAG_VALUEFORE);
    sci->send(SCI_INDICSETALPHA, kLineIndicator, 255);   // the colour is already blended
    sci->send(SCI_INDICSETOUTLINEALPHA, kLineIndicator, 0);
    sci->send(SCI_INDICSETUNDER, kLineIndicator, 1);
    sci->send(SCI_INDICSETSTYLE, kRemovedIndicator, INDIC_COMPOSITIONTHICK);
    sci->send(SCI_INDICSETFLAGS, kRemovedIndicator, SC_INDICFLAG_VALUEFORE);
}

void lines(ScintillaEditBase *sci, int first, int last, int durationMs)
{
    const auto [start, end] = lineRange(sci, first, last);
    mark(sci, start, end, kLineIndicator, highlightColour(), durationMs);
}

void range(ScintillaEditBase *sci, Sci_Position start, Sci_Position end)
{
    const int first = int(sci->send(SCI_LINEFROMPOSITION, start));
    if (end <= start) {
        removed(sci, std::max(0, first - (first > 0 && sci->send(SCI_POSITIONFROMLINE, first) == start ? 1 : 0)));
        return;
    }
    int last = int(sci->send(SCI_LINEFROMPOSITION, end));
    if (last > first && sci->send(SCI_POSITIONFROMLINE, last) == end)
        --last;   // ends with a line end: not the next line
    lines(sci, first, last);
}

void removed(ScintillaEditBase *sci, int line)
{
    const auto [start, end] = lineRange(sci, line, line);
    mark(sci, start, end, kRemovedIndicator, removedColour());
}

void clear(ScintillaEditBase *sci)
{
    const sptr_t length = sci->send(SCI_GETLENGTH);
    for (int i : {kIdIndicator, kLineIndicator, kRemovedIndicator})
        fill(sci, i, 0, length, 0);
}

bool active(ScintillaEditBase *sci)
{
    const sptr_t length = sci->send(SCI_GETLENGTH);
    sptr_t pos = 0;
    while (pos < length) {
        if (sci->send(SCI_INDICATORVALUEAT, kIdIndicator, pos))
            return true;
        const sptr_t end = sci->send(SCI_INDICATOREND, kIdIndicator, pos);
        if (end <= pos)
            break;
        pos = end;
    }
    return false;
}

QList<QByteArray> splitLines(const QByteArray &text)
{
    QList<QByteArray> lines;
    qsizetype start = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const char c = text.at(i);
        if (c == '\n' || c == '\r') {
            if (c == '\r' && i + 1 < text.size() && text.at(i + 1) == '\n')
                ++i;
            lines.append(text.mid(start, i + 1 - start));
            start = i + 1;
        }
    }
    lines.append(text.mid(start));
    return lines;
}

Changes replaceText(const QList<ScintillaEditBase *> &views, const QByteArray &utf8, bool highlight)
{
    ScintillaEditBase *sci = views.first();
    const QByteArray old(reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER)),
                         sci->send(SCI_GETLENGTH));
    const QList<QByteArray> a = splitLines(old);
    const QList<QByteArray> b = splitLines(utf8);
    const std::vector<LineDiff::Row> rows = LineDiff::align(a, b);
    const std::vector<LineDiff::Hunk> hunks = LineDiff::hunks(rows);
    Changes c;
    if (hunks.empty())
        return c;
    // Old line -> new line: the paired line, or for a removed line the next
    // line that is still there.
    std::vector<int> aToB(a.size(), 0);
    int nextB = int(b.size()) - 1;
    for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
        if (it->b >= 0)
            nextB = it->b;
        if (it->a >= 0)
            aToB[it->a] = it->b >= 0 ? it->b : nextB;
    }
    struct Where {
        sptr_t caretLine, caretCol, anchorLine, anchorCol, top;
    };
    QList<Where> where;
    auto lineCol = [](ScintillaEditBase *v, sptr_t pos, sptr_t *line, sptr_t *col) {
        *line = v->send(SCI_LINEFROMPOSITION, pos);
        *col = pos - v->send(SCI_POSITIONFROMLINE, *line);
    };
    for (ScintillaEditBase *v : views) {
        Where w{};
        lineCol(v, v->send(SCI_GETCURRENTPOS), &w.caretLine, &w.caretCol);
        lineCol(v, v->send(SCI_GETANCHOR), &w.anchorLine, &w.anchorCol);
        w.top = v->send(SCI_DOCLINEFROMVISIBLE, v->send(SCI_GETFIRSTVISIBLELINE));
        where.append(w);
    }

    QList<qsizetype> offset{0};   // start of each new line in utf8
    for (const QByteArray &l : b)
        offset.append(offset.last() + l.size());

    const bool ro = sci->send(SCI_GETREADONLY) != 0;
    sci->send(SCI_SETREADONLY, 0);
    sci->send(SCI_BEGINUNDOACTION);
    // Bottom up: the lines above a hunk keep their positions.
    const sptr_t lineCount = sci->send(SCI_GETLINECOUNT);
    for (auto it = hunks.rbegin(); it != hunks.rend(); ++it) {
        const sptr_t start = it->aStart >= lineCount ? sci->send(SCI_GETLENGTH) : sci->send(SCI_POSITIONFROMLINE, it->aStart);
        const sptr_t end = it->aEnd >= lineCount ? sci->send(SCI_GETLENGTH) : sci->send(SCI_POSITIONFROMLINE, it->aEnd);
        const QByteArray text = utf8.mid(offset.at(it->bStart), offset.at(it->bEnd) - offset.at(it->bStart));
        sci->send(SCI_SETTARGETRANGE, start, end);
        sci->send(SCI_REPLACETARGET, text.size(), reinterpret_cast<sptr_t>(text.constData()));
        c.added += it->bEnd - it->bStart;
        c.removed += it->aEnd - it->aStart;
    }
    sci->send(SCI_ENDUNDOACTION);
    sci->send(SCI_SETREADONLY, ro);
    c.hunks = int(hunks.size());

    auto mapped = [&](ScintillaEditBase *v, sptr_t line, sptr_t col) {
        const int nl = line < sptr_t(aToB.size()) ? aToB[line] : int(b.size()) - 1;
        const sptr_t start = v->send(SCI_POSITIONFROMLINE, nl);
        return std::min(start + col, sptr_t(v->send(SCI_GETLINEENDPOSITION, nl)));
    };
    for (int i = 0; i < views.size(); ++i) {
        ScintillaEditBase *v = views.at(i);
        const Where &w = where.at(i);
        v->send(SCI_SETSEL, mapped(v, w.anchorLine, w.anchorCol), mapped(v, w.caretLine, w.caretCol));
        const int top = w.top < sptr_t(aToB.size()) ? aToB[w.top] : 0;
        v->send(SCI_SETFIRSTVISIBLELINE, v->send(SCI_VISIBLEFROMDOCLINE, top));
    }

    if (highlight) {
        for (const LineDiff::Hunk &h : hunks) {
            // A last line that is empty only marks the end of the text.
            int last = h.bEnd - 1;
            if (last == b.size() - 1 && b.last().isEmpty())
                --last;
            if (last >= h.bStart)
                lines(sci, h.bStart, last);
            else
                removed(sci, std::max(0, h.bStart - 1));
        }
    }
    return c;
}

} // namespace Fade
