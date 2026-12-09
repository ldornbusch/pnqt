#include "editor/EditorCommands.h"

#include "editor/SciUtil.h"
#include "schemes/Scheme.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QClipboard>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSet>

#include <functional>
#include <vector>

namespace EditorCommands {

namespace {

struct Line {
    QByteArray text;   // without line ending
    QByteArray eol;    // "" for the last line of a range
};

struct LineRange {
    sptr_t first = 0;
    sptr_t last = 0;
};

// One undo step for everything a command does.
class UndoGroup {
public:
    explicit UndoGroup(ScintillaEditBase *sci) : m_sci(sci) { m_sci->send(SCI_BEGINUNDOACTION); }
    ~UndoGroup() { m_sci->send(SCI_ENDUNDOACTION); }
private:
    ScintillaEditBase *m_sci;
};

using SciUtil::range;

bool hasSelection(ScintillaEditBase *sci)
{
    return sci->send(SCI_GETSELECTIONEMPTY) == 0;
}

// Lines touched by the selection. A selection ending at column 0 doesn't
// include that line. Without a selection: the whole document if
// wholeDocument, else the caret line.
LineRange selectedLines(ScintillaEditBase *sci, bool wholeDocument)
{
    LineRange r;
    if (!hasSelection(sci)) {
        if (wholeDocument) {
            r.first = 0;
            r.last = sci->send(SCI_GETLINECOUNT) - 1;
        } else {
            r.first = r.last = sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS));
        }
        return r;
    }
    const sptr_t start = sci->send(SCI_GETSELECTIONSTART);
    const sptr_t end = sci->send(SCI_GETSELECTIONEND);
    r.first = sci->send(SCI_LINEFROMPOSITION, start);
    r.last = sci->send(SCI_LINEFROMPOSITION, end);
    if (r.last > r.first && sci->send(SCI_POSITIONFROMLINE, r.last) == end)
        --r.last;
    return r;
}

std::vector<Line> readLines(ScintillaEditBase *sci, const LineRange &r)
{
    std::vector<Line> lines;
    for (sptr_t l = r.first; l <= r.last; ++l) {
        const sptr_t start = sci->send(SCI_POSITIONFROMLINE, l);
        const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, l);
        const sptr_t next = l < r.last ? sci->send(SCI_POSITIONFROMLINE, l + 1) : end;
        lines.push_back({range(sci, start, end), range(sci, end, next)});
    }
    return lines;
}

// Replaces the lines of r with `lines`, keeping each line's own line ending
// (or the document's, for lines that had none). Selects the new text.
void writeLines(ScintillaEditBase *sci, const LineRange &r, const std::vector<Line> &lines)
{
    const QByteArray eol = SciUtil::eolBytes(sci);
    QByteArray out;
    for (size_t i = 0; i < lines.size(); ++i) {
        out += lines[i].text;
        if (i + 1 < lines.size())
            out += lines[i].eol.isEmpty() ? eol : lines[i].eol;
    }
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, r.first);
    const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, r.last);
    if (range(sci, start, end) == out)
        return;
    sci->send(SCI_SETTARGETRANGE, start, end);
    SciUtil::replaceTarget(sci, out);
}

void transformLines(ScintillaEditBase *sci, bool wholeDocument,
                    const std::function<void(std::vector<Line> &)> &fn)
{
    const bool hadSelection = hasSelection(sci);
    const LineRange r = selectedLines(sci, wholeDocument);
    std::vector<Line> lines = readLines(sci, r);
    fn(lines);
    UndoGroup undo(sci);
    writeLines(sci, r, lines);
    if (hadSelection) {
        const sptr_t start = sci->send(SCI_POSITIONFROMLINE, r.first);
        const sptr_t newLast = r.first + sptr_t(lines.size()) - 1;
        sci->send(SCI_SETSEL, start, sci->send(SCI_GETLINEENDPOSITION, std::max(r.first, newLast)));
    }
}

