#include "editor/EditorChild.h"

#include "editor/SciNumbers.h"
#include "editor/EditorStyle.h"

#include "editor/SciUtil.h"
#include "editor/CommandBar.h"
#include "schemes/FileAssoc.h"
#include "app/FileDialogs.h"
#include "editor/MiniToolBar.h"

#include "clips/ClipSession.h"
#include "clips/TextClips.h"
#include "features/Search.h"

#include "editor/EditorCommands.h"
#include "editor/EditorView.h"
#include "editor/Fade.h"
#include "editor/Minimap.h"
#include "editor/ByteView.h"
#include "editor/ScrollWidth.h"
#include "tools/Output.h"
#include "prefs/Registry.h"
#include "settings/Settings.h"
#include "features/Follow.h"
#include "features/OverlaySession.h"

#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QCheckBox>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QDateTime>
#include <QThreadPool>
#include <algorithm>
#include <memory>
#include <QKeyEvent>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSaveFile>
#include <QRegularExpression>
#include <QSettings>
#include <QSplitter>
#include "editor/SnapshotOpacityEffect.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QLabel>
#include <QSlider>
#include <QStyle>
#include <QWidgetAction>
#include <QMdiArea>
#include <QMenu>
#include <QScrollBar>
#include <QTimer>
#include <QJsonArray>
#include <QJsonObject>

namespace {

int s_untitledCounter = 0;

int toSciEol(TextFile::Eol eol) { return SciUtil::eolMode(eol); }

bool isBrace(int ch)
{
    return ch == '(' || ch == ')' || ch == '[' || ch == ']' || ch == '{' || ch == '}';
}

} // namespace

EditorChild::EditorChild(QWidget *parent)
    : QMdiSubWindow(parent), m_outer(new QSplitter(Qt::Vertical, this)), m_splitter(new QSplitter(m_outer))
{
    setAttribute(Qt::WA_DeleteOnClose);
    m_splitter->setChildrenCollapsible(false);
    m_outer->setChildrenCollapsible(false);
    m_outer->addWidget(m_splitter);
    // The info bar (session restore) goes above the text when needed.
    m_box = new QWidget(this);
    auto *boxLayout = new QVBoxLayout(m_box);
    boxLayout->setContentsMargins(0, 0, 0, 0);
    boxLayout->setSpacing(0);
    boxLayout->addWidget(m_outer);
    m_miniBar = new MiniToolBar(m_box);
    boxLayout->addWidget(m_miniBar);
    m_miniBar->setVisible(Prefs::flag(QStringLiteral("interface.miniToolbar")));
    if (Prefs::flag(QStringLiteral("interface.commandBar")))
        commandBar()->show();
    connect(m_miniBar, &MiniToolBar::commandRequested, this, &EditorChild::commandRequested);
    connect(this, &EditorChild::stateChanged, this, &EditorChild::updateMiniToolBar);
    setWidget(m_box);
    m_untitledNumber = ++s_untitledCounter;
    // New windows start with the Options > Defaults.
    m_viewOptions.lineNumbers = Prefs::flag(QStringLiteral("editor.lineNumbers"));
    m_viewOptions.wordWrap = Prefs::flag(QStringLiteral("editor.wordWrap"));
    m_viewOptions.eolMarkers = Prefs::flag(QStringLiteral("editor.eolMarkers"));
    m_viewOptions.whitespace = Prefs::flag(QStringLiteral("editor.whitespace"));
    m_eol = TextFile::eolFromName(Prefs::text(QStringLiteral("editor.lineEndings")));
    m_encoding = TextFile::encodingFromName(Prefs::text(QStringLiteral("editor.encoding")));
    m_active = createView();
    m_active->send(SCI_SETUSETABS, Prefs::flag(QStringLiteral("editor.useTabs")));
    m_active->send(SCI_SETTABWIDTH, Prefs::number(QStringLiteral("editor.tabWidth")));
    setScheme(SchemeRegistry::instance().plainText()->name);
    setMinimapVisible(Prefs::flag(QStringLiteral("view.minimap")));
    updateTitle();
    setupSystemMenu();
    updateMiniToolBar();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &EditorChild::applyStyles);
    connect(&Prefs::Registry::instance(), &Prefs::Registry::changed, this, &EditorChild::preferenceChanged);
}

void EditorChild::preferenceChanged(const QString &id)
{
    static const QStringList live{
        QStringLiteral("editor.caretSlopX"),   QStringLiteral("editor.caretSlopY"),
        QStringLiteral("editor.caretStrict"),  QStringLiteral("editor.blockCaret"),
        QStringLiteral("editor.multipleSelection"), QStringLiteral("editor.multipleTyping"),
        QStringLiteral("editor.virtualSpace"), QStringLiteral("editor.indentGuides"),
        QStringLiteral("editor.folding"),      QStringLiteral("editor.highlightWord"),
        QStringLiteral("editor.highlightLine"), QStringLiteral("editor.paddingTop"),
        QStringLiteral("editor.paddingBottom"), QStringLiteral("editor.longLines"),
        QStringLiteral("editor.longLineColumn"), QStringLiteral("editor.highlightLineBlend"),
        QStringLiteral("editor.highlightLineAlpha"), QStringLiteral("editor.markCharacters")};
    if (id == QLatin1String("editor.folding") || id.startsWith(QLatin1String("colors."))) {
        applyStyles();   // the lexer's fold property or the text's colors: lex again
    } else if (live.contains(id)) {
        // Nothing the lexer knows about: the editor's own colors and
        // settings only, the text is not lexed again.
        for (ScintillaEditBase *sci : m_views) {
            EditorStyle::applyEditorColors(sci, *ThemeManager::instance().currentTheme());
            applyPreferences(sci);
        }
        updateAllMargins(true);
        for (ScintillaEditBase *sci : m_views)
            if (Minimap *m = static_cast<EditorView *>(sci)->minimap())
                m->restyle();
    } else if (id == QLatin1String("interface.miniToolbar")) {
        m_miniBar->setVisible(Prefs::flag(id));
    } else if (id == QLatin1String("interface.commandBar")) {
        if (Prefs::flag(id))
            commandBar()->show();
        else if (m_commandBar)
            m_commandBar->hide();
    } else if (id == QLatin1String("general.fullPath")) {
        updateTitle();
    } else if (id == QLatin1String("view.minimapWidth") && m_minimap) {
        setMinimapVisible(false);   // rebuilt at the new width
        setMinimapVisible(true);
    }
}

void EditorChild::autoIndent(ScintillaEditBase *sci, int ch)
{
    const QString mode = Prefs::text(QStringLiteral("editor.autoIndent"));
    if (mode == QLatin1String("none"))
        return;
    const bool smart = mode == QLatin1String("smart");
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, pos);
    const int width = int(sci->send(SCI_GETINDENT)) > 0 ? int(sci->send(SCI_GETINDENT)) : int(sci->send(SCI_GETTABWIDTH));
    auto lineText = [sci](sptr_t l) {
        const sptr_t len = sci->send(SCI_LINELENGTH, l);
        QByteArray b(int(len), '\0');
        if (len > 0)
            sci->send(SCI_GETLINE, l, reinterpret_cast<sptr_t>(b.data()));
        return QString::fromUtf8(b);
    };

    if (ch == '}' && smart) {
        // "}" as the first character of a line: line up with its "{".
        const QString before = lineText(line).left(int(pos - sci->send(SCI_POSITIONFROMLINE, line)) - 1);
        if (!before.trimmed().isEmpty())
            return;
        // Brace matching compares styles: style the typed "}" (earlier lines are styled).
        sci->send(SCI_COLOURISE, sci->send(SCI_POSITIONFROMLINE, line), pos);
        const sptr_t open = sci->send(SCI_BRACEMATCH, pos - 1, 0);
        if (open < 0)
            return;
        sci->send(SCI_SETLINEINDENTATION, line, sci->send(SCI_GETLINEINDENTATION, sci->send(SCI_LINEFROMPOSITION, open)));
        return;
    }
    const int eol = int(sci->send(SCI_GETEOLMODE));
    if (!(ch == '\n' || (ch == '\r' && eol == SC_EOL_CR)) || line == 0)
        return;

    // Indentation of the previous line (PN: keep it), plus one level after
    // an opening bracket, or after ":" in Python-like languages (smart).
    const sptr_t prev = line - 1;
    int indent = int(sci->send(SCI_GETLINEINDENTATION, prev));
    QString prevText = lineText(prev);
    while (!prevText.isEmpty() && prevText.back().isSpace())
        prevText.chop(1);
    const QString lexer = scheme()->lexer;
    const bool colonBlocks = lexer == QLatin1String("python") || lexer == QLatin1String("yaml")
                             || lexer == QLatin1String("nim") || lexer == QLatin1String("gdscript");
    const QChar last = prevText.isEmpty() ? QChar() : prevText.back();
    // A bracket inside a comment or string does not open a block.
    const bool inCommentOrString = [&] {
        if (prevText.isEmpty())
            return false;
        sci->send(SCI_COLOURISE, sci->send(SCI_POSITIONFROMLINE, prev), sci->send(SCI_GETLINEENDPOSITION, prev));
        const int style = int(sci->send(SCI_GETSTYLEAT, sci->send(SCI_POSITIONFROMLINE, prev) + prevText.toUtf8().size() - 1));
        QByteArray tags(int(sci->send(SCI_TAGSOFSTYLE, style, 0)), '\0');
        if (!tags.isEmpty())
            sci->send(SCI_TAGSOFSTYLE, style, reinterpret_cast<sptr_t>(tags.data()));
        const QString role = StyleApplier::roleForStyle(*scheme(), style, QString::fromUtf8(tags));
        return role.startsWith(QLatin1String("comment")) || role.startsWith(QLatin1String("string"));
    }();
    const bool opens = smart && !inCommentOrString
                       && (last == QLatin1Char('{') || last == QLatin1Char('(') || last == QLatin1Char('[')
                           || (colonBlocks && last == QLatin1Char(':')));
    if (opens)
        indent += width;
    sci->send(SCI_SETLINEINDENTATION, line, indent);
    sptr_t caret = sci->send(SCI_GETLINEINDENTPOSITION, line);
    // "{|}" + Enter: the "}" goes onto its own line below, lined up with the "{" line.
    const QString rest = lineText(line).trimmed();
    if (opens && !rest.isEmpty()
        && ((last == QLatin1Char('{') && rest.startsWith(QLatin1Char('}')))
            || (last == QLatin1Char('(') && rest.startsWith(QLatin1Char(')')))
            || (last == QLatin1Char('[') && rest.startsWith(QLatin1Char(']'))))) {
        static const char *const eols[] = {"\r\n", "\r", "\n"};
        SciUtil::insertText(sci, caret, eols[eol]);
        sci->send(SCI_SETLINEINDENTATION, line + 1, indent - width);
        caret = sci->send(SCI_GETLINEINDENTPOSITION, line);
    }
    sci->send(SCI_GOTOPOS, caret);
}

bool EditorChild::smartStartScan()
{
    if (!Prefs::flag(QStringLiteral("files.smartStart")))
        return false;
    // Only documents with the default scheme (PN) or plain text.
    const QString name = scheme()->name;
    if (name != Prefs::text(QStringLiteral("files.defaultScheme")) && name != SchemeRegistry::instance().plainText()->name)
        return false;
    ScintillaEditBase *sci = editor();
    const sptr_t n = qMin<sptr_t>(sci->send(SCI_GETLENGTH), FileAssoc::smartStartLongest());
    const QByteArray start = SciUtil::range(sci, 0, n);
    const QString found = FileAssoc::smartStartScheme(start);
    const Scheme *s = found.isEmpty() ? nullptr : SchemeRegistry::instance().scheme(found);
    if (!s || s->name == name)
        return false;
    setScheme(s->name);
    emit statusMessage(tr("SmartStart selected the scheme: %1").arg(s->title));
    return true;
}

