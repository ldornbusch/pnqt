#include "editor/Minimap.h"
#include "prefs/Registry.h"

#include "editor/EditorCommands.h"
#include "editor/SciUtil.h"
#include "features/HighlightPatterns.h"
#include "features/Search.h"
#include "settings/Settings.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QSettings>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

using SciUtil::fromBgr;

// Text further than this from what the lexer has done is drawn in the
// default color instead of making the lexer catch up at once.
constexpr sptr_t kMaxLexAhead = 4 * 1024 * 1024;

QRgb mix(QRgb a, QRgb b, int percentOfB)
{
    const int p = percentOfB, q = 100 - p;
    return qRgb((qRed(a) * q + qRed(b) * p) / 100, (qGreen(a) * q + qGreen(b) * p) / 100,
                (qBlue(a) * q + qBlue(b) * p) / 100);
}

} // namespace

int Minimap::defaultWidth()
{
    return Prefs::number(QStringLiteral("view.minimapWidth"));
}

Minimap::Minimap(EditorView *editor) : QWidget(editor), m_editor(editor), m_timer(new QTimer(this))
{
    setObjectName(QStringLiteral("minimap"));
    setFocusPolicy(Qt::NoFocus);
    setCursor(Qt::ArrowCursor);
    // Not WA_OpaquePaintEvent: Qt would then leave the area under it
    // unpainted, a dark block when the window is see-through.

    // Changes arrive in bursts (the lexer, typing): one picture for each.
    m_timer->setSingleShot(true);
    m_timer->setInterval(0);
    connect(m_timer, &QTimer::timeout, this, &Minimap::sync);

    editor->installEventFilter(this);
    editor->viewport()->installEventFilter(this);   // margins change only the viewport
    editor->setMinimap(this);
    editor->setRightMargin(defaultWidth());
    connect(editor, &ScintillaEditBase::updateUi, this, [this](Scintilla::Update) { sync(); });
    connect(editor, &ScintillaEditBase::modified, this,
            [this](Scintilla::ModificationFlags type, Scintilla::Position position, Scintilla::Position length,
                   Scintilla::Position, const QByteArray &, Scintilla::Position, Scintilla::FoldLevel,
                   Scintilla::FoldLevel) {
                const int t = int(type);
                if (t & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT | SC_MOD_CHANGEINDICATOR))
                    changed();
                // Styles: only where the picture is (the lexer works through
                // the rest of the file while idle).
                else if ((t & SC_MOD_CHANGESTYLE) && shows(sptr_t(position), sptr_t(length)))
                    changed();
            });
    restyle();
    place();
    show();
    sync();
}

Minimap::~Minimap()
{
    if (m_editor) {
        m_editor->removeEventFilter(this);
        m_editor->viewport()->removeEventFilter(this);
        m_editor->setRightMargin(0);
        m_editor->setMinimap(nullptr);
    }
}

void Minimap::restyle()
{
    if (!m_editor)
        return;
    const QColor back = fromBgr(m_editor->send(SCI_STYLEGETBACK, STYLE_DEFAULT));
    m_back = back.rgb();
    for (int s = 0; s < 256; ++s) {
        m_paper[s] = fromBgr(m_editor->send(SCI_STYLEGETBACK, s)).rgb();
        // A block is heavier than the glyph it stands for: soften it.
        m_ink[s] = mix(m_paper[s], fromBgr(m_editor->send(SCI_STYLEGETFORE, s)).rgb(), 62);
    }
    m_dirty = true;
    sync();
}

void Minimap::place()
{
    if (!m_editor)
        return;
    const QRect vp = m_editor->viewport()->geometry();
    const int top = vp.top() - m_editor->topPadding();
    setGeometry(vp.right() + 1, top, m_editor->rightMargin(), vp.bottom() + 1 - top);
}

QPair<int, int> Minimap::shadedLines() const
{
    if (!m_editor)
        return {0, 0};
    const sptr_t first = m_editor->send(SCI_GETFIRSTVISIBLELINE);
    const sptr_t lines = m_editor->send(SCI_GETLINECOUNT);
    const int top = int(m_editor->send(SCI_DOCLINEFROMVISIBLE, first));
    int bottom = int(m_editor->send(SCI_DOCLINEFROMVISIBLE, first + m_editor->send(SCI_LINESONSCREEN)));
    bottom = int(std::min<sptr_t>(lines, std::max(bottom, top + 1)));
    return {top, bottom};
}

bool Minimap::shows(sptr_t position, sptr_t length) const
{
    if (!m_editor)
        return false;
    const sptr_t first = m_editor->send(SCI_POSITIONFROMLINE, m_first);
    const sptr_t last = m_editor->send(SCI_GETLINEENDPOSITION, m_first + height() / kLineHeight + 1);
    return position <= last && position + length >= first;
}

