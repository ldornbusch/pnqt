#include "editor/ByteView.h"

#include "editor/SciUtil.h"
#include "editor/CharInfo.h"
#include "editor/EditorChild.h"
#include "prefs/Registry.h"
#include "schemes/StyleApplier.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QFontDatabase>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QScrollBar>
#include <QToolTip>

#include <algorithm>

namespace Bytes {

Kind classify(int cp, int length)
{
    if (cp < 0)
        return Kind::Invalid;
    if (cp == 0x0A || cp == 0x0D)
        return Kind::LineEnd;
    if (cp == 0x09)
        return Kind::Tab;
    if (cp < 0x20 || (cp >= 0x7F && cp <= 0x9F))
        return Kind::Control;
    if (cp == 0xA0 || cp == 0x2007 || cp == 0x202F)
        return Kind::NoBreakSpace;
    if (cp == 0xAD || cp == 0x34F || cp == 0x61C || cp == 0x180E || (cp >= 0x200B && cp <= 0x200F)
        || (cp >= 0x2028 && cp <= 0x202E) || (cp >= 0x2060 && cp <= 0x2064) || (cp >= 0x2066 && cp <= 0x206F)
        || cp == 0xFEFF)
        return Kind::Invisible;
    return length > 1 ? Kind::MultiByte : Kind::Plain;
}

std::pair<int, int> decodeUtf8(const char *s, qint64 available)
{
    if (available <= 0)
        return {-1, 1};
    const auto *p = reinterpret_cast<const uchar *>(s);
    const uchar c = p[0];
    if (c < 0x80)
        return {c, 1};
    int length, cp, min;
    if (c >= 0xC2 && c <= 0xDF) {
        length = 2, cp = c & 0x1F, min = 0x80;
    } else if (c >= 0xE0 && c <= 0xEF) {
        length = 3, cp = c & 0x0F, min = 0x800;
    } else if (c >= 0xF0 && c <= 0xF4) {
        length = 4, cp = c & 0x07, min = 0x10000;
    } else {
        return {-1, 1};
    }
    if (available < length)
        return {-1, 1};
    for (int i = 1; i < length; ++i) {
        if ((p[i] & 0xC0) != 0x80)
            return {-1, 1};
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return {-1, 1};
    return {cp, length};
}

void Map::reset(ScintillaEditBase *sci, TextFile::Encoding encoding)
{
    m_sci = sci;
    m_encoding = encoding;
    switch (encoding) {
    case TextFile::Encoding::Utf8Bom:
        m_bom = QByteArray("\xEF\xBB\xBF");
        break;
    case TextFile::Encoding::Utf16LE:
        m_bom = QByteArray("\xFF\xFE");
        break;
    case TextFile::Encoding::Utf16BE:
        m_bom = QByteArray("\xFE\xFF");
        break;
    default:
        m_bom.clear();
    }
    m_dirty = true;
    m_encoded.clear();
    m_offsets.clear();
    m_positions.clear();
    m_codePoints.clear();
}

bool Map::direct() const
{
    return m_encoding == TextFile::Encoding::Utf8 || m_encoding == TextFile::Encoding::Utf8Bom;
}

void Map::ensure()
{
    if (!m_dirty || direct() || !m_sci)
        return;
    m_dirty = false;
    const qint64 length = m_sci->send(SCI_GETLENGTH);
    const QByteArray utf8(reinterpret_cast<const char *>(m_sci->send(SCI_GETCHARACTERPOINTER)), length);
    m_positions.clear();
    m_codePoints.clear();
    m_offsets.clear();
    const bool utf16 = m_encoding == TextFile::Encoding::Utf16LE || m_encoding == TextFile::Encoding::Utf16BE;
    for (qint64 pos = 0; pos < length;) {
        auto [cp, l] = decodeUtf8(utf8.constData() + pos, length - pos);
        // An unpaired surrogate kept from a UTF-16 file (TextFile): three
        // bytes here, one code unit in the file.
        const auto *u = reinterpret_cast<const uchar *>(utf8.constData() + pos);
        if (utf16 && cp < 0 && length - pos >= 3 && u[0] == 0xED && u[1] >= 0xA0 && u[1] <= 0xBF && (u[2] & 0xC0) == 0x80)
            l = 3;
        m_positions.append(pos);
        m_codePoints.append(cp);
        pos += l;
    }
    m_encoded = TextFile::encode(utf8, m_encoding);
    if (!m_bom.isEmpty() && m_encoded.startsWith(m_bom))
        m_encoded.remove(0, m_bom.size());
    const bool singleByte = !utf16 && m_encoded.size() == m_positions.size();
    m_offsets.reserve(m_positions.size());
    qint64 offset = m_bom.size();
    for (int i = 0; i < m_positions.size(); ++i) {
        m_offsets.append(offset);
        const int cp = m_codePoints[i];
        if (utf16)
            offset += cp > 0xFFFF ? 4 : 2;
        else if (singleByte)
            offset += 1;
        else   // a multi-byte code page: encode the character on its own
            offset += TextFile::encode(cp < 0 ? QByteArray("?") : QString::fromUcs4(reinterpret_cast<const char32_t *>(&cp), 1).toUtf8(),
                                       m_encoding)
                          .size();
    }
}

qint64 Map::size()
{
    if (!m_sci)
        return 0;
    if (direct())
        return m_bom.size() + m_sci->send(SCI_GETLENGTH);
    ensure();
    return m_bom.size() + m_encoded.size();
}

QByteArray Map::bytes(qint64 offset, qint64 length)
{
    const qint64 total = size();
    offset = std::clamp<qint64>(offset, 0, total);
    length = std::clamp<qint64>(length, 0, total - offset);
    QByteArray out;
    out.reserve(length);
    const qint64 bom = m_bom.size();
    if (offset < bom) {
        const qint64 n = std::min(bom - offset, length);
        out += m_bom.mid(offset, n);
        offset += n;
        length -= n;
    }
    if (length <= 0)
        return out;
    if (direct()) {
        const char *p = reinterpret_cast<const char *>(m_sci->send(SCI_GETRANGEPOINTER, uptr_t(offset - bom), length));
        out.append(p, length);
    } else {
        out += m_encoded.mid(offset - bom, length);
    }
    return out;
}

Unit Map::directUnit(const char *doc, qint64 docLength, Sci_Position pos) const
{
    const auto [cp, l] = decodeUtf8(doc + pos, docLength - pos);
    Unit u;
    u.offset = m_bom.size() + pos;
    u.length = l;
    u.pos = pos;
    u.posLength = l;
    u.codePoint = cp;
    u.kind = classify(cp, l);
    return u;
}

QVector<Unit> Map::units(qint64 from, qint64 to)
{
    QVector<Unit> out;
    const qint64 total = size();
    from = std::max<qint64>(from, 0);
    to = std::min(to, total);
    if (from >= to)
        return out;
    const qint64 bom = m_bom.size();
    if (from < bom) {
        Unit u;
        u.offset = 0;
        u.length = int(bom);
        u.codePoint = 0xFEFF;
        u.kind = Kind::Bom;
        out.append(u);
    }
    if (to <= bom)
        return out;
    const qint64 docLength = m_sci->send(SCI_GETLENGTH);
    if (direct()) {
        const qint64 docFrom = std::max(from, bom) - bom, docTo = to - bom;
        // A window of the document around the range, so a character that
        // starts before it or ends after it is read whole.
        const qint64 winStart = std::max<qint64>(0, docFrom - 3);
        const qint64 winEnd = std::min(docLength, docTo + 3);
        const char *win = reinterpret_cast<const char *>(m_sci->send(SCI_GETRANGEPOINTER, uptr_t(winStart), winEnd - winStart));
        const char *doc = win - winStart;   // indexed by document position, only within the window
        qint64 start = docFrom;
        for (int k = 1; k <= 3 && docFrom - k >= winStart; ++k) {
            const auto [cp, l] = decodeUtf8(doc + docFrom - k, winEnd - (docFrom - k));
            if (cp >= 0 && l > k) {
                start = docFrom - k;
                break;
            }
            if (cp >= 0)   // an earlier character ends before docFrom
                break;
        }
        for (qint64 pos = start; pos < docTo;) {
            const Unit u = directUnit(doc, winEnd, pos);
            out.append(u);
            pos += u.length;
        }
        return out;
    }
    ensure();
    const qint64 n = m_offsets.size();
    qint64 i = std::upper_bound(m_offsets.begin(), m_offsets.end(), from) - m_offsets.begin() - 1;
    i = std::max<qint64>(i, 0);
    for (; i < n && m_offsets[i] < to; ++i) {
        Unit u;
        u.offset = m_offsets[i];
        u.length = int((i + 1 < n ? m_offsets[i + 1] : bom + m_encoded.size()) - u.offset);
        u.pos = m_positions[i];
        u.posLength = int((i + 1 < n ? m_positions[i + 1] : docLength) - u.pos);
        u.codePoint = m_codePoints[i];
        u.kind = classify(u.codePoint, u.length);
        if (u.end() > from)
            out.append(u);
    }
    return out;
}

Unit Map::unitAt(qint64 offset)
{
    const QVector<Unit> us = units(offset, offset + 1);
    for (const Unit &u : us)
        if (offset >= u.offset && offset < u.end())
            return u;
    Unit end;   // the end of the file
    end.offset = size();
    end.length = 0;
    end.pos = m_sci ? m_sci->send(SCI_GETLENGTH) : 0;
    return end;
}

qint64 Map::offsetOf(Sci_Position pos)
{
    if (!m_sci)
        return 0;
    const qint64 docLength = m_sci->send(SCI_GETLENGTH);
    pos = std::clamp<Sci_Position>(pos, 0, docLength);
    if (direct())
        return m_bom.size() + pos;
    ensure();
    if (pos >= docLength)
        return size();
    qint64 i = std::lower_bound(m_positions.begin(), m_positions.end(), pos) - m_positions.begin();
    if (i >= m_positions.size() || m_positions[i] != pos)
        --i;   // inside a character: its start
    return i < 0 ? m_bom.size() : m_offsets[i];
}

} // namespace Bytes

// ---------------------------------------------------------------- the view

namespace {

using SciUtil::fromBgr;

bool dark()
{
    return ThemeManager::instance().isNight();
}

QColor kindColour(Bytes::Kind k)
{
    const bool d = dark();
    switch (k) {
    case Bytes::Kind::Invalid:
        return StyleApplier::editorColour("byte_invalid", d ? QColor(0x80, 0x20, 0x20) : QColor(0xff, 0xb0, 0xb0));
    case Bytes::Kind::Bom:
        return StyleApplier::editorColour("byte_bom", d ? QColor(0x5a, 0x30, 0x70) : QColor(0xe0, 0xc8, 0xf0));
    case Bytes::Kind::LineEnd:
    case Bytes::Kind::Tab:
        return StyleApplier::editorColour("byte_eol", d ? QColor(0x24, 0x40, 0x58) : QColor(0xd8, 0xe8, 0xf8));
    case Bytes::Kind::NoBreakSpace:
        return StyleApplier::editorColour("byte_nbsp", d ? QColor(0x70, 0x58, 0x10) : QColor(0xff, 0xe0, 0x90));
    case Bytes::Kind::Invisible:
    case Bytes::Kind::Control:
        return StyleApplier::editorColour("byte_invisible", d ? QColor(0x80, 0x48, 0x10) : QColor(0xff, 0xc8, 0x88));
    case Bytes::Kind::MultiByte:
        return StyleApplier::editorColour("byte_multibyte", d ? QColor(0x2a, 0x40, 0x30) : QColor(0xe4, 0xf4, 0xe4));
    case Bytes::Kind::Plain:
        break;
    }
    return {};
}

// What the character column shows for a character.
QString glyph(const Bytes::Unit &u)
{
    switch (u.kind) {
    case Bytes::Kind::Invalid:
        return QStringLiteral("�");
    case Bytes::Kind::LineEnd:
        return u.codePoint == 0x0D ? QStringLiteral("␍") : QStringLiteral("␊");
    case Bytes::Kind::Tab:
        return QStringLiteral("␉");
    case Bytes::Kind::NoBreakSpace:
        return QStringLiteral("␣");
    case Bytes::Kind::Bom:
    case Bytes::Kind::Control:
    case Bytes::Kind::Invisible:
        return QStringLiteral("·");
    default:
        break;
    }
    const char32_t cp = char32_t(u.codePoint);
    QString s = QString::fromUcs4(&cp, 1);
    const QChar::Category cat = QChar::category(cp);
    if (cat == QChar::Mark_NonSpacing || cat == QChar::Mark_SpacingCombining || cat == QChar::Mark_Enclosing)
        s.prepend(QChar(0x25CC));   // a combining mark on a dotted circle
    return s;
}

} // namespace

ByteView::ByteView(EditorChild *child, QWidget *parent) : QAbstractScrollArea(parent), m_child(child)
{
    setObjectName(QStringLiteral("byteView"));
    setFocusPolicy(Qt::StrongFocus);
    setFrameShape(QFrame::NoFrame);
    // paintEvent fills the whole viewport itself. With Qt's own fill the
    // viewport counts as opaque, and under a window's transparency (the
    // opacity effect) Qt then skipped the window background below it: the
    // bytes came out mixed with black instead of with what is underneath.
    viewport()->setAutoFillBackground(false);
    m_rowBytes = std::clamp(Prefs::text(QStringLiteral("byteView.rowBytes")).toInt(), 8, 32);
    m_map.reset(child->editor(), child->encoding());
    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("byteView.info"));
    m_info->setTextFormat(Qt::PlainText);
    m_info->setContentsMargins(6, 1, 6, 1);
    m_info->setToolTip(tr("The character at the caret of the byte view: code point, name, bytes"));
    for (ScintillaEditBase *sci : child->views())
        attach(sci);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &ByteView::restyle);
    connect(&Prefs::Registry::instance(), &Prefs::Registry::changed, this, [this](const QString &id) {
        if (id == QLatin1String("byteView.rowBytes"))
            setRowBytes(Prefs::text(id).toInt());
    });
    restyle();
    syncFromEditor();
}

