#pragma once

#include <QByteArray>
#include <QList>

#include <vector>

// Line diff (Myers O(ND)) and the row alignment used to show two documents
// side by side or on top of each other. Shared by the window overlay and,
// in milestone 3, the Diff Result window.
namespace LineDiff {

// One display row. `a` is a line of the old/other document, `b` a line of
// the new/own document, -1 where that side has an empty spacer row.
struct Row {
    enum Kind { Same, Changed, Removed, Added };
    int a = -1;
    int b = -1;
    Kind kind = Same;
};

// Rows covering both documents in order. Within a block of differences,
// old and new lines are paired up as Changed rows (same row on both sides);
// the rest are Removed (only in a) or Added (only in b).
std::vector<Row> align(const QList<QByteArray> &a, const QList<QByteArray> &b);

// Number of blocks of consecutive non-Same rows.
int hunkCount(const std::vector<Row> &rows);

} // namespace LineDiff
