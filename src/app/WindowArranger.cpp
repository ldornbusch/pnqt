#include "app/WindowArranger.h"

#include <QCoreApplication>
#include <QPointF>
#include <QRectF>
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


double windowScore(const Item &it, const QSize &size)
{
    const double width = double(it.visibleColumns(size)) / qMax(1, it.columns);
    // Lines count most, but a line cut off at a quarter of its width is
    // hardly readable.
    return it.visibleLines(size) * (0.3 + 0.7 * width);
}

double naturalArea(const Item &it)
{
    const QSize s = it.natural();
    return double(s.width()) * s.height();
}

// Sizes that fill `length` exactly: `split` first, then what is left over
// goes to the parts in proportion to what they want.
bool fill(const QList<int> &want, const QList<int> &minimum, int length, QList<int> &size)
{
    if (!split(want, minimum, length, size))
        return false;
    int left = length - std::accumulate(size.begin(), size.end(), 0);
    const qint64 total = std::accumulate(want.begin(), want.end(), qint64(0));
    for (int k = 0; k < size.size() && left > 0; ++k) {
        const int extra = k == size.size() - 1 ? left : int(qint64(left) * want[k] / qMax<qint64>(1, total));
        size[k] += extra;
    }
    const int sum = std::accumulate(size.begin(), size.end(), 0);
    size.last() += length - sum;
    return true;
}

// --- Recursive split ------------------------------------------------------
// The region is cut in two, left|right or top|bottom; the windows keep the
// order they have on screen (by their centres) and each side gets what its
// windows need. Every cut position (and, for small groups, both
// directions) is tried; the best-scoring tree wins.
double slice(const QList<Item> &items, const QList<QPointF> &centre, const QList<int> &group, const QRect &region,
             QList<QRect> &out)
{
    const int n = int(group.size());
    if (n == 1) {
        if (region.width() < minimumSize(items[group[0]]).width() || region.height() < minimumSize(items[group[0]]).height())
            return -1;
        out[group[0]] = region;
        return windowScore(items[group[0]], region.size());
    }
    double best = -1;
    QList<QRect> bestOut;
    const bool wide = region.width() >= region.height();
    for (const bool across : {true, false}) {   // across: left | right
        if (n > 6 && across != wide)
            continue;
        QList<int> order = group;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return across ? centre[a].x() < centre[b].x() : centre[a].y() < centre[b].y();
        });
        const int length = across ? region.width() : region.height();
        const int depth = across ? region.height() : region.width();
        auto need = [&](const QList<int> &g, int &want, int &minimum) {
            double area = 0;
            int sum = 0;
            minimum = 0;
            for (int i : g) {
                const QSize nat = items[i].natural(), mn = minimumSize(items[i]);
                area += naturalArea(items[i]);
                sum += across ? nat.width() : nat.height();
                minimum = qMax(minimum, across ? mn.width() : mn.height());
            }
            want = qBound(minimum, int(area / qMax(1, depth)) + 1, qMax(minimum, sum));
        };
        // Large groups: only the cuts that divide the need most evenly.
        QList<int> cuts;
        for (int k = 1; k < n; ++k)
            cuts << k;
        if (n > 8) {
            QList<double> acc{0};
            for (int i : order)
                acc << acc.last() + naturalArea(items[i]);
            std::stable_sort(cuts.begin(), cuts.end(), [&](int x, int y) {
                return qAbs(acc[x] - acc.last() / 2) < qAbs(acc[y] - acc.last() / 2);
            });
            cuts = cuts.mid(0, 3);
        }
        for (int k : cuts) {
            const QList<int> first = order.mid(0, k), second = order.mid(k);
            int w1, m1, w2, m2;
            need(first, w1, m1);
            need(second, w2, m2);
            QList<int> sizes;
            if (!fill({w1, w2}, {m1, m2}, length, sizes))
                continue;
            QRect r1 = region, r2 = region;
            if (across) {
                r1.setWidth(sizes[0]);
                r2.setLeft(region.left() + sizes[0]);
            } else {
                r1.setHeight(sizes[0]);
                r2.setTop(region.top() + sizes[0]);
            }
            QList<QRect> trial = out;
            const double s1 = slice(items, centre, first, r1, trial);
            if (s1 < 0)
                continue;
            const double s2 = slice(items, centre, second, r2, trial);
            if (s2 < 0)
                continue;
            if (s1 + s2 > best) {
                best = s1 + s2;
                bestOut = trial;
            }
        }
    }
    if (best >= 0)
        out = bestOut;
    return best;
}