int indentLength(const QByteArray &s)
{
    int i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t'))
        ++i;
    return i;
}

bool isBlank(const QByteArray &s)
{
    return indentLength(s) == s.size();
}

void gotoPos(ScintillaEditBase *sci, sptr_t pos)
{
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, pos);
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, line);
    sci->send(SCI_GOTOPOS, pos);
}

constexpr int bookmarkMask()
{
    return 1 << kBookmarkMarker;
}

} // namespace

QByteArray text(ScintillaEditBase *sci)
{
    return SciUtil::text(sci);
}

// ------------------------------------------------------------ Selection

void compressWhitespace(ScintillaEditBase *sci)
{
    transformLines(sci, true, [](std::vector<Line> &lines) {
        for (Line &l : lines) {
            const int indent = indentLength(l.text);
            QByteArray out = l.text.left(indent);
            bool inBlank = false;
            for (int i = indent; i < l.text.size(); ++i) {
                const char c = l.text[i];
                if (c == ' ' || c == '\t') {
                    if (!inBlank)
                        out += ' ';
                    inBlank = true;
                } else {
                    out += c;
                    inBlank = false;
                }
            }
            l.text = out;
        }
    });
}

void stripTrailingBlanks(ScintillaEditBase *sci)
{
    transformLines(sci, true, [](std::vector<Line> &lines) {
        for (Line &l : lines) {
            int end = l.text.size();
            while (end > 0 && (l.text[end - 1] == ' ' || l.text[end - 1] == '\t'))
                --end;
            l.text.truncate(end);
        }
    });
}

void stripTrailingBlanksAll(ScintillaEditBase *sci)
{
    bool open = false;
    for (sptr_t line = sci->send(SCI_GETLINECOUNT) - 1; line >= 0; --line) {
        const sptr_t start = sci->send(SCI_POSITIONFROMLINE, line);
        const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, line);
        sptr_t p = end;
        while (p > start) {
            const int ch = int(sci->send(SCI_GETCHARAT, p - 1));
            if (ch != ' ' && ch != '\t')
                break;
            --p;
        }
        if (p == end)
            continue;
        if (!open) {
            sci->send(SCI_BEGINUNDOACTION);
            open = true;
        }
        sci->send(SCI_DELETERANGE, p, end - p);
    }
    if (open)
        sci->send(SCI_ENDUNDOACTION);
}

void ensureFinalNewline(ScintillaEditBase *sci)
{
    const sptr_t len = sci->send(SCI_GETLENGTH);
    if (len == 0)
        return;
    const int last = int(sci->send(SCI_GETCHARAT, len - 1));
    if (last == '\n' || last == '\r')
        return;
    const int mode = int(sci->send(SCI_GETEOLMODE));
    const char *eol = mode == SC_EOL_CRLF ? "\r\n" : mode == SC_EOL_CR ? "\r" : "\n";
    SciUtil::appendText(sci, eol);
}

void clearWordHighlight(ScintillaEditBase *sci)
{
    if (!sci->property("pnqtWordHighlight").toBool())
        return;
    sci->setProperty("pnqtWordHighlight", false);
    sci->send(SCI_SETINDICATORCURRENT, kWordIndicator);
    sci->send(SCI_INDICATORCLEARRANGE, 0, sci->send(SCI_GETLENGTH));
}

