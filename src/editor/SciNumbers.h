#pragma once

// Every Scintilla indicator and marker number PN-Qt uses, in one place.
// A view has 36 indicators (0-7 belong to the lexers, 8 and up are free)
// and 32 markers per line (25-31 are the fold margin's). Two features that
// took the same number would draw over each other without any error, so a
// new one gets the next free number here, and nowhere else is a number
// written out.
namespace SciNumbers {

// Indicators (ranges of text).
enum Indicator {
    FindIndicator = 8,           // Search: Mark All
    DiffInlineIndicator = 9,     // Diff window: the changed part of a changed line
    WordIndicator = 10,          // the other occurrences of the selected word
    ClipFieldIndicator = 13,     // text clips: the fields to fill in
    FadeIdIndicator = 14,        // change highlights: which change a range belongs to
    FadeLineIndicator = 15,      // change highlights: changed lines
    FadeRemovedIndicator = 16,   // change highlights: where lines were removed
    PatternIndicator = 17,       // highlight patterns (followed files)
    CharMarkIndicator = 18,      // Options > Visual Help > Mark characters
};

// Markers (whole lines).
enum Marker {
    BookmarkMarker = 1,              // the plain bookmark
    NumberedBookmarkFirst = 2,       // 2..11: the numbered bookmarks 0-9
    DiffAddedMarker = 20,            // Diff window and overlay: line only on this side
    DiffRemovedMarker = 21,          // ... line only on the other side
    DiffChangedMarker = 22,          // Diff window: a changed line
    FollowNoteMarker = 23,           // Follow File: a line it wrote (separator, note), not from the file
};

}   // namespace SciNumbers
