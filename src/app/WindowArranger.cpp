#include "app/WindowArranger.h"

#include <QtGlobal>

#include <algorithm>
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
bool placeRest(const QList<Item> &items, const QList<int> &rest, const QRect &region, QList<QRect> &rects)
{
    if (rest.isEmpty())
        return true;
    const auto t = [](const QSize &s, bool transposed) { return transposed ? s.transposed() : s; };
    bool found = false;
    double best = -1;
    QList<QRect> bestRects;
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
            if (!ok)
                continue;
            const double s = score(items, candidate);
            if (s > best) {
                best = s;
                bestRects = candidate;
                found = true;
            }
        }
    }
    if (found)
        rects = bestRects;
    return found;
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
    const int n = int(items.size());
    QList<QRect> best;
    double bestScore = -1;
    int bestComplete = -1;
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
    for (const QList<int> &complete : subsets) {
        QList<int> rest;
        for (int i = 0; i < n; ++i)
            if (!complete.contains(i))
                rest << i;
        for (const Packing packing : {Packing::Columns, Packing::Rows}) {
            QList<QRect> rects(n);
            int used = 0;
            if (!packComplete(items, complete, area, packing, rects, used))
                continue;
            const QRect region = packing == Packing::Columns ? QRect(used, 0, area.width() - used, area.height())
                                                             : QRect(0, used, area.width(), area.height() - used);
            if (!rest.isEmpty() && (region.width() <= 0 || region.height() <= 0))
                continue;
            if (!placeRest(items, rest, region, rects))
                continue;
            const double s = score(items, rects);
            // Better score wins; on a tie, more complete windows.
            if (s > bestScore + 0.01 || (s > bestScore - 0.01 && int(complete.size()) > bestComplete)) {
                bestScore = s;
                bestComplete = int(complete.size());
                best = rects;
            }
        }
    }
    if (best.isEmpty()) {
        // Nothing fits even at the minimum size: plain vertical tiling.
        const int w = qMax(1, area.width() / qMax(1, n));
        for (int i = 0; i < n; ++i)
            best << QRect(i * w, 0, i == n - 1 ? area.width() - i * w : w, area.height());
    }
    return best;
}

} // namespace WindowArranger
