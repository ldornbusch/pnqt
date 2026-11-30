#include "features/OverlaySession.h"

#include "editor/EditorChild.h"
#include "editor/EditorView.h"
#include "features/Search.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <Scintilla.h>

#include <QMdiArea>
#include <QSettings>

namespace {

constexpr int kAddedMarker = 20;     // line only in the primary document (green)
constexpr int kRemovedMarker = 21;   // line only in the secondary document (red)

EditorView *viewOf(const EditorChild *e)
{
    return static_cast<EditorView *>(e->editor());
}

QList<QByteArray> documentLines(ScintillaEditBase *sci)
{
    QList<QByteArray> lines;
    const sptr_t count = sci->send(SCI_GETLINECOUNT);
    lines.reserve(int(count));
    for (sptr_t l = 0; l < count; ++l) {
        const sptr_t start = sci->send(SCI_POSITIONFROMLINE, l);
        const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, l);
        lines << QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, start, end - start)),
                            int(end - start));
    }
    return lines;
}

constexpr int kSelectionElements[] = {
    SC_ELEMENT_SELECTION_BACK, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, SC_ELEMENT_SELECTION_SECONDARY_BACK,
    SC_ELEMENT_SELECTION_INACTIVE_BACK, SC_ELEMENT_SELECTION_INACTIVE_ADDITIONAL_BACK,
};

int bgr(const QColor &c)
{
    return c.red() | (c.green() << 8) | (c.blue() << 16);
}

} // namespace

OverlaySession *OverlaySession::start(EditorChild *primary, EditorChild *secondary)
{
    if (!primary || !secondary || primary == secondary)
        return nullptr;
    primary->stopOverlay();
    secondary->stopOverlay();
    return new OverlaySession(primary, secondary);
}

OverlaySession::OverlaySession(EditorChild *primary, EditorChild *secondary)
    : QObject(primary), m_primary(primary), m_secondary(secondary), m_top(primary)
{
    m_primary->setOverlaySession(this);
    m_secondary->setOverlaySession(this);

    // Both windows normal-sized, the primary exactly on top of the secondary.
    for (EditorChild *e : {secondary, primary})
        if (e->isMaximized() || e->isMinimized())
            e->showNormal();
    m_syncing = true;
    primary->setGeometry(secondary->geometry());
    m_syncing = false;
    viewOf(primary)->send(SCI_SETZOOM, viewOf(secondary)->send(SCI_GETZOOM));
    saveSelections(primary);
    saveSelections(secondary);
    applyChrome(primary, true);
    applyChrome(secondary, true);

    if (QMdiArea *area = primary->mdiArea()) {
        area->setActiveSubWindow(primary);
        connect(area, &QMdiArea::subWindowActivated, this, [this](QMdiSubWindow *w) {
            if (w && (w == m_primary || w == m_secondary))
                activated(static_cast<EditorChild *>(w));
        });
    }
    primary->raise();
    keepStacked();
    primary->setTransparency(m_transparency);
    secondary->setTransparency(0);

    m_colours = Settings::ini().value(QStringLiteral("overlay/diff_colours"), true).toBool();
    m_rediffTimer.setSingleShot(true);
    m_rediffTimer.setInterval(300);
    connect(&m_rediffTimer, &QTimer::timeout, this, &OverlaySession::rediff);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        // EditorChild has just re-applied its theme; switch the overlay look back on.
        applyChrome(m_primary, true);
        applyChrome(m_secondary, true);
        applyDiffColours();
    });
    rediff();
    setRow(0);
}

EditorChild *OverlaySession::partnerOf(const EditorChild *e) const
{
    if (e == m_primary)
        return m_secondary;
    if (e == m_secondary)
        return m_primary;
    return nullptr;
}

