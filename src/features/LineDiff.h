#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

#include <vector>

// Line diff (Myers O(ND)) and the row alignment used to show two documents
// side by side or on top of each other. Shared by the window overlay and
// the Diff Result window.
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

// The lines as they are compared when differences in white space and/or in
// case do not count: without any white space, case-folded (Unicode, so Ä
// and ä are the same too). Compare these with align(), show the originals.
// One rule for the Diff window, the overlay and the MCP diff tool.
QList<QByteArray> comparable(const QList<QByteArray> &lines, bool ignoreWhitespace, bool ignoreCase);

// Number of blocks of consecutive non-Same rows.
int hunkCount(const std::vector<Row> &rows);

// A block of consecutive non-Same rows: rows [firstRow, endRow), lines
// [aStart, aEnd) of a and [bStart, bEnd) of b. An empty line range is the
// place where the other side's lines would go.
struct Hunk {
    int firstRow = 0;
    int endRow = 0;
    int aStart = 0;
    int aEnd = 0;
    int bStart = 0;
    int bEnd = 0;
};
std::vector<Hunk> hunks(const std::vector<Row> &rows);

// Changed parts within a pair of changed lines, by words: byte ranges
// (start, length) in each line, neighbouring ranges merged.
struct InlineChanges {
    QList<QPair<int, int>> a;
    QList<QPair<int, int>> b;
};
InlineChanges inlineChanges(const QByteArray &a, const QByteArray &b);

// Unified diff ("diff -u") of two documents given as lines (without line
// endings), `context` lines around each change; empty if they are equal.
QByteArray unified(const QList<QByteArray> &a, const QList<QByteArray> &b, const std::vector<Row> &rows,
                   const QString &nameA, const QString &nameB, int context = 3);

} // namespace LineDiff