void highlightSelectedWord(ScintillaEditBase *sci)
{
    clearWordHighlight(sci);
    if (sci->send(SCI_GETSELECTIONS) != 1)
        return;
    const sptr_t a = sci->send(SCI_GETSELECTIONSTART), b = sci->send(SCI_GETSELECTIONEND);
    if (b <= a || b - a > 200 || sci->send(SCI_WORDSTARTPOSITION, a, 1) != a
        || sci->send(SCI_WORDENDPOSITION, a, 1) != b)
        return;   // not exactly one word
    const QByteArray word = range(sci, a, b);
    const sptr_t len = sci->send(SCI_GETLENGTH);
    if (len > 8 * 1024 * 1024)
        return;   // too big to mark on every selection change
    sci->setProperty("pnqtWordHighlight", true);
    sci->send(SCI_SETINDICATORCURRENT, kWordIndicator);
    sci->send(SCI_SETSEARCHFLAGS, SCFIND_WHOLEWORD | SCFIND_MATCHCASE);
    sptr_t from = 0;
    int count = 0;
    while (from < len && count < 10000) {
        sci->send(SCI_SETTARGETRANGE, from, len);
        const sptr_t hit = sci->send(SCI_SEARCHINTARGET, word.size(), reinterpret_cast<sptr_t>(word.constData()));
        if (hit < 0)
            break;
        if (hit != a)
            sci->send(SCI_INDICATORFILLRANGE, hit, word.size());
        from = hit + word.size();
        ++count;
    }
}

void removeBlankLines(ScintillaEditBase *sci)
{
    transformLines(sci, true, [](std::vector<Line> &lines) {
        std::vector<Line> kept;
        for (const Line &l : lines)
            if (!isBlank(l.text))
                kept.push_back(l);
        if (kept.empty())
            kept.push_back({});
        lines = kept;
    });
}

void joinLines(ScintillaEditBase *sci)
{
    LineRange r = selectedLines(sci, false);
    if (r.last == r.first) {
        if (r.first + 1 >= sci->send(SCI_GETLINECOUNT))
            return;
        r.last = r.first + 1;   // no multi-line selection: join with the next line
    }
    UndoGroup undo(sci);
    sci->send(SCI_SETTARGETRANGE, sci->send(SCI_POSITIONFROMLINE, r.first),
              sci->send(SCI_GETLINEENDPOSITION, r.last));
    sci->send(SCI_LINESJOIN);
}

void splitLines(ScintillaEditBase *sci, int column)
{
    const LineRange r = selectedLines(sci, false);
    const sptr_t pixels = column > 0 ? sci->sends(SCI_TEXTWIDTH, STYLE_DEFAULT, QByteArray(column, 'x').constData()) : 0;
    UndoGroup undo(sci);
    sci->send(SCI_SETTARGETRANGE, sci->send(SCI_POSITIONFROMLINE, r.first),
              sci->send(SCI_GETLINEENDPOSITION, r.last));
    sci->send(SCI_LINESSPLIT, pixels);
}

// ------------------------------------------------------------ Comments

bool commentLine(ScintillaEditBase *sci, const Scheme &scheme)
{
    if (scheme.lineComment.isEmpty())
        return false;
    const QByteArray token = scheme.lineComment.toUtf8() + ' ';
    transformLines(sci, false, [&](std::vector<Line> &lines) {
        for (Line &l : lines) {
            if (isBlank(l.text))
                continue;
            l.text.insert(indentLength(l.text), token);
        }
    });
    return true;
}

bool commentStream(ScintillaEditBase *sci, const Scheme &scheme)
{
    if (scheme.blockCommentStart.isEmpty() || !hasSelection(sci))
        return false;
    const QByteArray open = scheme.blockCommentStart.toUtf8() + ' ';
    const QByteArray close = ' ' + scheme.blockCommentEnd.toUtf8();
    const sptr_t start = sci->send(SCI_GETSELECTIONSTART);
    const sptr_t end = sci->send(SCI_GETSELECTIONEND);
    UndoGroup undo(sci);
    SciUtil::insertText(sci, end, close);
    SciUtil::insertText(sci, start, open);
    sci->send(SCI_SETSEL, start, end + open.size() + close.size());
    return true;
}

bool commentBlock(ScintillaEditBase *sci, const Scheme &scheme)
{
    if (scheme.blockCommentStart.isEmpty())
        return false;
    const QByteArray open = scheme.blockCommentStart.toUtf8();
    const QByteArray close = scheme.blockCommentEnd.toUtf8();
    transformLines(sci, false, [&](std::vector<Line> &lines) {
        const QByteArray indent = lines.front().text.left(indentLength(lines.front().text));
        lines.insert(lines.begin(), Line{indent + open, {}});
        lines.back().eol.clear();
        lines.push_back(Line{indent + close, {}});
    });
    return true;
}

