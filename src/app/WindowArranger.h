#pragma once

#include <QList>
#include <QRect>
#include <QSize>
#include <QString>

// Window > Arrange Naturally (PN-Qt addition): sizes document windows by
// their content at the current zoom. Four algorithms; pressing the command
// again shows the next one (see variants()).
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

// The rectangles (in area coordinates, in item order): the first variant.
QList<QRect> arrange(const QList<Item> &items, const QSize &area);

// The layouts of the four algorithms, in this order (pressing Arrange
// Naturally again shows the next one):
//  - Columns: as many windows as possible complete at their natural size,
//    packed in columns or rows; the others share the rest in a grid.
//  - Recursive split: the area cut in two again and again, each side as big
//    as its windows need; straight edges, no gaps.
//  - Editor columns: full-height columns of stacked windows, like an IDE.
//  - Treemap: area in proportion to the amount of text, cells near square.
// The last three keep the order the windows have on screen (`current`:
// their geometries now, in item order; empty = item order). Identical
// layouts appear once; one that cannot give every window its minimum size
// is left out.
struct Variant {
    QString name;
    QList<QRect> rects;
};
QList<Variant> variants(const QList<Item> &items, const QSize &area, const QList<QRect> &current = {});

} // namespace WindowArranger