void ByteView::attach(ScintillaEditBase *sci)
{
    connect(sci, &ScintillaEditBase::updateUi, this, [this, sci](Scintilla::Update) {
        if (m_child && sci == m_child->editor())
            syncFromEditor();
    });
    connect(sci, &ScintillaEditBase::zoom, this, [this, sci](int) {
        if (m_child && sci == m_child->editor())
            restyle();
    });
    connect(sci, &ScintillaEditBase::modified, this,
            [this](Scintilla::ModificationFlags type, Scintilla::Position, Scintilla::Position, Scintilla::Position,
                   const QByteArray &, Scintilla::Position, Scintilla::FoldLevel, Scintilla::FoldLevel) {
                if (int(type) & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
                    documentChanged();
            });
}

void ByteView::setRowBytes(int n)
{
    n = n <= 8 ? 8 : n >= 32 ? 32 : 16;
    if (n == m_rowBytes)
        return;
    const qint64 top = firstVisibleOffset();
    m_rowBytes = n;
    updateScrollBars();
    verticalScrollBar()->setValue(int(top / m_rowBytes));
    ensureVisible(m_caret);
    viewport()->update();
}

std::pair<qint64, qint64> ByteView::selection() const
{
    return {std::min(m_anchor, m_caret), std::max(m_anchor, m_caret)};
}

qint64 ByteView::firstVisibleOffset() const
{
    return qint64(verticalScrollBar()->value()) * m_rowBytes;
}

void ByteView::restyle()
{
    ScintillaEditBase *sci = m_child ? m_child->editor() : nullptr;
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (sci) {
        const int size = int(sci->send(SCI_STYLEGETSIZE, STYLE_DEFAULT)) + int(sci->send(SCI_GETZOOM));
        f.setPointSize(std::max(6, size));
    }
    m_font = f;
    const QFontMetrics fm(f);
    m_charW = std::max(1, fm.horizontalAdvance(QLatin1Char('0')));
    m_lineH = fm.height();
    m_ascent = fm.ascent();
    const int infoHeight = m_info->sizeHint().height();
    setViewportMargins(0, 0, 0, infoHeight);
    updateScrollBars();
    viewport()->update();
}

int ByteView::offsetDigits()
{
    return m_map.size() > 0xFFFFFFFFLL ? 12 : 8;
}

int ByteView::hexX(int column) const
{
    const int digits = const_cast<ByteView *>(this)->offsetDigits();
    return 4 + (digits + 2) * m_charW + (column * 3 + column / 8) * m_charW;
}

int ByteView::charX(int column) const
{
    return hexX(m_rowBytes) + m_charW + column * m_charW;
}

void ByteView::updateScrollBars()
{
    const qint64 rows = m_map.size() / m_rowBytes + 1;
    const int visible = std::max(1, viewport()->height() / std::max(1, m_lineH));
    verticalScrollBar()->setRange(0, int(std::max<qint64>(0, rows - visible)));
    verticalScrollBar()->setPageStep(visible);
    verticalScrollBar()->setSingleStep(1);
    const int width = charX(m_rowBytes) + 4;
    horizontalScrollBar()->setRange(0, std::max(0, width - viewport()->width()));
    horizontalScrollBar()->setPageStep(viewport()->width());
    horizontalScrollBar()->setSingleStep(m_charW);
}

void ByteView::ensureVisible(qint64 offset)
{
    const int row = int(offset / m_rowBytes);
    const int visible = std::max(1, viewport()->height() / std::max(1, m_lineH));
    QScrollBar *v = verticalScrollBar();
    if (row < v->value())
        v->setValue(row);
    else if (row >= v->value() + visible)
        v->setValue(row - visible + 1);
}

qint64 ByteView::offsetAt(const QPoint &p, bool *inChars) const
{
    const int row = verticalScrollBar()->value() + std::max(0, p.y()) / std::max(1, m_lineH);
    const int x = p.x() + horizontalScrollBar()->value();
    int column = 0;
    const bool chars = x >= charX(0) - m_charW / 2;
    if (chars) {
        column = std::clamp((x - charX(0)) / m_charW, 0, m_rowBytes - 1);
    } else {
        column = m_rowBytes - 1;
        for (int c = 0; c < m_rowBytes; ++c) {
            if (x < hexX(c) + 2 * m_charW + m_charW / 2) {
                column = c;
                break;
            }
        }
    }
    if (inChars)
        *inChars = chars;
    const qint64 size = const_cast<ByteView *>(this)->m_map.size();
    return std::min<qint64>(qint64(row) * m_rowBytes + column, size);
}

QRect ByteView::byteRect(qint64 offset) const
{
    const int row = int(offset / m_rowBytes) - verticalScrollBar()->value();
    const int column = int(offset % m_rowBytes);
    return QRect(hexX(column) - horizontalScrollBar()->value(), row * m_lineH, 2 * m_charW, m_lineH);
}

void ByteView::paintEvent(QPaintEvent *)
{
    updateInfo();
    QPainter p(viewport());
    p.setFont(m_font);
    ScintillaEditBase *sci = m_child ? m_child->editor() : nullptr;
    const QColor bg = sci ? fromBgr(sci->send(SCI_STYLEGETBACK, STYLE_DEFAULT)) : palette().base().color();
    const QColor fg = sci ? fromBgr(sci->send(SCI_STYLEGETFORE, STYLE_DEFAULT)) : palette().text().color();
    p.fillRect(viewport()->rect(), bg);
    QColor dim = StyleApplier::editorColour("line_number_fg", QColor(0x80, 0x80, 0x80));
    QColor selColour = StyleApplier::editorColour("selection_bg", palette().highlight().color());
    QColor frame = fg;
    frame.setAlpha(90);

    const int dx = -horizontalScrollBar()->value();
    const int firstRow = verticalScrollBar()->value();
    const int rows = viewport()->height() / std::max(1, m_lineH) + 1;
    const qint64 size = m_map.size();
    const qint64 from = qint64(firstRow) * m_rowBytes;
    const qint64 to = std::min(size, from + qint64(rows) * m_rowBytes);
    const QByteArray bytes = m_map.bytes(from, to - from);
    const QVector<Bytes::Unit> units = m_map.units(from, to);
    const auto [selFrom, selTo] = selection();
    const int digits = offsetDigits();

    // Column lines.
    p.setPen(frame);
    const int sep1 = hexX(0) - m_charW - m_charW / 2 + dx, sep2 = charX(0) - m_charW / 2 + dx;
    p.drawLine(sep1, 0, sep1, viewport()->height());
    p.drawLine(sep2, 0, sep2, viewport()->height());

    for (int r = 0; r < rows; ++r) {
        const qint64 rowStart = from + qint64(r) * m_rowBytes;
        if (rowStart > size || (rowStart == size && size % m_rowBytes != 0))
            break;
        p.setPen(dim);
        p.drawText(4 + dx, r * m_lineH + m_ascent, QStringLiteral("%1").arg(rowStart, digits, 16, QLatin1Char('0')).toUpper());
    }

    for (const Bytes::Unit &u : units) {
        const qint64 a = std::max(u.offset, from), b = std::min(u.end(), to);
        const QColor kc = kindColour(u.kind);
        for (qint64 off = a; off < b; ++off) {
            const int row = int((off - from) / m_rowBytes), col = int(off % m_rowBytes);
            const int y = row * m_lineH;
            const QRect hexCell(hexX(col) - m_charW / 2 + dx, y, 3 * m_charW, m_lineH);
            const QRect charCell(charX(col) + dx, y, m_charW, m_lineH);
            if (kc.isValid()) {
                p.fillRect(hexCell, kc);
                p.fillRect(charCell, kc);
            }
            if (off >= selFrom && off < selTo) {
                p.fillRect(hexCell, selColour);
                p.fillRect(charCell, selColour);
            }
            p.setPen(fg);
            p.drawText(hexX(col) + dx, y + m_ascent,
                       QStringLiteral("%1").arg(uchar(bytes[int(off - from)]), 2, 16, QLatin1Char('0')).toUpper());
        }
        // The character, at its first byte (or at the row start when it
        // continues from the row above it starts on).
        if (u.offset >= from || a == from) {
            const int row = int((a - from) / m_rowBytes), col = int(a % m_rowBytes);
            const int cells = int(std::min<qint64>(b - a, m_rowBytes - col));
            const QRect area(charX(col) + dx, row * m_lineH, cells * m_charW, m_lineH);
            if (u.offset >= from) {
                p.save();
                p.setClipRect(area.adjusted(0, 0, u.length > 1 ? m_charW : 0, 0));
                p.setPen(u.kind == Bytes::Kind::Plain || u.kind == Bytes::Kind::MultiByte ? fg : dim);
                p.drawText(area.left(), area.top() + m_ascent, glyph(u));
                p.restore();
            }
        }
        // Several bytes of one character: a frame around them per row.
        if (u.length > 1) {
            p.setPen(frame);
            p.setBrush(Qt::NoBrush);
            for (qint64 off = a; off < b;) {
                const int row = int((off - from) / m_rowBytes), col = int(off % m_rowBytes);
                const qint64 rowEnd = std::min(b, off - col + m_rowBytes);
                const int lastCol = int((rowEnd - 1) % m_rowBytes);
                const QRect box(QPoint(hexX(col) - m_charW / 2 + dx + 1, row * m_lineH + 1),
                                QPoint(hexX(lastCol) + 2 * m_charW + m_charW / 2 + dx - 2, row * m_lineH + m_lineH - 2));
                p.drawRoundedRect(box, 3, 3);
                off = rowEnd;
            }
        }
    }

    // The caret: a box around its byte and its character.
    if (m_caret >= from && m_caret <= to) {
        const int row = int((m_caret - from) / m_rowBytes), col = int(m_caret % m_rowBytes);
        // The column typing goes to gets the strong frame.
        QPen strong(fg), weak(fg);
        strong.setWidth(hasFocus() ? 2 : 1);
        if (!hasFocus())
            strong.setStyle(Qt::DotLine);
        weak.setStyle(Qt::DotLine);
        p.setBrush(Qt::NoBrush);
        const QRect hexBox(hexX(col) - 2 + dx, row * m_lineH, 2 * m_charW + 3, m_lineH - 1);
        p.setPen(m_charSide ? weak : strong);
        p.drawRect(hexBox);
        p.setPen(m_charSide ? strong : weak);
        p.drawRect(QRect(charX(col) + dx, row * m_lineH, m_charW, m_lineH - 1));
        if (m_nibble >= 0) {   // the first digit typed, waiting for the second
            p.fillRect(hexBox.adjusted(1, 1, 0, 0), selColour);
            p.setPen(fg);
            p.drawText(hexX(col) + dx, row * m_lineH + m_ascent, QString::number(m_nibble, 16).toUpper() + QLatin1Char('_'));
        }
    }
}

void ByteView::updateInfo()
{
    if (!m_child)
        return;
    const Bytes::Unit u = m_map.unitAt(m_caret);
    QString text, warn;
    if (u.length == 0) {
        text = tr("End of the file (%n byte(s))", nullptr, int(std::min<qint64>(m_map.size(), INT_MAX)));
    } else if (u.kind == Bytes::Kind::Bom) {
        text = tr("Byte order mark (%1)").arg(TextFile::encodingName(m_map.encoding())) + QStringLiteral(" · ")
               + QString::fromLatin1(m_map.bytes(u.offset, u.length).toHex(' ').toUpper());
    } else {
        const CharInfo::Info ci = CharInfo::at(m_child, u.pos);
        text = CharInfo::summary(ci);
        warn = ci.warning;
    }
    text = tr("Offset %1").arg(m_caret) + QStringLiteral("   ") + text;
    if (!m_message.isEmpty())
        warn = m_message;
    if (!warn.isEmpty())
        text += QStringLiteral("   \u26A0 ") + warn;
    if (m_info->text() != text)
        m_info->setText(text);
    m_info->setStyleSheet(warn.isEmpty() ? QString() : QStringLiteral("color: #d07000"));
}

void ByteView::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    const QRect vp = viewport()->geometry();
    m_info->setGeometry(vp.left(), vp.bottom() + 1 + (horizontalScrollBar()->isVisible() ? horizontalScrollBar()->height() : 0),
                        vp.width(), m_info->sizeHint().height());
    updateScrollBars();
}

