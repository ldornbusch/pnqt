#include "editor/ScrollWidth.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QTimer>
#include <QVariant>

#include <algorithm>
#include <utility>
#include <vector>

namespace ScrollWidth {
namespace {

const char *kAttached = "pnqtScrollWidth";
const char *kTimer = "pnqtScrollWidthTimer";
constexpr sptr_t kBigDocument = 2 * 1024 * 1024;

// How many of the lines with the most columns are measured in pixels: with
// bold styles or a proportional font the widest line need not be the one
// with the most characters, but it is close to the top.
constexpr size_t kCandidates = 8;

} // namespace

int update(ScintillaEditBase *sci)
{
    if (sci->send(SCI_GETWRAPMODE) != SC_WRAP_NONE)
        return int(sci->send(SCI_GETSCROLLWIDTH));

    // Display columns per line in one pass over the text (no copy: the
    // pointer is Scintilla's own buffer, gap closed). Tabs go to the next
    // tab stop; UTF-8 continuation bytes don't count.
    const sptr_t length = sci->send(SCI_GETLENGTH);
    const char *text = reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER));
    const int tab = std::max(1, int(sci->send(SCI_GETTABWIDTH)));
    std::vector<std::pair<sptr_t, sptr_t>> best;   // (columns, line), smallest first
    best.reserve(kCandidates + 1);
    sptr_t line = 0, col = 0;
    auto endLine = [&] {
        if (best.size() < kCandidates || col > best.front().first) {
            best.emplace_back(col, line);
            std::sort(best.begin(), best.end());
            if (best.size() > kCandidates)
                best.erase(best.begin());
        }
        ++line;
        col = 0;
    };
    for (sptr_t i = 0; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\n') {
            endLine();
        } else if (c == '\r') {
            if (i + 1 < length && text[i + 1] == '\n')
                ++i;
            endLine();
        } else if (c == '\t') {
            col = (col / tab + 1) * tab;
        } else if ((c & 0xC0) != 0x80) {
            ++col;
        }
    }
    endLine();

    // Pixels of the candidates, as Scintilla lays them out (also off screen).
    int widest = 0;
    for (const auto &[cols, l] : best) {
        if (cols == 0)
            continue;
        const sptr_t start = sci->send(SCI_POSITIONFROMLINE, l);
        const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, l);
        const int w = int(sci->send(SCI_POINTXFROMPOSITION, 0, end)
                          - sci->send(SCI_POINTXFROMPOSITION, 0, start));
        widest = std::max(widest, w);
    }
    // Room for the caret behind the last character, as Scintilla's tracking leaves.
    const int width = std::max(1, widest + int(sci->send(SCI_TEXTWIDTH, STYLE_DEFAULT,
                                                         reinterpret_cast<sptr_t>(" "))));
    if (sci->send(SCI_GETSCROLLWIDTH) != width)
        sci->send(SCI_SETSCROLLWIDTH, width);
    return width;
}

void schedule(ScintillaEditBase *sci)
{
    if (!sci || !sci->property(kAttached).toBool())
        return;
    auto *timer = sci->findChild<QTimer *>(QString::fromLatin1(kTimer), Qt::FindDirectChildrenOnly);
    if (!timer) {
        timer = new QTimer(sci);
        timer->setObjectName(QString::fromLatin1(kTimer));
        timer->setSingleShot(true);
        QObject::connect(timer, &QTimer::timeout, sci, [sci] { update(sci); });
    }
    // Small documents at once; big ones after a pause in typing, so holding
    // Backspace doesn't scan megabytes for every character.
    const bool big = sci->send(SCI_GETLENGTH) > kBigDocument;
    if (big || !timer->isActive())
        timer->start(big ? 300 : 0);
}

void attach(ScintillaEditBase *sci)
{
    if (sci->property(kAttached).toBool())
        return;
    sci->setProperty(kAttached, true);
    // Keep the tracking: it grows the width at once while typing; the scans
    // set it back to the exact width.
    sci->send(SCI_SETSCROLLWIDTHTRACKING, 1);
    QObject::connect(sci, &ScintillaEditBase::modified, sci,
                     [sci](Scintilla::ModificationFlags type, Scintilla::Position, Scintilla::Position,
                           Scintilla::Position linesAdded, const QByteArray &, Scintilla::Position,
                           Scintilla::FoldLevel, Scintilla::FoldLevel) {
                         if ((int(type) & SC_MOD_DELETETEXT)
                             || ((int(type) & SC_MOD_INSERTTEXT) && linesAdded != 0))
                             schedule(sci);
                     });
    QObject::connect(sci, &ScintillaEditBase::zoom, sci, [sci](int) { schedule(sci); });
    schedule(sci);
}

} // namespace ScrollWidth
