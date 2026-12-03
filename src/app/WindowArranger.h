#pragma once

#include <QList>
#include <QRect>
#include <QSize>
#include <QString>

// Window > Arrange Naturally (PN-Qt addition): sizes document windows by
// their content at the current zoom. As many windows as possible are shown
// completely, each only as big as it needs to be; the others share the rest
// of the area so that as many lines as possible are visible. Packing in
// columns and in rows is tried, and the better result wins.
namespace WindowArranger {

// One document window, measured in its current state.
struct Item {
    int lines = 1;        // lines of text (what "complete" means)
    int columns = 1;      // longest line in character cells
    int lineHeight = 16;  // pixels per line
    int charWidth = 8;    // pixels per character cell
    QSize chrome;         // window size minus the text area (title, frame, margins; no scroll bars)
    int scrollBar = 0;    // scroll bar thickness: added when lines are cut off / not all lines fit

    QSize natural() const;   // the size that shows everything (no scroll bars needed)
    // The height that shows every line in a window `width` wide (with a
    // horizontal scroll bar if the lines are cut off).
    int heightFor(int width) const;
    int visibleLines(const QSize &size) const;
    int visibleColumns(const QSize &size) const;
};

// Smallest sensible window (title bar and a few lines).
QSize minimumSize(const Item &item);

// How good a layout is: visible lines, weighted by how much of the line
// width can be seen. Higher is better.
double score(const QList<Item> &items, const QList<QRect> &rects);

// The rectangles (in area coordinates, in item order): the balanced variant.
QList<QRect> arrange(const QList<Item> &items, const QSize &area);

// Layouts that weigh the compromises differently (pressing Arrange
// Naturally again shows the next one): Balanced (most readable lines),
// Active window first, Whole windows (as many complete windows as
// possible), Full line width (no cut-off lines), Most lines (cut or not).
// Identical layouts appear once; the balanced one is always first.
// `active`: index of the window in use, -1 if none.
struct Variant {
    QString name;
    QList<QRect> rects;
};
QList<Variant> variants(const QList<Item> &items, const QSize &area, int active = -1);

} // namespace WindowArranger