void Minimap::changed()
{
    m_dirty = true;
    if (!m_timer->isActive())
        m_timer->start();
}

void Minimap::sync()
{
    if (!m_editor)
        return;
    const int total = int(m_editor->send(SCI_GETLINECOUNT));
    const int visible = std::max(1, height() / kLineHeight);
    const auto [top, bottom] = shadedLines();
    // Scrolls with the editor, proportionally, once the file is longer
    // than the minimap.
    int first = 0;
    if (total > visible) {
        const int maxTop = std::max(1, total - (bottom - top));
        const double ratio = std::clamp(double(top) / maxTop, 0.0, 1.0);
        first = int(ratio * (total - visible) + 0.5);
    }
    QColor shade = fromBgr(m_editor->send(SCI_STYLEGETFORE, STYLE_DEFAULT));
    shade.setAlpha(36);
    const QRect rect(0, (top - first) * kLineHeight, width(), (bottom - top) * kLineHeight);
    if (first != m_first || m_dirty || m_image.size() != size() * m_image.devicePixelRatio()
        || m_image.devicePixelRatio() != std::ceil(devicePixelRatioF())) {
        m_first = first;
        render();
        update();
    }
    if (rect != m_shadeRect || shade != m_shadeColor) {
        update(m_shadeRect);
        m_shadeRect = rect;
        m_shadeColor = shade;
        update(m_shadeRect);
    }
}

// One block for a character, in the color of its style; a tab goes to the
// next tab stop. Only the lines and columns that fit are read.
void Minimap::render()
{
    m_dirty = false;
    ++m_renders;
    const int scale = std::max(1, int(std::ceil(devicePixelRatioF())));
    const QSize pixels = size().expandedTo(QSize(1, 1)) * scale;
    if (m_image.size() != pixels)
        m_image = QImage(pixels, QImage::Format_RGB32);
    m_image.setDevicePixelRatio(scale);
    m_image.fill(m_back);
    if (!m_editor)
        return;

    const int columns = width();
    const int rows = height() / kLineHeight + 1;
    const int total = int(m_editor->send(SCI_GETLINECOUNT));
    const int last = std::min(total, m_first + rows);
    if (last <= m_first)
        return;
    const int tab = std::max(1, int(m_editor->send(SCI_GETTABWIDTH)));

    // The colors need the lexer to have been here.
    const sptr_t rangeEnd = m_editor->send(SCI_GETLINEENDPOSITION, last - 1);
    const sptr_t styled = m_editor->send(SCI_GETENDSTYLED);
    if (styled < rangeEnd && rangeEnd - styled <= kMaxLexAhead) {
        m_editor->send(SCI_COLOURISE, styled, rangeEnd);
        m_timer->stop();   // its own style changes: no new round
        m_dirty = false;
    }

    const int ink = 2 * scale;                 // of the line's 3 * scale pixels
    auto fill = [this, scale](int column, int row, int width, int height, QRgb color) {
        const int x0 = column * scale, x1 = std::min(m_image.width(), (column + width) * scale);
        for (int y = row; y < std::min(m_image.height(), row + height); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(m_image.scanLine(y));
            std::fill(line + x0, line + std::max(x0, x1), color);
        }
    };
    std::vector<char> buffer;
    std::vector<int> columnOf;   // column of each byte, for the indicators
    for (int line = m_first; line < last; ++line) {
        const sptr_t start = m_editor->send(SCI_POSITIONFROMLINE, line);
        const sptr_t lineEnd = m_editor->send(SCI_GETLINEENDPOSITION, line);
        // Enough bytes for the columns, were they all four-byte characters.
        const sptr_t end = std::min(lineEnd, start + sptr_t(columns) * 4);
        if (end <= start)
            continue;
        const int length = int(end - start);
        buffer.resize(size_t(length) * 2 + 2);
        Sci_TextRange range{{Sci_PositionCR(start), Sci_PositionCR(end)}, buffer.data()};
        m_editor->send(SCI_GETSTYLEDTEXT, 0, reinterpret_cast<sptr_t>(&range));
        columnOf.assign(size_t(length) + 1, columns);
        const int y = (line - m_first) * kLineHeight * scale;
        int column = 0;
        for (int i = 0; i < length && column < columns; ++i) {
            const unsigned char c = static_cast<unsigned char>(buffer[size_t(i) * 2]);
            const unsigned char style = static_cast<unsigned char>(buffer[size_t(i) * 2 + 1]);
            columnOf[size_t(i)] = column;
            if ((c & 0xC0) == 0x80)
                continue;   // inside a UTF-8 character
            if (c == '\t') {
                column += tab - column % tab;
                continue;
            }
            if (m_paper[style] != m_back)
                fill(column, y, 1, kLineHeight * scale, m_paper[style]);
            if (c > ' ')
                fill(column, y, 1, ink, m_ink[style]);
            ++column;
        }
        columnOf[size_t(length)] = column;
        // Mark All hits, the selected word, highlight patterns: a stretch in
        // the indicator's color, the text over it kept visible.
        for (int indicator : {Search::kFindIndicator, EditorCommands::kWordIndicator, HighlightPatterns::kIndicator}) {
            // Highlight patterns keep each line's color in the value.
            const bool valueColor = m_editor->send(SCI_INDICGETFLAGS, indicator) & SC_INDICFLAG_VALUEFORE;
            const QRgb indicatorColor = fromBgr(m_editor->send(SCI_INDICGETFORE, indicator)).rgb();
            sptr_t pos = start;
            while (pos < end) {
                const sptr_t next = std::max(pos + 1, sptr_t(m_editor->send(SCI_INDICATOREND, indicator, pos)));
                if (const sptr_t value = m_editor->send(SCI_INDICATORVALUEAT, indicator, pos)) {
                    const int from = columnOf[size_t(pos - start)];
                    const int to = columnOf[size_t(std::min(next, end) - start)];
                    const QRgb color = valueColor ? fromBgr(value & SC_INDICVALUEMASK).rgb() : indicatorColor;
                    if (to > from)
                        fill(from, y, to - from, kLineHeight * scale, mix(m_back, color, 70));
                }
                pos = next;
            }
        }
    }
}