void ByteView::scrollContentsBy(int, int)
{
    viewport()->update();
}

void ByteView::setCaret(qint64 offset, qint64 anchor)
{
    const qint64 size = m_map.size();
    m_caret = std::clamp<qint64>(offset, 0, size);
    m_anchor = anchor < 0 ? m_caret : std::clamp<qint64>(anchor, 0, size);
    ensureVisible(m_caret);
    pushToEditor();
    viewport()->update();
}

void ByteView::pushToEditor()
{
    ScintillaEditBase *sci = m_child ? m_child->editor() : nullptr;
    if (!sci)
        return;
    const auto [from, to] = selection();
    Sci_Position anchor, caret;
    if (from == to) {
        anchor = caret = m_map.unitAt(m_caret).pos;
    } else {
        const Bytes::Unit a = m_map.unitAt(from), b = m_map.unitAt(to - 1);
        const Sci_Position start = a.pos, end = b.pos + b.posLength;
        anchor = m_caret >= m_anchor ? start : end;
        caret = m_caret >= m_anchor ? end : start;
    }
    m_pushing = true;
    sci->send(SCI_SETSEL, uptr_t(anchor), caret);
    m_lastDocCaret = caret;
    m_pushing = false;
}

void ByteView::syncFromEditor()
{
    ScintillaEditBase *sci = m_child ? m_child->editor() : nullptr;
    if (!sci || m_dragging || m_pushing)
        return;
    if (m_map.direct() != (m_child->encoding() == TextFile::Encoding::Utf8 || m_child->encoding() == TextFile::Encoding::Utf8Bom))
        encodingChanged();
    const Sci_Position anchor = sci->send(SCI_GETANCHOR), caret = sci->send(SCI_GETCURRENTPOS);
    if (anchor == caret) {
        // Keep a caret inside a character (on its second byte, say).
        if (m_anchor != m_caret || m_map.unitAt(m_caret).pos != caret)
            m_caret = m_anchor = m_map.offsetOf(caret);
    } else {
        m_anchor = m_map.offsetOf(anchor);
        m_caret = m_map.offsetOf(caret);
    }
    if (caret != m_lastDocCaret) {
        m_lastDocCaret = caret;
        ensureVisible(m_caret);
    }
    viewport()->update();
}

