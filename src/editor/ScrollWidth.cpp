#include "editor/ScrollWidth.h"
#include "editor/SciUtil.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QTimer>
#include <QVariant>

#include <algorithm>
#include <cstdint>
#include <cstring>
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

// Characters in [p, e) without tabs or line ends: the bytes that are not
// UTF-8 continuation bytes (10xxxxxx), eight at a time.
std::ptrdiff_t characters(const char *p, const char *e)
{
    const std::ptrdiff_t bytes = e - p;
    std::ptrdiff_t continuation = 0;
    const char *const whole = p + bytes / 8 * 8;
    for (; p < whole; p += 8) {
        std::uint64_t w;
        std::memcpy(&w, p, 8);
        // 1 in each byte with bit 7 set and bit 6 clear (bit 6 shifted up
        // onto bit 7; what crosses into the next byte is masked away), then
        // the eight bytes summed by one multiplication: no popcount, which
        // plain x86-64 builds would do in software.
        const std::uint64_t ones = (w & ~(w << 1) & 0x8080808080808080ull) >> 7;
        continuation += std::ptrdiff_t((ones * 0x0101010101010101ull) >> 56);
    }
    for (; p < e; ++p)
        continuation += (static_cast<unsigned char>(*p) & 0xC0) == 0x80;
    return bytes - continuation;
}

// Display columns of one line [p, e) (no line ends in it).
std::ptrdiff_t columns(const char *p, const char *e, int tab)
{
    std::ptrdiff_t col = 0;
    while (const char *t = static_cast<const char *>(std::memchr(p, '\t', size_t(e - p)))) {
        col += characters(p, t);
        col = (col / tab + 1) * tab;
        p = t + 1;
    }
    return col + characters(p, e);
}

} // namespace

int update(ScintillaEditBase *sci)
{
    if (sci->send(SCI_GETWRAPMODE) != SC_WRAP_NONE)
        return int(sci->send(SCI_GETSCROLLWIDTH));

    // The lines with the most columns (no copy: the pointer is Scintilla's
    // own buffer, gap closed).
    const auto best = widestLines(SciUtil::characters(sci), sci->send(SCI_GETLENGTH),
                                  int(sci->send(SCI_GETTABWIDTH)), kCandidates);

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

std::vector<std::pair<std::ptrdiff_t, std::ptrdiff_t>> widestLines(const char *text, std::ptrdiff_t length,
                                                                   int tab, std::size_t count)
{
    tab = std::max(1, tab);
    std::vector<std::pair<std::ptrdiff_t, std::ptrdiff_t>> best;   // (columns, line), fewest first
    best.reserve(count + 1);
    std::ptrdiff_t line = 0;
    auto endLine = [&](std::ptrdiff_t col) {
        if (best.size() < count || col > best.front().first) {
            best.emplace_back(col, line);
            std::sort(best.begin(), best.end());
            if (best.size() > count)
                best.erase(best.begin());
        }
        ++line;
    };
    const char *p = text;
    const char *const end = text + length;
    for (;;) {
        const char *lf = static_cast<const char *>(std::memchr(p, '\n', size_t(end - p)));
        const char *e = lf ? lf : end;
        if (lf && e > p && e[-1] == '\r')   // CR LF
            --e;
        // A lone CR ends a line too (old Mac files).
        while (const char *cr = static_cast<const char *>(std::memchr(p, '\r', size_t(e - p)))) {
            endLine(columns(p, cr, tab));
            p = cr + 1;
        }
        endLine(columns(p, e, tab));
        if (!lf)
            break;
        p = lf + 1;
    }
    return best;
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
