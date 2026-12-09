// PN's options, declared once. Pages and order follow PN 2.4's Options
// dialog (pnwtl/mainfrm.cpp, OptionsPage*.cpp); labels are PN's. Ini keys
// keep the names used before the registry existed.
#include "prefs/Registry.h"

#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "editor/TextFile.h"

#include <QCoreApplication>
#include <QSet>

#include <functional>

namespace Prefs {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("Prefs", s); }


struct Decl {
    Registry &r;
    QString page;
    QString group;

    Option &add(const QString &id, const QString &key, Type type, const QVariant &def, const QString &label,
                const QString &help = {}, const QStringList &keywords = {})
    {
        Option o;
        o.id = id;
        o.key = key;
        o.type = type;
        o.def = def;
        o.page = page;
        o.group = group;
        o.label = label;
        o.help = help;
        o.keywords = keywords;
        return r.addOption(std::move(o));
    }
    Option &check(const QString &id, const QString &key, bool def, const QString &label, const QString &help = {},
                  const QStringList &keywords = {})
    {
        return add(id, key, Type::Bool, def, label, help, keywords);
    }
    Option &number(const QString &id, const QString &key, int def, int min, int max, const QString &label,
                   const QString &suffix = {}, const QString &help = {}, const QStringList &keywords = {})
    {
        Option &o = add(id, key, Type::Int, def, label, help, keywords);
        o.min = min;
        o.max = max;
        o.suffix = suffix;
        return o;
    }
    Option &choice(const QString &id, const QString &key, const QVariant &def, const QString &label,
                   QList<Choice> choices, const QString &help = {}, const QStringList &keywords = {})
    {
        Option &o = add(id, key, Type::Choice, def, label, help, keywords);
        o.choices = std::move(choices);
        return o;
    }
};

QList<Choice> schemeChoices()
{
    QList<Choice> list;
    for (const Scheme *s : SchemeRegistry::instance().schemes())
        list << Choice{s->title, s->name};
    return list;
}

QList<Choice> themeChoices()
{
    QList<Choice> list;
    for (const QString &name : SchemeRegistry::instance().themeNames()) {
        const Theme *t = SchemeRegistry::instance().theme(name);
        list << Choice{t && !t->title.isEmpty() ? t->title : name, name};
    }
    return list;
}

} // namespace