void EditorChild::charAdded(ScintillaEditBase *sci, int ch)
{
    if (m_smartStart && isUntitled()) {
        // PN: try while the text is no longer than the longest phrase.
        if (smartStartScan() || sci->send(SCI_GETLENGTH) > FileAssoc::smartStartLongest())
            m_smartStart = false;
    }
    if (sci->send(SCI_GETSELECTIONS) > 1)
        return;
    autoIndent(sci, ch);
    if (!Prefs::flag(QStringLiteral("autocomplete.enabled")))
        return;
    // Auto-close HTML/XML tags: "<tag ...>" gets its "</tag>".
    if (ch == '>' && Prefs::flag(QStringLiteral("autocomplete.closeTags"))) {
        const QString lexer = scheme()->lexer;
        if (lexer == QLatin1String("hypertext") || lexer == QLatin1String("xml") || lexer == QLatin1String("phpscript")) {
            const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
            const sptr_t from = std::max<sptr_t>(0, pos - 512);
            const QByteArray before = QByteArray(SciUtil::range(sci, from, pos));
            static const QRegularExpression open(QStringLiteral("<([A-Za-z_][\\w:.-]*)(?:\\s[^<>]*)?>$"));
            const QRegularExpressionMatch m = open.match(QString::fromUtf8(before));
            static const QStringList voids{"area", "base", "br", "col", "embed", "hr", "img", "input",
                                           "link", "meta", "param", "source", "track", "wbr"};
            if (m.hasMatch() && !before.endsWith("/>")
                && !(lexer == QLatin1String("hypertext") && voids.contains(m.captured(1).toLower()))) {
                const QByteArray close = "</" + m.captured(1).toUtf8() + ">";
                SciUtil::insertText(sci, pos, close);
            }
        }
        return;
    }
    // Autocomplete after N characters.
    if (Prefs::text(QStringLiteral("autocomplete.when")) != QLatin1String("auto") || sci->send(SCI_AUTOCACTIVE))
        return;
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    if (pos - sci->send(SCI_WORDSTARTPOSITION, pos, 1) >= Prefs::number(QStringLiteral("autocomplete.chars"))
        && sci->send(SCI_WORDENDPOSITION, pos, 1) == pos)
        showAutocomplete(sci);
}

void EditorChild::applyPreferences(ScintillaEditBase *sci)
{
    using Prefs::flag;
    using Prefs::number;
    const bool strict = flag(QStringLiteral("editor.caretStrict"));
    sci->send(SCI_SETXCARETPOLICY, CARET_SLOP | (strict ? CARET_STRICT : 0), number(QStringLiteral("editor.caretSlopX")));
    sci->send(SCI_SETYCARETPOLICY, CARET_SLOP | CARET_EVEN | (strict ? CARET_STRICT : 0),
              number(QStringLiteral("editor.caretSlopY")));
    sci->send(SCI_SETCARETSTYLE, flag(QStringLiteral("editor.blockCaret")) ? CARETSTYLE_BLOCK : CARETSTYLE_LINE);
    const bool multi = flag(QStringLiteral("editor.multipleSelection"));
    sci->send(SCI_SETMULTIPLESELECTION, multi);
    sci->send(SCI_SETADDITIONALSELECTIONTYPING, multi && flag(QStringLiteral("editor.multipleTyping")));
    sci->send(SCI_SETVIRTUALSPACEOPTIONS,
              flag(QStringLiteral("editor.virtualSpace")) ? SCVS_RECTANGULARSELECTION | SCVS_USERACCESSIBLE : SCVS_NONE);

    sci->send(SCI_SETINDENTATIONGUIDES, flag(QStringLiteral("editor.indentGuides")) ? SC_IV_LOOKBOTH : SC_IV_NONE);
    if (!flag(QStringLiteral("editor.folding"))) {
        sci->sends(SCI_SETPROPERTY, reinterpret_cast<uptr_t>("fold"), "0");
        sci->send(SCI_FOLDALL, SC_FOLDACTION_EXPAND);
        sci->send(SCI_SETMARGINWIDTHN, 2, 0);
    } else {
        sci->send(SCI_SETMARGINWIDTHN, 2, 14);
    }
    if (!flag(QStringLiteral("editor.highlightLine"))) {
        sci->send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK);
        sci->send(SCI_SETCARETLINEVISIBLE, 0);
    } else if (flag(QStringLiteral("editor.highlightLineBlend"))) {
        // PN's "Blend highlight color": see-through, drawn under the text.
        const sptr_t c = sci->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) & 0xffffff;
        sci->send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK,
                  c | (sptr_t(number(QStringLiteral("editor.highlightLineAlpha"))) << 24));
        sci->send(SCI_SETCARETLINELAYER, SC_LAYER_UNDER_TEXT);
    } else {
        sci->send(SCI_SETCARETLINELAYER, SC_LAYER_BASE);
    }
    sci->send(SCI_SETEXTRAASCENT, number(QStringLiteral("editor.paddingTop")));
    sci->send(SCI_SETEXTRADESCENT, number(QStringLiteral("editor.paddingBottom")));
    const QString ll = Prefs::text(QStringLiteral("editor.longLines"));
    sci->send(SCI_SETEDGEMODE, ll == QLatin1String("line")         ? EDGE_LINE
                               : ll == QLatin1String("background") ? EDGE_BACKGROUND
                                                                   : EDGE_NONE);
    sci->send(SCI_SETEDGECOLUMN, number(QStringLiteral("editor.longLineColumn")));
    if (!flag(QStringLiteral("editor.highlightWord")))
        EditorCommands::clearWordHighlight(sci);
}

EditorChild::~EditorChild()
{
    // Destroyed without closing (e.g. at exit): unlink the partner window
    // while this one is still complete.
    if (m_session)
        m_session->stop();
}

ScintillaEditBase *EditorChild::createView(QSplitter *into)
{
    if (!into)
        into = m_splitter;
    auto *sci = new EditorView(into);
    if (!m_views.isEmpty()) {
        // Same document, own view (caret, scroll position, selection).
        sci->send(SCI_SETDOCPOINTER, 0, m_views.first()->send(SCI_GETDOCPOINTER));
    }
    m_views.append(sci);
    into->addWidget(sci);
    setupView(sci);
    if (m_minimap)
        new Minimap(sci);
    if (m_byteView)
        m_byteView->attach(sci);

    connect(sci, &ScintillaEditBase::savePointChanged, this, [this](bool) {
        updateTitle();
        emit stateChanged();
    });
    connect(sci, &ScintillaEditBase::updateUi, this, [this, sci](Scintilla::Update u) {
        braceMatch(sci);
        if ((int(u) & int(Scintilla::Update::Selection)) && Prefs::flag(QStringLiteral("editor.highlightWord")))
            EditorCommands::highlightSelectedWord(sci);
        if (sci == m_active) {
            emit stateChanged();
            emit caretMoved();
        }
    });
    connect(sci, &ScintillaEditBase::modified, this,
            [this, sci](Scintilla::ModificationFlags type, Scintilla::Position pos, Scintilla::Position length,
                        Scintilla::Position linesAdded, const QByteArray &, Scintilla::Position,
                        Scintilla::FoldLevel, Scintilla::FoldLevel) {
                // Once per change: every view of the document reports it.
                if ((int(type) & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)) && sci == m_views.first())
                    emit textChanged(pos, sci->send(SCI_LINEFROMPOSITION, pos), length, linesAdded,
                                     (int(type) & SC_MOD_INSERTTEXT) != 0);
                if (linesAdded != 0 || (int(type) & SC_MOD_CHANGEMARKER))
                    updateAllMargins();
                if (int(type) & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
                    ++m_contentVersion;
                if (m_session && (int(type) & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)))
                    m_session->scheduleRediff();
            });
    connect(sci, &ScintillaEditBase::charAdded, this, [this, sci](int ch) {
        // What charAdded does (indent, close tags) happens again on replay:
        // keep it out of a recorded macro.
        if (m_recording)
            sci->send(SCI_STOPRECORD);
        charAdded(sci, ch);
        if (m_recording)
            sci->send(SCI_STARTRECORD);
    });
    connect(sci, &ScintillaEditBase::macroRecord, this,
            [this](Scintilla::Message m, Scintilla::uptr_t w, Scintilla::sptr_t l) {
                emit macroRecorded(int(m), qint64(w), qint64(l));
            });
    if (m_recording)
        sci->send(SCI_STARTRECORD);
    connect(sci, &ScintillaEditBase::zoom, this, [this, sci](int zoom) {
        updateMargins(sci, true);
        if (m_session && sci == m_active)
            m_session->zoomChanged(this, zoom);
    });
    connect(sci, &ScintillaEditBase::focusChanged, this, [this, sci](bool focused) {
        if (focused)
            setActiveView(sci);
    });
    // Overlay: follow scrolling at once (updateUi only comes with the next paint).
    for (QScrollBar *bar : {sci->verticalScrollBar(), sci->horizontalScrollBar()})
        connect(bar, &QScrollBar::valueChanged, this, [this, sci] {
            if (m_session && sci == m_active)
                m_session->viewScrolled(this);
        });
    // Clip list (Insert Text Clip): insert the picked clip, not its text.
    connect(sci, &ScintillaEditBase::autoCompleteSelection, this, [this, sci](Scintilla::Position, const QString &text) {
        if (!sci->property("pnqtClipList").toBool())
            return;
        sci->setProperty("pnqtClipList", false);
        sci->send(SCI_AUTOCCANCEL);
        const QString shortcut = text.section(QLatin1Char(':'), 0, 0);
        if (const TextClips::Clip *clip = TextClips::Library::instance().findShortcut(m_schemeName, shortcut)) {
            const TextClips::Clip copy = *clip;
            const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
            insertClipRange(copy, sci->send(SCI_WORDSTARTPOSITION, pos, 1), pos);
        }
    });
    connect(sci, &ScintillaEditBase::notify, this, [sci](Scintilla::NotificationData *n) {
        if (n->nmhdr.code == Scintilla::Notification::AutoCCancelled)
            sci->setProperty("pnqtClipList", false);
    });
    sci->installEventFilter(this);
    sci->viewport()->installEventFilter(this);
    return sci;
}

void EditorChild::setupView(ScintillaEditBase *sci)
{
    sci->send(SCI_SETCODEPAGE, SC_CP_UTF8);
    sci->send(SCI_SETEOLMODE, toSciEol(m_eol));
    sci->send(SCI_SETTABWIDTH, 4);
    sci->send(SCI_SETUSETABS, 1);
    sci->send(SCI_SETINDENT, 0);
    sci->send(SCI_SETSCROLLWIDTH, 1);
    ScrollWidth::attach(sci);
    sci->send(SCI_SETMULTIPLESELECTION, 1);
    sci->send(SCI_SETADDITIONALSELECTIONTYPING, 1);
    sci->send(SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH);
    sci->send(SCI_SETRECTANGULARSELECTIONMODIFIER, SCMOD_ALT);
    sci->send(SCI_USEPOPUP, SC_POPUP_NEVER);   // PN's editor context menu instead
    if (m_views.size() > 1) {
        sci->send(SCI_SETUSETABS, m_views.first()->send(SCI_GETUSETABS));
        sci->send(SCI_SETREADONLY, m_views.first()->send(SCI_GETREADONLY));
    }

    // Margins: 0 = line numbers, 1 = bookmarks/markers, 2 = folding.
    sci->send(SCI_SETMARGINS, 3);
    sci->send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    sci->send(SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
    sci->send(SCI_SETMARGINWIDTHN, 1, 0);   // shown while there are bookmarks
    sci->send(SCI_SETMARGINMASKN, 1, ~SC_MASK_FOLDERS);
    sci->send(SCI_SETMARGINSENSITIVEN, 1, 1);
    sci->send(SCI_SETMARGINTYPEN, 2, SC_MARGIN_SYMBOL);
    sci->send(SCI_SETMARGINMASKN, 2, SC_MASK_FOLDERS);
    sci->send(SCI_SETMARGINWIDTHN, 2, 14);
    sci->send(SCI_SETMARGINSENSITIVEN, 2, 1);

    // PN's box-tree fold markers.
    sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPEN, SC_MARK_BOXMINUS);
    sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDER, SC_MARK_BOXPLUS);
    sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERSUB, SC_MARK_VLINE);
    sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERTAIL, SC_MARK_LCORNER);
    sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEREND, SC_MARK_BOXPLUSCONNECTED);
    sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPENMID, SC_MARK_BOXMINUSCONNECTED);
    sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_TCORNER);
    sci->send(SCI_MARKERENABLEHIGHLIGHT, 1);
    sci->send(SCI_SETAUTOMATICFOLD,
              SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE);
    sci->send(SCI_SETFOLDFLAGS, SC_FOLDFLAG_LINEAFTER_CONTRACTED);
    EditorCommands::defineBookmarkMarkers(sci);
    sci->send(SCI_MARKERDEFINE, SciNumbers::FollowNoteMarker, SC_MARK_EMPTY);   // only a tag

    // Clicking the bookmark margin toggles a bookmark (PN behavior).
    connect(sci, &ScintillaEditBase::marginClicked, this,
            [sci](Scintilla::Position position, Scintilla::KeyMod, int margin) {
                if (margin != 1)
                    return;
                const sptr_t line = sci->send(SCI_LINEFROMPOSITION, position);
                if (sci->send(SCI_MARKERGET, line) & (1 << EditorCommands::kBookmarkMarker))
                    sci->send(SCI_MARKERDELETE, line, EditorCommands::kBookmarkMarker);
                else
                    sci->send(SCI_MARKERADD, line, EditorCommands::kBookmarkMarker);
            });

    applyViewOptions(sci);
}

