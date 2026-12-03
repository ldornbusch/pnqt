#include "app/WindowArranger.h"

#include <QCoreApplication>
#include <QtGlobal>

#include <algorithm>
#include <functional>
#include <numeric>

namespace WindowArranger {

namespace {

constexpr int kMinLines = 3;
constexpr int kMinTextWidth = 160;   // room for the title and some text

// One packing strategy: the complete windows in columns (or rows), the
// others in the rest of the area.
enum class Packing { Columns, Rows };

// Packs `complete` windows at their natural size. Columns: windows stacked
// top to bottom, a new column when the height is used up; each column as
// wide as its widest window. Rows: the same, transposed. Returns false if
// they don't fit; `used` is the width (columns) or height (rows) taken.
bool packComplete(const QList<Item> &items, const QList<int> &complete, const QSize &area, Packing packing,
                  QList<QRect> &rects, int &used)
{
    QList<int> order = complete;
    // Tallest (columns) or widest (rows) first: fewer, fuller lines.
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const QSize sa = items[a].natural(), sb = items[b].natural();
        return packing == Packing::Columns ? sa.height() > sb.height() : sa.width() > sb.width();
    });
    struct Line {
        QList<int> members;
        int fill = 0;    // height used (columns) / width used (rows)
        int extent = 0;  // column width / row height
    };
    QList<Line> lines;
    const int length = packing == Packing::Columns ? area.height() : area.width();
    for (int i : order) {
        const QSize n = items[i].natural();
        const int along = packing == Packing::Columns ? n.height() : n.width();
        const int across = packing == Packing::Columns ? n.width() : n.height();
        if (along > length)
            return false;
        // First line with room (first-fit decreasing).
        Line *target = nullptr;
        for (Line &l : lines)
            if (l.fill + along <= length) {
                target = &l;
                break;
            }
        if (!target) {
            lines.append(Line());
            target = &lines.last();
        }
        target->members << i;
        target->fill += along;
        target->extent = qMax(target->extent, across);
    }
    used = 0;
    for (const Line &l : lines) {
        int pos = 0;
        for (int i : l.members) {
            const QSize n = items[i].natural();
            // Windows in a column share its width (rows: its height): tidier.
            rects[i] = packing == Packing::Columns ? QRect(used, pos, l.extent, n.height())
                                                   : QRect(pos, used, n.width(), l.extent);
            pos += packing == Packing::Columns ? n.height() : n.width();
        }
        used += l.extent;
    }
    return used <= (packing == Packing::Columns ? area.width() : area.height());
}

// Splits `length` into shares: windows that fit completely get what they
// want (smallest first, while each needs no more than an equal share of
// what is left); the others share the rest in proportion to their content,
// each at least its minimum. False if the minimums don't fit.
bool split(const QList<int> &want, const QList<int> &minimum, int length, QList<int> &size)
{
    if (std::accumulate(minimum.begin(), minimum.end(), 0) > length)
        return false;
    const int n = int(want.size());
    size = QList<int>(n, -1);
    int left = length;
    int open = n;
    for (bool changed = true; changed && open > 0;) {
        changed = false;
        const int share = left / open;
        for (int k = 0; k < n; ++k)
            if (size[k] < 0 && want[k] <= share) {
                size[k] = want[k];
                left -= want[k];
                --open;
                changed = true;
            }
    }
    int total = 0;
    for (int k = 0; k < n; ++k)
        if (size[k] < 0)
            total += want[k];
    const int pool = left;
    for (int k = 0; k < n; ++k)
        if (size[k] < 0) {
            size[k] = qMax(minimum[k], int(qint64(want[k]) * pool / qMax(1, total)));
            left -= size[k];
        }
    // Give back what the minimums took, from the biggest shares.
    while (left < 0) {
        int k = -1;
        for (int j = 0; j < size.size(); ++j)
            if (size[j] > minimum[j] && (k < 0 || size[j] - minimum[j] > size[k] - minimum[k]))
                k = j;
        if (k < 0)
            return false;
        const int give = qMin(-left, size[k] - minimum[k]);
        size[k] -= give;
        left += give;
    }
    return true;
}

// The remaining windows in `region`, in a grid: 1..n columns of stacked
// windows (or, transposed, rows of windows side by side), sizes in
// proportion to their content. The best-scoring grid is kept; false if no
// grid gives every window its minimum size.
using Sink = std::function<void(const QList<QRect> &)>;

