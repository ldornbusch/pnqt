#pragma once

#include "editor/TextFile.h"

#include <QByteArray>
#include <QString>

class EditorChild;

// Targeted fixes for encoding problems (docs/hex-view.md): through the text,
// one undo step each, changed lines light up. Tools > Fix Characters and
// File > Encoding > Reinterpret As; also MCP fix_characters.
namespace EncodingFixes {

enum class Fix {
    Spaces,           // non-breaking and other unusual spaces -> ' '
    Invisible,        // zero-width characters, soft hyphens, BOM in the text, direction controls -> removed
    LookAlikes,       // curly quotes, dashes, ellipsis, full-width forms, Cyrillic/Greek in Latin words -> ASCII
    InvalidReplace,   // invalid bytes -> U+FFFD
    InvalidRemove,    // invalid bytes -> removed
    InvalidAnsi,      // invalid bytes -> read as ANSI (Windows-1252), e.g. a Latin-1 'é' in a UTF-8 file
};

struct Result {
    QByteArray text;
    int count = 0;   // characters (or bytes) changed
};

// The fix applied to UTF-8 text (invalid bytes allowed).
Result apply(Fix fix, const QByteArray &utf8);
// Every line ending made `eol`; count = line endings changed.
Result normalizeLineEndings(const QByteArray &utf8, TextFile::Eol eol);
// The bytes the text has in `from` (with its byte order mark), read as `to`.
QByteArray reinterpret(const QByteArray &utf8, TextFile::Encoding from, TextFile::Encoding to);

// On a document: the selection, or the whole text without one. Returns the
// count; `error` says why nothing was done (write protected).
int applyTo(EditorChild *e, Fix fix, QString *error = nullptr);
int normalizeLineEndings(EditorChild *e, QString *error = nullptr);
// Reads the file's bytes again as another encoding (the whole document) and
// makes that the document's encoding.
bool reinterpretAs(EditorChild *e, TextFile::Encoding to, QString *error = nullptr);

QString fixName(Fix fix);   // for messages
// "nbsp" etc. for MCP / ids.
QString fixId(Fix fix);
bool fixFromId(const QString &id, Fix *fix);

} // namespace EncodingFixes