bool EditorChild::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        if (auto *sci = qobject_cast<ScintillaEditBase *>(watched)) {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (ClipSession *clip = ClipSession::active(sci)) {
                if (!sci->send(SCI_AUTOCACTIVE) && clip->handleKey(ke))
                    return true;
            } else if (ke->key() == Qt::Key_Tab && !(ke->modifiers() & ~Qt::KeypadModifier)
                       && !sci->send(SCI_AUTOCACTIVE) && sci == m_active && expandClipAtCaret()) {
                return true;
            } else if (ke->key() == Qt::Key_Escape && ke->modifiers() == Qt::NoModifier && !sci->send(SCI_AUTOCACTIVE)
                       && !sci->send(SCI_CALLTIPACTIVE) && sci->send(SCI_GETSELECTIONS) == 1) {
                // PN: Esc closes the output windows (autocomplete, call tips
                // and extra carets first).
                if (individualOutputVisible()) {
                    setIndividualOutputVisible(false);
                    return true;
                }
                if (m_escapeHandler && m_escapeHandler())
                    return true;
            }
        }
    }
    if (event->type() == QEvent::ContextMenu) {
        auto *sci = qobject_cast<ScintillaEditBase *>(watched);
        if (!sci)
            sci = qobject_cast<ScintillaEditBase *>(watched->parent());
        if (sci) {
            auto *ce = static_cast<QContextMenuEvent *>(event);
            setActiveView(sci);
            if (ce->reason() == QContextMenuEvent::Mouse) {
                // Right-click outside the selection moves the caret there.
                const QPoint p = sci->viewport()->mapFromGlobal(ce->globalPos());
                const sptr_t pos = sci->send(SCI_POSITIONFROMPOINT, p.x(), p.y());
                const sptr_t s = sci->send(SCI_GETSELECTIONSTART);
                const sptr_t e = sci->send(SCI_GETSELECTIONEND);
                if (pos < s || pos > e || s == e)
                    sci->send(SCI_SETEMPTYSELECTION, pos);
            }
            emit contextMenuRequested(ce->globalPos());
            return true;
        }
    }
    return QMdiSubWindow::eventFilter(watched, event);
}

// ------------------------------------------------------------ text clips

namespace {
std::function<void(ClipContext *)> &clipHook()
{
    static std::function<void(ClipContext *)> hook;
    return hook;
}
} // namespace

namespace {
std::function<QStringList(const EditorChild *)> &wordsHook()
{
    static std::function<QStringList(const EditorChild *)> hook;
    return hook;
}
} // namespace

void EditorChild::setAutocompleteWordsHook(std::function<QStringList(const EditorChild *)> hook)
{
    wordsHook() = std::move(hook);
}

bool EditorChild::showAutocomplete(ScintillaEditBase *sci)
{
    const QStringList extra = Prefs::flag(QStringLiteral("autocomplete.tags")) && wordsHook() ? wordsHook()(this)
                                                                                                : QStringList();
    return EditorCommands::autocomplete(sci, *scheme(), Prefs::flag(QStringLiteral("autocomplete.keywords")), extra);
}

void EditorChild::setRecording(bool on)
{
    m_recording = on;
    for (ScintillaEditBase *v : views())
        v->send(on ? SCI_STARTRECORD : SCI_STOPRECORD);
}

void EditorChild::setClipContextHook(std::function<void(ClipContext *)> hook)
{
    clipHook() = std::move(hook);
}

ClipContext EditorChild::clipContext() const
{
    ClipContext ctx;
    ScintillaEditBase *sci = m_active;
    ctx.filePath = m_path;
    ctx.line = caretLine();
    ctx.column = caretColumn();
    if (sci) {
        ctx.word = Search::wordAtCaret(sci);
        const sptr_t line = sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS));
        const sptr_t a = sci->send(SCI_POSITIONFROMLINE, line);
        const sptr_t b = sci->send(SCI_GETLINEENDPOSITION, line);
        ctx.lineText = QString::fromUtf8(SciUtil::range(sci, a, b));
        const sptr_t s = sci->send(SCI_GETSELECTIONSTART), e = sci->send(SCI_GETSELECTIONEND);
        if (e > s)
            ctx.selectedText = QString::fromUtf8(SciUtil::range(sci, s, e));
        ctx.useTabs = sci->send(SCI_GETUSETABS);
        ctx.tabSize = int(sci->send(SCI_GETTABWIDTH));
    }
    if (clipHook())
        clipHook()(&ctx);
    return ctx;
}

void EditorChild::insertClipRange(const TextClips::Clip &clip, sptr_t start, sptr_t end)
{
    ScintillaEditBase *sci = m_active;
    if (!sci || sci->send(SCI_GETREADONLY))
        return;
    ClipSession::insert(sci, clip, clipVariables(clipContext()), start, end);
}

void EditorChild::insertClip(const TextClips::Clip &clip)
{
    if (ScintillaEditBase *sci = m_active)
        insertClipRange(clip, sci->send(SCI_GETSELECTIONSTART), sci->send(SCI_GETSELECTIONEND));
}

bool EditorChild::expandClipAtCaret()
{
    ScintillaEditBase *sci = m_active;
    if (!sci || sci->send(SCI_GETSELECTIONS) > 1 || sci->send(SCI_GETSELECTIONEMPTY) == 0
        || sci->send(SCI_GETREADONLY))
        return false;
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const sptr_t start = sci->send(SCI_WORDSTARTPOSITION, pos, 1);
    const sptr_t end = sci->send(SCI_WORDENDPOSITION, pos, 1);
    if (start == end || end > pos)   // not at the end of a word
        return false;
    const QString word = QString::fromUtf8(SciUtil::range(sci, start, end));
    const TextClips::Clip *clip = TextClips::Library::instance().findShortcut(m_schemeName, word);
    if (!clip)
        return false;
    const TextClips::Clip copy = *clip;
    insertClipRange(copy, start, end);
    return true;
}

void EditorChild::insertClipCommand()
{
    ScintillaEditBase *sci = m_active;
    if (!sci || sci->send(SCI_GETREADONLY))
        return;
    if (expandClipAtCaret())
        return;
    // A list of "shortcut:hint", sorted by shortcut (as PN).
    QList<const TextClips::Clip *> clips;
    for (const TextClips::Clip *c : TextClips::Library::instance().clips(m_schemeName))
        if (!c->shortcut.isEmpty())
            clips << c;
    if (clips.isEmpty())
        return;
    std::sort(clips.begin(), clips.end(), [](auto *a, auto *b) {
        return a->shortcut.compare(b->shortcut, Qt::CaseInsensitive) < 0;
    });
    QStringList items;
    for (const TextClips::Clip *c : clips)
        items << c->shortcut + QLatin1Char(':') + QString(c->name).replace(QLatin1Char('\x1f'), QLatin1Char(' '));
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const sptr_t typed = pos - sci->send(SCI_WORDSTARTPOSITION, pos, 1);
    const QByteArray list = items.join(QChar(0x1f)).toUtf8();
    const sptr_t sep = sci->send(SCI_AUTOCGETSEPARATOR);
    sci->send(SCI_AUTOCSETSEPARATOR, 0x1f);
    sci->send(SCI_AUTOCSETIGNORECASE, 1);
    sci->send(SCI_AUTOCSETORDER, SC_ORDER_CUSTOM);
    sci->send(SCI_AUTOCSHOW, typed, reinterpret_cast<sptr_t>(list.constData()));
    sci->send(SCI_AUTOCSETSEPARATOR, sep);
    sci->send(SCI_AUTOCSETORDER, SC_ORDER_PRESORTED);
    sci->setProperty("pnqtClipList", bool(sci->send(SCI_AUTOCACTIVE)));
}

void EditorChild::setActiveView(ScintillaEditBase *sci)
{
    if (m_active == sci)
        return;
    m_active = sci;
    emit stateChanged();
}

void EditorChild::braceMatch(ScintillaEditBase *sci)
{
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    sptr_t at = -1;
    if (isBrace(int(sci->send(SCI_GETCHARAT, pos))))
        at = pos;
    else if (pos > 0 && isBrace(int(sci->send(SCI_GETCHARAT, pos - 1))))
        at = pos - 1;
    if (at < 0) {
        sci->send(SCI_BRACEHIGHLIGHT, INVALID_POSITION, INVALID_POSITION);
    } else {
        const sptr_t match = sci->send(SCI_BRACEMATCH, at, 0);
        if (match < 0)
            sci->send(SCI_BRACEBADLIGHT, at);
        else
            sci->send(SCI_BRACEHIGHLIGHT, at, match);
    }
}

void EditorChild::updateAllMargins(bool force)
{
    for (ScintillaEditBase *sci : m_views)
        updateMargins(sci, force);
}

QPair<int, int> EditorChild::neededMarginWidths(ScintillaEditBase *sci) const
{
    // Line numbers: exactly the digits needed, plus a little room.
    int lineNumbers = 0;
    if (m_viewOptions.lineNumbers) {
        const int digits = int(QString::number(qlonglong(sci->send(SCI_GETLINECOUNT))).size());
        const QByteArray sample(digits, '9');
        const sptr_t digitWidth = sci->sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, "9");
        lineNumbers = int(sci->sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, sample.constData())
                          + std::max<sptr_t>(4, digitWidth / 2) + 2);
    }
    // Bookmark margin only while there are bookmarks.
    const int bookmarks = EditorCommands::hasBookmarks(sci) ? 16 : 0;
    return {lineNumbers, bookmarks};
}

void EditorChild::updateMargins(ScintillaEditBase *sci, bool force)
{
    const int digits = int(QString::number(qlonglong(sci->send(SCI_GETLINECOUNT))).size());
    const QVariant cached = sci->property("pnqtDigits");
    sci->setProperty("pnqtDigits", digits);
    EditorChild *partner = overlayPartner();
    if (!force && !partner && cached.isValid() && cached.toInt() == digits
        && (sci->send(SCI_GETMARGINWIDTHN, 1) > 0) == EditorCommands::hasBookmarks(sci))
        return;

    QPair<int, int> w = neededMarginWidths(sci);
    if (partner) {
        // Overlaid windows share margin widths so the text columns line up.
        const QPair<int, int> other = partner->neededMarginWidths(partner->editor());
        w = {std::max(w.first, other.first), std::max(w.second, other.second)};
        for (ScintillaEditBase *v : partner->views()) {
            if (v->send(SCI_GETMARGINWIDTHN, 0) != w.first)
                v->send(SCI_SETMARGINWIDTHN, 0, w.first);
            if (v->send(SCI_GETMARGINWIDTHN, 1) != w.second)
                v->send(SCI_SETMARGINWIDTHN, 1, w.second);
        }
    }
    sci->send(SCI_SETMARGINWIDTHN, 0, w.first);
    sci->send(SCI_SETMARGINWIDTHN, 1, w.second);
}

