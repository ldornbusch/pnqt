#include "features/Search.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <regex>


namespace Search {

namespace {

struct Pattern {
    QByteArray find;
    QByteArray replace;
    int flags = 0;
    bool regex = false;
    bool bad = false;   // invalid regular expression
};

Pattern compile(const Options &opt)
{
    Pattern p;
    p.regex = opt.regex;
    if (opt.regex) {
        p.find = opt.findText.toUtf8();
        // Scintilla reports an invalid pattern as "not found"; check it here.
        try {
            std::regex check(p.find.constData(), size_t(p.find.size()), std::regex::ECMAScript);
        } catch (const std::regex_error &) {
            p.bad = true;
        }
        // Accept $1..$9 as well as \1..\9 in the replacement.
        const QByteArray rep = opt.replaceText.toUtf8();
        for (int i = 0; i < rep.size(); ++i) {
            if (rep[i] == '$' && i + 1 < rep.size() && rep[i + 1] >= '0' && rep[i + 1] <= '9')
                p.replace += '\\';
            else
                p.replace += rep[i];
        }
    } else if (opt.backslashes) {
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
    if (opt.regex)
        p.flags |= SCFIND_REGEXP | SCFIND_CXX11REGEX;
    return p;
}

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

sptr_t replaceTarget(ScintillaEditBase *sci, const Pattern &p)
{
    const unsigned msg = p.regex ? SCI_REPLACETARGETRE : SCI_REPLACETARGET;
    return sci->send(msg, p.replace.size(), reinterpret_cast<sptr_t>(p.replace.constData()));
}

} // namespace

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
