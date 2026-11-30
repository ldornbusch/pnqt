#pragma once

#include <QString>

class ScintillaEditBase;
struct Scheme;
struct Theme;

namespace StyleApplier {

// Sets the Lexilla lexer, keywords and properties of the scheme, then styles
// every lexer style through the theme's roles, plus the editor chrome
// (caret, selection, margins, fold markers, ...). Recolourises the document.
void apply(ScintillaEditBase *sci, const Scheme &scheme, const Theme &theme);

// Semantic role for one style: the scheme's [styles] entry if present,
// otherwise derived from the lexer's style tags (TagsOfStyle), else "default".
QString roleForStyle(const Scheme &scheme, int style, const QString &lexerTags);

} // namespace StyleApplier