bool uncomment(ScintillaEditBase *sci, const Scheme &scheme)
{
    const QByteArray lineTok = scheme.lineComment.toUtf8();
    const QByteArray open = scheme.blockCommentStart.toUtf8();
    const QByteArray close = scheme.blockCommentEnd.toUtf8();

    // Block comment: opening and closing token on their own lines.
    if (!open.isEmpty()) {
        const LineRange r = selectedLines(sci, false);
        if (r.last > r.first) {
            std::vector<Line> lines = readLines(sci, r);
            if (lines.front().text.trimmed() == open && lines.back().text.trimmed() == close) {
                lines.erase(lines.begin());
                lines.pop_back();
                if (lines.empty())
                    lines.push_back({});
                lines.back().eol.clear();
                UndoGroup undo(sci);
                writeLines(sci, r, lines);
                return true;
            }
        }
    }

    // Stream comment around the selection: "/* text */" -> "text"
    if (!open.isEmpty() && hasSelection(sci)) {
        const sptr_t start = sci->send(SCI_GETSELECTIONSTART);
        const sptr_t end = sci->send(SCI_GETSELECTIONEND);
        const QByteArray sel = range(sci, start, end);
        const QByteArray trimmed = sel.trimmed();
        if (trimmed.startsWith(open) && trimmed.endsWith(close)
            && trimmed.size() >= open.size() + close.size()) {
            QByteArray inner = trimmed.mid(open.size(), trimmed.size() - open.size() - close.size());
            if (inner.startsWith(' ')) inner.remove(0, 1);
            if (inner.endsWith(' ')) inner.chop(1);
            const int lead = sel.indexOf(trimmed);
            const QByteArray out = sel.left(lead) + inner + sel.mid(lead + trimmed.size());
            UndoGroup undo(sci);
            sci->send(SCI_SETTARGETRANGE, start, end);
            SciUtil::replaceTarget(sci, out);
            sci->send(SCI_SETSEL, start, start + out.size());
            return true;
        }
    }

    bool changed = false;
    transformLines(sci, false, [&](std::vector<Line> &lines) {
        if (lineTok.isEmpty())
            return;
        for (Line &l : lines) {
            const int indent = indentLength(l.text);
            if (l.text.mid(indent).startsWith(lineTok)) {
                int len = lineTok.size();
                if (indent + len < l.text.size() && l.text[indent + len] == ' ')
                    ++len;
                l.text.remove(indent, len);
                changed = true;
            }
        }
    });
    return changed;
}

// ------------------------------------------------------------ Tabs / spaces

void tabsToSpaces(ScintillaEditBase *sci)
{
    const int tabWidth = std::max(1, int(sci->send(SCI_GETTABWIDTH)));
    transformLines(sci, true, [tabWidth](std::vector<Line> &lines) {
        for (Line &l : lines) {
            if (!l.text.contains('\t'))
                continue;
            const QString s = QString::fromUtf8(l.text);
            QString out;
            int col = 0;
            for (const QChar c : s) {
                if (c == QLatin1Char('\t')) {
                    const int n = tabWidth - col % tabWidth;
                    out += QString(n, QLatin1Char(' '));
                    col += n;
                } else {
                    out += c;
                    if (!c.isLowSurrogate())
                        ++col;
                }
            }
            l.text = out.toUtf8();
        }
    });
}

void spacesToTabs(ScintillaEditBase *sci)
{
    const int tabWidth = std::max(1, int(sci->send(SCI_GETTABWIDTH)));
    transformLines(sci, true, [tabWidth](std::vector<Line> &lines) {
        for (Line &l : lines) {
            const int indent = indentLength(l.text);
            int col = 0;
            for (int i = 0; i < indent; ++i)
                col = l.text[i] == '\t' ? (col / tabWidth + 1) * tabWidth : col + 1;
            const QByteArray newIndent = QByteArray(col / tabWidth, '\t') + QByteArray(col % tabWidth, ' ');
            l.text = newIndent + l.text.mid(indent);
        }
    });
}