void ByteView::documentChanged()
{
    m_map.invalidate();
    updateScrollBars();
    viewport()->update();
}

void ByteView::encodingChanged()
{
    if (!m_child)
        return;
    m_map.reset(m_child->editor(), m_child->encoding());
    m_lastDocCaret = -1;
    updateScrollBars();
    syncFromEditor();
}

bool ByteView::overwrite(qint64 offset, const QByteArray &input, QString *error)
{
    auto fail = [&](const QString &why) {
        m_message = why;
        if (error)
            *error = why;
        viewport()->update();
        return false;
    };
    ScintillaEditBase *sci = m_child ? m_child->editor() : nullptr;
    if (!sci)
        return false;
    if (m_child->isReadOnly())
        return fail(tr("The document is write-protected (File > Write Protect)"));
    const qint64 size = m_map.size(), bom = m_map.bomLength();
    if (offset < bom)
        return fail(tr("The byte order mark belongs to the encoding: change it with File > Encoding"));
    QByteArray bytes = input.left(std::max<qint64>(0, size - offset));
    if (bytes.isEmpty())
        return fail(tr("Overwriting can't add bytes at the end of the file: type in the text instead"));
    const qint64 end = offset + bytes.size();
    const QVector<Bytes::Unit> before = m_map.units(offset, end);
    const Bytes::Unit first = before.first(), last = before.last();
    const bool split = first.offset != offset || last.end() != end;
    Sci_Position docStart, docEnd;
    QByteArray utf8;
    if (m_map.direct()) {
        docStart = offset - bom;
        docEnd = end - bom;
        utf8 = bytes;
    } else {
        // Re-decode the characters the bytes belong to; the result has to
        // give the same bytes again, or the encoding can't hold them.
        QByteArray raw = m_map.bytes(first.offset, last.end() - first.offset);
        raw.replace(int(offset - first.offset), int(bytes.size()), bytes);
        utf8 = TextFile::decodeAs(raw, m_map.encoding(), TextFile::Eol::Lf).utf8;
        QByteArray again = TextFile::encode(utf8, m_map.encoding());
        again.remove(0, int(bom));   // encode() starts with the byte order mark
        if (again != raw)
            return fail(tr("These bytes are not valid in %1; nothing was changed").arg(TextFile::encodingName(m_map.encoding())));
        docStart = first.pos;
        docEnd = last.pos + last.posLength;
    }
    sci->send(SCI_BEGINUNDOACTION);
    sci->send(SCI_SETTARGETRANGE, uptr_t(docStart), docEnd);
    sci->send(SCI_REPLACETARGET, uptr_t(utf8.size()), reinterpret_cast<sptr_t>(utf8.constData()));
    sci->send(SCI_ENDUNDOACTION);
    m_map.invalidate();
    m_message.clear();
    const QVector<Bytes::Unit> after = m_map.units(first.offset, last.end());
    const bool invalid = std::any_of(after.begin(), after.end(), [](const Bytes::Unit &u) { return u.kind == Bytes::Kind::Invalid; });
    if (invalid)
        m_message = tr("The bytes are no longer valid %1 (shown in red); Ctrl+Z undoes it")
                        .arg(m_map.direct() ? QStringLiteral("UTF-8") : TextFile::encodingName(m_map.encoding()));
    else if (split)
        m_message = tr("The overwrite changed the characters around it");
    m_caret = m_anchor = std::min(end, size);
    m_lastDocCaret = -1;
    ensureVisible(m_caret);
    pushToEditor();
    viewport()->update();
    return true;
}

