#include "features/Search.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include "editor/ByteView.h"
#include "editor/TextFile.h"
#include "features/Regex.h"

#include <QRegularExpression>

#include <vector>


namespace Search {

namespace {

struct Pattern {
    QByteArray find;
    QByteArray replace;
    int flags = 0;
    bool regex = false;
    bool bad = false;   // invalid regular expression
    QRegularExpression re;
    QString replaceTemplate;
};

Pattern compile(const Options &opt)
{
    Pattern p;
    p.regex = opt.regex;
    if (opt.regex) {
        p.find = opt.findText.toUtf8();
        p.re = Regex::compile(opt.findText, opt.matchCase, opt.wholeWord);
        p.bad = !p.re.isValid();
        p.replaceTemplate = opt.replaceText;
        return p;
    }
    if (opt.backslashes) {
        p.find = expandBackslashes(opt.findText);
        p.replace = expandBackslashes(opt.replaceText);
    } else {
        p.find = opt.findText.toUtf8();
        p.replace = opt.replaceText.toUtf8();
    }
    if (opt.matchCase)
        p.flags |= SCFIND_MATCHCASE;
    if (opt.wholeWord)
        p.flags |= SCFIND_WHOLEWORD;
    return p;
}

// ---- Regular expressions run on the document as UTF-16 text; Scintilla
// positions are UTF-8 byte offsets.

struct DocText {
    QString text;
    // Documents keep invalid UTF-8 bytes as they are. Each one is a U+FFFD
    // here; these are their indexes in `text` (ascending), so that the
    // offsets count one byte for them, not the three of a real U+FFFD.
    std::vector<qsizetype> invalid;
    explicit DocText(ScintillaEditBase *sci)
    {
        const sptr_t len = sci->send(SCI_GETLENGTH);
        const char *p = reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER));
        if (TextFile::isValidUtf8(QByteArray::fromRawData(p, qsizetype(len)))) {
            text = QString::fromUtf8(p, qsizetype(len));
            return;
        }
        text.reserve(qsizetype(len));
        for (sptr_t i = 0; i < len;) {
            const auto [cp, n] = Bytes::decodeUtf8(p + i, len - i);
            if (cp < 0) {
                invalid.push_back(text.size());
                text += QChar(QChar::ReplacementCharacter);
            } else {
                const char32_t c = char32_t(cp);
                text += QString::fromUcs4(&c, 1);
            }
            i += n;
        }
    }
};

// Converts between UTF-16 indexes and UTF-8 byte offsets by walking the
// text; cheap for increasing positions (the walk continues), restarts when
// asked for an earlier one.
class OffsetMap {
public:
    explicit OffsetMap(const DocText &doc) : m_t(doc.text), m_invalid(doc.invalid) {}

    sptr_t toByte(qsizetype index)
    {
        if (index < m_i)
            reset();
        while (m_i < index && m_i < m_t.size())
            step();
        return m_b;
    }
    qsizetype toIndex(sptr_t byte)
    {
        if (byte < m_b)
            reset();
        while (m_b < byte && m_i < m_t.size())
            step();
        return m_i;
    }

private:
    void reset() { m_i = 0; m_b = 0; m_next = 0; }
    void step()
    {
        const char16_t c = m_t.at(m_i).unicode();
        if (m_next < m_invalid.size() && m_invalid[m_next] == m_i) {
            m_b += 1;   // one invalid byte
            ++m_next;
        } else if (c < 0x80)
            m_b += 1;
        else if (c < 0x800)
            m_b += 2;
        else if (QChar::isHighSurrogate(c) && m_i + 1 < m_t.size() && QChar::isLowSurrogate(m_t.at(m_i + 1).unicode())) {
            m_b += 4;
            ++m_i;
        } else
            m_b += 3;
        ++m_i;
    }
    const QString &m_t;
    const std::vector<qsizetype> &m_invalid;
    size_t m_next = 0;   // the first entry of m_invalid at or after m_i
    qsizetype m_i = 0;
    sptr_t m_b = 0;
};

struct Hit {
    sptr_t start;
    sptr_t end;
    QRegularExpressionMatch match;
};

