// Apache Velocity Template Language (.vm, .vtl): Lexilla has no lexer for it.
//
// Template text (usually HTML) with:
//   ## line comment, #* block comment *#, #** doc comment *#, #[[ unparsed ]]#
//   #if(...) #elseif(...) #else #end #foreach(...) #set(...) #macro(...) ...
//   #{if}(...) braced directives, #myMacro(...) and #@blockMacro(...) calls
//   $ref $!ref ${ref} $!{ref} $ref.prop.method(args)[index]
//   \$ref \#if: escaped (plain text)
// Inside (...) of directives, macros and method calls: strings ("..."
// interpolates references), numbers, operators, keywords (true, and, eq, in...).
// HTML tags, attributes and <!-- comments --> get light styling.
//
// Keyword sets: 0 = directives, 1 = expression keywords, 2 = more directives
// (e.g. custom ones registered in velocity.properties).

#include "schemes/lexers/Lexers.h"

#include <cassert>
#include <cstring>
#include <string>
#include <string_view>

// Lexilla's headers, in the order its own lexers use.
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
    VTL_DEFAULT = 0,
    VTL_COMMENTLINE,
    VTL_COMMENTBLOCK,
    VTL_COMMENTDOC,
    VTL_DIRECTIVE,
    VTL_MACRO,
    VTL_REFERENCE,
    VTL_STRING,
    VTL_NUMBER,
    VTL_OPERATOR,
    VTL_KEYWORD,
    VTL_IDENTIFIER,
    VTL_UNPARSED,
    VTL_TAG,
    VTL_ATTRIBUTE,
    VTL_HTMLCOMMENT,
};

const LexicalClass kClasses[] = {
    {VTL_DEFAULT, "SCE_VTL_DEFAULT", "default", "Template text"},
    {VTL_COMMENTLINE, "SCE_VTL_COMMENTLINE", "comment line", "## comment"},
    {VTL_COMMENTBLOCK, "SCE_VTL_COMMENTBLOCK", "comment", "#* comment *#"},
    {VTL_COMMENTDOC, "SCE_VTL_COMMENTDOC", "comment documentation", "#** doc comment *#"},
    {VTL_DIRECTIVE, "SCE_VTL_DIRECTIVE", "keyword", "Directive: #if #foreach #set ..."},
    {VTL_MACRO, "SCE_VTL_MACRO", "identifier function", "Macro call: #name(...)"},
    {VTL_REFERENCE, "SCE_VTL_REFERENCE", "identifier variable", "Reference: $name.property"},
    {VTL_STRING, "SCE_VTL_STRING", "literal string", "String"},
    {VTL_NUMBER, "SCE_VTL_NUMBER", "literal numeric", "Number"},
    {VTL_OPERATOR, "SCE_VTL_OPERATOR", "operator", "Operator"},
    {VTL_KEYWORD, "SCE_VTL_KEYWORD", "keyword", "Expression keyword: true and eq in ..."},
    {VTL_IDENTIFIER, "SCE_VTL_IDENTIFIER", "identifier", "Word in an expression"},
    {VTL_UNPARSED, "SCE_VTL_UNPARSED", "literal string", "#[[ unparsed content ]]#"},
    {VTL_TAG, "SCE_VTL_TAG", "tag", "HTML tag"},
    {VTL_ATTRIBUTE, "SCE_VTL_ATTRIBUTE", "attribute", "HTML attribute"},
    {VTL_HTMLCOMMENT, "SCE_VTL_HTMLCOMMENT", "comment", "<!-- HTML comment -->"},
};

const char *const kWordLists[] = {"Directives", "Expression keywords", "More directives", nullptr};

bool isIdStart(int ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
}

bool isIdChar(int ch)
{
    return isIdStart(ch) || (ch >= '0' && ch <= '9') || ch == '-';
}

bool isDigit(int ch)
{
    return ch >= '0' && ch <= '9';
}

// Line state: bits 0-7 parenthesis depth, bit 8 inside an HTML tag,
// bits 9-10 open string quote (1 = ", 2 = ').
struct State {
    int depth = 0;
    bool inTag = false;
    int quote = 0;

    int pack() const { return (depth & 0xff) | (inTag ? 0x100 : 0) | ((quote == '"' ? 1 : quote == '\'' ? 2 : 0) << 9); }
    static State unpack(int v)
    {
        State s;
        s.depth = v & 0xff;
        s.inTag = (v & 0x100) != 0;
        const int q = (v >> 9) & 3;
        s.quote = q == 1 ? '"' : q == 2 ? '\'' : 0;
        return s;
    }
};