// --- Editor columns -------------------------------------------------------
// Full-height columns of stacked windows (left to right and top to bottom
// as they are on screen); each column as wide as its widest window needs,
// each window as high as its text. 1 to 4 columns; the best wins.
QList<QRect> editorColumns(const QList<Item> &items, const QList<QPointF> &centre, const QSize &area)
{
    const int n = int(items.size());
    QList<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return centre[a].x() < centre[b].x(); });
    double best = -1;
    QList<QRect> bestRects;
    const auto tryColumns = [&](const QList<QList<int>> &cols) {
        QList<int> wantW, minW, widths;
        for (const QList<int> &c : cols) {
            int w = 0, m = 0;
            for (int i : c) {
                w = qMax(w, items[i].natural().width());
                m = qMax(m, minimumSize(items[i]).width());
            }
            wantW << w;
            minW << m;
        }
        if (!fill(wantW, minW, area.width(), widths))
            return;
        QList<QRect> rects(n);
        int x = 0;
        for (int c = 0; c < cols.size(); ++c) {
            QList<int> stack = cols[c];
            std::stable_sort(stack.begin(), stack.end(), [&](int a, int b) { return centre[a].y() < centre[b].y(); });
            QList<int> wantH, minH, heights;
            for (int i : stack) {
                wantH << items[i].heightFor(widths[c]);
                minH << minimumSize(items[i]).height();
            }
            if (!split(wantH, minH, area.height(), heights))
                return;
            // What is left goes to the windows that need more, else the last.
            int left = area.height() - std::accumulate(heights.begin(), heights.end(), 0);
            QList<int> hungry;
            for (int k = 0; k < stack.size(); ++k)
                if (heights[k] < wantH[k])
                    hungry << k;
            if (hungry.isEmpty())
                hungry << int(stack.size()) - 1;
            for (int j = 0; j < hungry.size(); ++j) {
                const int extra = j == hungry.size() - 1 ? left : left / int(hungry.size() - j);
                heights[hungry[j]] += extra;
                left -= extra;
            }
            int y = 0;
            for (int k = 0; k < stack.size(); ++k) {
                rects[stack[k]] = QRect(x, y, widths[c], heights[k]);
                y += heights[k];
            }
            x += widths[c];
        }
        const double s = score(items, rects);
        if (s > best) {
            best = s;
            bestRects = rects;
        }
    };
    // Every way to cut the order into 1..4 contiguous columns.
    const int maxCols = qMin(n, 4);
    std::function<void(int, int, QList<QList<int>> &)> cut = [&](int from, int colsLeft, QList<QList<int>> &cols) {
        if (colsLeft == 1) {
            cols << order.mid(from);
            tryColumns(cols);
            cols.removeLast();
            return;
        }
        for (int end = from + 1; end <= n - (colsLeft - 1); ++end) {
            cols << order.mid(from, end - from);
            cut(end, colsLeft - 1, cols);
            cols.removeLast();
        }
    };
    for (int c = 1; c <= maxCols; ++c) {
        QList<QList<int>> cols;
        cut(0, c, cols);
    }
    return bestRects;
}

