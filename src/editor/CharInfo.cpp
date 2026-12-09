#include "editor/CharInfo.h"

#include "editor/SciUtil.h"
#include "editor/EditorChild.h"
#include "prefs/Registry.h"
#include "schemes/StyleApplier.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QVector>

#include <algorithm>

namespace CharInfo {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("CharInfo", text);
}

struct Table {
    QByteArray text;
    QVector<quint32> codePoints;   // sorted
    QVector<int> starts;           // of each name in text
    struct Range {
        quint32 first, last;
        QByteArray prefix;
    };
    QVector<Range> ranges;
};

const Table &table()
{
    static const Table t = [] {
        Table t;
        QFile f(QStringLiteral(":/unicode/names.z"));
        if (!f.open(QIODevice::ReadOnly))
            return t;
        t.text = qUncompress(f.readAll());
        int pos = 0;
        while (pos < t.text.size()) {
            int end = t.text.indexOf('\n', pos);
            if (end < 0)
                end = int(t.text.size());
            const int space = t.text.indexOf(' ', pos);
            if (t.text.at(pos) == 'R' && space == pos + 1) {
                // "R <first> <last> <PREFIX WITH SPACES>"
                const QByteArray line = t.text.mid(pos, end - pos);
                const int s2 = line.indexOf(' ', 2), s3 = line.indexOf(' ', s2 + 1);
                if (s2 > 0 && s3 > 0)
                    t.ranges.append({line.mid(2, s2 - 2).toUInt(nullptr, 16), line.mid(s2 + 1, s3 - s2 - 1).toUInt(nullptr, 16),
                                     line.mid(s3 + 1)});
            } else if (space > pos && space < end) {
                t.codePoints.append(t.text.mid(pos, space - pos).toUInt(nullptr, 16));
                t.starts.append(space + 1);
            }
            pos = end + 1;
        }
        return t;
    }();
    return t;
}

} // namespace

QString name(int cp)
{
    if (cp < 0)
        return {};
    const Table &t = table();
    const auto it = std::lower_bound(t.codePoints.begin(), t.codePoints.end(), quint32(cp));
    if (it != t.codePoints.end() && *it == quint32(cp)) {
        const int start = t.starts[int(it - t.codePoints.begin())];
        const int end = t.text.indexOf('\n', start);
        return QString::fromLatin1(t.text.mid(start, (end < 0 ? t.text.size() : end) - start));
    }
    for (const Table::Range &r : t.ranges)
        if (quint32(cp) >= r.first && quint32(cp) <= r.last)
            return QString::fromLatin1(r.prefix) + QStringLiteral("%1").arg(cp, 4, 16, QLatin1Char('0')).toUpper();
    return {};
}

static const QHash<int, char> &lookAlikeLetters()
{
    static const QHash<int, char> letters{
        {0x0430, 'a'}, {0x0435, 'e'}, {0x043E, 'o'}, {0x0440, 'p'}, {0x0441, 'c'}, {0x0443, 'y'}, {0x0445, 'x'},
        {0x0456, 'i'}, {0x0458, 'j'}, {0x0455, 's'}, {0x0410, 'A'}, {0x0412, 'B'}, {0x0415, 'E'}, {0x041A, 'K'},
        {0x041C, 'M'}, {0x041D, 'H'}, {0x041E, 'O'}, {0x0420, 'P'}, {0x0421, 'C'}, {0x0422, 'T'}, {0x0425, 'X'},
        {0x0406, 'I'}, {0x0408, 'J'}, {0x0405, 'S'}, {0x03BF, 'o'}, {0x0391, 'A'}, {0x0392, 'B'}, {0x0395, 'E'},
        {0x0396, 'Z'}, {0x0397, 'H'}, {0x0399, 'I'}, {0x039A, 'K'}, {0x039C, 'M'}, {0x039D, 'N'}, {0x039F, 'O'},
        {0x03A1, 'P'}, {0x03A4, 'T'}, {0x03A5, 'Y'}, {0x03A7, 'X'}};
    return letters;
}

bool isCyrillicOrGreekLookAlike(int cp)
{
    return lookAlikeLetters().contains(cp);
}

QString asciiFor(int cp, bool mixedScript)
{
    switch (cp) {
    case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032:
        return QStringLiteral("'");
    case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033:
        return QStringLiteral("\"");
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: case 0xFE63:
        return QStringLiteral("-");
    case 0x2026:
        return QStringLiteral("...");
    case 0x2044: case 0x2215:
        return QStringLiteral("/");
    case 0x01C3:
        return QStringLiteral("!");
    case 0x037E:
        return QStringLiteral(";");
    case 0x00A0: case 0x2007: case 0x202F: case 0x205F: case 0x3000: case 0x1680:
        return QStringLiteral(" ");
    case 0x200B: case 0x200C: case 0x200D: case 0x2060: case 0xFEFF: case 0x00AD:
        return QLatin1String("");
    default:
        break;
    }
    if (cp >= 0x2000 && cp <= 0x200A)   // en space ... hair space
        return QStringLiteral(" ");
    if (cp >= 0xFF01 && cp <= 0xFF5E)   // full-width forms
        return QString(QChar(cp - 0xFEE0));
    if (mixedScript && isCyrillicOrGreekLookAlike(cp)) {
        return QString(QLatin1Char(lookAlikeLetters().value(cp)));
    }
    return QString();
}