void ByteView::setTypingCharacters(bool on)
{
    m_charSide = on;
    m_nibble = -1;
    viewport()->update();
}

bool ByteView::event(QEvent *event)
{
    // Keys the byte view handles itself go before the window's shortcuts
    // (Ctrl+C copies hex here, typing overwrites, Delete explains).
    if (event->type() == QEvent::ShortcutOverride) {
        auto *key = static_cast<QKeyEvent *>(event);
        const bool plain = !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
        if (key->matches(QKeySequence::Copy) || (plain && !key->text().isEmpty() && key->text().at(0).isPrint())
            || key->key() == Qt::Key_Delete || key->key() == Qt::Key_Backspace || key->key() == Qt::Key_Tab
            || key->key() == Qt::Key_Backtab || key->key() == Qt::Key_Home || key->key() == Qt::Key_End) {
            event->accept();
            return true;
        }
    }
    return QAbstractScrollArea::event(event);
}

bool ByteView::focusNextPrevChild(bool)
{
    return false;   // Tab switches the column
}

void ByteView::focusInEvent(QFocusEvent *event)
{
    QAbstractScrollArea::focusInEvent(event);
    if (m_child)
        emit m_child->stateChanged();   // OVR in the status bar
}

void ByteView::focusOutEvent(QFocusEvent *event)
{
    QAbstractScrollArea::focusOutEvent(event);
    m_nibble = -1;
    if (m_child)
        emit m_child->stateChanged();
}

