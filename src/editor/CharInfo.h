#pragma once

#include "editor/ByteView.h"
#include "editor/SciNumbers.h"

#include <QByteArray>
#include <QString>

#include <Sci_Position.h>

class EditorChild;
class ScintillaEditBase;

// What a character is (docs/hex-view.md "Character info"): its Unicode name,
// its bytes in the file and why it may deserve a look.
namespace CharInfo {

// "LATIN SMALL LETTER E WITH ACUTE"; empty for unassigned code points. The
// name table (data/unicode/names.z) is loaded on first use.
QString name(int codePoint);

// The plain ASCII a look-alike stands for: "\"" for a curly quote, "-" for a
// dash or minus sign, " " for a non-breaking space, "" for a zero-width
// character, "a" for a Cyrillic а; a null string when the character is not
// one. Cyrillic and Greek letters count only in a word with Latin letters
// (`mixedScript`).
QString asciiFor(int codePoint, bool mixedScript = true);
bool isCyrillicOrGreekLookAlike(int codePoint);
// A Cyrillic or Greek look-alike next to a Latin letter (prev/next: the
// code points around it, -1 at the ends): a word in mixed scripts.
bool inMixedScript(int codePoint, int prev, int next);

// Why the character deserves a look, or empty. -1 is an invalid byte.
QString warning(int codePoint, bool mixedScript = true);

struct Info {
    int codePoint = -1;     // -1: an invalid byte, -2: the end of the document
    QByteArray bytes;       // in the file's encoding
    QString name;
    QString warning;
};
// The character at a document position.
Info at(EditorChild *e, Sci_Position pos);
// "U+00E9 LATIN SMALL LETTER E WITH ACUTE · C3 A9"
QString summary(const Info &info);
QString codePointText(int codePoint);   // "U+00E9"
// One code point as text (one or two UTF-16 units); empty if it is no
// code point. Unlike QString::fromUcs4 it keeps U+FEFF, which Qt drops as a
// byte order mark.
QString text(int codePoint);

// Options > Visual Help > Mark characters: an indicator on suspicious (or
// all non-ASCII) characters in the visible lines, and invisible characters
// drawn as small labels (ZWSP, SHY, ...).
namespace Marks {
constexpr int kIndicator = SciNumbers::CharMarkIndicator;
void setupView(ScintillaEditBase *sci);
void update(ScintillaEditBase *sci);
// Whether the character at [p, p+available) is marked in this mode
// ("suspicious" or "nonAscii"); `prev`/`next` are the neighboring code points.
bool marked(const QString &mode, int codePoint, int prev, int next);
} // namespace Marks

} // namespace CharInfo