// --- Treemap ----------------------------------------------------------------
// Squarified treemap: each window gets an area in proportion to its text
// (between twice its minimum size and the whole area), in strips whose
// cells are as close to square as possible. Windows that come out below
// their minimum size get more weight and the map is laid out again.
QList<QRect> treemap(const QList<Item> &items, const QSize &area)
{
    const int n = int(items.size());
    const double total = double(area.width()) * area.height();
    QList<double> weight(n);
    for (int i = 0; i < n; ++i) {
        const QSize mn = minimumSize(items[i]);
        // At least twice the minimum, also where that is more than the whole area.
        weight[i] = std::max(2.0 * mn.width() * mn.height(), std::min(naturalArea(items[i]), total));
    }
    QList<QRect> rects;
    for (int attempt = 0; attempt < 6; ++attempt) {
        QList<int> order(n);
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return weight[a] > weight[b]; });
        const double sum = std::accumulate(weight.begin(), weight.end(), 0.0);
        QList<double> cell(n);
        for (int i = 0; i < n; ++i)
            cell[i] = weight[i] / sum * total;
        QList<QRectF> out(n);
        QRectF free(0, 0, area.width(), area.height());
        auto worst = [&](const QList<int> &row, double side) {
            double s = 0, mx = 0, mn = 1e300;
            for (int i : row) {
                s += cell[i];
                mx = qMax(mx, cell[i]);
                mn = qMin(mn, cell[i]);
            }
            return qMax(side * side * mx / (s * s), s * s / (side * side * mn));
        };
        auto layRow = [&](const QList<int> &row, bool last) {
            double s = 0;
            for (int i : row)
                s += cell[i];
            const bool column = free.width() >= free.height();   // strip along the shorter side
            const double side = column ? free.height() : free.width();
            const double thick = last ? (column ? free.width() : free.height()) : s / side;
            double pos = 0;
            for (int i : row) {
                const double len = cell[i] / s * side;
                out[i] = column ? QRectF(free.left(), free.top() + pos, thick, len)
                                : QRectF(free.left() + pos, free.top(), len, thick);
                pos += len;
            }
            if (column)
                free.setLeft(free.left() + thick);
            else
                free.setTop(free.top() + thick);
        };
        QList<int> row;
        for (int k = 0; k < n; ++k) {
            const int i = order[k];
            const double side = qMin(free.width(), free.height());
            QList<int> grown = row;
            grown << i;
            if (row.isEmpty() || worst(grown, side) <= worst(row, side)) {
                row = grown;
            } else {
                layRow(row, false);
                row = {i};
            }
        }
        layRow(row, true);
        // Whole pixels; neighbours share edges because they share the values.
        rects.clear();
        bool small = false;
        for (int i = 0; i < n; ++i) {
            const int l = qRound(out[i].left()), t = qRound(out[i].top());
            const int r = qRound(out[i].right()), b = qRound(out[i].bottom());
            rects << QRect(QPoint(l, t), QPoint(r - 1, b - 1));
            const QSize mn = minimumSize(items[i]);
            if (rects[i].width() < mn.width() || rects[i].height() < mn.height()) {
                weight[i] *= 1.6;
                small = true;
            }
        }
        if (!small)
            break;
    }
    return rects;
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
    for (int i = 0; i < items.size(); ++i)
        s += windowScore(items[i], rects[i].size());
    return s;
}

QList<QRect> arrange(const QList<Item> &items, const QSize &area)
{
    return variants(items, area).first().rects;
}

// The columns layout: as many windows complete as possible, the others in
// a grid in the rest; most readable lines win.
QList<QRect> columnsLayout(const QList<Item> &items, const QSize &area)
{
    const int n = int(items.size());
    std::pair<double, double> best{-1e300, -1e300};
    QList<QRect> bestRects;
    const Sink offer = [&](const QList<QRect> &candidate) {
        const std::pair<double, double> v(score(items, candidate), double(completeCount(items, candidate)));
        if (v.first > best.first + 0.01 || (v.first > best.first - 0.01 && v.second > best.second)) {
            best = v;
            bestRects = candidate;
        }
    };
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
    {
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
    }
    if (!bestRects.isEmpty())
        fillGaps(items, bestRects, area);
    return bestRects;
}

QList<Variant> variants(const QList<Item> &items, const QSize &area, const QList<QRect> &current)
{
    const int n = int(items.size());
    // Where the windows are now (their order is kept), else item order.
    QList<QPointF> centre;
    for (int i = 0; i < n; ++i)
        centre << (current.size() == n ? QPointF(current[i].center()) : QPointF(i, i));
    QList<std::pair<const char *, QList<QRect>>> layouts;
    layouts.append({QT_TRANSLATE_NOOP("WindowArranger", "Columns"), columnsLayout(items, area)});
    {
        QList<int> all(n);
        std::iota(all.begin(), all.end(), 0);
        QList<QRect> rects(n);
        if (n > 0 && slice(items, centre, all, QRect(QPoint(0, 0), area), rects) >= 0)
            layouts.append({QT_TRANSLATE_NOOP("WindowArranger", "Recursive split"), rects});
    }
    layouts.append({QT_TRANSLATE_NOOP("WindowArranger", "Editor columns"), editorColumns(items, centre, area)});
    layouts.append({QT_TRANSLATE_NOOP("WindowArranger", "Treemap"), n > 0 ? treemap(items, area) : QList<QRect>()});
    QList<Variant> out;
    for (const auto &[name, rects] : std::as_const(layouts)) {
        if (rects.isEmpty())
            continue;
        bool seen = false;
        for (const Variant &v : std::as_const(out))
            seen = seen || sameLayout(v.rects, rects);
        if (!seen)
            out << Variant{QCoreApplication::translate("WindowArranger", name), rects};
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