void setEolMode(ScintillaEditBase *sci, TextFile::Eol eol, bool convertExisting)
{
    const int mode = SciUtil::eolMode(eol);
    sci->send(SCI_SETEOLMODE, mode);
    if (convertExisting)
        sci->send(SCI_CONVERTEOLS, mode);
}

// ------------------------------------------------------------ Misc

void indentLines(ScintillaEditBase *sci, bool unindent)
{
    const LineRange r = selectedLines(sci, false);
    const int step = int(sci->send(SCI_GETINDENT)) > 0 ? int(sci->send(SCI_GETINDENT))
                                                       : int(sci->send(SCI_GETTABWIDTH));
    const bool hadSelection = hasSelection(sci);
    UndoGroup undo(sci);
    for (sptr_t l = r.first; l <= r.last; ++l) {
        const int cur = int(sci->send(SCI_GETLINEINDENTATION, l));
        if (!unindent && sci->send(SCI_GETLINEENDPOSITION, l) == sci->send(SCI_POSITIONFROMLINE, l)
            && r.first != r.last)
            continue;   // leave empty lines alone in a multi-line indent
        const int next = unindent ? std::max(0, (cur - 1) / step * step) : (cur / step + 1) * step;
        sci->send(SCI_SETLINEINDENTATION, l, next);
    }
    if (hadSelection)
        sci->send(SCI_SETSEL, sci->send(SCI_POSITIONFROMLINE, r.first),
                  sci->send(SCI_GETLINEENDPOSITION, r.last));
}

bool autocomplete(ScintillaEditBase *sci, const Scheme &scheme, bool keywords, const QStringList &extra)
{
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const sptr_t start = sci->send(SCI_WORDSTARTPOSITION, pos, 1);
    const QByteArray prefix = range(sci, start, pos);
    if (prefix.isEmpty())
        return false;

    QSet<QByteArray> words;
    for (const QString &set : keywords ? scheme.keywords : QStringList())
        for (const QString &w : set.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            const QByteArray b = w.toUtf8();
            if (b.startsWith(prefix) && b != prefix)
                words.insert(b);
        }
    for (const QString &w : extra) {
        const QByteArray b = w.toUtf8();
        if (b.startsWith(prefix) && b != prefix && !b.contains(' '))
            words.insert(b);
    }
    // Words in the document: search for the prefix at word starts.
    const QByteArray doc = text(sci);
    sci->send(SCI_SETSEARCHFLAGS, SCFIND_WORDSTART | SCFIND_MATCHCASE);
    sptr_t from = 0;
    const sptr_t len = doc.size();
    while (from < len && words.size() < 1000) {
        sci->send(SCI_SETTARGETRANGE, from, len);
        const sptr_t hit = sci->send(SCI_SEARCHINTARGET, prefix.size(), reinterpret_cast<sptr_t>(prefix.constData()));
        if (hit < 0)
            break;
        const sptr_t end = sci->send(SCI_WORDENDPOSITION, hit, 1);
        if (hit != start && end > hit + prefix.size())
            words.insert(doc.mid(int(hit), int(end - hit)));
        from = std::max(end, hit + 1);
    }
    if (words.isEmpty())
        return false;
    QList<QByteArray> list(words.begin(), words.end());
    std::sort(list.begin(), list.end());
    QByteArray joined;
    for (const QByteArray &w : list) {
        if (!joined.isEmpty())
            joined += ' ';
        joined += w;
    }
    sci->send(SCI_AUTOCSETSEPARATOR, ' ');
    sci->send(SCI_AUTOCSETORDER, SC_ORDER_PRESORTED);
    sci->send(SCI_AUTOCSHOW, prefix.size(), reinterpret_cast<sptr_t>(joined.constData()));
    return true;
}

