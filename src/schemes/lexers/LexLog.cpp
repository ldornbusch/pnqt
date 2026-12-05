// Log files (Follow File, *.log, /var/log): Lexilla has no lexer for them.
//
// Line by line, no state between lines. Recognised anywhere in a line:
//   timestamps   2026-12-05T10:00:00.123Z, 2026-12-05 10:00:00,123,
//                Dec  5 10:00:00 (syslog, at the start), [05/Dec/2026:10:00:00 +0100]
//                (Apache/nginx), 10:00:00.123
//   levels       TRACE DEBUG INFO NOTICE WARN WARNING ERROR ERR SEVERE CRITICAL
//                CRIT FATAL ALERT EMERG PANIC (whole words, any case; also as a
//                JSON value: "level":"error")
//   IP addresses 192.168.0.1, 10.0.0.1:8080
//   URLs, paths  https://..., /usr/lib/x.so, C:\dir\file
//   strings      "..." (JSON keys before ':' get their own style)
//   numbers
// Lines PN-Qt inserts while following ("— file truncated 15:42:07 —") are
// separators. A syslog source (host program[pid]:) is styled too.
//
// Keyword set 0: more words to style as errors, 1: as warnings.

#include "schemes/lexers/Lexers.h"

#include <cassert>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include "ILexer.h"
#include "Scintilla.h"
#include "SciLexer.h"

#include "WordList.h"
#include "LexAccessor.h"
#include "Accessor.h"
#include "StyleContext.h"
#include "CharacterSet.h"
#include "LexerModule.h"

using namespace Lexilla;

