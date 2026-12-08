#pragma once

#include "editor/SciNumbers.h"

#include <QString>

class ScintillaEditBase;

// Find/replace in one Scintilla view: the engine behind PN's Find and
// Replace dialog, Quick Find and the toolbar find box.
namespace Search {

struct Options {
    QString findText;
    QString replaceText;
    bool matchCase = false;
    bool wholeWord = false;
    bool regex = false;            // PCRE (features/Regex.h): look-behind, named groups, \< \>; $1, ${name}, \U in replacements
    bool backslashes = false;      // \n \t \r \\ \xHH in plain-text find/replace
    bool searchUp = false;
    bool wrap = true;
    bool inSelection = false;      // Replace All / Mark All only inside the selection
};

enum class Result {
    Found,
    FoundAfterWrap,   // found, after wrapping past the end (or start) of the document
    NotFound,
    BadPattern,       // invalid regular expression
};

// Selects the next match after (or before, with searchUp) the selection.
Result findNext(ScintillaEditBase *sci, const Options &opt);

// If the selection is a match, replaces it; then selects the next match.
Result replace(ScintillaEditBase *sci, const Options &opt);

// Replaces all matches (in the document or the selection) as one undo step.
// Returns the count, or -1 for an invalid pattern.
int replaceAll(ScintillaEditBase *sci, const Options &opt);

// Highlights all matches with the find indicator and returns the count
// (-1 for an invalid pattern). clearMarks() removes the highlights.
constexpr int kFindIndicator = SciNumbers::FindIndicator;
int markAll(ScintillaEditBase *sci, const Options &opt);
void clearMarks(ScintillaEditBase *sci);

// Word at the caret, or the selection if there is one (single line only).
QString wordAtCaret(ScintillaEditBase *sci);

// Why a regular expression is invalid ("" if it is valid or not a regex).
QString patternError(const Options &opt);

// Expands \n \t \r \0 \\ \xHH; exposed for tests.
QByteArray expandBackslashes(const QString &s);

} // namespace Search