QString urlAtCaret(ScintillaEditBase *sci)
{
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, pos);
    const sptr_t lineStart = sci->send(SCI_POSITIONFROMLINE, line);
    const QString s = QString::fromUtf8(range(sci, lineStart, sci->send(SCI_GETLINEENDPOSITION, line)));
    const int col = QString::fromUtf8(range(sci, lineStart, pos)).size();
    static const QRegularExpression re(
        QStringLiteral(R"((?:https?|ftp)://[^\s"'<>()\[\]{}]+|mailto:[^\s"'<>]+)"));
    auto it = re.globalMatch(s);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (col >= m.capturedStart() && col <= m.capturedEnd())
            return m.captured();
    }
    return {};
}

void clipboardSwap(ScintillaEditBase *sci)
{
    if (!hasSelection(sci))
        return;
    QClipboard *cb = QGuiApplication::clipboard();
    const QByteArray incoming = cb->text().toUtf8();
    const sptr_t start = sci->send(SCI_GETSELECTIONSTART);
    const sptr_t end = sci->send(SCI_GETSELECTIONEND);
    cb->setText(QString::fromUtf8(range(sci, start, end)));
    UndoGroup undo(sci);
    sci->send(SCI_SETTARGETRANGE, start, end);
    SciUtil::replaceTarget(sci, incoming);
    sci->send(SCI_SETSEL, start, start + incoming.size());
}

void gotoMatchingBrace(ScintillaEditBase *sci)
{
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    sptr_t match = sci->send(SCI_BRACEMATCH, pos, 0);
    if (match < 0 && pos > 0)
        match = sci->send(SCI_BRACEMATCH, pos - 1, 0);
    if (match >= 0)
        gotoPos(sci, match);
}

// ------------------------------------------------------------ Bookmarks

void defineBookmarkMarkers(ScintillaEditBase *sci)
{
    sci->send(SCI_MARKERDEFINE, kBookmarkMarker, SC_MARK_BOOKMARK);
    for (int n = 0; n < 10; ++n)
        sci->send(SCI_MARKERDEFINE, kNumberedBookmarkFirst + n, SC_MARK_CHARACTER + '0' + n);
}

void toggleBookmark(ScintillaEditBase *sci)
{
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS));
    if (sci->send(SCI_MARKERGET, line) & bookmarkMask())
        sci->send(SCI_MARKERDELETE, line, kBookmarkMarker);
    else
        sci->send(SCI_MARKERADD, line, kBookmarkMarker);
}

void nextBookmark(ScintillaEditBase *sci)
{
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS));
    sptr_t next = sci->send(SCI_MARKERNEXT, line + 1, bookmarkMask());
    if (next < 0)
        next = sci->send(SCI_MARKERNEXT, 0, bookmarkMask());
    if (next >= 0)
        gotoLine(sci, int(next) + 1);
}

void previousBookmark(ScintillaEditBase *sci)
{
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS));
    sptr_t prev = line > 0 ? sci->send(SCI_MARKERPREVIOUS, line - 1, bookmarkMask()) : -1;
    if (prev < 0)
        prev = sci->send(SCI_MARKERPREVIOUS, sci->send(SCI_GETLINECOUNT) - 1, bookmarkMask());
    if (prev >= 0)
        gotoLine(sci, int(prev) + 1);
}

void clearBookmarks(ScintillaEditBase *sci)
{
    sci->send(SCI_MARKERDELETEALL, kBookmarkMarker);
}

void setNumberedBookmark(ScintillaEditBase *sci, int n)
{
    const int marker = kNumberedBookmarkFirst + n;
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS));
    const bool here = sci->send(SCI_MARKERGET, line) & (1 << marker);
    sci->send(SCI_MARKERDELETEALL, marker);
    if (!here)
        sci->send(SCI_MARKERADD, line, marker);
}

