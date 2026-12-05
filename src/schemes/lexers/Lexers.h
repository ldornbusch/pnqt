#pragma once

// Lexers of our own for languages Lexilla does not cover (src/schemes/lexers),
// written against Lexilla's lexlib. Schemes name them like Lexilla lexers.

namespace Scintilla {
class ILexer5;
}

namespace PnLexers {

// Our lexers first, then Lexilla's CreateLexer. nullptr if nobody knows the name.
Scintilla::ILexer5 *create(const char *name);

// Names of our own lexers.
const char *const *names();

Scintilla::ILexer5 *createVelocity();
Scintilla::ILexer5 *createLog();

} // namespace PnLexers