// The word after '#' (skipping '{' and '@') starting at pos; also where it ends.
std::string wordAt(LexAccessor &styler, Sci_Position pos, Sci_Position *end)
{
    std::string w;
    if (styler.SafeGetCharAt(pos) == '{' || styler.SafeGetCharAt(pos) == '@')
        ++pos;
    while (isIdChar(static_cast<unsigned char>(styler.SafeGetCharAt(pos))) && w.size() < 64)
        w += styler.SafeGetCharAt(pos++);
    if (styler.SafeGetCharAt(pos) == '}')
        ++pos;
    *end = pos;
    return w;
}

bool isDirective(const std::string &w, WordList *lists[])
{
    if (lists[0]->Length() == 0 && lists[2]->Length() == 0) {
        static const char *const builtins[] = {"if", "elseif", "else", "end", "foreach", "set", "macro", "parse",
                                               "include", "stop", "break", "define", "evaluate", nullptr};
        for (const char *const *b = builtins; *b; ++b)
            if (w == *b)
                return true;
        return false;
    }
    return lists[0]->InList(w.c_str()) || lists[2]->InList(w.c_str());
}

void colourise(Sci_PositionU startPos, Sci_Position length, int initStyle, WordList *lists[], Accessor &styler)
{
    StyleContext sc(startPos, length, initStyle, styler);
    State st;
    if (sc.currentLine > 0)
        st = State::unpack(styler.GetLineState(sc.currentLine - 1));
    // Styles that never continue onto the next line.
    switch (sc.state) {
    case VTL_COMMENTLINE: case VTL_DIRECTIVE: case VTL_MACRO: case VTL_REFERENCE: case VTL_NUMBER:
    case VTL_OPERATOR: case VTL_KEYWORD: case VTL_IDENTIFIER: case VTL_ATTRIBUTE:
        sc.SetState(VTL_DEFAULT);
        break;
    default:
        break;
    }

    bool refBraced = false;
    int refReturn = VTL_DEFAULT;   // STRING when the reference is inside "..."
    bool afterRef = false;         // '(' or '[' right after a reference opens arguments
    bool afterName = false;        // '(' after a directive/macro name (spaces allowed)

    auto startReference = [&](int returnTo) {
        refReturn = returnTo;
        refBraced = false;
        sc.SetState(VTL_REFERENCE);
    };
    auto refStarts = [&]() {
        return sc.ch == '$'
               && (isIdStart(sc.chNext) || sc.chNext == '{'
                   || (sc.chNext == '!' && (isIdStart(sc.GetRelative(2)) || sc.GetRelative(2) == '{')));
    };

    for (; sc.More(); sc.Forward()) {
        // 1. Finish the current token.
        switch (sc.state) {
        case VTL_COMMENTLINE:
            if (sc.atLineStart)
                sc.SetState(VTL_DEFAULT);
            break;
        case VTL_COMMENTBLOCK:
        case VTL_COMMENTDOC:
            if (sc.Match('*', '#')) {
                sc.Forward();
                sc.ForwardSetState(VTL_DEFAULT);
            }
            break;
        case VTL_UNPARSED:
            if (sc.Match("]]#")) {
                sc.Forward(2);
                sc.ForwardSetState(VTL_DEFAULT);
            }
            break;
        case VTL_HTMLCOMMENT:
            if (sc.Match("-->")) {
                sc.Forward(2);
                sc.ForwardSetState(VTL_DEFAULT);
            }
            break;
        case VTL_DIRECTIVE:
        case VTL_MACRO:
            if (!(isIdChar(sc.ch) || ((sc.ch == '{' || sc.ch == '@') && sc.chPrev == '#')
                  || (sc.ch == '}' && sc.chPrev != '#'))) {
                sc.SetState(VTL_DEFAULT);
                afterName = true;
            }
            break;
        case VTL_REFERENCE:
            if ((sc.ch == '!' && sc.chPrev == '$') || (sc.ch == '{' && (sc.chPrev == '$' || sc.chPrev == '!'))) {
                refBraced = refBraced || sc.ch == '{';
            } else if (isIdChar(sc.ch) || (sc.ch == '.' && isIdStart(sc.chNext))) {
                // name, .property
            } else {
                if (refBraced && sc.ch == '}')
                    sc.Forward();
                if (refReturn == VTL_STRING) {
                    if (sc.ch == st.quote) {
                        sc.SetState(VTL_STRING);
                        sc.ForwardSetState(VTL_DEFAULT);
                        st.quote = 0;
                    } else if (refStarts()) {
                        startReference(VTL_STRING);
                        continue;
                    } else {
                        sc.SetState(VTL_STRING);
                        if (sc.atLineEnd)
                            styler.SetLineState(sc.currentLine, st.pack());
                        continue;
                    }
                } else {
                    sc.SetState(VTL_DEFAULT);
                    afterRef = true;
                }
            }
            break;
        case VTL_STRING:
            if (sc.ch == st.quote) {
                sc.ForwardSetState(VTL_DEFAULT);
                st.quote = 0;
            } else if (st.quote == '"' && refStarts()) {
                startReference(VTL_STRING);
            }
            break;
        case VTL_NUMBER:
            if (!(isDigit(sc.ch) || (sc.ch == '.' && isDigit(sc.chNext))))
                sc.SetState(VTL_DEFAULT);
            break;
        case VTL_KEYWORD:
        case VTL_IDENTIFIER:
            if (!isIdChar(sc.ch)) {
                char word[64];
                sc.GetCurrent(word, sizeof word);
                if (!lists[1]->InList(word))
                    sc.ChangeState(VTL_IDENTIFIER);
                sc.SetState(VTL_DEFAULT);
            }
            break;
        case VTL_OPERATOR:
            sc.SetState(VTL_DEFAULT);
            break;
        case VTL_TAG:
            if (sc.chPrev == '>' || !(isIdChar(sc.ch) || sc.ch == ':' || ((sc.ch == '/' || sc.ch == '!') && sc.chPrev == '<')))
                sc.SetState(VTL_DEFAULT);
            break;
        case VTL_ATTRIBUTE:
            if (!(isIdChar(sc.ch) || sc.ch == ':'))
                sc.SetState(VTL_DEFAULT);
            break;
        default:
            break;
        }

        // 2. Start a new token.
        if (sc.state == VTL_DEFAULT) {
            const bool openArgs = (afterRef && (sc.ch == '(' || sc.ch == '['))
                                  || (afterName && sc.ch == '(');
            if (afterName && (sc.ch == ' ' || sc.ch == '\t')) {
                // #if (...): keep waiting for the parenthesis
            } else {
                afterName = false;
            }
            afterRef = false;

            if (openArgs) {
                ++st.depth;
                afterName = false;
                sc.SetState(VTL_OPERATOR);
            } else if (sc.Match('#', '#')) {
                sc.SetState(VTL_COMMENTLINE);
            } else if (sc.Match("#**") && sc.GetRelative(3) != '#') {
                sc.SetState(VTL_COMMENTDOC);
                sc.Forward(2);
            } else if (sc.Match('#', '*')) {
                sc.SetState(VTL_COMMENTBLOCK);
                sc.Forward();
            } else if (sc.Match("#[[")) {
                sc.SetState(VTL_UNPARSED);
                sc.Forward(2);
            } else if (sc.ch == '\\' && (sc.chNext == '$' || sc.chNext == '#')) {
                sc.Forward();   // escaped: plain text
            } else if (sc.ch == '#' && (isIdStart(sc.chNext) || sc.chNext == '{' || sc.chNext == '@')) {
                Sci_Position end = 0;
                const std::string w = wordAt(styler, sc.currentPos + 1, &end);
                Sci_Position next = end;
                while (styler.SafeGetCharAt(next) == ' ' || styler.SafeGetCharAt(next) == '\t')
                    ++next;
                if (sc.chNext != '@' && isDirective(w, lists))
                    sc.SetState(VTL_DIRECTIVE);
                else if (!w.empty() && styler.SafeGetCharAt(next) == '(')
                    sc.SetState(VTL_MACRO);   // else plain text, e.g. a colour #ff0000
            } else if (refStarts()) {
                startReference(VTL_DEFAULT);
            } else if (st.depth > 0) {
                if (sc.ch == '"' || sc.ch == '\'') {
                    st.quote = sc.ch;
                    sc.SetState(VTL_STRING);
                } else if (isDigit(sc.ch) || (sc.ch == '-' && isDigit(sc.chNext) && !isIdChar(sc.chPrev))) {
                    sc.SetState(VTL_NUMBER);
                } else if (isIdStart(sc.ch)) {
                    sc.SetState(VTL_KEYWORD);
                } else if (sc.ch == '(' || sc.ch == '[' || sc.ch == '{') {
                    ++st.depth;
                    sc.SetState(VTL_OPERATOR);
                } else if (sc.ch == ')' || sc.ch == ']' || sc.ch == '}') {
                    --st.depth;
                    sc.SetState(VTL_OPERATOR);
                } else if (sc.ch > 0 && sc.ch < 0x80 && std::strchr("=!<>+-*/%&|,.:", sc.ch)) {
                    // (sc.ch is a code point: as a char, U+012B would be '+')
                    sc.SetState(VTL_OPERATOR);
                }
            } else if (st.inTag) {
                if (sc.ch == '>' || (sc.ch == '/' && sc.chNext == '>')) {
                    st.inTag = sc.ch == '/';
                    sc.SetState(VTL_TAG);
                } else if (sc.ch == '"' || sc.ch == '\'') {
                    st.quote = sc.ch;
                    sc.SetState(VTL_STRING);
                } else if (isIdStart(sc.ch)) {
                    sc.SetState(VTL_ATTRIBUTE);
                } else if (sc.ch == '=') {
                    sc.SetState(VTL_OPERATOR);
                }
            } else if (sc.Match("<!--")) {
                sc.SetState(VTL_HTMLCOMMENT);
                sc.Forward(3);
            } else if (sc.ch == '<' && (isIdStart(sc.chNext) || sc.chNext == '!'
                                        || (sc.chNext == '/' && isIdStart(sc.GetRelative(2))))) {
                st.inTag = true;
                sc.SetState(VTL_TAG);
            }
        }
        if (sc.atLineEnd)
            styler.SetLineState(sc.currentLine, st.pack());
    }
    sc.Complete();
}