void placeRest(const QList<Item> &items, const QList<int> &rest, const QRect &region, const QList<QRect> &rects,
               const Sink &sink)
{
    if (rest.isEmpty()) {
        sink(rects);
        return;
    }
    const auto t = [](const QSize &s, bool transposed) { return transposed ? s.transposed() : s; };
    const int n = int(rest.size());
    for (const bool transposed : {false, true}) {
        const QSize area = t(region.size(), transposed);
        // Tallest first, each into the column with the least height so far.
        QList<int> order = rest;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return t(items[a].natural(), transposed).height() > t(items[b].natural(), transposed).height();
        });
        for (int columns = 1; columns <= n; ++columns) {
            if (transposed && (columns == 1 || columns == n))
                continue;   // same as a single column / row untransposed
            QList<QList<int>> groups(columns);
            QList<int> heights(columns, 0);
            for (int i : order) {
                const int c = int(std::min_element(heights.begin(), heights.end()) - heights.begin());
                groups[c] << i;
                heights[c] += t(items[i].natural(), transposed).height();
            }
            QList<int> wantW, minW;
            for (const QList<int> &g : groups) {
                int w = 0, m = 0;
                for (int i : g) {
                    w = qMax(w, t(items[i].natural(), transposed).width());
                    m = qMax(m, t(minimumSize(items[i]), transposed).width());
                }
                wantW << w;
                minW << m;
            }
            QList<int> widths;
            if (!split(wantW, minW, area.width(), widths))
                continue;
            QList<QRect> candidate = rects;
            bool ok = true;
            int x = 0;
            for (int c = 0; c < columns && ok; ++c) {
                QList<int> wantH, minH, sizes;
                for (int i : groups[c]) {
                    // Room for the scroll bar the other size makes necessary:
                    // horizontal if the lines are cut off (columns), vertical
                    // if not all lines fit (rows, transposed).
                    const Item &it = items[i];
                    wantH << (transposed ? it.natural().width() + (widths[c] < it.natural().height() ? it.scrollBar : 0)
                                         : it.heightFor(widths[c]));
                    minH << t(minimumSize(items[i]), transposed).height();
                }
                ok = split(wantH, minH, area.height(), sizes);
                int y = 0;
                for (int k = 0; ok && k < groups[c].size(); ++k) {
                    const QRect r(x, y, widths[c], sizes[k]);
                    candidate[groups[c][k]] = (transposed ? QRect(r.y(), r.x(), r.height(), r.width()) : r)
                                                  .translated(region.topLeft());
                    y += sizes[k];
                }
                x += widths[c];
            }
            if (ok)
                sink(candidate);
        }
    }
}

bool complete(const Item &it, const QRect &r)
{
    return it.visibleLines(r.size()) >= it.lines && it.visibleColumns(r.size()) >= it.columns;
}

// One way to weigh the compromises: a main value (higher is better, equal
// within 0.01) and a tie-breaker.
struct Objective {
    const char *name;
    std::function<std::pair<double, double>(const QList<Item> &, const QList<QRect> &)> value;
    std::pair<double, double> best{-1e300, -1e300};
    QList<QRect> rects;

    void offer(const QList<Item> &items, const QList<QRect> &candidate)
    {
        const auto v = value(items, candidate);
        if (v.first > best.first + 0.01 || (v.first > best.first - 0.01 && v.second > best.second)) {
            best = v;
            rects = candidate;
        }
    }
};

int completeCount(const QList<Item> &items, const QList<QRect> &rects)
{
    int c = 0;
    for (int i = 0; i < items.size(); ++i)
        c += complete(items[i], rects[i]) ? 1 : 0;
    return c;
}

// Windows that show only part of their text grow into free space to the
// right, then down, up to the next window or the edge of the area (complete
// windows keep their natural size).
void fillGaps(const QList<Item> &items, QList<QRect> &rects, const QSize &area)
{
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < rects.size(); ++i) {
            if (complete(items[i], rects[i]))
                continue;
            QRect &r = rects[i];
            int right = area.width();
            for (int j = 0; j < rects.size(); ++j) {
                const QRect &o = rects[j];
                if (j != i && o.top() <= r.bottom() && o.bottom() >= r.top() && o.left() > r.right())
                    right = qMin(right, o.left());
            }
            r.setRight(right - 1);
            int bottom = area.height();
            for (int j = 0; j < rects.size(); ++j) {
                const QRect &o = rects[j];
                if (j != i && o.left() <= r.right() && o.right() >= r.left() && o.top() > r.bottom())
                    bottom = qMin(bottom, o.top());
            }
            r.setBottom(bottom - 1);
        }
    }
}

