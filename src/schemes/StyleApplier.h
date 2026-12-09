#pragma once

#include <QColor>
#include <QList>
#include <QString>

class ScintillaEditBase;
struct Scheme;
struct Theme;

namespace StyleApplier {

// Sets the Lexilla lexer, keywords and properties of the scheme, then styles
// every lexer style through the theme's roles, plus the editor chrome
// (caret, selection, margins, fold markers, ...). Recolourises the document.
// Views that show a document use EditorStyle::apply, which adds what the
// editor features draw (change highlights, patterns, character marks).
void apply(ScintillaEditBase *sci, const Scheme &scheme, const Theme &theme);

// Only the part that does not depend on the language: caret, caret line,
// selection, margins, markers and indicators. The lexer and the text's
// colours stay as they are, so nothing is lexed again.
void applyEditorColours(ScintillaEditBase *sci, const Theme &theme);

// Semantic role for one style: the scheme's [styles] entry if present,
// otherwise derived from the lexer's style tags (TagsOfStyle), else "default".
QString roleForStyle(const Scheme &scheme, int style, const QString &lexerTags);

// An editor colour of the theme ([editor] table: "caret", "selection_bg",
// "template_field", ...), unless the user set one for the theme's mode in
// Options > Fonts and Colours (option "colors.light.<key>" / "colors.night.<key>").
QColor editorColour(const Theme &theme, const char *key, const QColor &fallback);
// The same for the current theme.
QColor editorColour(const char *key, const QColor &fallback);

// Colours of messages in the interface, not in the text (an error or a
// warning in a dialog or the status bar, "not found" in Quick Find): the
// theme's [editor] message_error, message_warning, message_error_bg. One
// red for every error, readable on the window background in both modes.
enum class Message { Error, Warning, ErrorBackground };
QColor messageColour(Message m);
// A style sheet for a label or line edit showing that message: text in the
// colour, or white text on ErrorBackground.
QString messageStyle(Message m);

// The keys that can be overridden, with their labels (Options.cpp).
struct ColourKey {
    const char *key;
    const char *label;
};
const QList<ColourKey> &userColourKeys();

} // namespace StyleApplier
