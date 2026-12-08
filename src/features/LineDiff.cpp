#include "features/LineDiff.h"

#include <cctype>

#include <QHash>
#include <QRegularExpression>

#include <algorithm>

namespace LineDiff {

namespace {

enum class Op { Equal, Delete, Insert };

// Myers' algorithm on integer ids. Returns the edit script for a -> b, or an
// empty optional-ish flag (ok = false) when the edit distance exceeds maxD.
std::vector<Op> myers(const std::vector<int> &a, const std::vector<int> &b, int maxD, bool *ok)
{
    const int n = int(a.size()), m = int(b.size());
    const int max = n + m;
    const int off = max + 1;
    std::vector<int> v(size_t(2 * max + 3), 0);
    std::vector<std::vector<int>> trace;   // v before step d, for k in [-d, d]
    *ok = false;
    int dFound = -1;
    for (int d = 0; d <= max && d <= maxD; ++d) {
        trace.emplace_back(v.begin() + (off - d), v.begin() + (off + d + 1));
        for (int k = -d; k <= d; k += 2) {
            int x = (k == -d || (k != d && v[off + k - 1] < v[off + k + 1])) ? v[off + k + 1] : v[off + k - 1] + 1;
            int y = x - k;
            while (x < n && y < m && a[size_t(x)] == b[size_t(y)]) {
                ++x;
                ++y;
            }
            v[off + k] = x;
            if (x >= n && y >= m) {
                dFound = d;
                break;
            }
        }
        if (dFound >= 0)
            break;
    }
    if (dFound < 0)
        return {};
    *ok = true;

    std::vector<Op> ops;
    int x = n, y = m;
    for (int d = dFound; d >= 0; --d) {
        const std::vector<int> &vd = trace[size_t(d)];
        auto at = [&](int k) { return vd[size_t(k + d)]; };
        const int k = x - y;
        int prevK;
        if (d == 0)
            prevK = 0;
        else
            prevK = (k == -d || (k != d && at(k - 1) < at(k + 1))) ? k + 1 : k - 1;
        const int prevX = d == 0 ? 0 : at(prevK);
        const int prevY = prevX - prevK;
        while (x > prevX && y > prevY) {
            ops.push_back(Op::Equal);
            --x;
            --y;
        }
        if (d > 0) {
            ops.push_back(x == prevX ? Op::Insert : Op::Delete);
            x = prevX;
            y = prevY;
        }
    }
    std::reverse(ops.begin(), ops.end());
    return ops;
}

} // namespace

QList<QByteArray> comparable(const QList<QByteArray> &lines, bool ignoreWhitespace, bool ignoreCase)
{
    if (!ignoreWhitespace && !ignoreCase)
        return lines;
    static const QRegularExpression space(QStringLiteral("\\s+"));
    QList<QByteArray> out;
    out.reserve(lines.size());
    for (const QByteArray &line : lines) {
        QString s = QString::fromUtf8(line);
        if (ignoreWhitespace)
            s.remove(space);
        if (ignoreCase)
            s = s.toCaseFolded();
        out << s.toUtf8();
    }
    return out;
}

std::vector<Row> align(const QList<QByteArray> &a, const QList<QByteArray> &b)
{
    // Lines -> ids, so the diff compares ints.
    QHash<QByteArray, int> ids;
    auto idsOf = [&](const QList<QByteArray> &lines) {
        std::vector<int> out;
        out.reserve(size_t(lines.size()));
        for (const QByteArray &l : lines)
            out.push_back(*ids.insert(l, ids.value(l, int(ids.size()))));
        return out;
    };
    const std::vector<int> ia = idsOf(a);
    const std::vector<int> ib = idsOf(b);

    // Common prefix and suffix need no diffing.
    size_t pre = 0;
    while (pre < ia.size() && pre < ib.size() && ia[pre] == ib[pre])
        ++pre;
    size_t suf = 0;
    while (suf < ia.size() - pre && suf < ib.size() - pre && ia[ia.size() - 1 - suf] == ib[ib.size() - 1 - suf])
        ++suf;
    const std::vector<int> ma(ia.begin() + long(pre), ia.end() - long(suf));
    const std::vector<int> mb(ib.begin() + long(pre), ib.end() - long(suf));

    bool ok = false;
    std::vector<Op> ops = myers(ma, mb, 4000, &ok);
    if (!ok) {   // too different: one big changed block
        ops.assign(ma.size(), Op::Delete);
        ops.insert(ops.end(), mb.size(), Op::Insert);
    }

    std::vector<Row> rows;
    for (size_t i = 0; i < pre; ++i)
        rows.push_back({int(i), int(i), Row::Same});

    int x = int(pre), y = int(pre);
    std::vector<int> dels, ins;
    auto flush = [&] {
        const size_t paired = std::min(dels.size(), ins.size());
        for (size_t i = 0; i < paired; ++i)
            rows.push_back({dels[i], ins[i], Row::Changed});
        for (size_t i = paired; i < dels.size(); ++i)
            rows.push_back({dels[i], -1, Row::Removed});
        for (size_t i = paired; i < ins.size(); ++i)
            rows.push_back({-1, ins[i], Row::Added});
        dels.clear();
        ins.clear();
    };
    for (Op op : ops) {
        switch (op) {
        case Op::Equal:
            flush();
            rows.push_back({x++, y++, Row::Same});
            break;
        case Op::Delete:
            dels.push_back(x++);
            break;
        case Op::Insert:
            ins.push_back(y++);
            break;
        }
    }
    flush();
    for (size_t i = 0; i < suf; ++i)
        rows.push_back({x++, y++, Row::Same});
    return rows;
}

int hunkCount(const std::vector<Row> &rows)
{
    int count = 0;
    bool inHunk = false;
    for (const Row &r : rows) {
        const bool diff = r.kind != Row::Same;
        if (diff && !inHunk)
            ++count;
        inHunk = diff;
    }
    return count;
}

std::vector<Hunk> hunks(const std::vector<Row> &rows)
{
    std::vector<Hunk> out;
    int nextA = 0, nextB = 0;   // first line of each side after the rows so far
    for (size_t i = 0; i < rows.size();) {
        const Row &r = rows[i];
        if (r.kind == Row::Same) {
            nextA = r.a + 1;
            nextB = r.b + 1;
            ++i;
            continue;
        }
        Hunk h;
        h.firstRow = int(i);
        h.aStart = h.aEnd = nextA;
        h.bStart = h.bEnd = nextB;
        for (; i < rows.size() && rows[i].kind != Row::Same; ++i) {
            if (rows[i].a >= 0)
                h.aEnd = nextA = rows[i].a + 1;
            if (rows[i].b >= 0)
                h.bEnd = nextB = rows[i].b + 1;
        }
        h.endRow = int(i);
        out.push_back(h);
    }
    return out;
}

namespace {

// Words, runs of spaces, or single other characters (UTF-8 sequences kept whole).
QList<QPair<int, int>> tokens(const QByteArray &s)
{
    QList<QPair<int, int>> out;
    auto kind = [](unsigned char c) {
        if (c == ' ' || c == '\t')
            return 1;
        if (std::isalnum(c) || c == '_' || c >= 0x80)
            return 2;
        return 3;
    };
    int i = 0;
    while (i < s.size()) {
        const int k = kind(uchar(s[i]));
        int j = i + 1;
        if (k != 3)
            while (j < s.size() && kind(uchar(s[j])) == k)
                ++j;
        out.append({i, j - i});
        i = j;
    }
    return out;
}

void addRange(QList<QPair<int, int>> &ranges, int start, int length)
{
    if (!ranges.isEmpty() && ranges.last().first + ranges.last().second == start)
        ranges.last().second += length;
    else
        ranges.append({start, length});
}

} // namespace

InlineChanges inlineChanges(const QByteArray &a, const QByteArray &b)
{
    const QList<QPair<int, int>> ta = tokens(a), tb = tokens(b);
    QList<QByteArray> wa, wb;
    for (const auto &[start, length] : ta)
        wa << a.mid(start, length);
    for (const auto &[start, length] : tb)
        wb << b.mid(start, length);
    InlineChanges out;
    for (const Row &r : align(wa, wb)) {
        if (r.kind == Row::Same)
            continue;
        if (r.a >= 0)
            addRange(out.a, ta[r.a].first, ta[r.a].second);
        if (r.b >= 0)
            addRange(out.b, tb[r.b].first, tb[r.b].second);
    }
    return out;
}

QByteArray unified(const QList<QByteArray> &a, const QList<QByteArray> &b, const std::vector<Row> &rows,
                   const QString &nameA, const QString &nameB, int context)
{
    const std::vector<Hunk> hs = hunks(rows);
    if (hs.empty())
        return {};
    QByteArray out = "--- " + nameA.toUtf8() + "\n+++ " + nameB.toUtf8() + "\n";
    size_t h = 0;
    while (h < hs.size()) {
        // Merge hunks whose context would touch.
        size_t last = h;
        while (last + 1 < hs.size() && hs[last + 1].aStart - hs[last].aEnd <= 2 * context)
            ++last;
        const int aFrom = std::max(0, hs[h].aStart - context);
        const int bFrom = std::max(0, hs[h].bStart - context);
        const int aTo = std::min(int(a.size()), hs[last].aEnd + context);
        const int bTo = std::min(int(b.size()), hs[last].bEnd + context);
        auto range = [](int from, int to) {
            const int n = to - from;
            // "-l,s": l is 1-based; an empty range names the line before it.
            return QByteArray::number(n == 0 ? from : from + 1) + (n == 1 ? QByteArray() : "," + QByteArray::number(n));
        };
        out += "@@ -" + range(aFrom, aTo) + " +" + range(bFrom, bTo) + " @@\n";
        int ai = aFrom, bi = bFrom;
        for (size_t k = h; k <= last; ++k) {
            for (; ai < hs[k].aStart; ++ai, ++bi)
                out += " " + a[ai] + "\n";
            for (; ai < hs[k].aEnd; ++ai)
                out += "-" + a[ai] + "\n";
            for (; bi < hs[k].bEnd; ++bi)
                out += "+" + b[bi] + "\n";
        }
        for (; ai < aTo; ++ai, ++bi)
            out += " " + a[ai] + "\n";
        h = last + 1;
    }
    return out;
}

} // namespace LineDiff