QString warning(int cp, bool mixedScript)
{
    if (cp < 0)
        return tr("Invalid byte: not part of a UTF-8 character");
    switch (cp) {
    case 0x00A0: case 0x2007: case 0x202F:
        return tr("Non-breaking space: looks like a space, but programs don't treat it as one");
    case 0x200B:
        return tr("Zero-width space: invisible");
    case 0x200C: case 0x200D: case 0x2060:
        return tr("Zero-width joiner or non-joiner: invisible");
    case 0xFEFF:
        return tr("Byte order mark inside the text: invisible");
    case 0x00AD:
        return tr("Soft hyphen: invisible unless the line breaks there");
    case 0xFFFD:
        return tr("Replacement character: something here could not be decoded");
    default:
        break;
    }
    if (cp == 0x061C || cp == 0x200E || cp == 0x200F || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069))
        return tr("Text direction control: invisible, can make the text look different from what it is");
    if ((cp < 0x20 && cp != 0x09 && cp != 0x0A && cp != 0x0D) || (cp >= 0x7F && cp <= 0x9F))
        return tr("Control character");
    if (cp >= 0xFF01 && cp <= 0xFF5E)
        return tr("Full-width form of %1").arg(asciiFor(cp));
    if (isCyrillicOrGreekLookAlike(cp))
        return mixedScript ? tr("Looks like the Latin letter %1").arg(asciiFor(cp)) : QString();
    const QString ascii = asciiFor(cp);
    if (!ascii.isNull() && cp != 0x2026) {
        if (ascii == QLatin1String(" "))
            return tr("Unusual space: looks like a normal space");
        return tr("Looks like %1").arg(ascii);
    }
    return {};
}

QString codePointText(int cp)
{
    return QStringLiteral("U+%1").arg(cp, 4, 16, QLatin1Char('0')).toUpper();
}

QString text(int cp)
{
    if (cp < 0 || cp > 0x10FFFF)
        return {};
    const char32_t c = char32_t(cp);
    if (!QChar::requiresSurrogates(c))
        return QString(QChar(char16_t(c)));
    const QChar pair[2] = {QChar(QChar::highSurrogate(c)), QChar(QChar::lowSurrogate(c))};
    return QString(pair, 2);
}

Info at(EditorChild *e, Sci_Position pos)
{
    Info info;
    ScintillaEditBase *sci = e->editor();
    const Sci_Position length = sci->send(SCI_GETLENGTH);
    if (pos >= length) {
        info.codePoint = -2;
        return info;
    }
    const qint64 n = std::min<qint64>(4, length - pos);
    const char *p = SciUtil::rangePointer(sci, pos, n);
    const auto [cp, l] = Bytes::decodeUtf8(p, n);
    info.codePoint = cp;
    const QByteArray utf8(p, l);
    const TextFile::Encoding enc = e->encoding();
    if (cp < 0 || enc == TextFile::Encoding::Utf8 || enc == TextFile::Encoding::Utf8Bom) {
        info.bytes = utf8;
    } else {
        info.bytes = TextFile::encode(utf8, enc);
        if (enc == TextFile::Encoding::Utf16LE || enc == TextFile::Encoding::Utf16BE)
            info.bytes.remove(0, 2);   // the byte order mark encode() adds
    }
    info.name = name(cp);
    // A Cyrillic or Greek look-alike counts in a word with Latin letters.
    bool mixed = false;
    if (isCyrillicOrGreekLookAlike(cp)) {
        const Sci_Position before = sci->send(SCI_POSITIONBEFORE, pos), after = pos + l;
        auto latin = [&](Sci_Position at) {
            if (at < 0 || at >= length || at == pos)
                return false;
            const int c = int(sci->send(SCI_GETCHARAT, at)) & 0xff;
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        };
        mixed = latin(before) || latin(after);
    }
    info.warning = warning(cp, mixed);
    return info;
}

QString summary(const Info &info)
{
    if (info.codePoint == -2)
        return {};
    const QString hex = QString::fromLatin1(info.bytes.toHex(' ').toUpper());
    if (info.codePoint < 0)
        return tr("Invalid byte %1").arg(hex);
    QString s = codePointText(info.codePoint);
    if (!info.name.isEmpty())
        s += QLatin1Char(' ') + info.name;
    return s + QStringLiteral(" · ") + hex;
}

// ---------------------------------------------------------------- marks