// All matches starting in [start, end) and ending by `end` (byte offsets).
std::vector<Hit> regexAll(const Pattern &p, const DocText &doc, sptr_t start, sptr_t end)
{
    std::vector<Hit> out;
    OffsetMap map(doc);
    const qsizetype from = map.toIndex(start);
    const qsizetype to = map.toIndex(end);
    OffsetMap pos(doc);
    QRegularExpressionMatchIterator it = p.re.globalMatch(doc.text, from);
    while (it.hasNext()) {
        QRegularExpressionMatch m = it.next();
        if (m.capturedEnd() > to)   // an empty match at the end (e.g. "$") still counts
            break;
        const sptr_t s = pos.toByte(m.capturedStart());
        const sptr_t e = pos.toByte(m.capturedEnd());
        out.push_back({s, e, std::move(m)});
    }
    return out;
}

void selectRange(ScintillaEditBase *sci, sptr_t s, sptr_t e);

Result regexFindNext(ScintillaEditBase *sci, const Pattern &p, const Options &opt)
{
    const DocText doc(sci);
    OffsetMap map(doc);
    const sptr_t selStart = sci->send(SCI_GETSELECTIONSTART);
    const sptr_t selEnd = sci->send(SCI_GETSELECTIONEND);
    const qsizetype startIdx = map.toIndex(selStart);
    const qsizetype endIdx = map.toIndex(selEnd);

    auto found = [&](const QRegularExpressionMatch &m, Result r) {
        OffsetMap pm(doc);
        const sptr_t s = pm.toByte(m.capturedStart());
        selectRange(sci, s, pm.toByte(m.capturedEnd()));
        return r;
    };
    if (!opt.searchUp) {
        QRegularExpressionMatch m = p.re.match(doc.text, endIdx);
        // An empty match exactly at the caret would never move on.
        if (m.hasMatch() && m.capturedLength() == 0 && m.capturedStart() == endIdx && endIdx == startIdx)
            m = endIdx < doc.text.size() ? p.re.match(doc.text, endIdx + 1) : QRegularExpressionMatch();
        if (m.hasMatch())
            return found(m, Result::Found);
        if (!opt.wrap)
            return Result::NotFound;
        m = p.re.match(doc.text, 0);
        return m.hasMatch() ? found(m, Result::FoundAfterWrap) : Result::NotFound;
    }
    // Searching up: the last match that starts before the selection.
    QRegularExpressionMatch last, lastAll;
    QRegularExpressionMatchIterator it = p.re.globalMatch(doc.text);
    while (it.hasNext()) {
        QRegularExpressionMatch m = it.next();
        if (m.capturedStart() < startIdx)
            last = m;
        lastAll = std::move(m);
    }
    if (last.hasMatch())
        return found(last, Result::Found);
    if (!opt.wrap || !lastAll.hasMatch())
        return Result::NotFound;
    return found(lastAll, Result::FoundAfterWrap);
}

} // namespace

namespace {

// Searches [start, end) (end < start searches backwards). Returns the match
// start, -1 if none, -2 for a bad pattern. The match is left in the target.
sptr_t searchIn(ScintillaEditBase *sci, const Pattern &p, sptr_t start, sptr_t end)
{
    sci->send(SCI_SETSEARCHFLAGS, p.flags);
    sci->send(SCI_SETTARGETRANGE, start, end);
    return sci->send(SCI_SEARCHINTARGET, p.find.size(), reinterpret_cast<sptr_t>(p.find.constData()));
}

void selectTarget(ScintillaEditBase *sci)
{
    const sptr_t s = sci->send(SCI_GETTARGETSTART);
    const sptr_t e = sci->send(SCI_GETTARGETEND);
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, sci->send(SCI_LINEFROMPOSITION, s));
    sci->send(SCI_SETSEL, s, e);
    sci->send(SCI_SCROLLRANGE, s, e);
}

void selectRange(ScintillaEditBase *sci, sptr_t s, sptr_t e)
{
    sci->send(SCI_SETTARGETRANGE, s, e);
    selectTarget(sci);
}

sptr_t replaceTarget(ScintillaEditBase *sci, const Pattern &p)
{
    return sci->send(SCI_REPLACETARGET, p.replace.size(), reinterpret_cast<sptr_t>(p.replace.constData()));
}

} // namespace

QString patternError(const Options &opt)
{
    return opt.regex ? Regex::errorText(Regex::compile(opt.findText, opt.matchCase, opt.wholeWord)) : QString();
}

