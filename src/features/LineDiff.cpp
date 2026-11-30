#include "features/LineDiff.h"

#include <QHash>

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

} // namespace LineDiff