// ------------------------------------------------------------ Overlay

void EditorChild::setupSystemMenu()
{
    // Window icon menu: a transparency slider for this window (just for
    // the look, or to peek at what is underneath), and starting an overlay.
    // During an overlay the slider sets the overlay's transparency (always
    // on its top window), the same as the slider in the Overlay toolbar.
    QMenu *menu = systemMenu();
    if (!menu)
        return;
    menu->addSeparator();
    auto *box = new QWidget(menu);
    box->setObjectName(QStringLiteral("window.transparency"));
    auto *row = new QHBoxLayout(box);
    row->setContentsMargins(menu->style()->pixelMetric(QStyle::PM_MenuHMargin) + 24, 2, 8, 2);
    auto *label = new QLabel(tr("Transparency:"), box);
    auto *slider = new QSlider(Qt::Horizontal, box);
    slider->setObjectName(QStringLiteral("window.transparency.slider"));
    slider->setRange(0, 90);
    slider->setSingleStep(5);
    slider->setPageStep(10);
    slider->setMinimumWidth(120);
    auto *value = new QLabel(box);
    value->setMinimumWidth(value->fontMetrics().horizontalAdvance(QStringLiteral("90 %")));
    row->addWidget(label);
    row->addWidget(slider, 1);
    row->addWidget(value);
    const QString tip = tr("Transparency of this window: 0 % is opaque, 90 % almost invisible");
    for (QWidget *w : std::initializer_list<QWidget *>{box, label, slider, value})
        w->setToolTip(tip);
    auto *slide = new QWidgetAction(menu);
    slide->setDefaultWidget(box);
    menu->addAction(slide);
    connect(slider, &QSlider::valueChanged, this, [this, value](int v) {
        value->setText(QStringLiteral("%1 %").arg(v));
        if (m_session)
            m_session->setTransparency(v);
        else if (v != m_transparency)
            setTransparency(v);
    });
    connect(menu, &QMenu::aboutToShow, this, [this, slider, value] {
        const int v = m_session ? m_session->transparency() : m_transparency;
        const QSignalBlocker block(slider);
        slider->setValue(v);
        value->setText(QStringLiteral("%1 %").arg(v));
    });
    menu->addSeparator();
    QMenu *overlay = menu->addMenu(tr("&Overlay on"));
    connect(overlay, &QMenu::aboutToShow, this, [this, overlay] { fillOverlayMenu(overlay); });
    QAction *stop = menu->addAction(tr("Stop Overla&y"), this, &EditorChild::stopOverlay);
    connect(menu, &QMenu::aboutToShow, this, [this, stop] { stop->setEnabled(m_session != nullptr); });
}

void EditorChild::setTransparency(int percent)
{
    m_transparency = std::clamp(percent, 0, 90);
    // On the whole subwindow: only then does Qt treat it as non-opaque and
    // paint the windows underneath.
    if (m_transparency == 0) {
        setGraphicsEffect(nullptr);   // no offscreen rendering when opaque
    } else {
        auto *effect = qobject_cast<SnapshotOpacityEffect *>(graphicsEffect());
        if (!effect) {
            effect = new SnapshotOpacityEffect(this);
            setGraphicsEffect(effect);
        }
        effect->setOpacity(1.0 - m_transparency / 100.0);
    }
    // Changing the effect only repaints the frame; the editor views (opaque,
    // static-contents children) and the windows underneath need an explicit
    // repaint, or the screen keeps showing the old blend.
    for (QWidget *w : findChildren<QWidget *>())
        w->update();
    update();
    if (QWidget *p = parentWidget())
        p->update(geometry());
    emit stateChanged();
}

void EditorChild::setOverlaySession(OverlaySession *session)
{
    m_session = session;
    updateAllMargins(true);
    emit stateChanged();
}

OverlaySession *EditorChild::overlaySession() const
{
    return m_session;
}

EditorChild *EditorChild::overlayPartner() const
{
    return m_session ? m_session->partnerOf(this) : nullptr;
}

void EditorChild::stopOverlay()
{
    if (m_session)
        m_session->stop();
}

void EditorChild::fillOverlayMenu(QMenu *menu)
{
    menu->clear();
    QMdiArea *area = mdiArea();
    if (!area)
        return;
    for (QMdiSubWindow *w : area->subWindowList(QMdiArea::StackingOrder)) {
        auto *other = qobject_cast<EditorChild *>(w);
        if (!other || other == this)
            continue;
        QAction *a = menu->addAction(other->windowTitle(), this, [this, other] { OverlaySession::start(this, other); });
        a->setCheckable(true);
        a->setChecked(other == overlayPartner());
    }
    if (menu->isEmpty())
        menu->addAction(tr("(no other windows)"))->setEnabled(false);
}

void EditorChild::moveEvent(QMoveEvent *event)
{
    QMdiSubWindow::moveEvent(event);
    if (m_session)
        m_session->geometryChanged(this);
}

void EditorChild::resizeEvent(QResizeEvent *event)
{
    QMdiSubWindow::resizeEvent(event);
    if (m_session)
        m_session->geometryChanged(this);
}

const Scheme *EditorChild::scheme() const
{
    const SchemeRegistry &reg = SchemeRegistry::instance();
    const Scheme *s = reg.scheme(m_schemeName);
    return s ? s : reg.plainText();
}

void EditorChild::setScheme(const QString &name)
{
    const bool changed = name != m_schemeName;
    m_schemeName = name;
    applyStyles();
    // The scheme's own indentation (PN: Override indentation), when it
    // gets the scheme; later changes of the user stay.
    if (changed) {
        const Scheme *s = scheme();
        if (s->useTabs)
            for (ScintillaEditBase *sci : m_views)
                sci->send(SCI_SETUSETABS, *s->useTabs);
        if (s->tabWidth > 0)
            setTabWidth(s->tabWidth);
    }
    emit stateChanged();
}

void EditorChild::applyStyles()
{
    const SchemeRegistry &reg = SchemeRegistry::instance();
    const Scheme &s = m_viewOptions.highlighting ? *scheme() : *reg.plainText();
    for (ScintillaEditBase *sci : m_views) {
        EditorStyle::apply(sci, s, *ThemeManager::instance().currentTheme());
        applyPreferences(sci);
    }
    updateAllMargins(true);   // font may have changed
    for (ScintillaEditBase *sci : m_views)
        if (Minimap *m = static_cast<EditorView *>(sci)->minimap())
            m->restyle();
}

OutputView *EditorChild::individualOutput(bool create)
{
    if (!m_output && create) {
        m_output = new OutputView(m_outer);
        m_output->setObjectName(QStringLiteral("output.individual"));
        m_outer->addWidget(m_output);
        m_outer->setSizes({m_outer->height() * 3 / 4, m_outer->height() / 4});
        connect(m_output, &OutputView::hideRequested, this, [this] { setIndividualOutputVisible(false); });
        connect(m_output, &OutputView::errorActivated, this, &EditorChild::outputErrorActivated);
        m_output->hide();
    }
    return m_output;
}

bool EditorChild::individualOutputVisible()
{
    loadIfPending();
    return m_output && m_output->isVisibleTo(this);
}

void EditorChild::setIndividualOutputVisible(bool on)
{
    if (OutputView *o = individualOutput(on)) {
        o->setVisible(on);
        if (on && m_outer->sizes().value(1) < 40)
            m_outer->setSizes({m_outer->height() * 3 / 4, m_outer->height() / 4});
    }
    emit stateChanged();
}

bool EditorChild::byteViewVisible() const
{
    return m_byteView;
}

ByteView *EditorChild::byteView() const
{
    return m_byteView;
}

void EditorChild::setByteViewVisible(bool on)
{
    loadIfPending();
    if (on == bool(m_byteView))
        return;
    if (on) {
        m_byteView = new ByteView(this);
        QList<int> sizes = m_outer->sizes();
        m_outer->insertWidget(1, m_byteView);
        if (!sizes.isEmpty() && sizes.first() > 0) {
            const int text = sizes.first();
            sizes[0] = text * 3 / 5;
            sizes.insert(1, text - sizes[0]);
            m_outer->setSizes(sizes);
        }
        connect(this, &EditorChild::stateChanged, m_byteView, &ByteView::syncFromEditor);
    } else {
        const bool hadFocus = m_byteView->hasFocus();
        delete m_byteView;
        if (hadFocus)
            m_active->setFocus();
    }
    emit stateChanged();
}

void EditorChild::setMinimapVisible(bool on)
{
    m_minimap = on;
    for (ScintillaEditBase *sci : m_views) {
        auto *view = static_cast<EditorView *>(sci);
        if (on && !view->minimap())
            new Minimap(view);
        else if (!on && view->minimap())
            delete view->minimap();
    }
    emit stateChanged();
}