namespace {

enum {
    LOG_DEFAULT = 0,
    LOG_TIMESTAMP,
    LOG_TRACE,
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL,
    LOG_IP,
    LOG_URL,
    LOG_PATH,
    LOG_STRING,
    LOG_KEY,
    LOG_NUMBER,
    LOG_SOURCE,
    LOG_SEPARATOR,
};

const LexicalClass kClasses[] = {
    {LOG_DEFAULT, "SCE_LOG_DEFAULT", "default", "Text"},
    {LOG_TIMESTAMP, "SCE_LOG_TIMESTAMP", "literal date", "Date and time"},
    {LOG_TRACE, "SCE_LOG_TRACE", "level trace", "TRACE"},
    {LOG_DEBUG, "SCE_LOG_DEBUG", "level debug", "DEBUG"},
    {LOG_INFO, "SCE_LOG_INFO", "level info", "INFO, NOTICE"},
    {LOG_WARN, "SCE_LOG_WARN", "level warning", "WARN, WARNING"},
    {LOG_ERROR, "SCE_LOG_ERROR", "level error", "ERROR, SEVERE, CRITICAL"},
    {LOG_FATAL, "SCE_LOG_FATAL", "level fatal", "FATAL, ALERT, EMERG, PANIC"},
    {LOG_IP, "SCE_LOG_IP", "literal ip", "IP address"},
    {LOG_URL, "SCE_LOG_URL", "link", "URL"},
    {LOG_PATH, "SCE_LOG_PATH", "literal path", "File path"},
    {LOG_STRING, "SCE_LOG_STRING", "literal string", "Quoted string"},
    {LOG_KEY, "SCE_LOG_KEY", "identifier key", "JSON key"},
    {LOG_NUMBER, "SCE_LOG_NUMBER", "literal numeric", "Number"},
    {LOG_SOURCE, "SCE_LOG_SOURCE", "identifier source", "Host and program (syslog)"},
    {LOG_SEPARATOR, "SCE_LOG_SEPARATOR", "comment separator", "— file truncated — (Follow File)"},
};

const char *const kWordLists[] = {"More error words", "More warning words", nullptr};

struct Span {
    size_t start;
    size_t length;
    int style;
};

bool digit(char c) { return c >= '0' && c <= '9'; }
bool alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool word(char c) { return alpha(c) || digit(c) || c == '_'; }

// n digits at s[i..]
bool digits(const std::string &s, size_t i, size_t n)
{
    if (i + n > s.size())
        return false;
    for (size_t k = 0; k < n; ++k)
        if (!digit(s[i + k]))
            return false;
    return true;
}

size_t skipDigits(const std::string &s, size_t i)
{
    while (i < s.size() && digit(s[i]))
        ++i;
    return i;
}

// HH:MM:SS with optional .fraction / ,fraction and time zone; returns the end or 0.
size_t timeAt(const std::string &s, size_t i)
{
    if (!(digits(s, i, 2) && i + 8 <= s.size() && s[i + 2] == ':' && digits(s, i + 3, 2) && s[i + 5] == ':'
          && digits(s, i + 6, 2)))
        return 0;
    size_t e = i + 8;
    if (e + 1 < s.size() && (s[e] == '.' || s[e] == ',') && digit(s[e + 1]))
        e = skipDigits(s, e + 1);
    if (e < s.size() && s[e] == 'Z')
        ++e;
    else if (e + 5 <= s.size() && (s[e] == '+' || s[e] == '-') && digits(s, e + 1, 2)
             && (digits(s, e + 3, 2) || (s[e + 3] == ':' && digits(s, e + 4, 2))))
        e += s[e + 3] == ':' ? 6 : 5;
    return e;
}

size_t timestampAt(const std::string &s, size_t i, bool lineStart)
{
    if (i > 0 && word(s[i - 1]))
        return 0;
    // 2026-12-05[T ]10:00:00...
    if (digits(s, i, 4) && i + 10 <= s.size() && s[i + 4] == '-' && digits(s, i + 5, 2) && s[i + 7] == '-'
        && digits(s, i + 8, 2)) {
        size_t e = i + 10;
        if (e + 1 < s.size() && (s[e] == 'T' || s[e] == ' '))
            if (const size_t t = timeAt(s, e + 1))
                return t;
        return e;
    }
    // Dec  5 10:00:00 (syslog), only at the start of a line.
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (lineStart && i + 15 <= s.size())
        for (const char *m : months)
            if (s.compare(i, 3, m) == 0 && s[i + 3] == ' ') {
                size_t d = i + 4;
                if (s[d] == ' ')
                    ++d;
                const size_t de = skipDigits(s, d);
                if (de > d && de - d <= 2 && de < s.size() && s[de] == ' ')
                    if (const size_t t = timeAt(s, de + 1))
                        return t;
            }
    // [05/Dec/2026:10:00:00 +0100] (Apache, nginx)
    if (s[i] == '[' && digits(s, i + 1, 2) && i + 12 < s.size() && s[i + 3] == '/' && s[i + 7] == '/'
        && digits(s, i + 8, 4) && s[i + 12] == ':') {
        const size_t close = s.find(']', i);
        if (close != std::string::npos && close - i < 40)
            return close + 1;
    }
    // A time on its own.
    return timeAt(s, i);
}

size_t ipAt(const std::string &s, size_t i)
{
    if (i > 0 && (word(s[i - 1]) || s[i - 1] == '.'))
        return 0;
    size_t e = i;
    for (int part = 0; part < 4; ++part) {
        const size_t d = skipDigits(s, e);
        if (d == e || d - e > 3)
            return 0;
        e = d;
        if (part < 3) {
            if (e >= s.size() || s[e] != '.')
                return 0;
            ++e;
        }
    }
    if (e < s.size() && (word(s[e]) || (s[e] == '.' && e + 1 < s.size() && digit(s[e + 1]))))
        return 0;
    if (e + 1 < s.size() && s[e] == ':' && digit(s[e + 1]))
        e = skipDigits(s, e + 1);   // :port
    return e;
}

bool pathChar(char c)
{
    return word(c) || c == '/' || c == '\\' || c == '.' || c == '-' || c == '+' || c == '~' || c == '@' || c == '%'
           || static_cast<unsigned char>(c) >= 0x80;
}

size_t urlAt(const std::string &s, size_t i)
{
    for (const char *scheme : {"https://", "http://", "ftp://", "file://"}) {
        const size_t n = std::strlen(scheme);
        if (s.compare(i, n, scheme) == 0) {
            size_t e = i + n;
            while (e < s.size() && !std::isspace(static_cast<unsigned char>(s[e])) && s[e] != '"' && s[e] != '\''
                   && s[e] != '<' && s[e] != '>')
                ++e;
            while (e > i + n && (s[e - 1] == '.' || s[e - 1] == ',' || s[e - 1] == ')' || s[e - 1] == ']'))
                --e;
            return e;
        }
    }
    return 0;
}

size_t pathAt(const std::string &s, size_t i)
{
    if (i > 0 && (pathChar(s[i - 1]) || s[i - 1] == ':'))
        return 0;
    size_t e = i;
    if (s[i] == '/' || s[i] == '~') {
        if (s[i] == '~' && !(i + 1 < s.size() && s[i + 1] == '/'))
            return 0;
    } else if (alpha(s[i]) && i + 2 < s.size() && s[i + 1] == ':' && s[i + 2] == '\\') {
        e = i + 2;   // C:\...
    } else {
        return 0;
    }
    int slashes = 0;
    while (e < s.size() && pathChar(s[e])) {
        if (s[e] == '/' || s[e] == '\\')
            ++slashes;
        ++e;
    }
    while (e > i && (s[e - 1] == '.' || s[e - 1] == ','))
        --e;
    // "/" alone or "a/b" fractions are no paths; one slash needs a name after it.
    if (e - i < 2 || (slashes < 2 && !(e - i > 2 && word(s[e - 1]))))
        return 0;
    return e;
}

int levelOf(std::string w, WordList *lists[])
{
    for (char &c : w)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    if (w == "TRACE" || w == "TRC" || w == "VERBOSE")
        return LOG_TRACE;
    if (w == "DEBUG" || w == "DBG" || w == "FINE" || w == "FINER" || w == "FINEST")
        return LOG_DEBUG;
    if (w == "INFO" || w == "INF" || w == "NOTICE")
        return LOG_INFO;
    if (w == "WARN" || w == "WARNING" || w == "WRN")
        return LOG_WARN;
    if (w == "ERROR" || w == "ERR" || w == "SEVERE" || w == "CRITICAL" || w == "CRIT" || w == "FAILED"
        || w == "FAILURE" || w == "EXCEPTION")
        return LOG_ERROR;
    if (w == "FATAL" || w == "ALERT" || w == "EMERG" || w == "EMERGENCY" || w == "PANIC")
        return LOG_FATAL;
    std::string lower = w;
    for (char &c : lower)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    if (lists[0]->InList(w.c_str()) || lists[0]->InList(lower.c_str()))
        return LOG_ERROR;
    if (lists[1]->InList(w.c_str()) || lists[1]->InList(lower.c_str()))
        return LOG_WARN;
    return -1;
}

std::vector<Span> lexLine(const std::string &s, WordList *lists[])
{
    std::vector<Span> spans;
    if (s.compare(0, 4, "\xE2\x80\x94 ") == 0) {
        spans.push_back({0, s.size(), LOG_SEPARATOR});
        return spans;
    }
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t'))
        ++i;
    const size_t first = i;
    bool syslogSource = false;   // after a syslog timestamp at the start: host program[pid]:
    while (i < s.size()) {
        const char c = s[i];
        size_t e = 0;
        if ((e = timestampAt(s, i, i == first)) > i) {
            syslogSource = i == first && alpha(c);
            spans.push_back({i, e - i, LOG_TIMESTAMP});
            i = e;
            if (syslogSource) {
                // " host program[123]:"
                size_t h = i;
                while (h < s.size() && s[h] == ' ')
                    ++h;
                size_t colon = s.find(": ", h);
                if (colon != std::string::npos && colon - h < 80 && s.find('"', h) > colon) {
                    spans.push_back({h, colon + 1 - h, LOG_SOURCE});
                    i = colon + 1;
                }
            }
            continue;
        }
        if (digit(c) && (e = ipAt(s, i)) > i) {
            spans.push_back({i, e - i, LOG_IP});
            i = e;
            continue;
        }
        if (alpha(c) && (e = urlAt(s, i)) > i) {
            spans.push_back({i, e - i, LOG_URL});
            i = e;
            continue;
        }
        if ((c == '/' || c == '~' || alpha(c)) && (e = pathAt(s, i)) > i) {
            spans.push_back({i, e - i, LOG_PATH});
            i = e;
            continue;
        }
        if (c == '"') {
            size_t q = i + 1;
            while (q < s.size() && s[q] != '"') {
                if (s[q] == '\\')
                    ++q;
                ++q;
            }
            e = std::min(q + 1, s.size());
            size_t after = e;
            while (after < s.size() && s[after] == ' ')
                ++after;
            const bool key = after < s.size() && s[after] == ':';
            int style = key ? LOG_KEY : LOG_STRING;
            if (!key) {
                const int level = e - i >= 2 ? levelOf(s.substr(i + 1, e - i - 2), lists) : -1;
                if (level >= 0)
                    style = level;
            }
            spans.push_back({i, e - i, style});
            i = e;
            continue;
        }
        if (alpha(c) && (i == 0 || !word(s[i - 1]))) {
            size_t w = i;
            while (w < s.size() && word(s[w]))
                ++w;
            const int level = levelOf(s.substr(i, w - i), lists);
            if (level >= 0)
                spans.push_back({i, w - i, level});
            i = w;
            continue;
        }
        if (digit(c) && (i == 0 || !word(s[i - 1]))) {
            size_t w = skipDigits(s, i);
            if (w + 1 < s.size() && s[w] == '.' && digit(s[w + 1]))
                w = skipDigits(s, w + 1);
            if (w >= s.size() || !word(s[w]))
                spans.push_back({i, w - i, LOG_NUMBER});
            i = w;
            while (i < s.size() && word(s[i]))
                ++i;
            continue;
        }
        ++i;
    }
    return spans;
}

void colourise(Sci_PositionU startPos, Sci_Position length, int, WordList *lists[], Accessor &styler)
{
    // Always whole lines.
    const Sci_Position firstLine = styler.GetLine(startPos);
    const Sci_PositionU start = styler.LineStart(firstLine);
    const Sci_PositionU end = startPos + length;
    styler.StartAt(start);
    styler.StartSegment(start);
    Sci_Position line = firstLine;
    Sci_PositionU lineStart = start;
    while (lineStart < end) {
        Sci_PositionU lineEnd = styler.LineStart(line + 1);
        if (lineEnd > end || lineEnd <= lineStart)
            lineEnd = end;
        std::string text;
        for (Sci_PositionU p = lineStart; p < lineEnd; ++p) {
            const char ch = styler.SafeGetCharAt(p);
            if (ch == '\n' || ch == '\r')
                break;
            text += ch;
        }
        for (const Span &sp : lexLine(text, lists)) {
            if (sp.start > 0)
                styler.ColourTo(lineStart + sp.start - 1, LOG_DEFAULT);
            styler.ColourTo(lineStart + sp.start + sp.length - 1, sp.style);
        }
        styler.ColourTo(lineEnd - 1, LOG_DEFAULT);
        lineStart = lineEnd;
        ++line;
    }
    styler.Flush();
}

const LexerModule lmLog(SCLEX_AUTOMATIC, colourise, "log", nullptr, kWordLists, kClasses,
                        sizeof kClasses / sizeof kClasses[0]);

} // namespace

namespace PnLexers {

Scintilla::ILexer5 *createLog()
{
    return lmLog.Create();
}

} // namespace PnLexers
