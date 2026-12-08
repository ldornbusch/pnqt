#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

// Decoding/encoding of text files to and from the UTF-8 that Scintilla works
// with. Keeps the file's encoding and line endings so a load/save round trip
// does not change bytes the user did not edit.
namespace TextFile {

// Encodings: UTF-8, UTF-8 with BOM, UTF-16 LE/BE, ANSI (PN called them
// "UTF-8 No Mark" and "UTF-8").
enum class Encoding { Ansi, Utf8Bom, Utf16BE, Utf16LE, Utf8 };

enum class Eol { CrLf, Lf, Cr };

struct Decoded {
    QByteArray utf8;      // document text as UTF-8, without BOM
    Encoding encoding = Encoding::Utf8;
    Eol eol = Eol::Lf;
    // Not text (NUL bytes, many control bytes): the bytes are kept exactly
    // as they are (`utf8` is the raw file, `encoding` UTF-8), to be shown in
    // the Byte View, write-protected.
    bool binary = false;
    // UTF-16 with an odd number of bytes: the last byte (0-255), which is
    // not in `utf8` (saving leaves it out); -1 when there is none.
    // Unpaired surrogates are kept: they are in `utf8` as the three bytes
    // ED A0..BF xx (not valid UTF-8) and encode() writes them back.
    int oddByte = -1;
};

// NUL bytes or more than 10% control bytes in the first 64 KB.
bool looksBinary(const QByteArray &raw);
// Strict UTF-8 (RFC 3629): no overlong forms, no surrogates, nothing cut off.
bool isValidUtf8(const QByteArray &raw);

// Detects BOMs, then files that are not text (looksBinary), then valid
// UTF-8, then falls back to ANSI
// (Windows-1252 on Linux, the system code page on Windows).
Decoded decode(const QByteArray &raw, Eol defaultEol);
// Decodes as `encoding` whatever the bytes look like (File > Open with a
// chosen encoding); a matching byte order mark is skipped.
Decoded decodeAs(const QByteArray &raw, Encoding encoding, Eol defaultEol);

// Converts UTF-8 document text back to the file's encoding, adding a BOM where
// the encoding has one. Characters ANSI can't represent come out as '?';
// canEncode() checks for that first.
QByteArray encode(const QByteArray &utf8, Encoding encoding);
bool canEncode(const QByteArray &utf8, Encoding encoding);

// Writes a file so that it is either complete or untouched: into a
// temporary file next to it, renamed over it at the end (QSaveFile).
// On failure `error` gets the system's message.
bool writeAtomic(const QString &path, const QByteArray &bytes, QString *error = nullptr);

// Decodes a file that arrives in pieces (Follow File): keeps what a piece
// ends in the middle of (part of a UTF-8 or UTF-16 character, a multi-byte
// ANSI character) for the next one. A byte order mark at the very start is
// skipped. UTF-8 bytes pass through as they are (invalid ones too).
class StreamDecoder {
public:
    explicit StreamDecoder(Encoding encoding);
    ~StreamDecoder();
    StreamDecoder(const StreamDecoder &) = delete;
    StreamDecoder &operator=(const StreamDecoder &) = delete;
    QByteArray decode(const QByteArray &chunk);   // UTF-8
    void reset();                                 // the file starts over

private:
    struct Private;
    Private *d;
};

// Line ending of the first line break, or defaultEol if there is none.
Eol detectEol(const QByteArray &text, Eol defaultEol);

Eol platformEol();
QString encodingName(Encoding encoding);
QString eolName(Eol eol);
// Option values (Options > Defaults): "crlf"/"lf"/"cr",
// "utf8"/"utf8bom"/"utf16le"/"utf16be"/"ansi". Unknown: platform EOL / UTF-8.
Eol eolFromName(const QString &name);
Encoding encodingFromName(const QString &name);

// PN's multi-byte code pages for ANSI files that this system can convert:
// (label, codec name) - Shift-JIS, GBK, Unified Hangul, Big5, Johab.
QList<QPair<QString, QString>> multiByteCodePages();

} // namespace TextFile