void EditorChild::applyViewOptions(ScintillaEditBase *sci)
{
    sci->send(SCI_SETVIEWWS, m_viewOptions.whitespace ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
    sci->send(SCI_SETVIEWEOL, m_viewOptions.eolMarkers);
    sci->send(SCI_SETWRAPMODE, m_viewOptions.wordWrap ? SC_WRAP_WORD : SC_WRAP_NONE);
    updateMargins(sci, true);
}

void EditorChild::setViewOptions(const ViewOptions &opt)
{
    const bool restyle = opt.highlighting != m_viewOptions.highlighting;
    m_viewOptions = opt;
    for (ScintillaEditBase *sci : m_views)
        applyViewOptions(sci);
    if (restyle)
        applyStyles();
    emit stateChanged();
}

void EditorChild::setEol(TextFile::Eol eol, bool convertExisting)
{
    m_eol = eol;
    for (ScintillaEditBase *sci : m_views)
        EditorCommands::setEolMode(sci, eol, convertExisting && sci == m_views.first());
    emit stateChanged();
}

bool EditorChild::isReadOnly()
{
    loadIfPending();
    return m_active->send(SCI_GETREADONLY) != 0;
}

void EditorChild::setReadOnly(bool on)
{
    for (ScintillaEditBase *sci : m_views)
        sci->send(SCI_SETREADONLY, on);
    updateTitle();
    emit stateChanged();
}

bool EditorChild::useTabs()
{
    loadIfPending();
    return m_active->send(SCI_GETUSETABS) != 0;
}

void EditorChild::setUseTabs(bool on)
{
    for (ScintillaEditBase *sci : m_views)
        sci->send(SCI_SETUSETABS, on);
    emit stateChanged();
}

void EditorChild::split(Qt::Orientation dividerOrientation)
{
    // "Split Horizontal" = horizontal divider = views above each other.
    const Qt::Orientation orientation = dividerOrientation == Qt::Horizontal ? Qt::Vertical : Qt::Horizontal;
    ScintillaEditBase *first = m_active ? m_active : m_views.first();
    QSplitter *into = m_splitter;
    if (m_views.size() == 1) {
        m_splitter->setOrientation(orientation);
    } else {
        // PN: the active view is split again, in a splitter of its own.
        auto *parent = qobject_cast<QSplitter *>(first->parentWidget());
        if (!parent)
            return;
        const QList<int> sizes = parent->sizes();
        into = new QSplitter(orientation);
        into->setChildrenCollapsible(false);
        parent->insertWidget(parent->indexOf(first), into);
        into->addWidget(first);
        parent->setSizes(sizes);
    }
    ScintillaEditBase *second = createView(into);
    const Scheme &s = m_viewOptions.highlighting ? *scheme() : *SchemeRegistry::instance().plainText();
    EditorStyle::apply(second, s, *ThemeManager::instance().currentTheme());
    applyPreferences(second);
    updateMargins(second, true);
    second->send(SCI_SETFIRSTVISIBLELINE, first->send(SCI_GETFIRSTVISIBLELINE));
    second->send(SCI_GOTOPOS, first->send(SCI_GETCURRENTPOS));
    const int total = orientation == Qt::Vertical ? into->height() : into->width();
    into->setSizes({total / 2, total - total / 2});
    setActiveView(second);   // also without window focus (focus-in sets it otherwise)
    second->setFocus();
    emit stateChanged();
}

void EditorChild::closeView()
{
    if (m_views.size() < 2)
        return;
    ScintillaEditBase *gone = m_active;
    m_views.removeOne(gone);
    m_active = m_views.first();
    auto *parent = qobject_cast<QSplitter *>(gone->parentWidget());
    gone->hide();
    gone->setParent(nullptr);
    gone->deleteLater();   // releases its reference to the document
    // A nested splitter left with one pane gives it back to its parent.
    if (parent && parent != m_splitter && parent->count() == 1) {
        if (auto *grand = qobject_cast<QSplitter *>(parent->parentWidget())) {
            const QList<int> sizes = grand->sizes();
            QWidget *only = parent->widget(0);
            grand->insertWidget(grand->indexOf(parent), only);
            parent->setParent(nullptr);
            parent->deleteLater();
            grand->setSizes(sizes);
        }
    }
    // The outer splitter left with one nested splitter: take its panes over.
    if (m_splitter->count() == 1)
        if (auto *nested = qobject_cast<QSplitter *>(m_splitter->widget(0))) {
            const QList<int> sizes = nested->sizes();
            m_splitter->setOrientation(nested->orientation());
            while (nested->count() > 0)
                m_splitter->addWidget(nested->widget(0));
            nested->setParent(nullptr);
            nested->deleteLater();
            m_splitter->setSizes(sizes);
        }
    m_active->setFocus();
    emit stateChanged();
}

QJsonObject EditorChild::splitLayout(QWidget *w) const
{
    if (auto *sci = qobject_cast<ScintillaEditBase *>(w))
        return {{QStringLiteral("view"), int(m_views.indexOf(sci))}};
    auto *sp = qobject_cast<QSplitter *>(w);
    QJsonObject o;
    if (!sp)
        return o;
    o.insert(QStringLiteral("orientation"), sp->orientation() == Qt::Vertical ? QStringLiteral("vertical") : QStringLiteral("horizontal"));
    QJsonArray children, sizes;
    for (int i = 0; i < sp->count(); ++i)
        children.append(splitLayout(sp->widget(i)));
    for (int s : sp->sizes())
        sizes.append(s);
    o.insert(QStringLiteral("children"), children);
    o.insert(QStringLiteral("sizes"), sizes);
    return o;
}

void EditorChild::buildSplit(const QJsonObject &node, QSplitter *into, QHash<int, ScintillaEditBase *> *views)
{
    into->setOrientation(node.value(QStringLiteral("orientation")).toString() == QLatin1String("vertical") ? Qt::Vertical
                                                                                                          : Qt::Horizontal);
    for (const QJsonValue &v : node.value(QStringLiteral("children")).toArray()) {
        const QJsonObject child = v.toObject();
        if (child.contains(QStringLiteral("view"))) {
            const int index = child.value(QStringLiteral("view")).toInt();
            ScintillaEditBase *sci = nullptr;
            if (views->isEmpty() && !m_views.isEmpty()) {   // the window's first view
                sci = m_views.first();
                into->addWidget(sci);
            } else {
                sci = createView(into);
                const Scheme &s = m_viewOptions.highlighting ? *scheme() : *SchemeRegistry::instance().plainText();
                EditorStyle::apply(sci, s, *ThemeManager::instance().currentTheme());
                applyPreferences(sci);
                updateMargins(sci, true);
            }
            views->insert(index, sci);
        } else {
            auto *nested = new QSplitter;
            nested->setChildrenCollapsible(false);
            into->addWidget(nested);
            buildSplit(child, nested, views);
        }
    }
    QList<int> sizes;
    for (const QJsonValue &s : node.value(QStringLiteral("sizes")).toArray())
        sizes << s.toInt();
    if (sizes.size() == into->count())
        into->setSizes(sizes);
}

qint64 EditorChild::s_largeFileBytes = 32ll * 1024 * 1024;
qint64 EditorChild::s_maxFileBytes = 1024ll * 1024 * 1024;

void EditorChild::setFileSizeLimits(qint64 large, qint64 max)
{
    s_largeFileBytes = large;
    s_maxFileBytes = max;
}

// The one place a document's file is read. A file that is too large is
// refused with a message: the text is held several times while it is
// decoded, and past 2 GB the editor component cannot address it.
bool EditorChild::readWhole(const QString &path, QByteArray *raw, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = f.errorString();
        return false;
    }
    const qint64 size = f.size();
    if (size > s_maxFileBytes) {
        *error = tr("The file is too large to open (%1 MB; the limit is %2 MB).")
                     .arg(size / (1024 * 1024)).arg(s_maxFileBytes / (1024 * 1024));
        return false;
    }
    *raw = f.readAll();
    if (f.error() != QFileDevice::NoError || raw->size() < size) {
        *error = f.error() != QFileDevice::NoError ? f.errorString() : tr("The file could not be read completely.");
        return false;
    }
    return true;
}

bool EditorChild::load(const QString &path, QString *error, std::optional<TextFile::Encoding> encoding)
{
    QByteArray raw;
    if (!readWhole(path, &raw, error))
        return false;
    const TextFile::Eol defaultEol = TextFile::eolFromName(Prefs::text(QStringLiteral("editor.lineEndings")));
    const TextFile::Decoded d = encoding ? TextFile::decodeAs(raw, *encoding, defaultEol) : TextFile::decode(raw, defaultEol);

    m_path = QFileInfo(path).absoluteFilePath();
    rememberDiskState(raw);
    m_encoding = d.encoding;
    m_chosenEncoding = encoding;
    m_oddByte = d.oddByte;
    m_eol = d.eol;
    ScintillaEditBase *sci = m_views.first();
    const bool ro = sci->send(SCI_GETREADONLY) != 0;
    for (ScintillaEditBase *v : m_views)
        v->send(SCI_SETEOLMODE, toSciEol(m_eol));
    sci->send(SCI_SETREADONLY, 0);
    // Without undo collection (PN did the same): it would keep a second copy
    // of the whole file only to be emptied below (about a quarter of the
    // time for a large file).
    const bool collecting = sci->send(SCI_GETUNDOCOLLECTION) != 0;
    sci->send(SCI_SETUNDOCOLLECTION, 0);
    sci->send(SCI_CLEARALL);
    SciUtil::addText(sci, d.utf8);
    sci->send(SCI_SETREADONLY, ro);
    sci->send(SCI_EMPTYUNDOBUFFER);
    sci->send(SCI_SETUNDOCOLLECTION, collecting);
    sci->send(SCI_SETSAVEPOINT);
    for (ScintillaEditBase *v : m_views)
        v->send(SCI_GOTOPOS, 0);

    // A large file opens without syntax highlighting (lexing it all is what
    // takes long); View > Syntax Highlighting switches it on again.
    const bool large = raw.size() > s_largeFileBytes && !d.binary;
    if (large)
        m_viewOptions.highlighting = false;
    // The minimap pictures text: for a file that is not text it shows noise,
    // and for a large one gray blocks. View > Minimap switches it on again.
    if ((large || d.binary) && m_minimap)
        setMinimapVisible(false);
    setScheme(SchemeRegistry::instance().schemeForFile(m_path)->name);
    m_smartStart = false;
    // PN: files without a known type get one from their first line (a
    // .txt file stays plain text).
    if (!scheme()->extensions.contains(QFileInfo(m_path).suffix().toLower()))
        smartStartScan();
    // Files we may not write open write-protected (PN), unless allowed.
    if (!QFileInfo(m_path).isWritable() && !Prefs::flag(QStringLiteral("general.editReadOnly")))
        setReadOnly(true);
    // Not text: the bytes as they are, in the Byte View, write-protected
    // (docs/hex-view.md).
    if (d.binary) {
        setReadOnly(true);
        setByteViewVisible(true);
        showInfoBar(tr("%1 is not a text file: it is shown as bytes and write-protected.").arg(QFileInfo(m_path).fileName()),
                    {{tr("Allow Overwriting"), tr("Turn off the write protection to overwrite bytes in the Byte View"),
                      [this] {
                          setReadOnly(false);
                          hideInfoBar();
                          if (m_byteView)
                              m_byteView->setFocus();
                      }}});
    }
    if (d.oddByte >= 0)
        showInfoBar(tr("%1 ends in a single byte (0x%2) that is not part of a UTF-16 character. "
                       "Saving the file leaves it out.")
                        .arg(QFileInfo(m_path).fileName())
                        .arg(d.oddByte, 2, 16, QLatin1Char('0')),
                    {});
    if (large) {
        showInfoBar(tr("%1 is large (%2 MB): it is shown without syntax highlighting.")
                        .arg(QFileInfo(m_path).fileName()).arg(raw.size() / (1024 * 1024)),
                    {{tr("Highlight Anyway"), tr("Turn the syntax highlighting on for this file (View > Syntax Highlighting)"),
                      [this] {
                          ViewOptions o = m_viewOptions;
                          o.highlighting = true;
                          setViewOptions(o);
                          hideInfoBar();
                      }}});
    }
    updateTitle();
    return true;
}

bool EditorChild::revert(QString *error)
{
    if (isUntitled())
        return false;
    QByteArray raw;
    if (!readWhole(m_path, &raw, error))
        return false;
    const TextFile::Eol defaultEol = TextFile::eolFromName(Prefs::text(QStringLiteral("editor.lineEndings")));
    const TextFile::Decoded d = m_chosenEncoding ? TextFile::decodeAs(raw, *m_chosenEncoding, defaultEol)
                                                 : TextFile::decode(raw, defaultEol);
    rememberDiskState(raw);
    ScintillaEditBase *sci = m_active;
    const sptr_t firstLine = sci->send(SCI_GETFIRSTVISIBLELINE);
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const bool ro = sci->send(SCI_GETREADONLY) != 0;
    m_encoding = d.encoding;
    m_oddByte = d.oddByte;
    m_eol = d.eol;
    for (ScintillaEditBase *v : m_views)
        v->send(SCI_SETEOLMODE, toSciEol(m_eol));
    sci->send(SCI_SETREADONLY, 0);
    const bool collecting = sci->send(SCI_GETUNDOCOLLECTION) != 0;
    sci->send(SCI_SETUNDOCOLLECTION, 0);   // emptied below anyway (see load)
    SciUtil::setText(sci, d.utf8);   // by length: NUL bytes stay
    sci->send(SCI_SETREADONLY, ro);
    sci->send(SCI_EMPTYUNDOBUFFER);
    sci->send(SCI_SETUNDOCOLLECTION, collecting);
    sci->send(SCI_SETSAVEPOINT);
    sci->send(SCI_GOTOPOS, std::min<sptr_t>(pos, sci->send(SCI_GETLENGTH)));
    sci->send(SCI_SETFIRSTVISIBLELINE, firstLine);
    updateTitle();
    emit stateChanged();
    return true;
}

bool EditorChild::saveTo(const QString &path, QString *error)
{
    // A followed file may show only its end: never written over itself.
    if (m_follow && QFileInfo(path).absoluteFilePath() == m_path) {
        *error = tr("The file is being followed (View > Follow File)");
        return false;
    }
    const QByteArray bytes = TextFile::encode(EditorCommands::text(m_active), m_encoding);

    // The previous version as <file>.bak (PN's "Create backup files").
    if (Prefs::flag(QStringLiteral("general.backups")) && QFileInfo::exists(path)) {
        const QString bak = path + QStringLiteral(".bak");
        QFile::remove(bak);
        // No backup, no save: the option promises the previous version.
        if (!QFile::copy(path, bak)) {
            *error = tr("The backup %1 could not be written (Options > General > Create backup files when saving)")
                         .arg(QDir::toNativeSeparators(bak));
            return false;
        }
    }

    if (!TextFile::writeAtomic(path, bytes, error))
        return false;
    // While following, this wrote a copy of what is shown: the window stays
    // with its file.
    if (m_follow)
        return true;

    m_oddByte = -1;   // written without it: the document is what is on disk now
    const bool wasPlain = isUntitled() || m_schemeName == SchemeRegistry::instance().plainText()->name;
    m_path = QFileInfo(path).absoluteFilePath();
    rememberDiskState(bytes);
    m_active->send(SCI_SETSAVEPOINT);
    if (wasPlain)
        setScheme(SchemeRegistry::instance().schemeForFile(m_path)->name);
    updateTitle();
    emit saved(m_path);
    return true;
}

