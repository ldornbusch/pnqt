#pragma once

#include "editor/TextFile.h"
#include "editor/SciNumbers.h"

#include <QString>
#include <QStringList>

class ScintillaEditBase;
struct Scheme;

// PN's editing commands (Edit > Line / Selection / Comments, tabs/spaces,
// bookmarks, folding, ...) as plain functions on a Scintilla view, so they
// can be unit-tested without a window. Each command is one undo step.
//
// "Range" commands work on the lines touched by the selection, or on the
// whole document when nothing is selected.
namespace EditorCommands {

// Edit > Selection
void compressWhitespace(ScintillaEditBase *sci);   // runs of blanks -> one space (not indentation)
void stripTrailingBlanks(ScintillaEditBase *sci);

// Options > Files, on save: trailing blanks of every line / a line break at
// the end. Keep the caret; no-ops leave the undo history alone.
void stripTrailingBlanksAll(ScintillaEditBase *sci);
void ensureFinalNewline(ScintillaEditBase *sci);

// Options > Visual Help > "Highlight all instances of selected word": when
// the selection is one whole word, marks its other occurrences.
constexpr int kWordIndicator = SciNumbers::WordIndicator;
void highlightSelectedWord(ScintillaEditBase *sci);
void clearWordHighlight(ScintillaEditBase *sci);
void removeBlankLines(ScintillaEditBase *sci);
void joinLines(ScintillaEditBase *sci);            // selected lines -> one line
void splitLines(ScintillaEditBase *sci, int column); // wrap selected lines at column (0 = window width)

// Edit > Comments. Return false (and change nothing) if the scheme has no
// suitable comment tokens.
bool commentLine(ScintillaEditBase *sci, const Scheme &scheme);
bool commentStream(ScintillaEditBase *sci, const Scheme &scheme);
bool commentBlock(ScintillaEditBase *sci, const Scheme &scheme);
bool uncomment(ScintillaEditBase *sci, const Scheme &scheme);

// Edit > Convert Tabs to Spaces / Spaces to Tabs (uses the view's tab width).
// Tabs->spaces expands every tab; spaces->tabs only converts indentation.
void tabsToSpaces(ScintillaEditBase *sci);
void spacesToTabs(ScintillaEditBase *sci);

// Tools > Line Endings: sets the mode for new lines and optionally converts
// all existing line endings.
void setEolMode(ScintillaEditBase *sci, TextFile::Eol eol, bool convertExisting);

// Editor context menu > Indentation: indent/unindent the selected lines
// (or the caret line) by one indent step.
void indentLines(ScintillaEditBase *sci, bool unindent);

// Edit > Autocomplete: offers the scheme's keywords and the words in the
// document that start with the word before the caret.
// Without keywords: document words only (Options > Autocomplete). Returns
// false if there was nothing to offer.
// `extra`: more candidate words (tag names from ctags).
bool autocomplete(ScintillaEditBase *sci, const Scheme &scheme, bool keywords = true, const QStringList &extra = {});

// URL (http, https, ftp, file, mailto) under the caret, or empty.
QString urlAtCaret(ScintillaEditBase *sci);

// Edit > Clipboard Swap: selection <-> clipboard.
void clipboardSwap(ScintillaEditBase *sci);

// Brace under/before the caret -> its partner (Alt+[).
void gotoMatchingBrace(ScintillaEditBase *sci);

// Bookmarks: marker in the symbol margin. Numbered bookmarks 0..9 (Ctrl+K n
// sets, Ctrl+Q n jumps) use their own markers.
constexpr int kBookmarkMarker = SciNumbers::BookmarkMarker;
constexpr int kNumberedBookmarkFirst = SciNumbers::NumberedBookmarkFirst;          // markers 2..11
void defineBookmarkMarkers(ScintillaEditBase *sci);
void toggleBookmark(ScintillaEditBase *sci);
void nextBookmark(ScintillaEditBase *sci);
void previousBookmark(ScintillaEditBase *sci);
void clearBookmarks(ScintillaEditBase *sci);
void setNumberedBookmark(ScintillaEditBase *sci, int n);   // toggles if already on this line
bool jumpToNumberedBookmark(ScintillaEditBase *sci, int n);
bool hasBookmarks(ScintillaEditBase *sci);

// View > Folding
void toggleFoldAtCaret(ScintillaEditBase *sci);
void collapseAllFolds(ScintillaEditBase *sci);
void expandAllFolds(ScintillaEditBase *sci);

// Moves the caret to a 1-based line, unfolding and centring it.
void gotoLine(ScintillaEditBase *sci, int line);

// Document text as UTF-8 (helper for commands and tests).
QByteArray text(ScintillaEditBase *sci);

// Text through an outside program (scripts, tools with "text filter"):
// take the selection, or the whole document when nothing is selected or
// `wholeDocument`; later put the program's output in its place.
struct FilterInput {
    qint64 from = 0, to = 0;
    QByteArray text;          // [from, to)
    QByteArray fingerprint;   // of the whole document, to see it changed
};
FilterInput filterInput(ScintillaEditBase *sci, bool wholeDocument);
// Replaces [from, to) with `result` (or inserts it at the caret), one undo
// step, the new text selected (insert: the caret after it). The document's
// line endings are kept, and a final line end the input did not have is
// dropped (sort, tr and co. add one). False, and nothing changed, if the
// document is not the one the input came from any more.
bool applyFilterResult(ScintillaEditBase *sci, const FilterInput &in, QByteArray result, bool insertAtCaret = false);

} // namespace EditorCommands