bool jumpToNumberedBookmark(ScintillaEditBase *sci, int n)
{
    const sptr_t line = sci->send(SCI_MARKERNEXT, 0, 1 << (kNumberedBookmarkFirst + n));
    if (line < 0)
        return false;
    gotoLine(sci, int(line) + 1);
    return true;
}

bool hasBookmarks(ScintillaEditBase *sci)
{
    int mask = bookmarkMask();
    for (int n = 0; n < 10; ++n)
        mask |= 1 << (kNumberedBookmarkFirst + n);
    return sci->send(SCI_MARKERNEXT, 0, mask) >= 0;
}

// ------------------------------------------------------------ Folding

void toggleFoldAtCaret(ScintillaEditBase *sci)
{
    sci->send(SCI_COLOURISE, 0, -1);
    sptr_t line = sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS));
    if (!(sci->send(SCI_GETFOLDLEVEL, line) & SC_FOLDLEVELHEADERFLAG))
        line = sci->send(SCI_GETFOLDPARENT, line);
    if (line >= 0)
        sci->send(SCI_TOGGLEFOLD, line);
}

void collapseAllFolds(ScintillaEditBase *sci)
{
    sci->send(SCI_COLOURISE, 0, -1);
    sci->send(SCI_FOLDALL, SC_FOLDACTION_CONTRACT);
}

void expandAllFolds(ScintillaEditBase *sci)
{
    sci->send(SCI_COLOURISE, 0, -1);
    sci->send(SCI_FOLDALL, SC_FOLDACTION_EXPAND);
}

void gotoLine(ScintillaEditBase *sci, int line)
{
    const sptr_t l = std::clamp<sptr_t>(line - 1, 0, sci->send(SCI_GETLINECOUNT) - 1);
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, l);
    sci->send(SCI_GOTOLINE, l);
    sci->send(SCI_VERTICALCENTRECARET);
}

namespace {
QByteArray documentFingerprint(ScintillaEditBase *sci)
{
    return QCryptographicHash::hash(SciUtil::text(sci), QCryptographicHash::Sha1);
}
} // namespace

FilterInput filterInput(ScintillaEditBase *sci, bool wholeDocument)
{
    FilterInput in;
    in.from = sci->send(SCI_GETSELECTIONSTART);
    in.to = sci->send(SCI_GETSELECTIONEND);
    if (wholeDocument || in.from == in.to) {
        in.from = 0;
        in.to = sci->send(SCI_GETLENGTH);
    }
    in.text = SciUtil::range(sci, in.from, in.to);
    in.fingerprint = documentFingerprint(sci);
    return in;
}

bool applyFilterResult(ScintillaEditBase *sci, const FilterInput &in, QByteArray result, bool insertAtCaret)
{
    if (documentFingerprint(sci) != in.fingerprint)
        return false;
    if (!in.text.isEmpty() && !in.text.endsWith('\n') && result.endsWith('\n'))
        result.chop(result.endsWith("\r\n") ? 2 : 1);
    const QByteArray eol = SciUtil::eolBytes(sci->send(SCI_GETEOLMODE) == SC_EOL_CRLF ? TextFile::Eol::CrLf
                                             : sci->send(SCI_GETEOLMODE) == SC_EOL_CR ? TextFile::Eol::Cr
                                                                                      : TextFile::Eol::Lf);
    result.replace("\r\n", "\n");
    if (eol != "\n")
        result.replace("\n", eol);
    sci->send(SCI_BEGINUNDOACTION);
    if (insertAtCaret) {
        const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
        SciUtil::insertText(sci, pos, result);
        sci->send(SCI_GOTOPOS, pos + result.size());
    } else {
        sci->send(SCI_SETTARGETRANGE, uptr_t(in.from), in.to);
        SciUtil::replaceTarget(sci, result);
        sci->send(SCI_SETSEL, in.from, in.from + result.size());
    }
    sci->send(SCI_ENDUNDOACTION);
    return true;
}

} // namespace EditorCommands