bool sameLayout(const QList<QRect> &a, const QList<QRect> &b)
{
    for (int i = 0; i < a.size(); ++i) {
        const QRect &x = a[i], &y = b[i];
        if (qAbs(x.left() - y.left()) > 4 || qAbs(x.top() - y.top()) > 4 || qAbs(x.right() - y.right()) > 4
            || qAbs(x.bottom() - y.bottom()) > 4)
            return false;
    }
    return true;
}

} // namespace

QSize Item::natural() const
{
    return QSize(chrome.width() + qMax(columns * charWidth, kMinTextWidth), chrome.height() + qMax(lines, 1) * lineHeight);
}

int Item::heightFor(int width) const
{
    return natural().height() + (width < natural().width() ? scrollBar : 0);
}

int Item::visibleLines(const QSize &size) const
{
    const int hbar = size.width() < natural().width() ? scrollBar : 0;
    return qBound(0, (size.height() - chrome.height() - hbar) / qMax(1, lineHeight), lines);
}

int Item::visibleColumns(const QSize &size) const
{
    const int vbar = size.height() < heightFor(size.width()) ? scrollBar : 0;
    return qBound(0, (size.width() - chrome.width() - vbar) / qMax(1, charWidth), columns);
}

QSize minimumSize(const Item &item)
{
    return QSize(item.chrome.width() + kMinTextWidth,
                 item.chrome.height() + qMin(kMinLines, qMax(item.lines, 1)) * item.lineHeight);
}

double score(const QList<Item> &items, const QList<QRect> &rects)
{
    double s = 0;
    for (int i = 0; i < items.size(); ++i) {
        const Item &it = items[i];
        const double width = double(it.visibleColumns(rects[i].size())) / qMax(1, it.columns);
        // Lines count most, but a line cut off at a quarter of its width is
        // hardly readable.
        s += it.visibleLines(rects[i].size()) * (0.3 + 0.7 * width);
    }
    return s;
}

QList<QRect> arrange(const QList<Item> &items, const QSize &area)
{
    return variants(items, area).first().rects;
}

