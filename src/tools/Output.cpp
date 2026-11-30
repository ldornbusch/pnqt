#include "tools/Output.h"

#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <QContextMenuEvent>
#include <QMenu>
#include <QRegularExpression>
#include <QSettings>

namespace Output {

namespace {

struct Builtin {
    QRegularExpression re;
    bool anchored;
};

const QList<Builtin> &builtins()
{
    static const QList<Builtin> list = {
        // rustc / cargo: "  --> src/main.rs:3:5"
        {QRegularExpression(QStringLiteral(R"(^\s*--> (?P<f>.+?):(?P<l>[0-9]+):(?P<c>[0-9]+))")), true},
        // GCC, clang, most Unix tools: "file:line:[col:] message"
        {QRegularExpression(QStringLiteral(R"(^(?P<f>[^\s>][^:]*?|[A-Za-z]:[\\/][^:]*?):(?P<l>[0-9]+):((?P<c>[0-9]+):)? .*)")), true},
        // Microsoft: "file(line[,col]) : message"
        {QRegularExpression(QStringLiteral(R"(^\s*(?P<f>.+)\((?P<l>[0-9]+)(,(?P<c>[0-9]+))?\)\s*: )")), true},
        // Borland: "Error E2451 file line: message"
        {QRegularExpression(QStringLiteral(R"(^(Error|Warning) ((E|W)[0-9]{4} )?(?P<f>.+?) ((?P<c>[0-9]+) )?(?P<l>[0-9]+): .+)")), true},
        // lcc: "Error file: line message"
        {QRegularExpression(QStringLiteral(R"(^(Error|Warning) (?P<f>.+): (?P<l>[0-9]+) .+)")), true},
        // Perl: "... at file line N."
        {QRegularExpression(QStringLiteral(R"(at (?P<f>.+) line (?P<l>[0-9]+))")), false},
        // Python: 'File "x.py", line 3'
        {QRegularExpression(QStringLiteral(R"re(File "(?P<f>.+)", line (?P<l>[0-9]+))re")), false},
    };
    return list;
}

std::optional<ErrorRef> fromMatch(const QRegularExpressionMatch &m)
{
    if (!m.hasMatch())
        return std::nullopt;
    ErrorRef ref;
    ref.file = m.captured(QStringLiteral("f")).trimmed();
    ref.line = m.captured(QStringLiteral("l")).toInt();
    ref.column = m.captured(QStringLiteral("c")).toInt();
    if (ref.file.isEmpty() || ref.line <= 0)
        return std::nullopt;
    return ref;
}

} // namespace

QString patternToRegex(const QString &pattern)
{
    QString re;
    for (int i = 0; i < pattern.size(); ++i) {
        if (pattern.at(i) == QLatin1Char('%') && i + 1 < pattern.size()) {
            const QChar c = pattern.at(i + 1);
            if (c == QLatin1Char('f')) {
                re += QStringLiteral("(?P<f>.+)");
                ++i;
                continue;
            }
            if (c == QLatin1Char('l')) {
                re += QStringLiteral("(?P<l>[0-9]+)");
                ++i;
                continue;
            }
            if (c == QLatin1Char('c')) {
                re += QStringLiteral("(?P<c>[0-9]+)");
                ++i;
                continue;
            }
        }
        re += pattern.at(i);
    }
    return re;
}

std::optional<ErrorRef> parseLine(const QString &line, const QString &customPattern)
{
    if (line.startsWith(QLatin1String("> ")))
        return std::nullopt;   // our own info lines
    if (!customPattern.isEmpty()) {
        const QRegularExpression re(patternToRegex(customPattern));
        if (!re.isValid())
            return std::nullopt;
        return fromMatch(re.match(line));
    }
    for (const Builtin &b : builtins())
        if (auto ref = fromMatch(b.re.match(line)))
            return ref;
    return std::nullopt;
}

} // namespace Output

// ------------------------------------------------------------ OutputView