void OverlaySession::applyChrome(EditorChild *e, bool overlay)
{
    if (!e)
        return;
    for (ScintillaEditBase *sci : e->views()) {
        if (overlay) {
            // Only text and diff colours: no current-line band, no
            // inactive-selection tint, no Mark All highlights, no wrapping
            // or folding (both would break the row alignment).
            sci->send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK);
            sci->send(SCI_SETCARETLINEVISIBLE, 0);
            // Selections are invisible while overlaid (they would tint the
            // blend): fully transparent, on the under-text layer. (On the
            // default base layer Scintilla ignores alpha and draws them
            // black.) The selections that existed are restored on stop().
            sci->send(SCI_SETSELECTIONLAYER, SC_LAYER_UNDER_TEXT);
            for (int element : kSelectionElements)
                sci->send(SCI_SETELEMENTCOLOUR, element, 0);
            sci->send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT);
            sci->send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_TEXT);
            Search::clearMarks(sci);
            sci->send(SCI_SETWRAPMODE, SC_WRAP_NONE);
            sci->send(SCI_FOLDALL, SC_FOLDACTION_EXPAND);
            sci->send(SCI_SETAUTOMATICFOLD, SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CHANGE);
            sci->send(SCI_SETMARGINSENSITIVEN, 2, 0);
            sci->send(SCI_ANNOTATIONSETVISIBLE, ANNOTATION_STANDARD);
            // The band above line 1 (EditorView::setTopPadding) in the editor background.
            QPalette pal = sci->palette();
            const int back = int(sci->send(SCI_STYLEGETBACK, STYLE_DEFAULT));
            pal.setColor(QPalette::Window, QColor(back & 0xff, (back >> 8) & 0xff, (back >> 16) & 0xff));
            sci->setPalette(pal);
            sci->setAutoFillBackground(true);
        } else {
            // Back to Scintilla's defaults first: applyStyles() below sets
            // only the selection colours the theme defines.
            sci->send(SCI_SETSELECTIONLAYER, SC_LAYER_BASE);
            for (int element : kSelectionElements)
                sci->send(SCI_RESETELEMENTCOLOUR, element);
            sci->send(SCI_MARKERDELETEALL, kAddedMarker);
            sci->send(SCI_MARKERDELETEALL, kRemovedMarker);
            sci->send(SCI_ANNOTATIONCLEARALL);
            sci->send(SCI_ANNOTATIONSETVISIBLE, ANNOTATION_HIDDEN);
            sci->send(SCI_SETAUTOMATICFOLD, SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE);
            sci->send(SCI_SETMARGINSENSITIVEN, 2, 1);
            static_cast<EditorView *>(sci)->setTopPadding(0);
            sci->setPalette(QPalette());
            sci->setAutoFillBackground(false);
        }
    }
    if (!overlay) {
        e->applyStyles();
        e->setViewOptions(e->viewOptions());   // word wrap etc. back as they were
    }
}

void OverlaySession::saveSelections(EditorChild *e)
{
    for (ScintillaEditBase *sci : e->views()) {
        SavedSelection saved;
        saved.view = sci;
        const int n = int(sci->send(SCI_GETSELECTIONS));
        const int main = int(sci->send(SCI_GETMAINSELECTION));
        for (int k = 0; k < n; ++k) {
            const int i = (main + k) % n;   // main selection first
            saved.ranges.emplace_back(sci->send(SCI_GETSELECTIONNCARET, i), sci->send(SCI_GETSELECTIONNANCHOR, i));
        }
        m_savedSelections.push_back(std::move(saved));
        sci->send(SCI_SETEMPTYSELECTION, sci->send(SCI_GETCURRENTPOS));
    }
}

void OverlaySession::restoreSelections()
{
    for (const SavedSelection &saved : m_savedSelections) {
        ScintillaEditBase *sci = saved.view;
        if (!sci || saved.ranges.empty())
            continue;
        const sptr_t len = sci->send(SCI_GETLENGTH);   // the text may have been edited meanwhile
        auto clamp = [len](sptr_t p) { return std::clamp<sptr_t>(p, 0, len); };
        const auto &[caret0, anchor0] = saved.ranges.front();
        sci->send(SCI_SETSELECTION, clamp(caret0), clamp(anchor0));
        for (size_t i = 1; i < saved.ranges.size(); ++i)
            sci->send(SCI_ADDSELECTION, clamp(saved.ranges[i].first), clamp(saved.ranges[i].second));
        sci->send(SCI_SETMAINSELECTION, 0);
        sci->send(SCI_SCROLLCARET);
    }
    m_savedSelections.clear();
}

void OverlaySession::applyDiffColours()
{
    const Theme &theme = *ThemeManager::instance().currentTheme();
    const QColor added = theme.editorColor("overlay_added", theme.dark ? QColor(40, 110, 50) : QColor(120, 210, 120));
    const QColor removed = theme.editorColor("overlay_removed", theme.dark ? QColor(125, 40, 40) : QColor(235, 110, 110));
    for (EditorChild *e : {m_primary.data(), m_secondary.data()}) {
        if (!e)
            continue;
        for (ScintillaEditBase *sci : e->views()) {
            sci->send(SCI_MARKERDEFINE, kAddedMarker, SC_MARK_BACKGROUND);
            sci->send(SCI_MARKERDEFINE, kRemovedMarker, SC_MARK_BACKGROUND);
            sci->send(SCI_MARKERSETBACK, kAddedMarker, bgr(added));
            sci->send(SCI_MARKERSETBACK, kRemovedMarker, bgr(removed));
        }
    }
}

void OverlaySession::scheduleRediff()
{
    m_rediffTimer.start();
}