void ByteView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return QAbstractScrollArea::mousePressEvent(event);
    bool inChars = false;
    const qint64 off = offsetAt(event->position().toPoint(), &inChars);
    m_charSide = inChars;
    m_nibble = -1;
    m_message.clear();
    m_caret = off;
    if (!(event->modifiers() & Qt::ShiftModifier))
        m_anchor = off;
    m_dragging = true;
    pushToEditor();
    viewport()->update();
}

void ByteView::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging)
        return QAbstractScrollArea::mouseMoveEvent(event);
    const qint64 off = offsetAt(event->position().toPoint());
    // Dragging forward takes the byte under the mouse in.
    m_caret = off >= m_anchor ? std::min(off + 1, m_map.size()) : off;
    ensureVisible(m_caret);
    pushToEditor();
    viewport()->update();
}

void ByteView::mouseReleaseEvent(QMouseEvent *event)
{
    if (!m_dragging)
        return QAbstractScrollArea::mouseReleaseEvent(event);
    m_dragging = false;
    m_lastDocCaret = -1;
    syncFromEditor();
}

void ByteView::keyPressEvent(QKeyEvent *event)
{
    if (event->matches(QKeySequence::Copy)) {
        copyHex();
        return;
    }
    if (event->key() == Qt::Key_Escape && m_child && m_child->editor()) {
        m_child->editor()->setFocus();
        return;
    }
    if (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
        setTypingCharacters(!m_charSide);
        return;
    }
    const bool ctrl = event->modifiers() & Qt::ControlModifier;
    const QString text = event->text();
    if (!ctrl && !(event->modifiers() & Qt::AltModifier) && !text.isEmpty() && text.at(0).isPrint()) {
        // Overwrite: a hex digit (two make a byte) or a character.
        if (m_charSide) {
            QByteArray bytes = TextFile::encode(text.toUtf8(), m_map.encoding());
            bytes.remove(0, m_map.bomLength());   // encode() starts with the byte order mark
            overwrite(std::min(m_caret, m_anchor), bytes);
            return;
        }
        bool ok = false;
        const int digit = QString(text.at(0)).toInt(&ok, 16);
        if (!ok) {
            m_message = tr("Type hex digits 0-9 and A-F here, or press Tab to type characters");
            viewport()->update();
            return;
        }
        if (m_nibble < 0) {
            m_nibble = digit;
            m_caret = m_anchor = std::min(m_caret, m_anchor);
            viewport()->update();
            return;
        }
        const char byte = char((m_nibble << 4) | digit);
        m_nibble = -1;
        overwrite(m_caret, QByteArray(1, byte));
        return;
    }
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        if (event->key() == Qt::Key_Backspace && m_caret > 0) {
            m_nibble = -1;
            setCaret(m_caret - 1);
            return;
        }
        m_message = tr("The byte view only overwrites bytes; delete in the text instead");
        viewport()->update();
        return;
    }
    m_nibble = -1;
    m_message.clear();
    const int visible = std::max(1, viewport()->height() / std::max(1, m_lineH));
    qint64 to = m_caret;
    switch (event->key()) {
    case Qt::Key_Left: to -= 1; break;
    case Qt::Key_Right: to += 1; break;
    case Qt::Key_Up: to -= m_rowBytes; break;
    case Qt::Key_Down: to += m_rowBytes; break;
    case Qt::Key_PageUp: to -= qint64(visible) * m_rowBytes; break;
    case Qt::Key_PageDown: to += qint64(visible) * m_rowBytes; break;
    case Qt::Key_Home: to = ctrl ? 0 : m_caret - m_caret % m_rowBytes; break;
    case Qt::Key_End: to = ctrl ? m_map.size() : m_caret - m_caret % m_rowBytes + m_rowBytes - 1; break;
    default:
        return QAbstractScrollArea::keyPressEvent(event);
    }
    const qint64 size = m_map.size();
    if (to < 0 || to > size)
        to = event->key() == Qt::Key_Up || event->key() == Qt::Key_Down ? m_caret : std::clamp<qint64>(to, 0, size);
    setCaret(to, event->modifiers() & Qt::ShiftModifier ? m_anchor : -1);
}