int Minimap::lineAt(int y) const
{
    return m_first + std::max(0, y) / kLineHeight;
}

void Minimap::scrollEditorTo(int topLine)
{
    if (!m_editor)
        return;
    const int lines = int(m_editor->send(SCI_GETLINECOUNT));
    topLine = std::clamp(topLine, 0, std::max(0, lines - 1));
    m_editor->send(SCI_SETFIRSTVISIBLELINE, m_editor->send(SCI_VISIBLEFROMDOCLINE, topLine));
    sync();
}

// The picture, and over it the shaded rectangle on the lines the editor shows.
void Minimap::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    p.setClipRect(event->rect());
    if (m_image.isNull())
        p.fillRect(rect(), QColor(m_back));
    else
        p.drawImage(rect(), m_image);
    if (m_shadeRect.isEmpty() || !m_shadeRect.intersects(event->rect()))
        return;
    p.fillRect(m_shadeRect, m_shadeColor);
    QColor edge = m_shadeColor;
    edge.setAlpha(std::min(255, m_shadeColor.alpha() * 3));
    p.setPen(edge);
    p.drawRect(m_shadeRect.adjusted(0, 0, -1, -1));
}

void Minimap::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    sync();
}

bool Minimap::eventFilter(QObject *watched, QEvent *event)
{
    if (m_editor && (watched == m_editor || watched == m_editor->viewport())
        && (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest)) {
        place();
        sync();
    }
    return false;
}

void Minimap::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !m_editor)
        return;
    const int y = int(event->position().y());
    const int line = lineAt(y);
    const auto [top, bottom] = shadedLines();
    if (line < top || line >= bottom) {
        // Jump: the clicked line in the middle of the editor.
        scrollEditorTo(line - (bottom - top) / 2);
    }
    m_dragOffset = std::max(0, y - m_shadeRect.top());
}

void Minimap::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragOffset < 0 || !(event->buttons() & Qt::LeftButton) || !m_editor)
        return;
    // Where the top of the shade should be, in pixels, as a share of the
    // room it can move in.
    const int total = int(m_editor->send(SCI_GETLINECOUNT));
    const int visible = std::max(1, height() / kLineHeight);
    const auto [top, bottom] = shadedLines();
    const int shown = bottom - top;
    const int shadeTop = int(event->position().y()) - m_dragOffset;
    if (total > visible) {
        const int room = std::max(1, height() - shown * kLineHeight);
        const int maxTop = std::max(0, total - shown);
        scrollEditorTo(int(double(std::clamp(shadeTop, 0, room)) / room * maxTop + 0.5));
    } else {
        scrollEditorTo(shadeTop / kLineHeight);
    }
}

void Minimap::mouseReleaseEvent(QMouseEvent *)
{
    m_dragOffset = -1;
}

void Minimap::wheelEvent(QWheelEvent *event)
{
    if (m_editor)
        QApplication::sendEvent(m_editor->viewport(), event);
}