void declareOptions(Registry &r)
{
    const auto page = [&r](const char *id, const char *parent, const QString &title, const QStringList &kw = {}) {
        r.addPage({QString::fromLatin1(id), QString::fromLatin1(parent), title, kw});
    };

    // ------------------------------------------------------------ General
    page("general", "", tr("General"));
    {
        Decl d{r, QStringLiteral("general"), tr("Settings")};
        d.check(QStringLiteral("general.multipleInstances"), QStringLiteral("app/multiple_instances"), false,
                tr("&Allow multiple instances of Programmer's Notepad to start"),
                tr("Off: opening a file while PN-Qt runs opens it in the running window (pnqt --allowmulti overrides)"),
                {tr("single instance"), tr("one window"), tr("allowmulti")});
        d.check(QStringLiteral("general.maximizeNew"), QStringLiteral("app/maximize_new"), true,
                tr("&Maximize new document windows"),
                tr("New windows open maximized when there is no other window to follow"), {tr("mdi")});
        d.check(QStringLiteral("general.fullPath"), QStringLiteral("app/full_path"), false,
                tr("&Show full file path in document windows"), tr("Window titles show the whole path"),
                {tr("title")});
        d.check(QStringLiteral("general.newFileOnStart"), QStringLiteral("app/new_file_on_start"), true,
                tr("Start with a new, &blank document"), tr("When no files are given on the command line"),
                {tr("startup")});
        d.check(QStringLiteral("general.tabOrderRecent"), QStringLiteral("app/tab_order_recent"), true,
                tr("Tab &order controlled by recent use"),
                tr("Ctrl+Tab and Window > Next Window go to the most recently used window first; off: the order the windows were opened"),
                {tr("ctrl+tab"), tr("ctrl+f6"), tr("next window"), tr("window order")});
        d.check(QStringLiteral("general.checkUpdates"), QStringLiteral("app/check_updates"), false,
                tr("Check for &updates"))
            .unavailable = tr("Not available: PN-Qt does not look for updates; new versions are on its releases page on GitHub");
        Option &testing = d.check(QStringLiteral("general.testingReleases"), QStringLiteral("app/testing_releases"),
                                  false, tr("Look for testing releases"));
        testing.unavailable = tr("Not available: PN-Qt has no update service");
        testing.enabledBy = QStringLiteral("general.checkUpdates");
        d.check(QStringLiteral("general.backups"), QStringLiteral("app/backups"), false,
                tr("Create backup files when saving"), tr("Keeps the previous version as <file>.bak"),
                {tr("bak"), tr("backup")});
        d.check(QStringLiteral("general.editReadOnly"), QStringLiteral("app/edit_read_only"), false,
                tr("Allow editing of read-only files"),
                tr("Off: files you may not write open write-protected (File > Write Protect)"),
                {tr("write protect"), tr("readonly")});
        d.check(QStringLiteral("general.autoReload"), QStringLiteral("app/auto_reload"), false,
                tr("Reload files changed by other programs without asking"),
                tr("Only documents without unsaved changes; the changed lines light up (Visual Help > Change Highlights)"),
                {tr("reload"), tr("changed on disk"), tr("refresh"), tr("auto")});
        d.number(QStringLiteral("general.mruSize"), QStringLiteral("files/mru_size"), 4, 1, 50, tr("&Display"),
                 tr(" items in the most recently used list"), tr("Length of File > Recent Files (1 to 50)"),
                 {tr("recent files"), tr("mru"), tr("history")});
        d.group = tr("Tabs");
        d.check(QStringLiteral("general.tabs"), QStringLiteral("window/tabs"), true, tr("Show &Tabs"),
                tr("A tab for each open document"), {tr("tab bar")});
        d.check(QStringLiteral("general.tabsOnlyMaximized"), QStringLiteral("window/tabs_only_maximized"), false,
                tr("Only show with ma&ximized document windows"))
            .enabledBy = QStringLiteral("general.tabs");
        d.check(QStringLiteral("general.tabsBottom"), QStringLiteral("window/tabs_bottom"), false,
                tr("At the bottom of the main &window"))
            .enabledBy = QStringLiteral("general.tabs");
    }

    // Session restore (docs/session-restore.md); replaces PN's
    // "Remember open files/projects" (same setting).
    page("session", "general", tr("Session"), {tr("restore"), tr("hot exit"), tr("workspace")});
    {
        Decl d{r, QStringLiteral("session"), tr("Session")};
        const QStringList sessionWords{tr("session"), tr("restore"), tr("hot exit"), tr("remember"), tr("workspace")};
        d.check(QStringLiteral("general.rememberSession"), QStringLiteral("app/remember_session"), true,
                tr("&Restore previous session on start"),
                tr("Windows, layout, open files and projects come back as they were when PN-Qt was closed"),
                sessionWords);
        d.check(QStringLiteral("general.keepUnsaved"), QStringLiteral("session/keep_unsaved"), true,
                tr("&Keep unsaved changes on exit without asking"),
                tr("Unsaved and new documents are kept in the session and come back on the next start; "
                   "off: asks for each file when quitting, as PN did"),
                sessionWords + QStringList{tr("unsaved"), tr("ask"), tr("prompt"), tr("quit")})
            .enabledBy = QStringLiteral("general.rememberSession");
        d.check(QStringLiteral("general.storeUndo"), QStringLiteral("session/store_undo"), false,
                tr("Store &undo history"),
                tr("Undo still works after a restart for documents with unsaved changes (costs disk space)"),
                sessionWords + QStringList{tr("undo")})
            .enabledBy = QStringLiteral("general.keepUnsaved");
        d.number(QStringLiteral("general.autosaveSeconds"), QStringLiteral("session/autosave_seconds"), 30, 0, 3600,
                 tr("&Autosave the session every"), tr(" seconds"),
                 tr("Also crash recovery: after an unexpected exit at most this much is lost (0: only when quitting)"),
                 sessionWords + QStringList{tr("autosave"), tr("crash"), tr("recovery")})
            .enabledBy = QStringLiteral("general.rememberSession");
        d.number(QStringLiteral("general.maxBufferMB"), QStringLiteral("session/max_buffer_mb"), 50, 1, 4096,
                 tr("Autosave unsaved documents up to"), tr(" MB"),
                 tr("Bigger documents with unsaved changes are kept only when quitting, not by the autosave"),
                 sessionWords + QStringList{tr("autosave"), tr("large"), tr("size")})
            .enabledBy = QStringLiteral("general.keepUnsaved");
        d.check(QStringLiteral("general.restoreFindResults"), QStringLiteral("session/find_results"), false,
                tr("Restore the &Find Results"),
               tr("The results of the last Find in Files come back with the session (up to 5000 matches)"),
               sessionWords + QStringList{tr("find results"), tr("find in files"), tr("search")})
            .enabledBy = QStringLiteral("general.rememberSession");
        d.choice(QStringLiteral("general.missingFiles"), QStringLiteral("session/missing_files"), QStringLiteral("keep"),
                 tr("Files that are &missing on restore:"),
                 {{tr("Keep a placeholder window (Locate... / Close)"), QStringLiteral("keep")},
                  {tr("Leave them out"), QStringLiteral("drop")}},
                 tr("A missing file with unsaved changes always comes back with its text"),
                 sessionWords + QStringList{tr("missing"), tr("not found"), tr("deleted")})
            .enabledBy = QStringLiteral("general.rememberSession");
    }

    page("editor", "general", tr("Defaults"));
    {
        Decl d{r, QStringLiteral("editor"), tr("Defaults")};
        d.check(QStringLiteral("editor.lineNumbers"), QStringLiteral("editor/line_numbers"), true,
                tr("&Show Line Numbers"), tr("For new windows; View > Line Numbers changes the current one"),
                {tr("gutter"), tr("margin")});
        d.check(QStringLiteral("editor.wordWrap"), QStringLiteral("editor/word_wrap"), false, tr("&Word-Wrap"),
                tr("For new windows; View > Word Wrap changes the current one"), {tr("wrap"), tr("long lines")});
        d.check(QStringLiteral("editor.eolMarkers"), QStringLiteral("editor/eol_markers"), false,
                tr("Visible Line En&dings"), tr("For new windows"), {tr("eol"), tr("crlf"), tr("newline")});
        d.check(QStringLiteral("editor.whitespace"), QStringLiteral("editor/whitespace"), false,
                tr("Visible W&hitespace Characters"), tr("For new windows"), {tr("spaces"), tr("tabs"), tr("dots")});
        d.check(QStringLiteral("editor.useTabs"), QStringLiteral("editor/use_tabs"), true,
                tr("&Use the tab character for indentation"), tr("Off: indent with spaces"),
                {tr("indent"), tr("spaces"), tr("soft tabs")});
        d.number(QStringLiteral("editor.tabWidth"), QStringLiteral("editor/tab_width"), 4, 1, 16, tr("&Tab Width:"),
                 {}, {}, {tr("indent"), tr("indentation size")});
#ifdef Q_OS_WIN
        const QString defaultEol = QStringLiteral("crlf");
#else
        const QString defaultEol = QStringLiteral("lf");
#endif
        d.choice(QStringLiteral("editor.lineEndings"), QStringLiteral("editor/line_endings"), defaultEol,
                 tr("&Line Endings:"),
                 {{tr("Windows (CR+LF)"), QStringLiteral("crlf")},
                  {tr("Unix (LF)"), QStringLiteral("lf")},
                  {tr("Macintosh (CR)"), QStringLiteral("cr")}},
                 tr("For new files; opened files keep theirs"), {tr("eol"), tr("crlf"), tr("newline")});
        d.choice(QStringLiteral("editor.encoding"), QStringLiteral("editor/encoding"), QStringLiteral("utf8"),
                 tr("&Encoding:"),
                 {{tr("UTF-8"), QStringLiteral("utf8")},
                  {tr("UTF-8 with BOM"), QStringLiteral("utf8bom")},
                  {tr("UTF-16 LE"), QStringLiteral("utf16le")},
                  {tr("UTF-16 BE"), QStringLiteral("utf16be")},
                  {tr("ANSI"), QStringLiteral("ansi")}},
                 tr("For new files; opened files keep theirs"), {tr("charset"), tr("unicode"), tr("codepage")});
        // PN: Default, Shift-JIS, GBK, Unified Hangul, Big5, Johab; only
        // the code pages this system's Qt can convert are offered.
        Option &mb = d.choice(QStringLiteral("editor.ansiCharset"), QStringLiteral("editor/ansi_charset"),
                              QStringLiteral("default"), tr("&Multi-Byte Character Support for ANSI files:"), {},
                              tr("How files that are not Unicode are read and written. Default: Windows-1252 "
                                 "(the system code page on Windows)"),
                              {tr("japanese"), tr("chinese"), tr("korean"), tr("dbcs"), tr("codepage"), tr("charset")});
        mb.dynamicChoices = [] {
            QList<Choice> out{{tr("Default"), QStringLiteral("default")}};
            for (const auto &[label, codec] : TextFile::multiByteCodePages())
                out.append({label, codec});
            return out;
        };
        d.group = tr("Minimap");
        d.check(QStringLiteral("view.minimap"), QStringLiteral("view/minimap"), false,
                tr("Show the minimap in new windows"), tr("Default for new windows; View > Minimap switches it for the active window"), {tr("overview")});
        d.number(QStringLiteral("view.minimapWidth"), QStringLiteral("minimap/width"), 110, 40, 400, tr("Width:"),
                 tr(" pixels"), {}, {tr("overview")})
            .enabledBy = QStringLiteral("view.minimap");
        d.group = tr("Byte View");
        d.choice(QStringLiteral("byteView.rowBytes"), QStringLiteral("byte_view/row_bytes"), QStringLiteral("16"),
                 tr("Bytes per row:"),
                 {{QStringLiteral("8"), QStringLiteral("8")}, {QStringLiteral("16"), QStringLiteral("16")},
                  {QStringLiteral("32"), QStringLiteral("32")}},
                 tr("How many bytes a row of View > Byte View shows"), {tr("hex"), tr("bytes"), tr("encoding")});
    }

    page("editor.editing", "general", tr("Editing"));
    {
        // PN: a heading with the two limits and "Strictly enforce" below it.
        Decl d{r, QStringLiteral("editor.editing"), tr("Auto-scroll caret position limits")};
        d.number(QStringLiteral("editor.caretSlopX"), QStringLiteral("editor/caret_slop_x"), 20, 0, 500,
                 tr("&Horizontal:"), tr(" pixels"),
                 tr("How close the caret may get to the left/right edge before the view scrolls"),
                 {tr("scroll"), tr("margin"), tr("caret policy")});
        d.number(QStringLiteral("editor.caretSlopY"), QStringLiteral("editor/caret_slop_y"), 3, 0, 50,
                 tr("&Vertical:"), tr(" text lines"),
                 tr("How close the caret may get to the top/bottom before the view scrolls"),
                 {tr("scroll"), tr("margin"), tr("caret policy")});
        d.check(QStringLiteral("editor.caretStrict"), QStringLiteral("editor/caret_strict"), false,
                tr("Strictly enforce the auto-scroll positioning"));
        d.group = tr("Editing");
        d.check(QStringLiteral("editor.blockCaret"), QStringLiteral("editor/block_caret"), false,
                tr("Display block caret instead of line"), {}, {tr("cursor"), tr("overwrite")});
        d.check(QStringLiteral("editor.multipleSelection"), QStringLiteral("editor/multiple_selection"), true,
                tr("Allow multiple selections"), tr("Ctrl+click or Ctrl+drag adds a selection"),
                {tr("multi cursor"), tr("carets")});
        d.check(QStringLiteral("editor.multipleTyping"), QStringLiteral("editor/multiple_typing"), true,
                tr("Allow typing into multiple caret points"), {}, {tr("multi cursor"), tr("carets")})
            .enabledBy = QStringLiteral("editor.multipleSelection");
        d.check(QStringLiteral("editor.virtualSpace"), QStringLiteral("editor/virtual_space"), false,
                tr("Allow caret to be placed outside current text bounds"), {}, {tr("virtual space")});
        d.group = tr("Indentation");
        d.choice(QStringLiteral("editor.autoIndent"), QStringLiteral("editor/auto_indent"), QStringLiteral("smart"), {},
                 {{tr("No automatic indentation"), QStringLiteral("none")},
                  {tr("Keep the indentation of the previous line"), QStringLiteral("keep")},
                  {tr("Smart: also indent after { ( [ (and : in Python), line up }"), QStringLiteral("smart")}},
                 tr("What Enter does with the indentation of the new line"),
                 {tr("auto indent"), tr("autoindent"), tr("smart indent"), tr("enter"), tr("newline")})
            .radio = true;
    }

    page("editor.visualHelp", "general", tr("Visual Help"));
    {
        Decl d{r, QStringLiteral("editor.visualHelp"), tr("Settings")};
        d.check(QStringLiteral("editor.indentGuides"), QStringLiteral("editor/indent_guides"), true,
                tr("Show Indentation Guides"), {}, {tr("indent"), tr("vertical lines")});
        d.check(QStringLiteral("editor.folding"), QStringLiteral("editor/folding"), true,
                tr("Folding enabled for supporting schemes"), {}, {tr("fold"), tr("collapse"), tr("outline")});
        d.check(QStringLiteral("editor.highlightWord"), QStringLiteral("editor/highlight_word"), true,
                tr("Highlight all instances of selected word"), {}, {tr("smart highlight"), tr("occurrences")});
        d.check(QStringLiteral("editor.highlightLine"), QStringLiteral("editor/highlight_line"), true,
                tr("Highlight current editor line"),
                tr("The colour: Fonts and Colours > Base Style Settings > Current line (else the theme's)"),
                {tr("caret line"), tr("current line")});
        Option &blend = d.check(QStringLiteral("editor.highlightLineBlend"), QStringLiteral("editor/highlight_line_blend"),
                                false, tr("Blend highlight colour"),
                                tr("Draw the current line colour see-through over the text background"),
                                {tr("alpha"), tr("transparent"), tr("current line")});
        blend.enabledBy = QStringLiteral("editor.highlightLine");
        Option &alpha = d.number(QStringLiteral("editor.highlightLineAlpha"), QStringLiteral("editor/highlight_line_alpha"),
                                 60, 0, 255, tr("Alpha:"), {}, tr("0 = invisible, 255 = solid"),
                                 {tr("alpha"), tr("transparent"), tr("current line")});
        alpha.enabledBy = QStringLiteral("editor.highlightLineBlend");
        // PN-Qt addition (docs/hex-view.md): characters you can't tell apart
        // from others or can't see at all.
        d.choice(QStringLiteral("editor.markCharacters"), QStringLiteral("editor/mark_characters"), QStringLiteral("off"),
                 tr("Mark &characters:"),
                 {{tr("None"), QStringLiteral("off")},
                  {tr("Suspicious ones (look-alikes, invisible, invalid bytes)"), QStringLiteral("suspicious")},
                  {tr("All non-ASCII characters"), QStringLiteral("nonAscii")}},
                 tr("Marks characters that look like others or can't be seen, e.g. a non-breaking space, a curly quote "
                    "or a zero-width space; invisible ones are shown as small labels"),
                 {tr("unicode"), tr("homoglyph"), tr("look-alike"), tr("zero width"), tr("nbsp"), tr("invisible"),
                  tr("non-ascii"), tr("encoding")});
        d.group = tr("Line Padding");
        d.number(QStringLiteral("editor.paddingTop"), QStringLiteral("editor/padding_top"), 1, 0, 20, tr("Top:"),
                 tr(" pixels"), tr("Extra space above each line"), {tr("line spacing"), tr("line height")});
        d.number(QStringLiteral("editor.paddingBottom"), QStringLiteral("editor/padding_bottom"), 0, 0, 20,
                 tr("Bottom:"), tr(" pixels"), tr("Extra space below each line"),
                 {tr("line spacing"), tr("line height")});
        d.group = tr("Long Line Helpers");
        Option &ll = d.choice(QStringLiteral("editor.longLines"), QStringLiteral("editor/long_lines"),
                              QStringLiteral("none"), {},
                              {{tr("No long line help"), QStringLiteral("none")},
                               {tr("Show a line at the edge column"), QStringLiteral("line")},
                               {tr("Highlight text beyond the edge column"), QStringLiteral("background")}},
                              {}, {tr("ruler"), tr("edge"), tr("margin"), tr("80 columns")});
        ll.radio = true;
        d.number(QStringLiteral("editor.longLineColumn"), QStringLiteral("editor/long_line_column"), 76, 1, 1000,
                 tr("Rightmost Column:"), {}, {}, {tr("ruler"), tr("edge"), tr("80 columns")});
        d.group = tr("Change Highlights");
        const QStringList fadeWords{tr("fade"), tr("reload"), tr("follow"), tr("tail"), tr("log"), tr("changes")};
        d.check(QStringLiteral("editor.fade"), QStringLiteral("editor/fade"), true,
                tr("Highlight lines changed from outside"),
                tr("Lines changed by a reload, a followed file or the AI assistant light up and fade back to normal"),
                fadeWords);
        d.number(QStringLiteral("editor.fadeSeconds"), QStringLiteral("editor/fade_seconds"), 4, 1, 30,
                 tr("Fade duration:"), tr(" seconds"), {}, fadeWords)
            .enabledBy = QStringLiteral("editor.fade");
        d.number(QStringLiteral("editor.fadeIntensity"), QStringLiteral("editor/fade_intensity"), 60, 5, 100,
                 tr("Starting intensity:"), tr(" %"), tr("How strong the highlight is when it appears"), fadeWords)
            .enabledBy = QStringLiteral("editor.fade");
        d.check(QStringLiteral("editor.fadeSmooth"), QStringLiteral("editor/fade_smooth"), true,
                tr("Fade smoothly"),
                tr("Off (less motion): the highlight stays the same and disappears at the end"),
                fadeWords + QStringList{tr("reduce motion"), tr("animation")})
            .enabledBy = QStringLiteral("editor.fade");
        d.group = tr("Follow File");
        const QStringList followWords{tr("follow"), tr("tail"), tr("log"), tr("live")};
        d.number(QStringLiteral("follow.pollMs"), QStringLiteral("follow/poll_ms"), 500, 100, 10000,
                 tr("Check the file every:"), tr(" ms"),
                 tr("Besides change notifications, which don't work on network and container mounts"), followWords);
        d.number(QStringLiteral("follow.startLines"), QStringLiteral("follow/start_lines"), 1000, 0, 10000000,
                 tr("Start with the last:"), tr(" lines"), tr("0: the whole file, like tail -n"), followWords);
        d.number(QStringLiteral("follow.maxLines"), QStringLiteral("follow/max_lines"), 0, 0, 100000000,
                 tr("Keep at most:"), tr(" lines"), tr("Older lines are dropped from the top; 0: no limit"), followWords);
        d.check(QStringLiteral("follow.clearOnTruncate"), QStringLiteral("follow/clear_on_truncate"), false,
                tr("Clear the window when the file is truncated"),
                tr("Off: a separator line marks where the file started over"), followWords + QStringList{tr("logrotate")});
    }

    page("general.confirmations", "general", tr("Confirmations"));
    {
        Decl d{r, QStringLiteral("general.confirmations"), tr("Settings")};
        const QList<Choice> actions{{tr("Re-Open"), QStringLiteral("reopen")},
                                    {tr("Ask Me"), QStringLiteral("ask")},
                                    {tr("Switch"), QStringLiteral("switch")}};
        d.choice(QStringLiteral("confirm.reopen"), QStringLiteral("confirm/reopen"), QStringLiteral("switch"),
                 tr("When attempting to re-open a file:"), actions,
                 tr("Re-Open reloads it from disk (unsaved changes are lost after asking)"),
                 {tr("already open"), tr("reload")})
            .radio = true;
        d.choice(QStringLiteral("confirm.dropped"), QStringLiteral("confirm/dropped"), QStringLiteral("switch"),
                 tr("When an open file is dropped:"), actions, {}, {tr("drag and drop"), tr("already open")})
            .radio = true;
        d.check(QStringLiteral("confirm.encodingConversion"), QStringLiteral("app/ask_before_encoding_conversion"), true,
                tr("Ask before converting to an encoding that loses characters"),
                tr("Changing a document with characters ANSI cannot represent to ANSI asks first"),
                {tr("encoding"), tr("ansi"), tr("convert")});
    }

    page("general.interface", "general", tr("Interface"));
    {
        Decl d{r, QStringLiteral("general.interface"), tr("Language")};
        d.choice(QStringLiteral("interface.language"), QStringLiteral("interface/language"), QStringLiteral("auto"),
                 tr("Language:"),
                 {{tr("As the system"), QStringLiteral("auto")},
                  {QStringLiteral("English"), QStringLiteral("en")},
                  {QStringLiteral("Deutsch"), QStringLiteral("de")}},
                 tr("The language of the menus, dialogs and help. Menus and dialogs change at the next start of PN-Qt, the help at once"),
                 {tr("translation"), tr("locale"), tr("german"), tr("deutsch"), tr("help")});
        d.group = tr("File Dialogs");
        d.check(QStringLiteral("interface.openInCurrentDir"), QStringLiteral("interface/open_in_current_dir"), true,
                tr("&Open dialog should start in the directory of the current file."),
                tr("Off: it starts in the folder used last"), {tr("folder"), tr("directory")});
        d.group = tr("Find Dialog");
        d.check(QStringLiteral("find.hideOnFindNext"), QStringLiteral("find/close_on_find_next"), false,
                tr("&Hide when \"Find Next\" is clicked."));
        d.check(QStringLiteral("find.transparent"), QStringLiteral("find/transparent"), true,
                tr("Semi-transparent when not active."), {}, {tr("opacity"), tr("alpha")});
        d.group = tr("Other User Interface Options");
        d.check(QStringLiteral("interface.miniToolbar"), QStringLiteral("interface/mini_toolbar"), true,
                tr("Show Mini Editor Toolbar"),
                tr("Buttons at the bottom of each document window: syntax highlighting, word wrap, line numbers, "
                   "whitespace, line endings, minimap, write protect"),
                {tr("mini toolbar"), tr("editor toolbar"), tr("buttons")});
        d.check(QStringLiteral("interface.commandBar"), QStringLiteral("interface/command_bar"), false,
                tr("Enable Command Bar"),
                tr("A command box at the bottom of each document window: command names with completion, "
                   ":42, /find, s/old/new/g, w, q (Tools > Command Mode focuses it, also when this is off)"),
                {tr("command bar"), tr("command mode"), tr("palette"), tr("vi"), tr("ex")});
    }

    // Where PN-Qt behaves differently from PN 2.4 on purpose (usually an
    // improvement), the old behaviour can be switched back on here.
    page("general.classic", "general", tr("Classic or Modern"),
         {tr("pn 2.4"), tr("old"), tr("legacy"), tr("oldschool"), tr("original"), tr("compatibility")});
    {
        Decl d{r, QStringLiteral("general.classic"), tr("Behave like Programmer's Notepad 2.4")};
        d.check(QStringLiteral("classic.findMessageBox"), QStringLiteral("classic/find_message_box"), false,
                tr("Show a message box when the text is not found"),
                tr("PN 2.4 shows \"The specified text was not found\" in a box you have to close; "
                   "PN-Qt says it in the status bar and the Find dialog"),
                {tr("not found"), tr("find"), tr("message")});
        d.check(QStringLiteral("classic.flatSchemeMenus"), QStringLiteral("classic/flat_scheme_menus"), false,
                tr("List the schemes flat in File > New and View > Change Scheme"),
                tr("PN 2.4 lists all schemes in one long menu; PN-Qt groups them by their first letter"),
                {tr("scheme menu"), tr("letters"), tr("new"), tr("change scheme")});
        d.check(QStringLiteral("classic.hideEmptyRecent"), QStringLiteral("classic/hide_empty_recent"), false,
                tr("Hide Recent Projects while the list is empty"),
                tr("PN 2.4 hides the menu; PN-Qt shows it greyed out and says why"),
                {tr("recent projects"), tr("mru")});
        d.check(QStringLiteral("classic.tagsAllFiles"), QStringLiteral("classic/tags_all_files"), false,
                tr("Tags pane: show the tags of all open files"),
                tr("PN 2.4 lists every open saved file with its tags; PN-Qt shows the active document only"),
                {tr("tags"), tr("outline"), tr("all files")});
        d.check(QStringLiteral("classic.clipsToolbarBottom"), QStringLiteral("classic/clips_toolbar_bottom"), false,
                tr("Text Clips pane: buttons below the list"),
                tr("PN 2.4 has the clip buttons at the bottom of the pane; PN-Qt puts them beside the clip set box"),
                {tr("text clips"), tr("toolbar"), tr("buttons")});
        d.check(QStringLiteral("classic.hideOpenUrl"), QStringLiteral("classic/hide_open_url"), false,
                tr("Editor context menu: leave out \"Open URL\" when there is no URL"),
                tr("PN 2.4 removes the entry; PN-Qt shows it greyed out with the reason"),
                {tr("open url"), tr("context menu"), tr("link")});
    }

    page("general.keyboard", "general", tr("Keyboard"),
         {tr("shortcut"), tr("hotkey"), tr("key binding"), tr("keymap")});

    page("editor.autocomplete", "general", tr("Autocomplete"));
    {
        Decl d{r, QStringLiteral("editor.autocomplete"), tr("Autocomplete Settings")};
        d.check(QStringLiteral("autocomplete.enabled"), QStringLiteral("autocomplete/enabled"), true,
                tr("Enable Autocomplete"), tr("Edit > Autocomplete"), {tr("completion"), tr("intellisense")});
        d.check(QStringLiteral("autocomplete.keywords"), QStringLiteral("autocomplete/keywords"), true,
                tr("Include Scheme Keywords"), tr("Off: only words from the document"), {tr("completion")})
            .enabledBy = QStringLiteral("autocomplete.enabled");
        d.check(QStringLiteral("autocomplete.tags"), QStringLiteral("autocomplete/tags"), true, tr("Include Tags"),
                tr("Names of functions, classes, ... from ctags (open documents)"), {tr("ctags"), tr("completion")})
            .enabledBy = QStringLiteral("autocomplete.enabled");
        Option &when = d.choice(QStringLiteral("autocomplete.when"), QStringLiteral("autocomplete/when"),
                                QStringLiteral("manual"), {},
                                {{tr("Autocomplete when asked"), QStringLiteral("manual")},
                                 {tr("Autocomplete After:"), QStringLiteral("auto")}},
                                {}, {tr("completion"), tr("automatic")});
        when.radio = true;
        when.enabledBy = QStringLiteral("autocomplete.enabled");
        d.number(QStringLiteral("autocomplete.chars"), QStringLiteral("autocomplete/chars"), 2, 1, 20,
                 tr("&After:"), tr(" characters"), tr("Typed word length that opens the list"))
            .enabledBy = QStringLiteral("autocomplete.when=auto");
        d.check(QStringLiteral("autocomplete.closeTags"), QStringLiteral("autocomplete/close_tags"), true,
                tr("Auto-Close HTML/XML Tags"), tr("Typing > after <tag inserts </tag>"), {tr("xml"), tr("html")})
            .enabledBy = QStringLiteral("autocomplete.enabled");
    }

    // ------------------------------------------------------------ Fonts and Colours
    page("styles", "", tr("Fonts and Colours"), {tr("colors"), tr("fonts")});
    {
        Decl d{r, QStringLiteral("styles"), tr("Night Mode")};
        d.choice(QStringLiteral("view.nightMode"), QStringLiteral("view/night_mode"), QStringLiteral("system"),
                 tr("Colour scheme:"),
                 {{tr("Follow the system"), QStringLiteral("system")},
                  {tr("Light"), QStringLiteral("light")},
                  {tr("Night"), QStringLiteral("night")}},
                 tr("Same as View > Night Mode"), {tr("dark"), tr("dark mode"), tr("theme")})
            .radio = true;
        d.group = tr("Themes");
        Option &light = d.choice(QStringLiteral("view.lightTheme"), QStringLiteral("view/light_theme"),
                                 QStringLiteral("light"), tr("Light theme:"), {},
                                 tr("Theme files map style roles to colours (data/themes, <config>/themes)"),
                                 {tr("colors"), tr("palette")});
        light.dynamicChoices = themeChoices;
        Option &night = d.choice(QStringLiteral("view.nightTheme"), QStringLiteral("view/night_theme"),
                                 QStringLiteral("night"), tr("Night theme:"), {}, light.help,
                                 {tr("dark"), tr("colors"), tr("palette")});
        night.dynamicChoices = themeChoices;
    }

    // PN's "Base Style Settings": editor colours over the theme, separately
    // for light and night mode (empty: the theme's colour), side by side.
    {
        Decl d{r, QStringLiteral("styles"), tr("Base Style Settings")};
        static const QSet<QString> textKeys{QStringLiteral("caret"), QStringLiteral("selection_fg"),
                                            QStringLiteral("indent_guide"), QStringLiteral("edge")};
        for (const StyleApplier::ColourKey &k : StyleApplier::userColourKeys()) {
            const QString key = QString::fromLatin1(k.key);
            for (const char *modeName : {"light", "night"}) {
                const QString m = QString::fromLatin1(modeName);
                const bool night = m == QLatin1String("night");
                Option &o = d.add(QStringLiteral("colors.%1.%2").arg(m, key), QStringLiteral("colors/%1_%2").arg(m, key),
                                  Type::String, QString(), QCoreApplication::translate("StyleApplier", k.label),
                                  night ? tr("Night mode; empty: the colour of the night theme")
                                        : tr("Light mode; empty: the colour of the light theme"),
                                  {tr("colour"), tr("color"), m, key, tr("base style")});
                o.editor = QStringLiteral("color");
                if (!night) {
                    o.twin = QStringLiteral("colors.night.") + key;
                    o.twinText = textKeys.contains(key);
                }
            }
        }
    }

    // PN-Qt addition: the background behind the document windows (MDI area),
    // light and night mode side by side.
    page("styles.background", "styles", tr("Window Background"),
         {tr("wallpaper"), tr("gradient"), tr("image"), tr("mdi"), tr("atmosphere"), tr("backdrop")});
    {
        Decl d{r, QStringLiteral("styles.background"), tr("Window Background")};
        // Adds the light option, then the night one as its twin.
        auto both = [&](const QString &field, const std::function<Option &(const QString &p, const QString &k, bool night,
                                                                           const QStringList &kw)> &add) {
            for (bool night : {false, true}) {
                const QString m = night ? QStringLiteral("night") : QStringLiteral("light");
                const QStringList kw{tr("background"), tr("wallpaper"), night ? tr("dark") : tr("light")};
                Option &o = add(QStringLiteral("background.") + m + QLatin1Char('.'),
                                QStringLiteral("background/") + m + QLatin1Char('_'), night, kw);
                o.help += night ? tr(" (night mode)") : tr(" (light mode)");
                if (!night)
                    o.twin = QStringLiteral("background.night.") + field;
            }
        };
        both(QStringLiteral("mode"), [&](const QString &p, const QString &k, bool, const QStringList &kw) -> Option & {
            return d.choice(p + QStringLiteral("mode"), k + QStringLiteral("mode"), QStringLiteral("theme"), tr("Background:"),
                            {{tr("Gradient from the theme"), QStringLiteral("theme")},
                             {tr("Plain theme colour"), QStringLiteral("plain")},
                             {tr("Own gradient"), QStringLiteral("gradient")},
                             {tr("Image"), QStringLiteral("image")}},
                            tr("What is shown behind the document windows"), kw);
        });
        both(QStringLiteral("color1"), [&](const QString &p, const QString &k, bool, const QStringList &kw) -> Option & {
            Option &c1 = d.add(p + QStringLiteral("color1"), k + QStringLiteral("color1"), Type::String, QString(),
                               tr("First colour:"), tr("Start of the gradient (empty: from the theme)"),
                               kw + QStringList{tr("colour")});
            c1.editor = QStringLiteral("color");
            c1.enabledBy = p + QStringLiteral("mode=gradient");
            return c1;
        });
        both(QStringLiteral("color2"), [&](const QString &p, const QString &k, bool, const QStringList &kw) -> Option & {
            Option &c2 = d.add(p + QStringLiteral("color2"), k + QStringLiteral("color2"), Type::String, QString(),
                               tr("Second colour:"), tr("End of the gradient (empty: from the theme)"),
                               kw + QStringList{tr("colour")});
            c2.editor = QStringLiteral("color");
            c2.enabledBy = p + QStringLiteral("mode=gradient");
            return c2;
        });
        both(QStringLiteral("direction"), [&](const QString &p, const QString &k, bool, const QStringList &kw) -> Option & {
            Option &o = d.choice(p + QStringLiteral("direction"), k + QStringLiteral("direction"), QStringLiteral("diagonal"),
                                 tr("Direction:"),
                                 {{tr("Top to bottom"), QStringLiteral("vertical")},
                                  {tr("Left to right"), QStringLiteral("horizontal")},
                                  {tr("Diagonal"), QStringLiteral("diagonal")},
                                  {tr("Radial (from the centre)"), QStringLiteral("radial")}},
                                 tr("Direction of the gradient"), kw);
            o.enabledBy = p + QStringLiteral("mode=theme|gradient");
            return o;
        });
        both(QStringLiteral("image"), [&](const QString &p, const QString &k, bool, const QStringList &kw) -> Option & {
            Option &img = d.add(p + QStringLiteral("image"), k + QStringLiteral("image"), Type::String, QString(),
                                tr("Image:"), tr("PNG, JPEG, WebP, SVG, ..."), kw + QStringList{tr("picture"), tr("photo")});
            img.editor = QStringLiteral("image");
            img.enabledBy = p + QStringLiteral("mode=image");
            return img;
        });
        both(QStringLiteral("imageMode"), [&](const QString &p, const QString &k, bool, const QStringList &kw) -> Option & {
            Option &o = d.choice(p + QStringLiteral("imageMode"), k + QStringLiteral("image_mode"), QStringLiteral("fill"),
                                 tr("Placement:"),
                                 {{tr("Fill (crop to cover)"), QStringLiteral("fill")},
                                  {tr("Stretch"), QStringLiteral("stretch")},
                                  {tr("Centre"), QStringLiteral("center")},
                                  {tr("Tile"), QStringLiteral("tile")}},
                                 tr("How the image covers the area"), kw);
            o.enabledBy = p + QStringLiteral("mode=image");
            return o;
        });
        both(QStringLiteral("dim"), [&](const QString &p, const QString &k, bool night, const QStringList &kw) -> Option & {
            Option &o = d.number(p + QStringLiteral("dim"), k + QStringLiteral("dim"), night ? 40 : 20, 0, 90, tr("Dim:"),
                                 tr(" %"), tr("Blends the image toward the theme's background colour so windows stand out"),
                                 kw + QStringList{tr("fade"), tr("darken"), tr("opacity")});
            o.enabledBy = p + QStringLiteral("mode=image");
            return o;
        });
    }

    page("styles.edit", "styles", tr("Styles"),
         {tr("font"), tr("colour"), tr("color"), tr("bold"), tr("italic"), tr("syntax highlighting")});
    page("styles.advanced", "styles", tr("Advanced"),
         {tr("keywords"), tr("scheme"), tr("language"), tr("override indentation"), tr("per scheme")});

    // ------------------------------------------------------------ Files
    page("files", "", tr("Files"));
    {
        Decl d{r, QStringLiteral("files"), tr("File Save Options")};
        d.check(QStringLiteral("files.stripTrailing"), QStringLiteral("files/strip_trailing"), false,
                tr("Strip trailing spaces before saving"), {}, {tr("whitespace"), tr("trim")});
        d.check(QStringLiteral("files.ensureNewline"), QStringLiteral("files/ensure_newline"), false,
                tr("Ensure file ends with a blank line"), {}, {tr("final newline"), tr("eof")});
    }
    page("files.newFiles", "files", tr("New Files"));
    {
        Decl d{r, QStringLiteral("files.newFiles"), tr("New File")};
        Option &s = d.choice(QStringLiteral("files.defaultScheme"), QStringLiteral("files/default_scheme"),
                             QStringLiteral("text"), tr("Scheme:"), {},
                             tr("The scheme of File > New > Default"), {tr("language"), tr("syntax")});
        s.dynamicChoices = schemeChoices;
        d.group = tr("SmartStart");
        d.check(QStringLiteral("files.smartStart"), QStringLiteral("editor/smart_start"), true, tr("Enable SmartStart"),
                tr("A new document whose first characters are a starting phrase (e.g. <?php or #!/bin/sh) gets "
                   "that phrase's scheme; files without a known type get one from their first line"),
                {tr("smart start"), tr("detect language"), tr("shebang"), tr("auto scheme")});
    }
    page("files.alternate", "files", tr("Alternate Files"),
         {tr("header"), tr("source"), tr("switch"), tr("companion file"), tr("extensions")});
    page("integration", "", tr("Integration"), {tr("file associations"), tr("default editor"), tr("open with")});
    {
        Decl d{r, QStringLiteral("integration"), tr("File Associations")};
        d.check(QStringLiteral("integration.checkOnStart"), QStringLiteral("integration/check_on_start"), false,
                tr("PN-Qt should &check the associations when starting"),
                tr("Asks to associate the extensions below again when another program took them over"),
                {tr("file associations"), tr("default editor")});
        d.group = tr("Desktop");
        Option &menuEntry = d.check(QStringLiteral("integration.desktopEntry"), QStringLiteral("integration/desktop_entry"), true,
                                    tr("Add PN-Qt to the &applications menu"),
                                    tr("Installs PN-Qt's icon and menu entry for your user, so the task bar shows its icon"),
                                    {tr("task bar"), tr("taskbar"), tr("icon"), tr("launcher"), tr("desktop file")});
#ifdef Q_OS_WIN
        menuEntry.unavailable = tr("Not available on Windows: pin pnqt.exe to Start or to the task bar from its right-click menu");
#else
        Q_UNUSED(menuEntry);
#endif
    }

    // ------------------------------------------------------------ Tools
    page("tools", "", tr("Tools"), {tr("external tools"), tr("compiler"), tr("run")});
    page("tools.projectTools", "tools", tr("Project Tools"), {tr("project"), tr("template"), tr("build"), tr("external tools")});
    page("tools.tags", "tools", tr("Tags"), {tr("ctags"), tr("jump to"), tr("go to definition"), tr("outline")});
    {
        Decl d{r, QStringLiteral("tools.tags"), tr("Tags (universal-ctags)")};
        d.add(QStringLiteral("tags.ctags"), QStringLiteral("tags/ctags"), Type::String, QString(), tr("ctags program:"),
              tr("Empty: universal-ctags from the PATH. Used by the Tags pane, Jump To, Go to Definition "
                 "and tags in autocomplete"),
              {tr("ctags"), tr("universal-ctags"), tr("tags")});
        d.check(QStringLiteral("tags.whileTyping"), QStringLiteral("tags/while_typing"), true,
                tr("Update tags while typing (when the Tags pane is open)"),
                tr("Off: only when a document is opened, saved or activated"), {tr("refresh"), tr("ctags")});
    }
    // PN-Qt addition: the built-in MCP server (Model Context Protocol), so an
    // AI assistant can read (and, with full control, edit) what is open.
    page("mcp", "", tr("MCP Server"),
         {tr("ai"), tr("assistant"), tr("claude"), tr("llm"), tr("agent"), tr("model context protocol"), tr("automation")});
    {
        Decl d{r, QStringLiteral("mcp"), tr("AI assistants (Model Context Protocol)")};
        const QStringList kw{tr("mcp"), tr("ai"), tr("assistant"), tr("server")};
        Option &access = d.choice(QStringLiteral("mcp.access"), QStringLiteral("mcp/access"), QStringLiteral("off"),
                                  tr("Access:"),
                                  {{tr("Off"), QStringLiteral("off")},
                                   {tr("Read only: the open documents, and any file you can read (search, compare)"),
                                    QStringLiteral("read")},
                                   {tr("Full control: also edit, save anywhere, run commands and tools, change settings"),
                                    QStringLiteral("full")}},
                                  tr("What an AI assistant connected over MCP may do. While the server is on, every "
                                     "program you run on this computer can connect; other users cannot. Read only is "
                                     "not limited to the open documents: it reads any file that you can read. Full "
                                     "control is as much as a terminal."),
                                  kw + QStringList{tr("permission"), tr("read only")});
        access.radio = true;
        d.number(QStringLiteral("mcp.port"), QStringLiteral("mcp/port"), 7591, 1024, 65535, tr("Port:"), QString(),
                 tr("HTTP endpoint http://127.0.0.1:<port>/mcp. Clients that start programs use \"pnqt --mcp\" "
                    "(stdio), which connects here."),
                 kw + QStringList{tr("http"), tr("localhost"), tr("stdio")})
            .enabledBy = QStringLiteral("mcp.access=read|full");
        d.check(QStringLiteral("mcp.confirmWrites"), QStringLiteral("mcp/confirm_writes"), true,
                tr("Ask before each change"),
                tr("Full control: every edit, save, command or setting change waits for your Allow"),
                kw + QStringList{tr("confirm"), tr("approve"), tr("permission"), tr("safety")})
            .enabledBy = QStringLiteral("mcp.access=full");
    }
    page("extensions", "", tr("Extensions"), {tr("plugins"), tr("add-ins")});
}

} // namespace Prefs