// Folds #if/#foreach/#macro/#define/#@block ... #end, and multi-line comments.
void fold(Sci_PositionU startPos, Sci_Position length, int initStyle, WordList *[], Accessor &styler)
{
    const Sci_PositionU end = startPos + length;
    Sci_Position line = styler.GetLine(startPos);
    int levelPrev = styler.LevelAt(line) & SC_FOLDLEVELNUMBERMASK;
    int levelCurrent = levelPrev;
    int stylePrev = initStyle;
    const bool compact = styler.GetPropertyInt("fold.compact", 0) != 0;
    int visible = 0;
    auto isBlockComment = [](int s) { return s == VTL_COMMENTBLOCK || s == VTL_COMMENTDOC || s == VTL_UNPARSED; };

    for (Sci_PositionU i = startPos; i < end; ++i) {
        const char ch = styler.SafeGetCharAt(i);
        const int style = styler.StyleAt(i);
        if (isBlockComment(style) && !isBlockComment(stylePrev))
            ++levelCurrent;
        else if (!isBlockComment(style) && isBlockComment(stylePrev) && i > 0)
            --levelCurrent;
        if (ch == '#' && (style == VTL_DIRECTIVE || style == VTL_MACRO) && stylePrev != style) {
            Sci_Position wEnd = 0;
            const std::string w = wordAt(styler, Sci_Position(i) + 1, &wEnd);
            const char next = styler.SafeGetCharAt(i + 1);
            if (style == VTL_MACRO && next == '@')
                ++levelCurrent;
            else if (style == VTL_DIRECTIVE && (w == "if" || w == "foreach" || w == "macro" || w == "define"))
                ++levelCurrent;
            else if (style == VTL_DIRECTIVE && w == "end")
                --levelCurrent;
        }
        stylePrev = style;
        if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n')
            ++visible;
        const bool atEol = ch == '\n' || (ch == '\r' && styler.SafeGetCharAt(i + 1) != '\n') || i + 1 == end;
        if (atEol) {
            int lev = levelPrev;
            if (visible == 0 && compact)
                lev |= SC_FOLDLEVELWHITEFLAG;
            if (levelCurrent > levelPrev)
                lev |= SC_FOLDLEVELHEADERFLAG;
            if (lev != styler.LevelAt(line))
                styler.SetLevel(line, lev);
            ++line;
            levelPrev = levelCurrent < SC_FOLDLEVELBASE ? SC_FOLDLEVELBASE : levelCurrent;
            levelCurrent = levelPrev;
            visible = 0;
        }
    }
    const int flagsNext = styler.LevelAt(line) & ~SC_FOLDLEVELNUMBERMASK;
    styler.SetLevel(line, levelPrev | flagsNext);
}

const LexerModule lmVelocity(SCLEX_AUTOMATIC, colourise, "velocity", fold, kWordLists, kClasses,
                             sizeof kClasses / sizeof kClasses[0]);

} // namespace

namespace PnLexers {

Scintilla::ILexer5 *createVelocity()
{
    return lmVelocity.Create();
}

} // namespace PnLexers