QList<Variant> variants(const QList<Item> &items, const QSize &area, int active)
{
    const int n = int(items.size());
    // Lines weighted by how much of their width is visible.
    auto readable = [](const QList<Item> &its, const QList<QRect> &r, int boost) {
        double s = 0;
        for (int i = 0; i < its.size(); ++i) {
            const double width = double(its[i].visibleColumns(r[i].size())) / qMax(1, its[i].columns);
            s += its[i].visibleLines(r[i].size()) * (0.3 + 0.7 * width) * (i == boost ? 3 : 1);
        }
        return s;
    };
    QList<Objective> objectives{
        {QT_TRANSLATE_NOOP("WindowArranger", "Balanced"),
         [](const QList<Item> &its, const QList<QRect> &r) { return std::pair(score(its, r), double(completeCount(its, r))); }},
        {QT_TRANSLATE_NOOP("WindowArranger", "Active window first"),
         [&](const QList<Item> &its, const QList<QRect> &r) {
             const double mine = active >= 0 ? double(its[active].visibleLines(r[active].size())) : 0;
             return std::pair(mine + (active >= 0 && complete(its[active], r[active]) ? 1e6 : 0), readable(its, r, active));
         }},
        {QT_TRANSLATE_NOOP("WindowArranger", "Whole windows"),
         [](const QList<Item> &its, const QList<QRect> &r) { return std::pair(double(completeCount(its, r)), score(its, r)); }},
        {QT_TRANSLATE_NOOP("WindowArranger", "Full line width"),
         [](const QList<Item> &its, const QList<QRect> &r) {
             // Lines count fully only when not cut off.
             double s = 0;
             for (int i = 0; i < its.size(); ++i) {
                 const double width = double(its[i].visibleColumns(r[i].size())) / qMax(1, its[i].columns);
                 s += its[i].visibleLines(r[i].size()) * (width >= 1 ? 1.0 : 0.1 * width);
             }
             return std::pair(s, score(its, r));
         }},
        {QT_TRANSLATE_NOOP("WindowArranger", "Most lines"),
         [](const QList<Item> &its, const QList<QRect> &r) {
             double s = 0;
             for (int i = 0; i < its.size(); ++i)
                 s += its[i].visibleLines(r[i].size());
             return std::pair(s, score(its, r));
         }},
    };
    if (active < 0 || n < 2)
        objectives.removeAt(1);

    // Which windows are shown completely: every subset for a handful of
    // windows, else the smallest first.
    QList<QList<int>> subsets;
    if (n <= 10) {
        for (int mask = (1 << n) - 1; mask >= 0; --mask) {
            QList<int> s;
            for (int i = 0; i < n; ++i)
                if (mask & (1 << i))
                    s << i;
            subsets << s;
        }
    } else {
        QList<int> bySize(n);
        std::iota(bySize.begin(), bySize.end(), 0);
        std::stable_sort(bySize.begin(), bySize.end(), [&](int a, int b) {
            const QSize sa = items[a].natural(), sb = items[b].natural();
            return qint64(sa.width()) * sa.height() < qint64(sb.width()) * sb.height();
        });
        for (int k = n; k >= 0; --k)
            subsets << bySize.mid(0, k);
    }
    const auto search = [&](const Sink &offer) {
        for (const QList<int> &whole : subsets) {
            QList<int> rest;
            for (int i = 0; i < n; ++i)
                if (!whole.contains(i))
                    rest << i;
            for (const Packing packing : {Packing::Columns, Packing::Rows}) {
                QList<QRect> rects(n);
                int used = 0;
                if (!packComplete(items, whole, area, packing, rects, used))
                    continue;
                const QRect region = packing == Packing::Columns ? QRect(used, 0, area.width() - used, area.height())
                                                                 : QRect(0, used, area.width(), area.height() - used);
                if (!rest.isEmpty() && (region.width() <= 0 || region.height() <= 0))
                    continue;
                placeRest(items, rest, region, rects, offer);
            }
        }
    };
    // First the balanced layout; the other variants must stay reasonable
    // compromises: at least 75% of its readable lines, and no window shrunk
    // to a sliver (each keeps a third of the lines it gets there).
    search([&](const QList<QRect> &candidate) { objectives[0].offer(items, candidate); });
    const QList<QRect> &balanced = objectives[0].rects;
    const double floor = balanced.isEmpty() ? 0 : 0.75 * score(items, balanced);
    QList<int> keep(n, 0);
    for (int i = 0; i < n && !balanced.isEmpty(); ++i)
        keep[i] = qMin(items[i].visibleLines(balanced[i].size()), qMax(kMinLines, items[i].visibleLines(balanced[i].size()) / 3));
    if (objectives.size() > 1 && !balanced.isEmpty())
        search([&](const QList<QRect> &candidate) {
            if (score(items, candidate) < floor)
                return;
            for (int i = 0; i < n; ++i)
                if (items[i].visibleLines(candidate[i].size()) < keep[i])
                    return;
            for (int k = 1; k < objectives.size(); ++k)
                objectives[k].offer(items, candidate);
        });
    QList<Variant> out;
    for (const Objective &o : std::as_const(objectives)) {
        if (o.rects.isEmpty())
            continue;
        QList<QRect> rects = o.rects;
        fillGaps(items, rects, area);
        bool seen = false;
        for (const Variant &v : std::as_const(out))
            seen = seen || sameLayout(v.rects, rects);
        if (!seen)
            out << Variant{QCoreApplication::translate("WindowArranger", o.name), rects};
    }
    if (out.isEmpty()) {
        // Nothing fits even at the minimum size: plain vertical tiling.
        QList<QRect> tiled;
        const int w = qMax(1, area.width() / qMax(1, n));
        for (int i = 0; i < n; ++i)
            tiled << QRect(i * w, 0, i == n - 1 ? area.width() - i * w : w, area.height());
        out << Variant{QCoreApplication::translate("WindowArranger", "Tiled"), tiled};
    }
    return out;
}

} // namespace WindowArranger