namespace {
constexpr int kLinkStyle = 1;
constexpr int kInfoStyle = 2;
} // namespace

OutputView::OutputView(QWidget *parent) : ScintillaEditBase(parent)
{
    setObjectName(QStringLiteral("output.view"));
    send(SCI_SETCODEPAGE, SC_CP_UTF8);
    send(SCI_SETMARGINS, 0);
    send(SCI_SETREADONLY, 1);
    send(SCI_SETUNDOCOLLECTION, 0);
    send(SCI_USEPOPUP, SC_POPUP_NEVER);
    send(SCI_SETSCROLLWIDTHTRACKING, 1);
    send(SCI_SETSCROLLWIDTH, 1);
    send(SCI_SETCARETLINEVISIBLE, 0);
    send(SCI_SETHOTSPOTACTIVEUNDERLINE, 1);
    setWordWrap(Settings::ini().value(QStringLiteral("output/wrap"), false).toBool());
    applyTheme();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &OutputView::applyTheme);
    connect(this, &ScintillaEditBase::hotSpotClick, this, [this](Scintilla::Position pos, Scintilla::KeyMod) {
        if (auto ref = errorAt(int(send(SCI_LINEFROMPOSITION, pos))))
            emit errorActivated(*ref);
    });
    connect(this, &ScintillaEditBase::doubleClick, this, [this](Scintilla::Position, Scintilla::Position line) {
        if (auto ref = errorAt(int(line)))
            emit errorActivated(*ref);
    });
}

void OutputView::applyTheme()
{
    const Theme &theme = *ThemeManager::instance().currentTheme();
    StyleApplier::apply(this, *SchemeRegistry::instance().plainText(), theme);
    send(SCI_SETCARETLINEVISIBLE, 0);
    const sptr_t back = send(SCI_STYLEGETBACK, STYLE_DEFAULT);
    const QColor link = theme.editorColor("output_link", theme.dark ? QColor(240, 120, 110) : QColor(200, 30, 30));
    const QColor info = theme.editorColor("output_info", theme.dark ? QColor(140, 140, 150) : QColor(110, 110, 120));
    auto bgr = [](const QColor &c) { return c.red() | (c.green() << 8) | (c.blue() << 16); };
    // The extra styles: default font and background.
    QByteArray font(128, '\0');
    send(SCI_STYLEGETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(font.data()));
    for (int s : {kLinkStyle, kInfoStyle}) {
        send(SCI_STYLESETBACK, s, back);
        send(SCI_STYLESETFONT, s, reinterpret_cast<sptr_t>(font.constData()));
        send(SCI_STYLESETSIZEFRACTIONAL, s, send(SCI_STYLEGETSIZEFRACTIONAL, STYLE_DEFAULT));
    }
    send(SCI_STYLESETFORE, kLinkStyle, bgr(link));
    send(SCI_STYLESETHOTSPOT, kLinkStyle, 1);
    send(SCI_STYLESETFORE, kInfoStyle, bgr(info));
    send(SCI_STYLESETITALIC, kInfoStyle, 1);
}

void OutputView::append(const QString &text, const QString &pattern, const QString &baseDir)
{
    if (text.isEmpty())
        return;
    // Follow the end if it is visible (the user did not scroll up).
    const sptr_t lastVisible = send(SCI_GETFIRSTVISIBLELINE) + send(SCI_LINESONSCREEN);
    const bool follow = send(SCI_VISIBLEFROMDOCLINE, send(SCI_GETLINECOUNT) - 1) <= lastVisible + 1;
    QString normalised = text;
    normalised.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalised.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QByteArray utf8 = normalised.toUtf8();
    send(SCI_SETREADONLY, 0);
    send(SCI_APPENDTEXT, utf8.size(), reinterpret_cast<sptr_t>(utf8.constData()));
    send(SCI_SETREADONLY, 1);
    styleNewLines(pattern, baseDir);
    if (follow) {
        send(SCI_GOTOPOS, send(SCI_GETLENGTH));
        send(SCI_SCROLLTOEND);
    }
}

