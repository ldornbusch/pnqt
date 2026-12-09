#pragma once

#include "editor/TextFile.h"

#include <QByteArray>
#include <QColor>

#include <ScintillaEditBase.h>

// Small helpers every user of a Scintilla view needs: colours, the text,
// line endings. One copy, used by the editor, the panes, diff and MCP.
namespace SciUtil {

// QColor <-> Scintilla's colour value (0xBBGGRR).
inline int bgr(const QColor &c)
{
    return c.red() | (c.green() << 8) | (c.blue() << 16);
}

inline QColor fromBgr(sptr_t c)
{
    return QColor(int(c & 0xff), int((c >> 8) & 0xff), int((c >> 16) & 0xff));
}

// The whole document / the bytes of [start, end).
inline QByteArray text(const ScintillaEditBase *sci)
{
    return QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER)), int(sci->send(SCI_GETLENGTH)));
}

inline QByteArray range(const ScintillaEditBase *sci, sptr_t start, sptr_t end)
{
    // Never past the text: a position remembered a moment ago (the caret,
    // while Scintilla reports a deletion before it has moved it) may lie
    // behind the end by now, and Scintilla hands out the pointer unchecked.
    const sptr_t length = sci->send(SCI_GETLENGTH);
    start = qBound<sptr_t>(0, start, length);
    end = qBound<sptr_t>(0, end, length);
    if (end <= start)
        return {};
    return QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, start, end - start)),
                      int(end - start));
}

// Scintilla's own buffer, without a copy, for loops over much text. Valid
// only until the text changes; lengths are the caller's to keep right.
inline const char *characters(const ScintillaEditBase *sci)
{
    return reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER));
}

inline const char *rangePointer(const ScintillaEditBase *sci, sptr_t start, sptr_t length)
{
    return reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, uptr_t(start), length));
}

// Text into the document, by length (NUL bytes included).
inline sptr_t replaceTarget(ScintillaEditBase *sci, const QByteArray &utf8)
{
    return sci->send(SCI_REPLACETARGET, uptr_t(utf8.size()), reinterpret_cast<sptr_t>(utf8.constData()));
}

inline void insertText(ScintillaEditBase *sci, sptr_t pos, const QByteArray &utf8)
{
    // SCI_INSERTTEXT stops at a NUL byte: insert by length via the target.
    sci->send(SCI_SETTARGETRANGE, uptr_t(pos), pos);
    replaceTarget(sci, utf8);
}

inline void appendText(ScintillaEditBase *sci, const QByteArray &utf8)
{
    sci->send(SCI_APPENDTEXT, uptr_t(utf8.size()), reinterpret_cast<sptr_t>(utf8.constData()));
}

inline void addText(ScintillaEditBase *sci, const QByteArray &utf8)
{
    sci->send(SCI_ADDTEXT, uptr_t(utf8.size()), reinterpret_cast<sptr_t>(utf8.constData()));
}

// Replaces the whole document (one undo step, caret at the start). Unlike
// SCI_SETTEXT this takes a length, so NUL bytes do not cut the text short.
inline void setText(ScintillaEditBase *sci, const QByteArray &utf8)
{
    sci->send(SCI_BEGINUNDOACTION);
    sci->send(SCI_CLEARALL);
    addText(sci, utf8);
    sci->send(SCI_ENDUNDOACTION);
    sci->send(SCI_SETEMPTYSELECTION, 0);
}

// The font name of a style, whatever its length (Scintilla copies the whole
// name, so a buffer of a fixed size is not safe).
inline QByteArray styleFont(const ScintillaEditBase *sci, int style)
{
    const sptr_t n = sci->send(SCI_STYLEGETFONT, style, 0);
    if (n <= 0)
        return {};
    QByteArray font(int(n) + 1, '\0');
    sci->send(SCI_STYLEGETFONT, style, reinterpret_cast<sptr_t>(font.data()));
    font.truncate(int(qstrnlen(font.constData(), size_t(n))));
    return font;
}

// Line endings: TextFile::Eol <-> SC_EOL_*, and the bytes of one line end.
inline int eolMode(TextFile::Eol eol)
{
    switch (eol) {
    case TextFile::Eol::CrLf: return SC_EOL_CRLF;
    case TextFile::Eol::Cr: return SC_EOL_CR;
    case TextFile::Eol::Lf: break;
    }
    return SC_EOL_LF;
}

inline QByteArray eolBytes(TextFile::Eol eol)
{
    switch (eol) {
    case TextFile::Eol::CrLf: return "\r\n";
    case TextFile::Eol::Cr: return "\r";
    case TextFile::Eol::Lf: break;
    }
    return "\n";
}

inline QByteArray eolBytes(ScintillaEditBase *sci)
{
    switch (int(sci->send(SCI_GETEOLMODE))) {
    case SC_EOL_CRLF: return "\r\n";
    case SC_EOL_CR: return "\r";
    default: return "\n";
    }
}

} // namespace SciUtil
