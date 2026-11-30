#pragma once

#include "features/LineDiff.h"

#include <vector>

class EditorView;
class ScintillaEditBase;

// Shows two documents row-aligned (window overlay, Diff Result window):
// spacer rows are Scintilla annotations below a line (they count as display
// lines), spacers above line 1 are top padding of the view (EditorView).
namespace DiffLayout {

struct Layout {
    std::vector<int> rowOfA;      // display row of each line of a
    std::vector<int> rowOfB;
    int leadA = 0;                // spacer rows above line 1 of a
    int leadB = 0;
    std::vector<int> hunkRows;    // first row of each block of differences
};

// Sets the spacer annotations of both views (clearing all others).
Layout apply(ScintillaEditBase *a, ScintillaEditBase *b, const std::vector<LineDiff::Row> &rows);

// The row at the top of a view, and scrolling a view so `row` is at the top.
int rowOf(EditorView *view, int lead);
void setRow(EditorView *view, int lead, int row);

} // namespace DiffLayout