void OutputView::appendInfo(const QString &line)
{
    const sptr_t lineCount = send(SCI_GETLINECOUNT);
    const sptr_t lastStart = send(SCI_POSITIONFROMLINE, lineCount - 1);
    // Info lines start on a line of their own.
    QString text = line + QLatin1Char('\n');
    if (send(SCI_GETLENGTH) > lastStart)
        text.prepend(QLatin1Char('\n'));
    append(text);
}

void OutputView::styleNewLines(const QString &pattern, const QString &baseDir)
{
    const int lines = int(send(SCI_GETLINECOUNT));
    // The last line is complete only if it is empty (text ended with \n).
    const int complete = lines - 1;
    for (int l = m_styledLines; l < complete; ++l) {
        const sptr_t start = send(SCI_POSITIONFROMLINE, l);
        const sptr_t end = send(SCI_GETLINEENDPOSITION, l);
        const QString text = QString::fromUtf8(
            reinterpret_cast<const char *>(send(SCI_GETRANGEPOINTER, start, end - start)), int(end - start));
        int style = 0;
        if (text.startsWith(QLatin1String("> "))) {
            style = kInfoStyle;
        } else if (auto ref = Output::parseLine(text, pattern)) {
            ref->baseDir = baseDir;
            m_errors.insert(l, *ref);
            style = kLinkStyle;
        }
        send(SCI_STARTSTYLING, start);
        send(SCI_SETSTYLING, end - start, style);
    }
    m_styledLines = std::max(m_styledLines, complete);
}

void OutputView::clear()
{
    send(SCI_SETREADONLY, 0);
    send(SCI_CLEARALL);
    send(SCI_SETREADONLY, 1);
    m_styledLines = 0;
    m_errors.clear();
}

QString OutputView::text() const
{
    const sptr_t len = send(SCI_GETLENGTH);
    return QString::fromUtf8(reinterpret_cast<const char *>(send(SCI_GETRANGEPOINTER, 0, len)), int(len));
}

std::optional<Output::ErrorRef> OutputView::errorAt(int line) const
{
    auto it = m_errors.find(line);
    if (it == m_errors.end())
        return std::nullopt;
    return *it;
}

bool OutputView::wordWrap() const
{
    return send(SCI_GETWRAPMODE) != SC_WRAP_NONE;
}

void OutputView::setWordWrap(bool on)
{
    send(SCI_SETWRAPMODE, on ? SC_WRAP_WORD : SC_WRAP_NONE);
    Settings::ini().setValue(QStringLiteral("output/wrap"), on);
}

void OutputView::contextMenuEvent(QContextMenuEvent *event)
{
    // PN's output context menu (Cut is pointless here: read-only).
    QMenu menu(this);
    QAction *copy = menu.addAction(tr("&Copy"), this, [this] { send(SCI_COPY); });
    copy->setEnabled(send(SCI_GETSELECTIONEMPTY) == 0);
    menu.addAction(tr("Select &All"), this, [this] { send(SCI_SELECTALL); });
    menu.addSeparator();
    QAction *wrap = menu.addAction(tr("&Word Wrap"), this, [this] { setWordWrap(!wordWrap()); });
    wrap->setCheckable(true);
    wrap->setChecked(wordWrap());
    menu.addAction(tr("C&lear"), this, &OutputView::clear);
    menu.addSeparator();
    menu.addAction(tr("&Hide"), this, &OutputView::hideRequested);
    menu.exec(event->globalPos());
}

// ------------------------------------------------------------ OutputPane

OutputPane::OutputPane(QWidget *parent) : QDockWidget(tr("Output"), parent), m_view(new OutputView(this))
{
    setObjectName(QStringLiteral("dock.output"));
    setWidget(m_view);
    connect(m_view, &OutputView::hideRequested, this, &QWidget::hide);
}