void OverlaySession::rediff()
{
    if (!m_primary || !m_secondary)
        return;
    const int row = m_top ? rowOf(m_top) : 0;
    ScintillaEditBase *a = viewOf(m_secondary);
    ScintillaEditBase *b = viewOf(m_primary);
    m_rows = LineDiff::align(documentLines(a), documentLines(b));
    m_hunks = LineDiff::hunkCount(m_rows);

    applyDiffColours();
    a->send(SCI_MARKERDELETEALL, kRemovedMarker);
    a->send(SCI_MARKERDELETEALL, kAddedMarker);
    b->send(SCI_MARKERDELETEALL, kRemovedMarker);
    b->send(SCI_MARKERDELETEALL, kAddedMarker);
    a->send(SCI_ANNOTATIONCLEARALL);
    b->send(SCI_ANNOTATIONCLEARALL);

    // Spacer rows: below the last line placed so far on that side, or above
    // line 1 (lead) if there is none yet.
    std::vector<int> spacersA(size_t(a->send(SCI_GETLINECOUNT)), 0);
    std::vector<int> spacersB(size_t(b->send(SCI_GETLINECOUNT)), 0);
    m_rowOfSecondaryLine.assign(spacersA.size(), 0);
    m_rowOfPrimaryLine.assign(spacersB.size(), 0);
    m_hunkRows.clear();
    m_leadPrimary = m_leadSecondary = 0;
    int lastA = -1, lastB = -1;
    bool inHunk = false;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const LineDiff::Row &r = m_rows[i];
        const bool diff = r.kind != LineDiff::Row::Same;
        if (diff && !inHunk)
            m_hunkRows.push_back(int(i));
        inHunk = diff;
        if (r.a >= 0) {
            lastA = r.a;
            m_rowOfSecondaryLine[size_t(r.a)] = int(i);
            if (m_colours && (r.kind == LineDiff::Row::Removed || r.kind == LineDiff::Row::Changed))
                a->send(SCI_MARKERADD, r.a, kRemovedMarker);
        } else if (lastA >= 0) {
            ++spacersA[size_t(lastA)];
        } else {
            ++m_leadSecondary;
        }
        if (r.b >= 0) {
            lastB = r.b;
            m_rowOfPrimaryLine[size_t(r.b)] = int(i);
            if (m_colours && (r.kind == LineDiff::Row::Added || r.kind == LineDiff::Row::Changed))
                b->send(SCI_MARKERADD, r.b, kAddedMarker);
        } else if (lastB >= 0) {
            ++spacersB[size_t(lastB)];
        } else {
            ++m_leadPrimary;
        }
    }
    auto setSpacers = [](ScintillaEditBase *sci, const std::vector<int> &spacers) {
        for (size_t line = 0; line < spacers.size(); ++line) {
            if (!spacers[line])
                continue;
            QByteArray text(" ");
            for (int k = 1; k < spacers[line]; ++k)
                text += "\n ";
            sci->send(SCI_ANNOTATIONSETTEXT, line, reinterpret_cast<sptr_t>(text.constData()));
            sci->send(SCI_ANNOTATIONSETSTYLE, line, STYLE_DEFAULT);
        }
    };
    setSpacers(a, spacersA);
    setSpacers(b, spacersB);
    m_primary->refreshMargins();
    m_secondary->refreshMargins();
    setRow(row);
    emit changed();
}

int OverlaySession::rowOf(EditorChild *e) const
{
    EditorView *v = viewOf(e);
    const int lineHeight = std::max(1, int(v->send(SCI_TEXTHEIGHT, 0)));
    const int padRows = v->topPadding() / lineHeight;
    const int first = int(v->send(SCI_GETFIRSTVISIBLELINE));
    return padRows > 0 ? leadOf(e) - padRows + first : first + leadOf(e);
}

void OverlaySession::setRow(int row)
{
    if (!m_primary || !m_secondary)
        return;
    m_syncing = true;
    for (EditorChild *e : {m_primary.data(), m_secondary.data()}) {
        EditorView *v = viewOf(e);
        const int lead = leadOf(e);
        const int lineHeight = std::max(1, int(v->send(SCI_TEXTHEIGHT, 0)));
        const int first = row >= lead ? row - lead : 0;
        v->setTopPadding(row >= lead ? 0 : (lead - row) * lineHeight);
        if (v->send(SCI_GETFIRSTVISIBLELINE) != first)
            v->send(SCI_SETFIRSTVISIBLELINE, first);
    }
    m_syncing = false;
}

void OverlaySession::viewScrolled(EditorChild *source)
{
    if (m_syncing || !partnerOf(source))
        return;
    setRow(std::max(0, rowOf(source)));
    m_syncing = true;
    viewOf(partnerOf(source))->send(SCI_SETXOFFSET, viewOf(source)->send(SCI_GETXOFFSET));
    m_syncing = false;
}

