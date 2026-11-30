#include "diff/DiffLayout.h"

#include "editor/EditorView.h"

#include <QByteArray>

namespace DiffLayout {

Layout apply(ScintillaEditBase *a, ScintillaEditBase *b, const std::vector<LineDiff::Row> &rows)
{
    Layout out;
    a->send(SCI_ANNOTATIONCLEARALL);
    b->send(SCI_ANNOTATIONCLEARALL);
    // Spacer rows: below the last line placed so far on that side, or above
    // line 1 (lead) if there is none yet.
    std::vector<int> spacersA(size_t(a->send(SCI_GETLINECOUNT)), 0);
    std::vector<int> spacersB(size_t(b->send(SCI_GETLINECOUNT)), 0);
    out.rowOfA.assign(spacersA.size(), 0);
    out.rowOfB.assign(spacersB.size(), 0);
    int lastA = -1, lastB = -1;
    bool inHunk = false;
    for (size_t i = 0; i < rows.size(); ++i) {
        const LineDiff::Row &r = rows[i];
        const bool diff = r.kind != LineDiff::Row::Same;
        if (diff && !inHunk)
            out.hunkRows.push_back(int(i));
        inHunk = diff;
        if (r.a >= 0 && size_t(r.a) < spacersA.size()) {
            lastA = r.a;
            out.rowOfA[size_t(r.a)] = int(i);
        } else if (lastA >= 0) {
            ++spacersA[size_t(lastA)];
        } else {
            ++out.leadA;
        }
        if (r.b >= 0 && size_t(r.b) < spacersB.size()) {
            lastB = r.b;
            out.rowOfB[size_t(r.b)] = int(i);
        } else if (lastB >= 0) {
            ++spacersB[size_t(lastB)];
        } else {
            ++out.leadB;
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
    return out;
}

int rowOf(EditorView *v, int lead)
{
    const int lineHeight = std::max(1, int(v->send(SCI_TEXTHEIGHT, 0)));
    const int padRows = v->topPadding() / lineHeight;
    const int first = int(v->send(SCI_GETFIRSTVISIBLELINE));
    return padRows > 0 ? lead - padRows + first : first + lead;
}

void setRow(EditorView *v, int lead, int row)
{
    const int lineHeight = std::max(1, int(v->send(SCI_TEXTHEIGHT, 0)));
    const int first = row >= lead ? row - lead : 0;
    v->setTopPadding(row >= lead ? 0 : (lead - row) * lineHeight);
    if (v->send(SCI_GETFIRSTVISIBLELINE) != first)
        v->send(SCI_SETFIRSTVISIBLELINE, first);
}

} // namespace DiffLayout
