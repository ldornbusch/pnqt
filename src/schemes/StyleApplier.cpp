#include "schemes/StyleApplier.h"
#include "editor/SciNumbers.h"

#include "editor/SciUtil.h"
#include "schemes/Scheme.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "prefs/Registry.h"
#include "editor/ScrollWidth.h"

#include <ScintillaEditBase.h>
#include <ILexer.h>
#include <Lexilla.h>
#include "schemes/lexers/Lexers.h"
#include <Scintilla.h>

#include <algorithm>

namespace StyleApplier {

namespace {

sptr_t rgb(const QColor &c)
{
    return SciUtil::bgr(c);
}

sptr_t rgba(const QColor &c)
{
    return rgb(c) | (sptr_t(c.alpha()) << 24);
}

// Mix of two colors, used for derived chrome colors the theme doesn't set.
QColor blend(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(float(a.redF() * (1 - t) + b.redF() * t),
                            float(a.greenF() * (1 - t) + b.greenF() * t),
                            float(a.blueF() * (1 - t) + b.blueF() * t));
}

void setStyle(ScintillaEditBase *sci, int style, const RoleStyle &rs)
{
    sci->send(SCI_STYLESETFORE, style, rgb(*rs.fg));
    sci->send(SCI_STYLESETBACK, style, rgb(*rs.bg));
    sci->send(SCI_STYLESETBOLD, style, *rs.bold);
    sci->send(SCI_STYLESETITALIC, style, *rs.italic);
    sci->send(SCI_STYLESETUNDERLINE, style, *rs.underline);
    sci->send(SCI_STYLESETEOLFILLED, style, *rs.eolFilled);
    if (rs.font)
        sci->sends(SCI_STYLESETFONT, style, rs.font->toUtf8().constData());
    if (rs.size)
        sci->send(SCI_STYLESETSIZEFRACTIONAL, style, sptr_t(*rs.size * SC_FONT_SIZE_MULTIPLIER));
}

void applyChrome(ScintillaEditBase *sci, const Theme &theme)
{
    const RoleStyle def = theme.resolve(QStringLiteral("default"));
    const QColor fg = *def.fg;
    const QColor bg = *def.bg;

    // Margins (line numbers, bookmarks, folding)
    const RoleStyle lineNo = theme.resolve(QStringLiteral("line_number"));
    RoleStyle ln = lineNo;
    ln.fg = editorColor(theme, "line_number_fg", blend(bg, fg, 0.5));
    ln.bg = editorColor(theme, "line_number_bg", blend(bg, fg, 0.06));
    setStyle(sci, STYLE_LINENUMBER, ln);
    const QColor marginBg = *ln.bg;
    for (int m = 0; m < 3; ++m)
        sci->send(SCI_SETMARGINBACKN, m, rgb(marginBg));
    const QColor foldBg = editorColor(theme, "fold_margin", marginBg);
    sci->send(SCI_SETFOLDMARGINCOLOUR, 1, rgb(foldBg));
    sci->send(SCI_SETFOLDMARGINHICOLOUR, 1, rgb(foldBg));

    const QColor markerFg = editorColor(theme, "fold_marker_fg", marginBg);
    const QColor markerBg = editorColor(theme, "fold_marker_bg", blend(bg, fg, 0.45));
    for (int marker = SC_MARKNUM_FOLDEREND; marker <= SC_MARKNUM_FOLDEROPEN; ++marker) {
        sci->send(SCI_MARKERSETFORE, marker, rgb(markerFg));
        sci->send(SCI_MARKERSETBACK, marker, rgb(markerBg));
        sci->send(SCI_MARKERSETBACKSELECTED, marker, rgb(editorColor(theme, "fold_marker_active", markerBg)));
    }

    // Caret, current line, selection
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET, rgba(editorColor(theme, "caret", fg)));
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_ADDITIONAL,
              rgba(editorColor(theme, "caret", fg)));
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK,
              rgba(editorColor(theme, "current_line", blend(bg, fg, 0.06))));

    const QColor selBg = editorColor(theme, "selection_bg", blend(bg, QColor(0x33, 0x66, 0xcc), 0.4));
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, rgba(selBg));
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, rgba(selBg));
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_SECONDARY_BACK, rgba(selBg));
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK,
              rgba(editorColor(theme, "selection_inactive_bg", blend(bg, selBg, 0.6))));
    if (theme.editor.contains(QStringLiteral("selection_fg"))
        || !Prefs::text(QStringLiteral("colors.%1.selection_fg").arg(theme.dark ? QStringLiteral("night") : QStringLiteral("light"))).isEmpty()) {
        const QColor selFg = editorColor(theme, "selection_fg", fg);
        sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT, rgba(selFg));
        sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_TEXT, rgba(selFg));
    } else {
        sci->send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT);
        sci->send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_TEXT);
    }

    // Whitespace, indent guides, long-line edge
    sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_WHITE_SPACE,
              rgba(editorColor(theme, "whitespace", blend(bg, fg, 0.35))));
    RoleStyle guide = def;
    guide.fg = editorColor(theme, "indent_guide", blend(bg, fg, 0.2));
    setStyle(sci, STYLE_INDENTGUIDE, guide);
    sci->send(SCI_SETEDGECOLOUR, rgb(editorColor(theme, "edge", blend(bg, fg, 0.2))));

    // Brace matching
    RoleStyle braceOk = theme.resolve(QStringLiteral("brace.match"));
    if (!theme.roles.contains(QStringLiteral("brace.match"))) {
        braceOk.fg = theme.dark ? QColor(0xff, 0xd7, 0x00) : QColor(0x00, 0x00, 0xff);
        braceOk.bold = true;
    }
    setStyle(sci, STYLE_BRACELIGHT, braceOk);
    RoleStyle braceBad = theme.resolve(QStringLiteral("brace.bad"));
    if (!theme.roles.contains(QStringLiteral("brace.bad"))) {
        braceBad.fg = QColor(0xff, 0x30, 0x30);
        braceBad.bold = true;
    }
    setStyle(sci, STYLE_BRACEBAD, braceBad);
    setStyle(sci, STYLE_CONTROLCHAR, theme.resolve(QStringLiteral("control_char")));

    // Mark All highlights.
    const QColor mark = editorColor(theme, "find_mark", theme.dark ? QColor(0x80, 0x70, 0x20) : QColor(0xff, 0xd0, 0x40));
    sci->send(SCI_INDICSETSTYLE, SciNumbers::FindIndicator, INDIC_ROUNDBOX);
    sci->send(SCI_INDICSETFORE, SciNumbers::FindIndicator, rgb(mark));
    sci->send(SCI_INDICSETALPHA, SciNumbers::FindIndicator, 160);
    sci->send(SCI_INDICSETOUTLINEALPHA, SciNumbers::FindIndicator, 255);
    sci->send(SCI_INDICSETUNDER, SciNumbers::FindIndicator, 1);
    // Selected-word highlight.
    const QColor word = editorColor(theme, "selected_word", theme.dark ? QColor(0x50, 0x60, 0x80) : QColor(0xb0, 0xd0, 0xff));
    sci->send(SCI_INDICSETSTYLE, SciNumbers::WordIndicator, INDIC_ROUNDBOX);
    sci->send(SCI_INDICSETFORE, SciNumbers::WordIndicator, rgb(word));
    sci->send(SCI_INDICSETALPHA, SciNumbers::WordIndicator, 110);
    sci->send(SCI_INDICSETOUTLINEALPHA, SciNumbers::WordIndicator, 200);
    sci->send(SCI_INDICSETUNDER, SciNumbers::WordIndicator, 1);
    const QColor bookmark = editorColor(theme, "bookmark", QColor(0x30, 0x70, 0xd0));
    for (int m = 1; m <= 11; ++m) {   // EditorCommands bookmark markers
        sci->send(SCI_MARKERSETBACK, m, rgb(bookmark));
        sci->send(SCI_MARKERSETFORE, m, rgb(m == 1 ? bookmark : QColor(Qt::white)));
    }
    setStyle(sci, STYLE_CALLTIP, theme.resolve(QStringLiteral("calltip")));
}

} // namespace

