#pragma once

#include "editor/SciNumbers.h"

#include <QByteArray>
#include <QList>

#include <Sci_Position.h>

class ScintillaEditBase;

// Fading change highlights (docs/follow-mode.md, "Fade engine"): lines that
// changed from outside (a reload, a growing log in Follow mode, an AI edit)
// light up and fade back to normal over a few seconds, a visual timestamp.
//
// The highlights are Scintilla indicators, so they are document data: they
// move with edits and every view of the document (splits, minimap) shows
// them. One hidden indicator carries a group id per range (when it started),
// a second one paints the range with a colour per range (blended from the
// highlight colour into the background by age), a third draws the thin mark
// where lines were removed. One timer for the whole application runs while
// anything is fading.
//
// Options > Visual Help > Change Highlights: editor.fade (on/off),
// editor.fadeSeconds, editor.fadeIntensity, editor.fadeSmooth.
namespace Fade {

constexpr int kIdIndicator = SciNumbers::FadeIdIndicator;
constexpr int kLineIndicator = SciNumbers::FadeLineIndicator;
constexpr int kRemovedIndicator = SciNumbers::FadeRemovedIndicator;

// Indicator styles of one view (called by StyleApplier::apply).
void setupView(ScintillaEditBase *sci);

// Highlights whole lines [first, last] (0-based). No-op with the option off.
// `durationMs` > 0 fades over that time instead of the option's.
void lines(ScintillaEditBase *sci, int first, int last, int durationMs = 0);
// The lines of a changed byte range [start, end); an empty range (text
// removed) gets the removed mark.
void range(ScintillaEditBase *sci, Sci_Position start, Sci_Position end);
// Marks the place where lines were removed: a thin line under `line`
// (above the first line: under line 0).
void removed(ScintillaEditBase *sci, int line);
// Removes every highlight of the document.
void clear(ScintillaEditBase *sci);

// Whether the document has highlights right now (tests, status).
bool active(ScintillaEditBase *sci);

// Splits UTF-8 text into lines as Scintilla does (after "\n", "\r\n" or a
// lone "\r"), each line with its line end; the last one may be empty.
QList<QByteArray> splitLines(const QByteArray &text);

// Replaces the text of the document with `utf8` by changing only the lines
// that differ (one undo step), so caret, selections, folds, bookmarks and
// the scroll position stay where they belong. The changed and inserted lines
// fade, removed spots get the mark (with the option on). Returns the counts
// for "Reloaded: 4 changes (+12 −3)".
struct Changes {
    int hunks = 0;
    int added = 0;     // lines in the new text that are new or changed
    int removed = 0;   // lines of the old text that went or changed
};
// `views` are all views of the document (the first one makes the change);
// their carets, anchors and top lines are moved through the diff, so a caret
// in a changed line stays in that line at the same column.
Changes replaceText(const QList<ScintillaEditBase *> &views, const QByteArray &utf8, bool highlight = true);

} // namespace Fade