void ByteView::copyHex()
{
    const auto [from, to] = selection();
    const qint64 a = from == to ? m_map.unitAt(m_caret).offset : from;
    const qint64 b = from == to ? m_map.unitAt(m_caret).end() : to;
    const QByteArray bytes = m_map.bytes(a, std::min<qint64>(b - a, 16 * 1024 * 1024));
    QApplication::clipboard()->setText(QString::fromLatin1(bytes.toHex(' ').toUpper()));
}

void ByteView::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("byteView.menu"));
    QAction *copy = menu.addAction(tr("&Copy as Hex"), this, &ByteView::copyHex);
    copy->setShortcut(QKeySequence::Copy);
    QMenu *width = menu.addMenu(tr("&Bytes per Row"));
    auto *group = new QActionGroup(width);
    for (int n : {8, 16, 32}) {
        QAction *a = width->addAction(QString::number(n), this, [n] {
            Prefs::Registry::instance().setValue(QStringLiteral("byteView.rowBytes"), QString::number(n));
        });
        a->setCheckable(true);
        a->setChecked(n == m_rowBytes);
        group->addAction(a);
    }
    menu.addSeparator();
    menu.addAction(tr("C&lose Byte View"), this, [this] {
        if (m_child)
            m_child->setByteViewVisible(false);
    });
    menu.exec(event->globalPos());
}

