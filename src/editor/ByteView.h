#pragma once

#include "editor/TextFile.h"

#include <QAbstractScrollArea>
#include <QPointer>
#include <QVector>

#include <Sci_Position.h>

class EditorChild;
class ScintillaEditBase;

// View > Byte View (docs/hex-view.md): the bytes of the open document as
// they are stored in the file (in its encoding, with the byte order mark),
// below the text: offset, hex bytes and characters, linked to the text.
namespace Bytes {

// What a character is, for its colour and the character info.
enum class Kind {
    Plain,          // one byte, nothing special
    MultiByte,      // a character of several bytes
    Bom,            // the byte order mark at the start of the file
    Invalid,        // a byte that is not valid UTF-8
    LineEnd,        // CR, LF
    Tab,
    Control,        // other control characters
    NoBreakSpace,   // U+00A0, U+2007, U+202F
    Invisible,      // zero-width characters, soft hyphen, direction marks, ...
};

// The kind of a code point that takes `length` bytes in the file.
Kind classify(int codePoint, int length);

// One character of the document as bytes in the file.
struct Unit {
    qint64 offset = 0;       // in the file
    int length = 1;          // bytes in the file
    Sci_Position pos = 0;    // in the document (UTF-8, as Scintilla has it)
    int posLength = 0;       // bytes in the document (0: the byte order mark)
    int codePoint = -1;      // -1: an invalid byte
    Kind kind = Kind::Plain;
    qint64 end() const { return offset + length; }
};

// Decodes one UTF-8 character: its code point and length, or -1 and 1 for
// an invalid byte (overlong forms, surrogates and truncated sequences too).
std::pair<int, int> decodeUtf8(const char *p, qint64 available);

// The document's bytes in the file's encoding, and where each character is
// on both sides. For UTF-8 the document bytes are the file bytes (behind
// the byte order mark) and are read straight from Scintilla; for UTF-16 and
// ANSI the encoded text and the starts of the characters are kept and
// rebuilt when the text changed.
class Map {
public:
    void reset(ScintillaEditBase *sci, TextFile::Encoding encoding);
    void invalidate() { m_dirty = true; }   // the text changed
    TextFile::Encoding encoding() const { return m_encoding; }
    bool direct() const;
    int bomLength() const { return int(m_bom.size()); }

    qint64 size();
    QByteArray bytes(qint64 offset, qint64 length);
    // The characters that overlap [from, to), in order.
    QVector<Unit> units(qint64 from, qint64 to);
    Unit unitAt(qint64 offset);
    // File offset of the character that starts at (or contains) a document
    // position; the document's end gives size().
    qint64 offsetOf(Sci_Position pos);

private:
    void ensure();
    Unit directUnit(const char *doc, qint64 docLength, Sci_Position pos) const;

    ScintillaEditBase *m_sci = nullptr;
    TextFile::Encoding m_encoding = TextFile::Encoding::Utf8;
    QByteArray m_bom;
    bool m_dirty = true;
    QByteArray m_encoded;                  // not UTF-8: the text in the file's encoding
    QVector<qint64> m_offsets, m_positions;   // start of every character, file / document
    QVector<int> m_codePoints;
};

} // namespace Bytes

class ByteView : public QAbstractScrollArea {
    Q_OBJECT
public:
    explicit ByteView(EditorChild *child, QWidget *parent = nullptr);

    // Follows this text view of the window too (Window > Split).
    void attach(ScintillaEditBase *sci);
    Bytes::Map &map() { return m_map; }
    int rowBytes() const { return m_rowBytes; }
    void setRowBytes(int n);
    qint64 caretOffset() const { return m_caret; }
    // The selected bytes [from, to); from == to: none.
    std::pair<qint64, qint64> selection() const;
    // Puts the caret on a byte (and selects up to `anchor`); selects the
    // characters these bytes belong to in the text.
    void setCaret(qint64 offset, qint64 anchor = -1);
    // Top-left byte offset, for tests.
    qint64 firstVisibleOffset() const;
    // Byte under a point of the viewport, or -1; *inChars: in the character column.
    qint64 offsetAt(const QPoint &p, bool *inChars = nullptr) const;
    // Rectangle of a byte in the hex column (viewport coordinates).
    QRect byteRect(qint64 offset) const;

    // Overwrite mode (docs/hex-view.md): replaces bytes from `offset` on
    // with `bytes`, as an edit of the document (Ctrl+Z undoes it). Never
    // changes the length of the file; refuses the byte order mark, a write
    // protected document and bytes that the encoding can't hold (UTF-16).
    // A short note says when the overwrite split or merged characters.
    bool overwrite(qint64 offset, const QByteArray &bytes, QString *error = nullptr);
    // The column typing goes to: hex digits or characters (Tab switches).
    bool typingCharacters() const { return m_charSide; }
    void setTypingCharacters(bool on);
    QString message() const { return m_message; }

    // From the text: the text changed, the encoding changed, the caret moved.
    void documentChanged();
    void encodingChanged();
    void syncFromEditor();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    bool focusNextPrevChild(bool next) override;
    bool event(QEvent *event) override;
    bool viewportEvent(QEvent *event) override;
    void scrollContentsBy(int dx, int dy) override;

private:
    void restyle();
    void updateInfo();
    void updateScrollBars();
    void ensureVisible(qint64 offset);
    void pushToEditor();
    void copyHex();
    QString describe(const Bytes::Unit &u) const;
    int hexX(int column) const;    // x of a byte's hex digits in a row
    int charX(int column) const;   // x of a byte's character
    int offsetDigits();

    QPointer<EditorChild> m_child;
    class QLabel *m_info = nullptr;   // the character at the caret, below the bytes
    Bytes::Map m_map;
    int m_rowBytes = 16;
    QFont m_font;
    int m_charW = 8, m_lineH = 16, m_ascent = 12;
    qint64 m_caret = 0, m_anchor = 0;
    Sci_Position m_lastDocCaret = -1;
    bool m_dragging = false;
    bool m_pushing = false;   // the text's selection is being set from here
    bool m_charSide = false;  // typing goes to the character column
    int m_nibble = -1;        // the first hex digit typed for the caret's byte
    QString m_message;        // a note about the last overwrite
};