QByteArray expandBackslashes(const QString &s)
{
    const QByteArray in = s.toUtf8();
    QByteArray out;
    for (int i = 0; i < in.size(); ++i) {
        if (in[i] != '\\' || i + 1 >= in.size()) {
            out += in[i];
            continue;
        }
        const char c = in[++i];
        switch (c) {
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case '0': out += '\0'; break;
        case '\\': out += '\\'; break;
        case 'x': {
            bool ok = false;
            const int v = in.mid(i + 1, 2).toInt(&ok, 16);
            if (ok && i + 2 < in.size()) {
                out += char(v);
                i += 2;
            } else {
                out += "\\x";
            }
            break;
        }
        default:
            out += '\\';
            out += c;
        }
    }
    return out;
}

Result findNext(ScintillaEditBase *sci, const Options &opt)
{
    const Pattern p = compile(opt);
    if (p.bad)
        return Result::BadPattern;
    if (p.find.isEmpty())
        return Result::NotFound;
    if (p.regex)
        return regexFindNext(sci, p, opt);
    const sptr_t len = sci->send(SCI_GETLENGTH);
    const sptr_t selStart = sci->send(SCI_GETSELECTIONSTART);
    const sptr_t selEnd = sci->send(SCI_GETSELECTIONEND);

    sptr_t r = opt.searchUp ? searchIn(sci, p, selStart, 0) : searchIn(sci, p, selEnd, len);
    if (r == -2)
        return Result::BadPattern;
    if (r >= 0) {
        // An empty match exactly at the caret would never move on.
        if (sci->send(SCI_GETTARGETEND) == r && r == (opt.searchUp ? selStart : selEnd)) {
            const sptr_t from = opt.searchUp ? sci->send(SCI_POSITIONBEFORE, r) : sci->send(SCI_POSITIONAFTER, r);
            r = opt.searchUp ? searchIn(sci, p, from, 0) : searchIn(sci, p, from, len);
        }
        if (r >= 0) {
            selectTarget(sci);
            return Result::Found;
        }
    }
    if (!opt.wrap)
        return Result::NotFound;
    // The whole document: the only match may be the current selection itself.
    r = opt.searchUp ? searchIn(sci, p, len, 0) : searchIn(sci, p, 0, len);
    if (r < 0)
        return r == -2 ? Result::BadPattern : Result::NotFound;
    selectTarget(sci);
    return Result::FoundAfterWrap;
}

Result replace(ScintillaEditBase *sci, const Options &opt)
{
    const Pattern p = compile(opt);
    if (p.bad)
        return Result::BadPattern;
    const sptr_t selStart = sci->send(SCI_GETSELECTIONSTART);
    const sptr_t selEnd = sci->send(SCI_GETSELECTIONEND);
    if (p.regex) {
        // Is the selection itself a match? (Look-around sees the text around it.)
        const DocText doc(sci);
        OffsetMap map(doc);
        const qsizetype s = map.toIndex(selStart);
        const qsizetype e = map.toIndex(selEnd);
        const QRegularExpressionMatch m = p.re.match(doc.text, s, QRegularExpression::NormalMatch,
                                                     QRegularExpression::AnchorAtOffsetMatchOption);
        if (selEnd > selStart && m.hasMatch() && m.capturedEnd() == e) {
            const QByteArray rep = Regex::expand(m, p.replaceTemplate).toUtf8();
            sci->send(SCI_SETTARGETRANGE, selStart, selEnd);
            sci->send(SCI_REPLACETARGET, rep.size(), reinterpret_cast<sptr_t>(rep.constData()));
            const sptr_t at = opt.searchUp ? selStart : selStart + rep.size();
            sci->send(SCI_SETSEL, at, at);
        }
        return findNext(sci, opt);
    }
    // Is the selection itself a match?
    const sptr_t r = searchIn(sci, p, selStart, selEnd);
    if (r == -2)
        return Result::BadPattern;
    if (r == selStart && sci->send(SCI_GETTARGETEND) == selEnd && selEnd > selStart) {
        replaceTarget(sci, p);
        const sptr_t newEnd = sci->send(SCI_GETTARGETEND);
        // Continue after the replacement (or before it, searching up).
        if (opt.searchUp)
            sci->send(SCI_SETSEL, selStart, selStart);
        else
            sci->send(SCI_SETSEL, newEnd, newEnd);
    }
    return findNext(sci, opt);
}