void EditorChild::setFilePath(const QString &path)
{
    m_path = QFileInfo(path).absoluteFilePath();
    updateTitle();
    emit stateChanged();
}

bool EditorChild::save()
{
    if (m_follow)
        return true;   // the file is shown as it is on disk; nothing to save
    if (isUntitled())
        return saveAs();

    if (m_encoding == TextFile::Encoding::Ansi) {
        if (!TextFile::canEncode(EditorCommands::text(m_active), m_encoding)) {
            const auto answer = QMessageBox::warning(
                this, tr("Save"),
                tr("%1 contains characters that cannot be saved as ANSI.\n\n"
                   "Save it as UTF-8 instead?").arg(displayName()),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
            if (answer == QMessageBox::Cancel)
                return false;
            if (answer == QMessageBox::Yes)
                setEncoding(TextFile::Encoding::Utf8);
        }
    }

    // Never drop a byte without asking (TextFile::Decoded::oddByte).
    if (m_oddByte >= 0
        && QMessageBox::warning(this, tr("Save"),
                                tr("%1 ends in a single byte (0x%2) that is not part of a UTF-16 character. "
                                   "Saving leaves it out.\n\nSave anyway?")
                                    .arg(displayName())
                                    .arg(m_oddByte, 2, 16, QLatin1Char('0')),
                                QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel)
               != QMessageBox::Save)
        return false;

    if (!isReadOnly()) {
        const bool strip = Prefs::flag(QStringLiteral("files.stripTrailing"));
        const bool newline = Prefs::flag(QStringLiteral("files.ensureNewline"));
        if (strip || newline) {
            m_active->send(SCI_BEGINUNDOACTION);
            if (strip)
                EditorCommands::stripTrailingBlanksAll(m_active);
            if (newline)
                EditorCommands::ensureFinalNewline(m_active);
            m_active->send(SCI_ENDUNDOACTION);
        }
    }

    QString error;
    if (!saveTo(m_path, &error) && QFileInfo::exists(m_path) && !QFileInfo(m_path).isWritable()) {
        // PN: the file is write-protected on disk; offer another location or
        // removing the protection.
        QMessageBox box(QMessageBox::Warning, tr("Save"),
                        tr("The file \"%1\" could not be saved because it is write-protected.\n\n"
                           "You can either save in a different location or PN-Qt can attempt to remove the "
                           "protection and overwrite the file in its current location.")
                            .arg(QDir::toNativeSeparators(m_path)),
                        QMessageBox::NoButton, this);
        box.setObjectName(QStringLiteral("dialog.saveReadOnly"));
        QPushButton *saveAsButton = box.addButton(tr("Save &As..."), QMessageBox::AcceptRole);
        QPushButton *overwrite = box.addButton(tr("&Overwrite"), QMessageBox::DestructiveRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(saveAsButton);
        box.exec();
        if (box.clickedButton() == saveAsButton)
            return saveAs();
        if (box.clickedButton() != overwrite)
            return false;
        QFile::setPermissions(m_path, QFile::permissions(m_path) | QFileDevice::WriteOwner | QFileDevice::WriteUser);
        error.clear();
        if (saveTo(m_path, &error)) {
            m_diskWritable = 1;
            return true;
        }
        if (QMessageBox::question(this, tr("Save"),
                                  tr("PN-Qt could not remove the write protection from \"%1\".\n\n"
                                     "Would you like to save with a different name?")
                                      .arg(QDir::toNativeSeparators(m_path)))
            == QMessageBox::Yes)
            return saveAs();
        return false;
    }
    if (!error.isEmpty()) {
        QMessageBox::critical(this, tr("Save"),
                              tr("Could not save %1:\n%2").arg(QDir::toNativeSeparators(m_path), error));
        return false;
    }
    return true;
}

bool EditorChild::saveAs()
{
    const QString start = isUntitled() ? QString() : m_path;
    const FileDialogs::SaveResult r = FileDialogs::saveAs(this, start);
    if (r.path.isEmpty())
        return false;
    if (r.eol && *r.eol != m_eol)
        setEol(*r.eol, true);   // PN: "Ensure ... Format" converts the line ends
    if (m_follow) {
        // A copy of what is shown; the window keeps following its file.
        QString error;
        if (!saveTo(r.path, &error)) {
            QMessageBox::critical(this, tr("Save"),
                                  tr("Could not save %1:\n%2").arg(QDir::toNativeSeparators(r.path), error));
            return false;
        }
        return true;
    }
    const QString old = m_path;
    m_path = r.path;
    if (save())
        return true;
    m_path = old;
    return false;
}

QString EditorChild::displayName() const
{
    return isUntitled() ? tr("<new %1>").arg(m_untitledNumber) : QFileInfo(m_path).fileName();
}

bool EditorChild::isModified() const
{
    if (m_pendingLoad)
        return m_pendingModified;
    return m_active->send(SCI_GETMODIFY) != 0;
}

void EditorChild::setPendingLoad(std::function<void(EditorChild *)> load, bool modified)
{
    m_pendingLoad = std::move(load);
    m_pendingModified = modified;
    updateTitle();
    emit stateChanged();
}

void EditorChild::ensureLoaded()
{
    if (!m_pendingLoad)
        return;
    const auto load = std::move(m_pendingLoad);
    m_pendingLoad = nullptr;
    load(this);
    updateTitle();
    emit stateChanged();
}

void EditorChild::setEncoding(TextFile::Encoding enc)
{
    if (enc == m_encoding)
        return;
    m_encoding = enc;
    if (m_chosenEncoding)
        m_chosenEncoding = enc;   // what the file will be in from the next save on
    // The file on disk no longer matches: modified, so Save and Save All
    // write it (and closing asks).
    m_active->send(SCI_SETUNDOSAVEPOINT, -1);
    updateTitle();
    emit stateChanged();
}

int EditorChild::tabWidth()
{
    return int(editor()->send(SCI_GETTABWIDTH));
}

void EditorChild::setTabWidth(int width)
{
    for (ScintillaEditBase *sci : m_views)
        sci->send(SCI_SETTABWIDTH, qBound(1, width, 64));
    emit stateChanged();
}

int EditorChild::caretLine() const
{
    return int(m_active->send(SCI_LINEFROMPOSITION, m_active->send(SCI_GETCURRENTPOS))) + 1;
}

int EditorChild::caretColumn() const
{
    return int(m_active->send(SCI_GETCOLUMN, m_active->send(SCI_GETCURRENTPOS))) + 1;
}

bool EditorChild::maybeSave()
{
    if (!isModified())
        return true;
    const auto answer = QMessageBox::question(
        this, tr("Programmer's Notepad"), tr("Do you want to save the changes to %1?").arg(displayName()),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
    if (answer == QMessageBox::Cancel)
        return false;
    if (answer == QMessageBox::No)
        return true;
    return save();
}

void EditorChild::updateTitle()
{
    QString title = !isUntitled() && Prefs::flag(QStringLiteral("general.fullPath"))
                        ? QDir::toNativeSeparators(m_path)
                        : displayName();
    const bool readOnly = !m_missing && m_active && !m_pendingLoad && m_active->send(SCI_GETREADONLY);
    if (m_missing)
        title += tr(" [not found]");
    else if (readOnly)
        title += tr(" [read-only]");
    // The tab shows a lock instead of the text (DocumentTabBar).
    setProperty("pnqtReadOnly", readOnly);
    setProperty("pnqtReadOnlySuffix", tr(" [read-only]"));
    if (isModified())
        title += QStringLiteral(" *");
    setWindowTitle(title);
    setWindowFilePath(m_path);
    setToolTip(isUntitled() ? displayName() : QDir::toNativeSeparators(m_path));
}

void EditorChild::closeEvent(QCloseEvent *event)
{
    if (m_skipSavePrompt || maybeSave()) {
        stopOverlay();
        QMdiSubWindow::closeEvent(event);
    }   // detaches from the MDI area
    else
        event->ignore();
}

// ------------------------------------------------------------ Session state

namespace {

QString encodingKey(TextFile::Encoding e)
{
    switch (e) {
    case TextFile::Encoding::Ansi:    return QStringLiteral("ansi");
    case TextFile::Encoding::Utf8Bom: return QStringLiteral("utf8bom");
    case TextFile::Encoding::Utf16BE: return QStringLiteral("utf16be");
    case TextFile::Encoding::Utf16LE: return QStringLiteral("utf16le");
    case TextFile::Encoding::Utf8:    break;
    }
    return QStringLiteral("utf8");
}

QString eolKey(TextFile::Eol e)
{
    switch (e) {
    case TextFile::Eol::CrLf: return QStringLiteral("crlf");
    case TextFile::Eol::Cr:   return QStringLiteral("cr");
    case TextFile::Eol::Lf:   break;
    }
    return QStringLiteral("lf");
}

QJsonObject viewState(ScintillaEditBase *sci)
{
    QJsonObject v;
    QJsonArray sels;
    if (sci->send(SCI_SELECTIONISRECTANGLE)) {
        v.insert(QStringLiteral("rectangular"),
                 QJsonObject{{QStringLiteral("caret"), double(sci->send(SCI_GETRECTANGULARSELECTIONCARET))},
                             {QStringLiteral("anchor"), double(sci->send(SCI_GETRECTANGULARSELECTIONANCHOR))},
                             {QStringLiteral("caretVirtual"), double(sci->send(SCI_GETRECTANGULARSELECTIONCARETVIRTUALSPACE))},
                             {QStringLiteral("anchorVirtual"), double(sci->send(SCI_GETRECTANGULARSELECTIONANCHORVIRTUALSPACE))}});
    } else {
        const sptr_t n = sci->send(SCI_GETSELECTIONS);
        for (sptr_t i = 0; i < n; ++i)
            sels.append(QJsonObject{{QStringLiteral("caret"), double(sci->send(SCI_GETSELECTIONNCARET, i))},
                                    {QStringLiteral("anchor"), double(sci->send(SCI_GETSELECTIONNANCHOR, i))}});
        v.insert(QStringLiteral("selections"), sels);
        v.insert(QStringLiteral("main"), double(sci->send(SCI_GETMAINSELECTION)));
    }
    v.insert(QStringLiteral("firstLine"), double(sci->send(SCI_DOCLINEFROMVISIBLE, sci->send(SCI_GETFIRSTVISIBLELINE))));
    v.insert(QStringLiteral("xOffset"), double(sci->send(SCI_GETXOFFSET)));
    v.insert(QStringLiteral("zoom"), double(sci->send(SCI_GETZOOM)));
    return v;
}

void applyViewState(ScintillaEditBase *sci, const QJsonObject &v)
{
    const sptr_t length = sci->send(SCI_GETLENGTH);
    auto pos = [length](const QJsonValue &x) { return qBound<sptr_t>(0, sptr_t(x.toDouble()), length); };
    sci->send(SCI_SETZOOM, v.value(QStringLiteral("zoom")).toInt());
    const QJsonObject rect = v.value(QStringLiteral("rectangular")).toObject();
    if (!rect.isEmpty()) {
        sci->send(SCI_SETRECTANGULARSELECTIONANCHOR, pos(rect.value(QStringLiteral("anchor"))));
        sci->send(SCI_SETRECTANGULARSELECTIONCARET, pos(rect.value(QStringLiteral("caret"))));
        sci->send(SCI_SETRECTANGULARSELECTIONANCHORVIRTUALSPACE, rect.value(QStringLiteral("anchorVirtual")).toInt());
        sci->send(SCI_SETRECTANGULARSELECTIONCARETVIRTUALSPACE, rect.value(QStringLiteral("caretVirtual")).toInt());
    } else {
        const QJsonArray sels = v.value(QStringLiteral("selections")).toArray();
        for (int i = 0; i < sels.size(); ++i) {
            const QJsonObject s = sels[i].toObject();
            const sptr_t caret = pos(s.value(QStringLiteral("caret"))), anchor = pos(s.value(QStringLiteral("anchor")));
            sci->send(i == 0 ? SCI_SETSELECTION : SCI_ADDSELECTION, caret, anchor);
        }
        if (sels.size() > 1)
            sci->send(SCI_SETMAINSELECTION, qBound(0, v.value(QStringLiteral("main")).toInt(), int(sels.size()) - 1));
    }
    const sptr_t line = qBound<sptr_t>(0, sptr_t(v.value(QStringLiteral("firstLine")).toDouble()), sci->send(SCI_GETLINECOUNT) - 1);
    sci->send(SCI_SETFIRSTVISIBLELINE, sci->send(SCI_VISIBLEFROMDOCLINE, line));
    sci->send(SCI_SETXOFFSET, v.value(QStringLiteral("xOffset")).toInt());
}

} // namespace

void EditorChild::setUntitledNumber(int n)
{
    m_untitledNumber = n;
    s_untitledCounter = std::max(s_untitledCounter, n);
    updateTitle();
    emit stateChanged();
}

QJsonObject EditorChild::sessionState() const
{
    // Only for loaded documents (the session keeps a pending one's state).
    ScintillaEditBase *sci = m_views.first();
    QJsonObject j;
    j.insert(QStringLiteral("scheme"), m_schemeName);
    j.insert(QStringLiteral("encoding"), encodingKey(m_encoding));
    j.insert(QStringLiteral("eol"), eolKey(m_eol));
    j.insert(QStringLiteral("readOnly"), m_active->send(SCI_GETREADONLY) != 0);
    j.insert(QStringLiteral("useTabs"), m_active->send(SCI_GETUSETABS) != 0);
    j.insert(QStringLiteral("view"), QJsonObject{{QStringLiteral("lineNumbers"), m_viewOptions.lineNumbers},
                                                 {QStringLiteral("whitespace"), m_viewOptions.whitespace},
                                                 {QStringLiteral("eolMarkers"), m_viewOptions.eolMarkers},
                                                 {QStringLiteral("wordWrap"), m_viewOptions.wordWrap},
                                                 {QStringLiteral("highlighting"), m_viewOptions.highlighting}});
    j.insert(QStringLiteral("minimap"), m_minimap);
    if (m_byteView)
        j.insert(QStringLiteral("byteView"), true);
    j.insert(QStringLiteral("transparency"), m_transparency);
    if (m_follow)
        j.insert(QStringLiteral("follow"), true);
    j.insert(QStringLiteral("individualOutput"), m_output && m_output->isVisibleTo(this));
    QJsonArray views;
    for (ScintillaEditBase *v : m_views)
        views.append(viewState(v));
    j.insert(QStringLiteral("views"), views);
    j.insert(QStringLiteral("activeView"), int(m_views.indexOf(m_active)));
    if (m_views.size() > 1) {
        j.insert(QStringLiteral("split"), m_splitter->orientation() == Qt::Vertical ? QStringLiteral("horizontal")
                                                                                 : QStringLiteral("vertical"));
        QJsonArray sizes;
        for (int s : m_splitter->sizes())
            sizes.append(s);
        j.insert(QStringLiteral("splitSizes"), sizes);
        j.insert(QStringLiteral("splitLayout"), splitLayout(m_splitter));   // nested splits (PN)
    }
    // Folds: the contracted fold headers. Bookmarks: plain and numbered.
    QJsonArray folds;
    const sptr_t lines = sci->send(SCI_GETLINECOUNT);
    for (sptr_t l = 0; l < lines; ++l)
        if ((sci->send(SCI_GETFOLDLEVEL, l) & SC_FOLDLEVELHEADERFLAG) && !sci->send(SCI_GETFOLDEXPANDED, l))
            folds.append(double(l));
    if (!folds.isEmpty())
        j.insert(QStringLiteral("folds"), folds);
    QJsonArray marks;
    for (sptr_t l = sci->send(SCI_MARKERNEXT, 0, 1 << EditorCommands::kBookmarkMarker); l >= 0;
         l = sci->send(SCI_MARKERNEXT, l + 1, 1 << EditorCommands::kBookmarkMarker))
        marks.append(double(l));
    if (!marks.isEmpty())
        j.insert(QStringLiteral("bookmarks"), marks);
    QJsonObject numbered;
    for (int n = 0; n < 10; ++n) {
        const sptr_t l = sci->send(SCI_MARKERNEXT, 0, 1 << (EditorCommands::kNumberedBookmarkFirst + n));
        if (l >= 0)
            numbered.insert(QString::number(n), double(l));
    }
    if (!numbered.isEmpty())
        j.insert(QStringLiteral("numberedBookmarks"), numbered);
    return j;
}

void EditorChild::applySessionState(const QJsonObject &j)
{
    const QString scheme = j.value(QStringLiteral("scheme")).toString();
    if (!scheme.isEmpty() && SchemeRegistry::instance().scheme(scheme))
        setScheme(scheme);
    if (j.contains(QStringLiteral("encoding")))
        m_encoding = TextFile::encodingFromName(j.value(QStringLiteral("encoding")).toString());
    if (j.contains(QStringLiteral("eol"))) {
        m_eol = TextFile::eolFromName(j.value(QStringLiteral("eol")).toString());
        for (ScintillaEditBase *v : m_views)
            v->send(SCI_SETEOLMODE, toSciEol(m_eol));
    }
    if (j.contains(QStringLiteral("useTabs")))
        setUseTabs(j.value(QStringLiteral("useTabs")).toBool());
    const QJsonObject vo = j.value(QStringLiteral("view")).toObject();
    if (!vo.isEmpty()) {
        ViewOptions o = m_viewOptions;
        o.lineNumbers = vo.value(QStringLiteral("lineNumbers")).toBool(o.lineNumbers);
        o.whitespace = vo.value(QStringLiteral("whitespace")).toBool(o.whitespace);
        o.eolMarkers = vo.value(QStringLiteral("eolMarkers")).toBool(o.eolMarkers);
        o.wordWrap = vo.value(QStringLiteral("wordWrap")).toBool(o.wordWrap);
        o.highlighting = vo.value(QStringLiteral("highlighting")).toBool(o.highlighting);
        setViewOptions(o);
    }
    if (j.contains(QStringLiteral("minimap")))
        setMinimapVisible(j.value(QStringLiteral("minimap")).toBool());
    if (j.value(QStringLiteral("byteView")).toBool())
        setByteViewVisible(true);
    if (j.contains(QStringLiteral("transparency")))
        setTransparency(j.value(QStringLiteral("transparency")).toInt());
    if (j.value(QStringLiteral("individualOutput")).toBool())
        setIndividualOutputVisible(true);
    if (j.value(QStringLiteral("follow")).toBool() && !isUntitled())
        QTimer::singleShot(0, this, [this] {
            if (!m_follow && !isModified())
                setFollowing(true);
        });

    ScintillaEditBase *sci = m_views.first();
    const sptr_t lines = sci->send(SCI_GETLINECOUNT);
    for (const QJsonValue &l : j.value(QStringLiteral("bookmarks")).toArray())
        if (sptr_t(l.toDouble()) < lines)
            sci->send(SCI_MARKERADD, sptr_t(l.toDouble()), EditorCommands::kBookmarkMarker);
    const QJsonObject numbered = j.value(QStringLiteral("numberedBookmarks")).toObject();
    for (auto it = numbered.begin(); it != numbered.end(); ++it) {
        const int n = it.key().toInt();
        const sptr_t l = sptr_t(it.value().toDouble());
        if (n >= 0 && n < 10 && l < lines)
            sci->send(SCI_MARKERADD, l, EditorCommands::kNumberedBookmarkFirst + n);
    }
    const QJsonArray folds = j.value(QStringLiteral("folds")).toArray();
    if (!folds.isEmpty()) {
        sci->send(SCI_COLOURISE, 0, -1);   // fold levels come from the lexer
        for (const QJsonValue &l : folds)
            if (sptr_t(l.toDouble()) < lines)
                sci->send(SCI_FOLDLINE, sptr_t(l.toDouble()), SC_FOLDACTION_CONTRACT);
    }

    const QJsonArray views = j.value(QStringLiteral("views")).toArray();
    const QString split = j.value(QStringLiteral("split")).toString();
    if (views.size() > 1 && j.contains(QStringLiteral("splitLayout")) && m_views.size() == 1) {
        QHash<int, ScintillaEditBase *> byIndex;
        buildSplit(j.value(QStringLiteral("splitLayout")).toObject(), m_splitter, &byIndex);
        QList<ScintillaEditBase *> ordered;
        for (int i = 0; i < views.size(); ++i)
            if (ScintillaEditBase *v = byIndex.value(i))
                ordered << v;
        for (ScintillaEditBase *v : std::as_const(m_views))
            if (!ordered.contains(v))
                ordered << v;
        m_views = ordered;
    } else if (views.size() > 1 && !split.isEmpty() && m_views.size() == 1) {
        this->split(split == QLatin1String("horizontal") ? Qt::Horizontal : Qt::Vertical);
        QList<int> sizes;
        for (const QJsonValue &s : j.value(QStringLiteral("splitSizes")).toArray())
            sizes << s.toInt();
        if (sizes.size() == m_splitter->count())
            m_splitter->setSizes(sizes);
    }
    for (int i = 0; i < views.size() && i < m_views.size(); ++i)
        applyViewState(m_views[i], views[i].toObject());
    const int active = j.value(QStringLiteral("activeView")).toInt();
    if (active >= 0 && active < m_views.size())
        setActiveView(m_views[active]);
    // Read-only last: the steps above may need to write (folds don't, but
    // a future one might).
    if (j.contains(QStringLiteral("readOnly")))
        setReadOnly(j.value(QStringLiteral("readOnly")).toBool());
    updateTitle();
    emit stateChanged();
}

EditorChild::DiskState EditorChild::diskStateOf(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray raw = f.readAll();
    return {raw.size(), QFileInfo(path).lastModified().toMSecsSinceEpoch(),
            QCryptographicHash::hash(raw, QCryptographicHash::Sha1).toHex()};
}

namespace {
// From this size on, the checksum is computed in the background (SHA-1 does
// about 350 MB/s): the window doesn't wait for it.
constexpr qint64 kChecksumInBackground = 4 * 1024 * 1024;
} // namespace

void EditorChild::rememberDiskState(const QByteArray &bytes)
{
    m_checksum = {};   // an older one still running is not wanted any more
    m_diskState = {bytes.size(), QFileInfo(m_path).lastModified().toMSecsSinceEpoch(), {}};
    if (bytes.size() < kChecksumInBackground) {
        m_diskState.sha1 = QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex();
        return;
    }
    // The bytes are shared with the thread, not copied, and kept until it is
    // done; nothing changes them.
    auto promise = std::make_shared<std::promise<QByteArray>>();
    m_checksum = promise->get_future().share();
    QThreadPool::globalInstance()->start([promise, bytes] {
        promise->set_value(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex());
    });
}

void EditorChild::takeChecksum() const
{
    if (!m_checksum.valid())
        return;
    m_diskState.sha1 = m_checksum.get();
    m_checksum = {};
}

bool EditorChild::changedOnDisk(const QString &path, const DiskState &base)
{
    const QFileInfo fi(path);
    if (!fi.exists() || fi.size() != base.size)
        return true;
    if (fi.lastModified().toMSecsSinceEpoch() == base.mtime)
        return false;
    return base.sha1.isEmpty() || diskStateOf(path).sha1 != base.sha1;
}

void EditorChild::restoreUnsavedText(const QByteArray &utf8)
{
    ScintillaEditBase *sci = m_views.first();
    const bool ro = sci->send(SCI_GETREADONLY) != 0;
    sci->send(SCI_SETREADONLY, 0);
    // Byte-exact (NUL bytes too), one undo step back to what was loaded.
    sci->send(SCI_BEGINUNDOACTION);
    sci->send(SCI_CLEARALL);
    SciUtil::addText(sci, utf8);
    sci->send(SCI_ENDUNDOACTION);
    sci->send(SCI_SETREADONLY, ro);
    for (ScintillaEditBase *v : m_views)
        v->send(SCI_GOTOPOS, 0);
    updateTitle();
    emit stateChanged();
}

// ------------------------------------------------------------ Mini toolbar

CommandBar *EditorChild::commandBar()
{
    if (!m_commandBar) {
        m_commandBar = new CommandBar(m_box);
        m_commandBar->hide();
        // Between the text and the mini toolbar, as in PN.
        static_cast<QVBoxLayout *>(m_box->layout())->insertWidget(m_box->layout()->indexOf(m_miniBar), m_commandBar);
        connect(m_commandBar, &CommandBar::submitted, this, [this](const QString &line) {
            emit commandLineEntered(line);
        });
        connect(m_commandBar, &CommandBar::dismissed, this, [this] {
            if (!Prefs::flag(QStringLiteral("interface.commandBar")))
                m_commandBar->hide();
            if (m_active)
                m_active->setFocus();
        });
    }
    return m_commandBar;
}

void EditorChild::activateCommandBar()
{
    if (isMinimized())
        showNormal();
    commandBar()->activate();
}

void EditorChild::updateMiniToolBar()
{
    if (!m_miniBar || !m_active)
        return;
    m_miniBar->setChecked(QStringLiteral("view.syntaxHighlighting"), m_viewOptions.highlighting);
    m_miniBar->setChecked(QStringLiteral("view.wordWrap"), m_viewOptions.wordWrap);
    m_miniBar->setChecked(QStringLiteral("view.lineNumbers"), m_viewOptions.lineNumbers);
    m_miniBar->setChecked(QStringLiteral("view.whitespace"), m_viewOptions.whitespace);
    m_miniBar->setChecked(QStringLiteral("view.eolMarkers"), m_viewOptions.eolMarkers);
    m_miniBar->setChecked(QStringLiteral("view.minimap"), m_minimap);
    if (!m_pendingLoad)   // reading it would load a restored document
        m_miniBar->setChecked(QStringLiteral("file.writeProtect"), m_active->send(SCI_GETREADONLY) != 0);
}

// ------------------------------------------------------------ Info bar

void EditorChild::showInfoBar(const QString &text, const QList<InfoAction> &actions)
{
    hideInfoBar();
    auto *bar = new QFrame(m_box);
    bar->setObjectName(QStringLiteral("editor.infoBar"));
    bar->setFrameShape(QFrame::StyledPanel);
    bar->setAutoFillBackground(true);
    QPalette pal = bar->palette();
    const bool night = palette().color(QPalette::Window).lightness() < 128;
    pal.setColor(QPalette::Window, night ? QColor(0x5a, 0x4a, 0x1e) : QColor(0xff, 0xf3, 0xc4));
    pal.setColor(QPalette::WindowText, night ? QColor(0xf5, 0xe6, 0xb8) : QColor(0x4a, 0x3a, 0x08));
    bar->setPalette(pal);
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(8, 4, 4, 4);
    auto *icon = new QLabel(bar);
    icon->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxWarning).pixmap(16, 16));
    layout->addWidget(icon);
    auto *label = new QLabel(text, bar);
    label->setObjectName(QStringLiteral("editor.infoBar.text"));
    label->setWordWrap(true);
    layout->addWidget(label, 1);
    for (const InfoAction &a : actions) {
        auto *b = new QPushButton(a.text, bar);
        b->setToolTip(a.toolTip);
        const auto run = a.run;
        connect(b, &QPushButton::clicked, this, [run] { run(); });
        layout->addWidget(b);
    }
    auto *close = new QToolButton(bar);
    close->setAutoRaise(true);
    close->setText(QStringLiteral("\u2715"));
    close->setToolTip(tr("Hide this message"));
    connect(close, &QToolButton::clicked, this, &EditorChild::hideInfoBar);
    layout->addWidget(close);
    static_cast<QVBoxLayout *>(m_box->layout())->insertWidget(0, bar);
    m_infoBar = bar;
}

void EditorChild::hideInfoBar()
{
    if (m_infoBar) {
        m_infoBar->hide();
        m_infoBar->deleteLater();
        m_infoBar = nullptr;
    }
}

bool EditorChild::infoBarVisible() const
{
    return m_infoBar != nullptr;
}

QString EditorChild::infoBarText() const
{
    auto *label = m_infoBar ? m_infoBar->findChild<QLabel *>(QStringLiteral("editor.infoBar.text")) : nullptr;
    return label ? label->text() : QString();
}

void EditorChild::checkDisk(bool mayAsk)
{
    if (m_follow || m_checkingDisk || m_pendingLoad || isUntitled() || m_missing || m_ignoreDiskChanges
        || !m_diskState.isValid() || infoBarVisible())
        return;
    const QString shown = QDir::toNativeSeparators(m_path);
    const QFileInfo fi(m_path);
    if (!fi.exists()) {
        if (!m_missingNoticed) {
            m_missingNoticed = true;
            m_active->send(SCI_SETUNDOSAVEPOINT, -1);   // modified: saving brings it back
            updateTitle();
            emit stateChanged();
            emit statusMessage(tr("Warning: the file %1 does not exist any more.").arg(shown));
        }
        return;
    }
    m_missingNoticed = false;
    const int writable = fi.isWritable() ? 1 : 0;
    if (m_diskWritable >= 0 && writable != m_diskWritable && !Prefs::flag(QStringLiteral("general.editReadOnly")))
        setReadOnly(!writable);
    m_diskWritable = writable;
    if (fi.size() == m_diskState.size && fi.lastModified().toMSecsSinceEpoch() == m_diskState.mtime)
        return;
    // Another size is another text: the file is read for its checksum only
    // when the size stayed (a growing log would be read on every check).
    const bool sameSize = fi.size() == m_diskState.size;
    if (sameSize)
        takeChecksum();   // a large file's, if it is still being computed
    const DiskState now = sameSize ? diskStateOf(m_path)
                                   : DiskState{fi.size(), fi.lastModified().toMSecsSinceEpoch(), {}};
    if (!now.isValid())
        return;
    const bool sameText = !now.sha1.isEmpty() && now.sha1 == m_diskState.sha1;
    const DiskState before = m_diskState;
    const std::shared_future<QByteArray> beforeChecksum = m_checksum;
    m_checksum = {};
    m_diskState = now;   // asked once per change
    if (sameText)        // only touched
        return;
    // Option: documents without unsaved changes reload without asking.
    bool reload = !isModified() && Prefs::flag(QStringLiteral("general.autoReload"));
    if (!reload && !mayAsk) {
        // In the background: asked when the window is activated.
        m_diskState = before;
        m_checksum = beforeChecksum;
        return;
    }
    if (!reload) {
        m_checkingDisk = true;
        // Only warn about losing changes when there are unsaved ones.
        QMessageBox box(QMessageBox::Warning, tr("File Changed"),
                        (isModified() ? tr("%1\n\nThe file has been changed by another program. "
                                           "Reload it and lose your unsaved changes?")
                                      : tr("%1\n\nThe file has been changed by another program. Reload it?"))
                            .arg(shown),
                        QMessageBox::Yes | QMessageBox::No, this);
        box.setObjectName(QStringLiteral("dialog.fileChanged"));
        box.setDefaultButton(QMessageBox::Yes);
        box.setEscapeButton(QMessageBox::No);
        box.setCheckBox(new QCheckBox(tr("Do not check for updates to this file"), &box));
        QPushButton *compare = box.addButton(tr("&Compare"), QMessageBox::ActionRole);
        compare->setObjectName(QStringLiteral("fileChanged.compare"));
        compare->setToolTip(tr("Show the file on disk and your text side by side first; "
                               "the question comes back when you return to this window"));
        const int answer = box.exec();
        m_ignoreDiskChanges = box.checkBox()->isChecked();
        m_checkingDisk = false;
        if (box.clickedButton() == compare) {
            // Not answered yet: ask again the next time the window is checked.
            m_diskState = before;
            m_checksum = beforeChecksum;
            emit compareWithDiskRequested();
            return;
        }
        reload = answer == QMessageBox::Yes;
    }
    if (reload) {
        // Unlike PN's revert, one undo step (undo brings the old text back);
        // only the changed lines are replaced, so the caret, scroll
        // position, folds and bookmarks stay, and the changed lines fade.
        QString error;
        if (!loadDiskVersion(&error))
            emit statusMessage(tr("Could not reload %1: %2").arg(shown, error));
    } else {
        // PN: keep the text, it now differs from the file.
        m_active->send(SCI_SETUNDOSAVEPOINT, -1);
        updateTitle();
        emit stateChanged();
    }
}

bool EditorChild::loadDiskVersion(QString *error)
{
    if (isUntitled()) {
        if (error)
            *error = tr("The document has no file");
        return false;
    }
    QByteArray raw;
    QString why;
    if (!readWhole(m_path, &raw, &why)) {
        if (error)
            *error = why;
        return false;
    }
    const TextFile::Decoded d = m_chosenEncoding ? TextFile::decodeAs(raw, *m_chosenEncoding, m_eol)
                                                 : TextFile::decode(raw, m_eol);
    rememberDiskState(raw);   // a large file's checksum runs while the lines are compared
    m_encoding = d.encoding;
    m_oddByte = d.oddByte;
    m_eol = d.eol;
    for (ScintillaEditBase *v : m_views)
        v->send(SCI_SETEOLMODE, toSciEol(m_eol));
    const QByteArray before = EditorCommands::text(m_active);
    // One undo step that changes only the lines that differ.
    const Fade::Changes changes = Fade::replaceText(m_views, d.utf8);
    m_active->send(SCI_SETSAVEPOINT);
    if (changes.hunks)
        emit reloaded(before, changes.hunks, changes.added, changes.removed);
    updateTitle();
    emit stateChanged();
    return true;
}

void EditorChild::setFollowing(bool on)
{
    if (on == isFollowing() || (on && isUntitled()))
        return;
    ensureLoaded();
    if (on) {
        m_readOnlyBeforeFollow = isReadOnly();
        hideInfoBar();
        // A followed file is mostly a log: plain text gets the Log scheme.
        if (m_schemeName == SchemeRegistry::instance().plainText()->name && SchemeRegistry::instance().scheme(QStringLiteral("log")))
            setScheme(QStringLiteral("log"));
        m_follow = new FollowSession(this);
        connect(m_follow, &FollowSession::stateChanged, this, &EditorChild::stateChanged);
    } else {
        FollowSession *f = std::exchange(m_follow, nullptr);
        delete f;
        ScintillaEditBase *sci = m_views.first();
        sci->send(SCI_SETUNDOCOLLECTION, 1);
        // The whole file again, as a normal document (the followed text
        // may lack its start and has separator lines).
        QString error;
        if (!revert(&error))
            emit statusMessage(tr("Could not reload %1: %2").arg(QDir::toNativeSeparators(m_path), error));
        Fade::clear(sci);
        setReadOnly(m_readOnlyBeforeFollow);
        for (ScintillaEditBase *v : m_views)
            v->send(SCI_DOCUMENTEND);
    }
    updateTitle();
    emit stateChanged();
}

QWidget *EditorChild::textArea() const
{
    return m_splitter;
}

void EditorChild::insertTopBar(QWidget *bar)
{
    auto *layout = static_cast<QVBoxLayout *>(m_box->layout());
    layout->insertWidget(m_infoBar ? layout->indexOf(m_infoBar) + 1 : 0, bar);
}

void EditorChild::setMissing(bool on)
{
    m_missing = on;
    setProperty("pnqtMissing", on);
    if (on)
        setReadOnly(true);
    updateTitle();
    emit stateChanged();
}

void EditorChild::paintEvent(QPaintEvent *event)
{
    // Lazy loading: shown (not just a minimized title) -> load after this paint.
    if (m_pendingLoad && !isMinimized())
        QTimer::singleShot(0, this, &EditorChild::ensureLoaded);
    QMdiSubWindow::paintEvent(event);
}