QString roleForStyle(const Scheme &scheme, int style, const QString &lexerTags)
{
    if (auto it = scheme.styles.constFind(style); it != scheme.styles.constEnd())
        return *it;
    return roleFromLexerTags(lexerTags);
}

void applyEditorColors(ScintillaEditBase *sci, const Theme &theme)
{
    applyChrome(sci, theme);
}

void apply(ScintillaEditBase *sci, const Scheme &scheme, const Theme &theme)
{
    Scintilla::ILexer5 *lexer = PnLexers::create(scheme.lexer.toUtf8().constData());
    if (!lexer)
        lexer = CreateLexer("null");
    sci->send(SCI_SETILEXER, 0, reinterpret_cast<sptr_t>(lexer));

    for (const auto &[key, value] : scheme.properties)
        sci->sends(SCI_SETPROPERTY, reinterpret_cast<uptr_t>(key.toUtf8().constData()),
                   value.toUtf8().constData());
    if (scheme.wordChars.isEmpty())
        sci->send(SCI_SETCHARSDEFAULT);
    else
        sci->sends(SCI_SETWORDCHARS, 0, scheme.wordChars.toUtf8().constData());
    for (int i = 0; i < 9; ++i) {
        const QByteArray kw = i < scheme.keywords.size() ? scheme.keywords[i].simplified().toUtf8()
                                                         : QByteArray();
        sci->sends(SCI_SETKEYWORDS, i, kw.constData());
    }

    // Default style: font + default role, copied to all styles.
    const QByteArray family = theme.fontFamily.toUtf8();
    sci->sends(SCI_STYLESETFONT, STYLE_DEFAULT, family.constData());
    sci->send(SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, theme.fontSize * SC_FONT_SIZE_MULTIPLIER);
    setStyle(sci, STYLE_DEFAULT, theme.resolve(QStringLiteral("default")));
    sci->send(SCI_STYLECLEARALL);

    // Lexer styles. Lexilla tag tables are indexed by style number;
    // 32..39 are Scintilla's predefined styles.
    const int named = lexer ? std::min(lexer->NamedStyles(), 256) : 0;
    int last = named - 1;
    for (auto it = scheme.styles.constBegin(); it != scheme.styles.constEnd(); ++it)
        last = std::max(last, it.key());
    for (int style = 0; style <= last; ++style) {
        if (style >= STYLE_DEFAULT && style <= STYLE_LASTPREDEFINED)
            continue;
        const QString tags = style < named ? QString::fromUtf8(lexer->TagsOfStyle(style)) : QString();
        RoleStyle rs = theme.resolve(roleForStyle(scheme, style, tags));
        // The language's own colors (Fonts and Colors > Advanced) over the role.
        if (const auto own = scheme.colors[theme.dark ? 1 : 0].constFind(style);
            own != scheme.colors[theme.dark ? 1 : 0].cend()) {
            RoleStyle mine = *own;
            mine.inheritFrom(rs);
            rs = mine;
        }
        setStyle(sci, style, rs);
    }

    applyChrome(sci, theme);
    // No lexing of the whole document here (PN did that, and a 30 MB file
    // waited 2.8 s, again for every theme switch): Scintilla lexes what is
    // shown, and the rest in small steps while the program is idle.
    // Folding all, printing and export lex what they need themselves.
    sci->send(SCI_SETIDLESTYLING, SC_IDLESTYLING_ALL);
    ScrollWidth::schedule(sci);   // other fonts, other line widths
}

