#pragma once

class ScintillaEditBase;
struct Scheme;
struct Theme;

// Styling of a view that shows a document (editor windows, Diff windows):
// the scheme and theme through StyleApplier, then what the editor features
// draw on top: change highlights, highlight patterns and character marks.
// StyleApplier itself knows nothing about those features.
namespace EditorStyle {

// Lexer, colors and the features' indicators; lexes the text again.
void apply(ScintillaEditBase *sci, const Scheme &scheme, const Theme &theme);

// Only the editor's own colors and the features' indicators; the lexer
// and the text's colors stay, nothing is lexed again.
void applyEditorColors(ScintillaEditBase *sci, const Theme &theme);

}   // namespace EditorStyle