int replaceAll(ScintillaEditBase *sci, const Options &opt)
{
    const Pattern p = compile(opt);
    if (p.bad)
        return -1;
    if (p.find.isEmpty())
        return 0;
    sptr_t start = 0;
    sptr_t end = sci->send(SCI_GETLENGTH);
    if (opt.inSelection) {
        start = sci->send(SCI_GETSELECTIONSTART);
        end = sci->send(SCI_GETSELECTIONEND);
    }

    if (p.regex) {
        // Matches and replacements come from the unchanged text; applied
        // from the end so earlier positions stay valid.
        const DocText doc(sci);
        const std::vector<Hit> hits = regexAll(p, doc, start, end);
        sci->send(SCI_BEGINUNDOACTION);
        sptr_t delta = 0;
        for (auto h = hits.rbegin(); h != hits.rend(); ++h) {
            const QByteArray rep = Regex::expand(h->match, p.replaceTemplate).toUtf8();
            sci->send(SCI_SETTARGETRANGE, h->start, h->end);
            sci->send(SCI_REPLACETARGET, rep.size(), reinterpret_cast<sptr_t>(rep.constData()));
            delta += rep.size() - (h->end - h->start);
        }
        sci->send(SCI_ENDUNDOACTION);
        if (opt.inSelection && !hits.empty())
            sci->send(SCI_SETSEL, start, end + delta);
        return int(hits.size());
    }

    int count = 0;
    sci->send(SCI_BEGINUNDOACTION);
    sptr_t pos = start;
    while (pos <= end) {
        const sptr_t r = searchIn(sci, p, pos, end);
        if (r == -2) {
            count = -1;
            break;
        }
        if (r < 0)
            break;
        const sptr_t matchLen = sci->send(SCI_GETTARGETEND) - r;
        const sptr_t newLen = replaceTarget(sci, p);
        ++count;
        end += newLen - matchLen;
        pos = r + newLen;
        if (matchLen == 0) {   // empty match: step over one character
            if (pos >= sci->send(SCI_GETLENGTH))
                break;
            pos = sci->send(SCI_POSITIONAFTER, pos);
        }
    }
    sci->send(SCI_ENDUNDOACTION);
    if (opt.inSelection && count > 0)
        sci->send(SCI_SETSEL, start, end);
    return count;
}

int markAll(ScintillaEditBase *sci, const Options &opt)
{
    clearMarks(sci);
    const Pattern p = compile(opt);
    if (p.bad)
        return -1;
    if (p.find.isEmpty())
        return 0;
    sptr_t start = 0;
    sptr_t end = sci->send(SCI_GETLENGTH);
    if (opt.inSelection && sci->send(SCI_GETSELECTIONEMPTY) == 0) {
        start = sci->send(SCI_GETSELECTIONSTART);
        end = sci->send(SCI_GETSELECTIONEND);
    }
    sci->send(SCI_SETINDICATORCURRENT, kFindIndicator);
    int count = 0;
    if (p.regex) {
        const DocText doc(sci);
        for (const Hit &h : regexAll(p, doc, start, end))
            if (h.end > h.start) {
                sci->send(SCI_INDICATORFILLRANGE, h.start, h.end - h.start);
                ++count;
            }
        return count;
    }
    sptr_t pos = start;
    while (pos < end) {
        const sptr_t r = searchIn(sci, p, pos, end);
        if (r == -2)
            return -1;
        if (r < 0)
            break;
        const sptr_t e = sci->send(SCI_GETTARGETEND);
        if (e > r) {
            sci->send(SCI_INDICATORFILLRANGE, r, e - r);
            ++count;
            pos = e;
        } else {
            pos = sci->send(SCI_POSITIONAFTER, r);
        }
    }
    return count;
}

void clearMarks(ScintillaEditBase *sci)
{
    sci->send(SCI_SETINDICATORCURRENT, kFindIndicator);
    sci->send(SCI_INDICATORCLEARRANGE, 0, sci->send(SCI_GETLENGTH));
}

QString wordAtCaret(ScintillaEditBase *sci)
{
    sptr_t start = sci->send(SCI_GETSELECTIONSTART);
    sptr_t end = sci->send(SCI_GETSELECTIONEND);
    if (start == end) {
        const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
        start = sci->send(SCI_WORDSTARTPOSITION, pos, 1);
        end = sci->send(SCI_WORDENDPOSITION, pos, 1);
    }
    if (sci->send(SCI_LINEFROMPOSITION, start) != sci->send(SCI_LINEFROMPOSITION, end))
        return {};
    const char *p = reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, start, end - start));
    return QString::fromUtf8(p, int(end - start));
}

} // namespace Search