QString ByteView::describe(const Bytes::Unit &u) const
{
    QStringList lines;
    lines << tr("Offset %1 (0x%2)").arg(u.offset).arg(u.offset, 0, 16);
    const QByteArray bytes = const_cast<ByteView *>(this)->m_map.bytes(u.offset, u.length);
    QString what;
    switch (u.kind) {
    case Bytes::Kind::Invalid:
        what = tr("Invalid byte: not part of a UTF-8 character");
        break;
    case Bytes::Kind::Bom:
        what = tr("Byte order mark (%1)").arg(TextFile::encodingName(m_map.encoding()));
        break;
    case Bytes::Kind::NoBreakSpace:
        what = tr("Non-breaking space: looks like a space but is not one");
        break;
    case Bytes::Kind::Invisible:
        what = tr("Invisible character");
        break;
    case Bytes::Kind::Control:
        what = tr("Control character");
        break;
    case Bytes::Kind::LineEnd:
        what = u.codePoint == 0x0D ? tr("Line end: carriage return (CR)") : tr("Line end: line feed (LF)");
        break;
    case Bytes::Kind::Tab:
        what = tr("Tab");
        break;
    default:
        break;
    }
    if (u.codePoint >= 0 && u.kind != Bytes::Kind::Bom) {
        QString cp = CharInfo::codePointText(u.codePoint);
        if (u.kind == Bytes::Kind::Plain || u.kind == Bytes::Kind::MultiByte)
            cp += QStringLiteral("  ") + glyph(u);
        if (const QString n = CharInfo::name(u.codePoint); !n.isEmpty())
            cp += QStringLiteral("  ") + n;
        lines << cp;
    }
    lines << tr("Bytes: %1").arg(QString::fromLatin1(bytes.toHex(' ').toUpper()));
    if (!what.isEmpty())
        lines << what;
    return lines.join(QLatin1Char('\n'));
}

bool ByteView::viewportEvent(QEvent *event)
{
    if (event->type() == QEvent::ToolTip) {
        auto *help = static_cast<QHelpEvent *>(event);
        const qint64 off = offsetAt(help->pos());
        if (off < m_map.size())
            QToolTip::showText(help->globalPos(), describe(m_map.unitAt(off)), viewport());
        else
            QToolTip::hideText();
        return true;
    }
    return QAbstractScrollArea::viewportEvent(event);
}
