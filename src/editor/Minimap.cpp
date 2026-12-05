#include "editor/Minimap.h"

#include "editor/EditorView.h"
#include "settings/Settings.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QSettings>
#include <QWheelEvent>

namespace {

QColor fromBgr(sptr_t c)
{
    return QColor(int(c & 0xff), int((c >> 8) & 0xff), int((c >> 16) & 0xff));
}

} // namespace

int Minimap::defaultWidth()
{
    return std::clamp(Settings::ini().value(QStringLiteral("minimap/width"), 110).toInt(), 40, 400);
}

Minimap::Minimap(EditorView *editor) : ScintillaEditBase(editor), m_editor(editor)
{
    setObjectName(QStringLiteral("minimap"));
    setFocusPolicy(Qt::NoFocus);
    send(SCI_SETDOCPOINTER, 0, editor->send(SCI_GETDOCPOINTER));
    send(SCI_SETCODEPAGE, SC_CP_UTF8);
    send(SCI_SETMARGINS, 0);
    send(SCI_SETVSCROLLBAR, 0);
    send(SCI_SETHSCROLLBAR, 0);
    send(SCI_SETCARETSTYLE, CARETSTYLE_INVISIBLE);
    send(SCI_SETCARETLINEVISIBLE, 0);
    send(SCI_SETWRAPMODE, SC_WRAP_NONE);
    send(SCI_SETZOOM, -10);   // Scintilla's minimum: about 2 pt
    send(SCI_SETCURSOR, SC_CURSORARROW);
    send(SCI_SETEXTRAASCENT, 0);
    send(SCI_SETEXTRADESCENT, 0);
    send(SCI_USEPOPUP, SC_POPUP_NEVER);
    send(SCI_SETENDATLASTLINE, 0);
    send(SCI_SETMOUSEDWELLTIME, SC_TIME_FOREVER);
    // Selections do not show up here.
    send(SCI_SETSELECTIONLAYER, SC_LAYER_UNDER_TEXT);
    for (int element : {SC_ELEMENT_SELECTION_BACK, SC_ELEMENT_SELECTION_ADDITIONAL_BACK,
                        SC_ELEMENT_SELECTION_SECONDARY_BACK, SC_ELEMENT_SELECTION_INACTIVE_BACK,
                        SC_ELEMENT_SELECTION_INACTIVE_ADDITIONAL_BACK})
        send(SCI_SETELEMENTCOLOUR, element, 0);

    viewport()->installEventFilter(this);
    viewport()->setCursor(Qt::ArrowCursor);
    installEventFilter(this);
    editor->installEventFilter(this);
    editor->viewport()->installEventFilter(this);   // margins change only the viewport
    editor->setMinimap(this);
    editor->setRightMargin(defaultWidth());
    connect(editor, &ScintillaEditBase::updateUi, this, [this](Scintilla::Update) { sync(); });
    connect(editor, &ScintillaEditBase::zoom, this, [this](int) { sync(); });
    connect(editor, &ScintillaEditBase::modified, this,
            [this](Scintilla::ModificationFlags type, Scintilla::Position, Scintilla::Position,
                   Scintilla::Position linesAdded, const QByteArray &, Scintilla::Position, Scintilla::FoldLevel,
                   Scintilla::FoldLevel) {
                if (linesAdded != 0 || (int(type) & (SC_MOD_CHANGEFOLD | SC_MOD_CHANGEANNOTATION)))
                    sync();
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
    QByteArray font(128, '\0');
    for (int s = 0; s <= STYLE_MAX; ++s) {
        send(SCI_STYLESETFORE, s, m_editor->send(SCI_STYLEGETFORE, s));
        send(SCI_STYLESETBACK, s, m_editor->send(SCI_STYLEGETBACK, s));
        // Bold: at 2 pt normal glyphs are 1 px wisps; bold shows the colours.
        send(SCI_STYLESETWEIGHT, s, std::max<sptr_t>(SC_WEIGHT_BOLD, m_editor->send(SCI_STYLEGETWEIGHT, s)));
        send(SCI_STYLESETITALIC, s, m_editor->send(SCI_STYLEGETITALIC, s));
        send(SCI_STYLESETEOLFILLED, s, m_editor->send(SCI_STYLEGETEOLFILLED, s));
        send(SCI_STYLESETSIZEFRACTIONAL, s, m_editor->send(SCI_STYLEGETSIZEFRACTIONAL, s));
        font.fill('\0');
        m_editor->send(SCI_STYLEGETFONT, s, reinterpret_cast<sptr_t>(font.data()));
        if (font.at(0))
            send(SCI_STYLESETFONT, s, reinterpret_cast<sptr_t>(font.constData()));
    }
    // Indicators (Mark All hits, ...) are document data: show them the same
    // way. (Marker colours cannot be read back from Scintilla.)
    for (int i = 0; i <= INDICATOR_MAX; ++i) {
        send(SCI_INDICSETSTYLE, i, m_editor->send(SCI_INDICGETSTYLE, i));
        send(SCI_INDICSETFORE, i, m_editor->send(SCI_INDICGETFORE, i));
        send(SCI_INDICSETALPHA, i, m_editor->send(SCI_INDICGETALPHA, i));
        send(SCI_INDICSETOUTLINEALPHA, i, m_editor->send(SCI_INDICGETOUTLINEALPHA, i));
        send(SCI_INDICSETUNDER, i, m_editor->send(SCI_INDICGETUNDER, i));
        send(SCI_INDICSETFLAGS, i, m_editor->send(SCI_INDICGETFLAGS, i));
    }
    send(SCI_SETTABWIDTH, m_editor->send(SCI_GETTABWIDTH));
    // The strip around the text (and the overlay's band above line 1),
    // painted in eventFilter: with autoFillBackground Qt would take the
    // minimap for opaque and leave the area under it unpainted, which shows
    // as a dark block when the window is see-through.
    m_stripColour = fromBgr(m_editor->send(SCI_STYLEGETBACK, STYLE_DEFAULT));
    update();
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

int Minimap::firstLine() const
{
    return int(send(SCI_DOCLINEFROMVISIBLE, send(SCI_GETFIRSTVISIBLELINE)));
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

void Minimap::sync()
{
    if (!m_editor || m_syncing)
        return;
    m_syncing = true;
    const int lineHeight = std::max(1, int(send(SCI_TEXTHEIGHT, 0)));
    const int total = int(send(SCI_GETLINECOUNT));
    const int visible = std::max(1, viewport()->height() / lineHeight);
    const auto [top, bottom] = shadedLines();
    // Scrolls with the editor, proportionally, once the file is longer
    // than the minimap.
    int first = 0;
    if (total > visible) {
        const int maxTop = std::max(1, total - (bottom - top));
        const double ratio = std::clamp(double(top) / maxTop, 0.0, 1.0);
        first = int(ratio * (total - visible) + 0.5);
    }
    if (send(SCI_GETFIRSTVISIBLELINE) != first) {
        send(SCI_SETFIRSTVISIBLELINE, first);
        viewport()->update();   // Scintilla moved the pixels, the old shade with them
    }
    QColor shade = fromBgr(m_editor->send(SCI_STYLEGETFORE, STYLE_DEFAULT));
    shade.setAlpha(36);
    const QRect rect(0, (top - first) * lineHeight, viewport()->width(), (bottom - top) * lineHeight);
    if (rect != m_shadeRect || shade != m_shadeColour) {
        viewport()->update(m_shadeRect);
        m_shadeRect = rect;
        m_shadeColour = shade;
        viewport()->update(m_shadeRect);
    }
    m_syncing = false;
}

int Minimap::lineAt(int y) const
{
    const int lineHeight = std::max(1, int(send(SCI_TEXTHEIGHT, 0)));
    return firstLine() + std::max(0, y) / lineHeight;
}

void Minimap::scrollEditorTo(int topLine)
{
    if (!m_editor)
        return;
    const int lines = int(m_editor->send(SCI_GETLINECOUNT));
    topLine = std::clamp(topLine, 0, std::max(0, lines - 1));
    m_editor->send(SCI_SETFIRSTVISIBLELINE, m_editor->send(SCI_VISIBLEFROMDOCLINE, topLine));
}

// The shaded rectangle over the lines the editor shows, drawn over the text in
// the same paint (a child widget on top went dark under a window's
// transparency: the opacity effect does not see through such overlays).
void Minimap::paintEvent(QPaintEvent *event)
{
    ScintillaEditBase::paintEvent(event);
    if (m_shadeRect.isEmpty() || !m_shadeRect.intersects(event->rect()))
        return;
    QPainter p(viewport());
    p.setClipRect(event->rect());
    p.fillRect(m_shadeRect, m_shadeColour);
    QColor edge = m_shadeColour;
    edge.setAlpha(std::min(255, m_shadeColour.alpha() * 3));
    p.setPen(edge);
    p.drawRect(m_shadeRect.adjusted(0, 0, -1, -1));
}

bool Minimap::eventFilter(QObject *watched, QEvent *event)
{
    if (m_editor && (watched == m_editor || watched == m_editor->viewport())) {
        if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest) {
            place();
            sync();
        }
        return false;
    }
    if (watched == this && event->type() == QEvent::Paint) {
        QPainter p(this);
        p.fillRect(static_cast<QPaintEvent *>(event)->rect(), m_stripColour);
        return false;
    }
    if (watched == this && event->type() == QEvent::Resize) {
        sync();
        return false;
    }
    if (watched != viewport() && watched != this)
        return false;
    // No input reaches the minimap's Scintilla (it shares the document).
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() != Qt::LeftButton || !m_editor)
            return true;
        const int y = int(me->position().y());
        const int line = lineAt(y);
        const auto [top, bottom] = shadedLines();
        if (line < top || line >= bottom) {
            // Jump: the clicked line in the middle of the editor.
            scrollEditorTo(line - (bottom - top) / 2);
        }
        m_dragOffset = y - m_shadeRect.top();
        m_dragOffset = std::max(0, m_dragOffset);
        return true;
    }
    case QEvent::MouseMove: {
        auto *me = static_cast<QMouseEvent *>(event);
        if (m_dragOffset < 0 || !(me->buttons() & Qt::LeftButton) || !m_editor)
            return true;
        // Where the top of the shade should be, in pixels, as a share of
        // the room it can move in.
        const int lineHeight = std::max(1, int(send(SCI_TEXTHEIGHT, 0)));
        const int total = int(send(SCI_GETLINECOUNT));
        const int visible = std::max(1, viewport()->height() / lineHeight);
        const auto [top, bottom] = shadedLines();
        const int shown = bottom - top;
        const int shadeTop = int(me->position().y()) - m_dragOffset;
        if (total > visible) {
            const int room = std::max(1, viewport()->height() - shown * lineHeight);
            const int maxTop = std::max(0, total - shown);
            scrollEditorTo(int(double(std::clamp(shadeTop, 0, room)) / room * maxTop + 0.5));
        } else {
            scrollEditorTo(shadeTop / lineHeight);
        }
        return true;
    }
    case QEvent::MouseButtonRelease:
        m_dragOffset = -1;
        return true;
    case QEvent::Wheel:
        if (m_editor)
            QApplication::sendEvent(m_editor->viewport(), event);
        return true;
    case QEvent::ContextMenu:
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
    case QEvent::DragEnter:
    case QEvent::DragMove:
    case QEvent::Drop:
        return true;
    default:
        return false;
    }
}