void OverlaySession::geometryChanged(EditorChild *source)
{
    EditorChild *other = partnerOf(source);
    if (m_syncing || !other || source->isMaximized() || source->isMinimized())
        return;
    m_syncing = true;
    if (other->isMaximized() || other->isMinimized())
        other->showNormal();
    other->setGeometry(source->geometry());
    m_syncing = false;
}

void OverlaySession::zoomChanged(EditorChild *source, int zoom)
{
    EditorChild *other = partnerOf(source);
    if (m_syncing || !other)
        return;
    const int row = rowOf(source);
    m_syncing = true;
    viewOf(other)->send(SCI_SETZOOM, zoom);
    m_syncing = false;
    m_primary->refreshMargins();
    m_secondary->refreshMargins();
    setRow(row);
}

void OverlaySession::keepStacked()
{
    // The partner directly under the top window: otherwise a window
    // activated in between would shine through the transparent top one.
    EditorChild *under = m_top ? partnerOf(m_top) : nullptr;
    if (under)
        under->stackUnder(m_top);
}

void OverlaySession::activated(EditorChild *e)
{
    if (e == m_top) {
        keepStacked();
        return;
    }
    EditorChild *other = partnerOf(e);
    m_top = e;
    e->setTransparency(m_transparency);
    if (other)
        other->setTransparency(0);
    keepStacked();
    emit changed();
}

void OverlaySession::setDiffColours(bool on)
{
    if (on == m_colours)
        return;
    m_colours = on;
    Settings::ini().setValue(QStringLiteral("overlay/diff_colours"), on);
    rediff();   // emits changed()
}

void OverlaySession::setTransparency(int percent)
{
    m_transparency = std::clamp(percent, 0, 90);
    if (m_top)
        m_top->setTransparency(m_transparency);
    emit changed();
}

void OverlaySession::swap()
{
    EditorChild *other = m_top ? partnerOf(m_top) : nullptr;
    if (!other)
        return;
    if (QMdiArea *area = other->mdiArea())
        area->setActiveSubWindow(other);
    other->raise();
    activated(other);
}

void OverlaySession::moveToDifference(bool forward)
{
    if (m_hunkRows.empty() || !m_top)
        return;
    EditorChild *e = m_top;
    EditorView *v = viewOf(e);
    const bool isPrimary = e == m_primary;
    const std::vector<int> &rowOfLine = isPrimary ? m_rowOfPrimaryLine : m_rowOfSecondaryLine;
    const int caretLine = int(v->send(SCI_LINEFROMPOSITION, v->send(SCI_GETCURRENTPOS)));
    const int caretRow = caretLine < int(rowOfLine.size()) ? rowOfLine[size_t(caretLine)] : 0;

    int target = -1;
    if (forward) {
        for (int r : m_hunkRows)
            if (r > caretRow) { target = r; break; }
        if (target < 0)
            target = m_hunkRows.front();
    } else {
        for (auto it = m_hunkRows.rbegin(); it != m_hunkRows.rend(); ++it)
            if (*it < caretRow) { target = *it; break; }
        if (target < 0)
            target = m_hunkRows.back();
    }
    // The caret goes to this side's first line in the block, or to the line
    // just above it if this side has only spacers there.
    int line = 0;
    for (size_t i = size_t(target); i < m_rows.size() && m_rows[i].kind != LineDiff::Row::Same; ++i) {
        const int l = isPrimary ? m_rows[i].b : m_rows[i].a;
        if (l >= 0) { line = l; break; }
        if (i + 1 == m_rows.size() || m_rows[i + 1].kind == LineDiff::Row::Same) {
            for (int j = target - 1; j >= 0; --j) {
                const int p = isPrimary ? m_rows[size_t(j)].b : m_rows[size_t(j)].a;
                if (p >= 0) { line = p; break; }
            }
        }
    }
    v->send(SCI_GOTOLINE, line);
    setRow(std::max(0, target - 3));
    v->setFocus();
}

void OverlaySession::nextDifference() { moveToDifference(true); }
void OverlaySession::previousDifference() { moveToDifference(false); }

void OverlaySession::stop()
{
    if (!m_primary && !m_secondary) {
        deleteLater();
        return;
    }
    m_rediffTimer.stop();
    // Move the primary window a bit down and to the left (right if there is
    // no room), so both windows can be seen again.
    if (m_primary && m_secondary && m_primary->geometry() == m_secondary->geometry()) {
        m_syncing = true;
        const int step = 32;
        QRect r = m_primary->geometry();
        r.translate(r.left() >= step ? -step : step, step);
        m_primary->setGeometry(r);
        m_syncing = false;
    }
    for (EditorChild *e : {m_primary.data(), m_secondary.data()}) {
        if (!e)
            continue;
        e->setOverlaySession(nullptr);
        applyChrome(e, false);
        e->setTransparency(0);
    }
    restoreSelections();
    m_primary = nullptr;
    m_secondary = nullptr;
    emit stopped();
    deleteLater();
}