const QList<ColorKey> &userColorKeys()
{
    // PN's "Base Style Settings" (Fonts and Colors) and Visual Help colors.
    static const QList<ColorKey> keys{
        {"caret", QT_TRANSLATE_NOOP("StyleApplier", "Cursor color:")},
        {"selection_bg", QT_TRANSLATE_NOOP("StyleApplier", "Selection background:")},
        {"selection_fg", QT_TRANSLATE_NOOP("StyleApplier", "Selection foreground:")},
        {"indent_guide", QT_TRANSLATE_NOOP("StyleApplier", "Indentation guides:")},
        {"find_mark", QT_TRANSLATE_NOOP("StyleApplier", "Mark All highlight:")},
        {"selected_word", QT_TRANSLATE_NOOP("StyleApplier", "Selected word highlight:")},
        {"template_field", QT_TRANSLATE_NOOP("StyleApplier", "Template field:")},
        {"current_line", QT_TRANSLATE_NOOP("StyleApplier", "Current line:")},
        {"edge", QT_TRANSLATE_NOOP("StyleApplier", "Long line indicator:")},
        {"change_new", QT_TRANSLATE_NOOP("StyleApplier", "Changed lines (fading):")},
        {"change_removed", QT_TRANSLATE_NOOP("StyleApplier", "Removed lines mark (fading):")},
    };
    return keys;
}

QColor editorColor(const Theme &theme, const char *key, const QColor &fallback)
{
    const QString id = QStringLiteral("colors.%1.%2")
                           .arg(theme.dark ? QStringLiteral("night") : QStringLiteral("light"), QLatin1String(key));
    if (Prefs::Registry::instance().option(id)) {
        const QColor user(Prefs::text(id));
        if (user.isValid())
            return user;
    }
    return theme.editorColor(key, fallback);
}

QColor editorColor(const char *key, const QColor &fallback)
{
    const Theme *t = ThemeManager::instance().currentTheme();
    return t ? editorColor(*t, key, fallback) : fallback;
}

QColor messageColor(Message m)
{
    const bool night = ThemeManager::instance().isNight();
    switch (m) {
    case Message::Error: return editorColor("message_error", night ? QColor(0xff, 0x6b, 0x6b) : QColor(0xc6, 0x28, 0x28));
    case Message::Warning: return editorColor("message_warning", night ? QColor(0xe8, 0xa0, 0x40) : QColor(0xb0, 0x60, 0x00));
    case Message::ErrorBackground: break;
    }
    return editorColor("message_error_bg", night ? QColor(0xa0, 0x30, 0x30) : QColor(0xc8, 0x40, 0x40));
}

QString messageStyle(Message m)
{
    if (m == Message::ErrorBackground)
        return QStringLiteral("color: white; background: %1;").arg(messageColor(m).name());
    return QStringLiteral("color: %1;").arg(messageColor(m).name());
}

} // namespace StyleApplier
