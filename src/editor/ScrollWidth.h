#pragma once

#include <cstddef>
#include <utility>
#include <vector>

class ScintillaEditBase;

// Keeps a view's horizontal scroll range at the width of its longest line.
// Scintilla's own width tracking only grows and only sees lines that were
// painted, so the scroll bar stayed after the long line was deleted. This
// scans the whole document (one fast pass over the text, then the longest
// lines measured in pixels) after loading, after deletions and multi-line
// inserts, and after zoom or style changes; typing on one line still grows
// the width through Scintilla's tracking.
namespace ScrollWidth {

// Starts watching the view (call once, after it has its document).
void attach(ScintillaEditBase *sci);

// Rescans soon (several calls in a row cost one scan). No-op for views
// that are not attached.
void schedule(ScintillaEditBase *sci);

// Rescans now and sets the width; returns it in pixels.
int update(ScintillaEditBase *sci);

// The `count` lines with the most display columns as (columns, line),
// fewest first. Tabs go to the next
// tab stop, UTF-8 continuation bytes don't count, and CR LF, LF and a lone
// CR end a line, as in Scintilla. Fast: line ends through memchr and the
// characters counted eight bytes at a time.
std::vector<std::pair<std::ptrdiff_t, std::ptrdiff_t>> widestLines(const char *text, std::ptrdiff_t length,
                                                                   int tab, std::size_t count);

} // namespace ScrollWidth