bool inMixedScript(int cp, int prev, int next)
{
    auto latinLetter = [](int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    return isCyrillicOrGreekLookAlike(cp) && (latinLetter(prev) || latinLetter(next));
}

namespace Marks {

namespace {

struct Label {
    int cp;
    const char *text;
};
// Invisible characters drawn as small labels while marking is on.
constexpr Label kLabels[] = {
    {0x200B, "ZWSP"}, {0x200C, "ZWNJ"}, {0x200D, "ZWJ"}, {0x2060, "WJ"},  {0xFEFF, "ZWNBSP"}, {0x00AD, "SHY"},
    {0x200E, "LRM"},  {0x200F, "RLM"},  {0x202A, "LRE"}, {0x202B, "RLE"}, {0x202C, "PDF"},    {0x202D, "LRO"},
    {0x202E, "RLO"},  {0x2066, "LRI"},  {0x2067, "RLI"}, {0x2068, "FSI"}, {0x2069, "PDI"},    {0x061C, "ALM"},
};

QByteArray utf8Of(int cp)
{
    return text(cp).toUtf8();
}

} // namespace

bool marked(const QString &mode, int cp, int prev, int next)
{
    if (mode == QLatin1String("nonAscii"))
        return cp < 0 || cp >= 0x80;
    if (cp < 0)
        return true;
    if (cp < 0x80 && cp >= 0x20 && cp != 0x7F)
        return false;
    if (isCyrillicOrGreekLookAlike(cp))
        return inMixedScript(cp, prev, next);
    return !warning(cp, false).isEmpty();
}

void setupView(ScintillaEditBase *sci)
{
    const QString mode = Prefs::text(QStringLiteral("editor.markCharacters"));
    const bool on = mode == QLatin1String("suspicious") || mode == QLatin1String("nonAscii");
    const bool dark = ThemeManager::instance().isNight();
    const QColor c = StyleApplier::editorColor("char_mark", dark ? QColor(0xff, 0xa0, 0x40) : QColor(0xff, 0x80, 0x00));
    sci->send(SCI_INDICSETSTYLE, kIndicator, INDIC_ROUNDBOX);
    sci->send(SCI_INDICSETFORE, kIndicator, SciUtil::bgr(c));
    sci->send(SCI_INDICSETALPHA, kIndicator, 60);
    sci->send(SCI_INDICSETOUTLINEALPHA, kIndicator, 160);
    sci->send(SCI_INDICSETUNDER, kIndicator, 1);
    for (const Label &l : kLabels) {
        const QByteArray bytes = utf8Of(l.cp);
        // Empty bytes would mean NUL to Scintilla: its label would go, and
        // laying out a line over 2,000 characters would crash.
        Q_ASSERT(!bytes.isEmpty());
        if (bytes.isEmpty())
            continue;
        if (on)
            sci->send(SCI_SETREPRESENTATION, reinterpret_cast<uptr_t>(bytes.constData()), reinterpret_cast<sptr_t>(l.text));
        else
            sci->send(SCI_CLEARREPRESENTATION, reinterpret_cast<uptr_t>(bytes.constData()));
    }
    if (!sci->property("pnqtCharMarks").toBool()) {
        sci->setProperty("pnqtCharMarks", true);
        QObject::connect(sci, &ScintillaEditBase::updateUi, sci, [sci](Scintilla::Update u) {
            if (int(u) & (SC_UPDATE_CONTENT | SC_UPDATE_V_SCROLL))
                update(sci);
        });
    }
    if (!on) {
        sci->send(SCI_SETINDICATORCURRENT, kIndicator);
        sci->send(SCI_INDICATORCLEARRANGE, 0, sci->send(SCI_GETLENGTH));
        return;
    }
    update(sci);
}

void update(ScintillaEditBase *sci)
{
    const QString mode = Prefs::text(QStringLiteral("editor.markCharacters"));
    if (mode != QLatin1String("suspicious") && mode != QLatin1String("nonAscii"))
        return;
    // The visible lines, and a few around them.
    const int top = int(sci->send(SCI_DOCLINEFROMVISIBLE, sci->send(SCI_GETFIRSTVISIBLELINE)));
    const int lines = int(sci->send(SCI_LINESONSCREEN)) + 4;
    const int last = std::min(int(sci->send(SCI_GETLINECOUNT)) - 1,
                              int(sci->send(SCI_DOCLINEFROMVISIBLE, sci->send(SCI_GETFIRSTVISIBLELINE) + lines)));
    const Sci_Position start = sci->send(SCI_POSITIONFROMLINE, std::max(0, top - 2));
    const Sci_Position end = sci->send(SCI_GETLINEENDPOSITION, std::max(0, last));
    if (end <= start)
        return;
    const char *text = SciUtil::rangePointer(sci, start, end - start);
    sci->send(SCI_SETINDICATORCURRENT, kIndicator);
    sci->send(SCI_INDICATORCLEARRANGE, uptr_t(start), end - start);
    int prev = 0;
    for (qint64 i = 0; i < end - start;) {
        const auto [cp, l] = Bytes::decodeUtf8(text + i, end - start - i);
        if ((cp >= 0x20 && cp < 0x7F) || cp == '\t' || cp == '\n' || cp == '\r') {   // fast path: plain ASCII
            prev = cp;
            i += l;
            continue;
        }
        int next = 0;
        if (i + l < end - start)
            next = Bytes::decodeUtf8(text + i + l, end - start - i - l).first;
        if (marked(mode, cp, prev, next))
            sci->send(SCI_INDICATORFILLRANGE, uptr_t(start + i), l);
        prev = cp;
        i += l;
    }
}

} // namespace Marks

} // namespace CharInfo
