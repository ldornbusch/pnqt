#include "mcp/McpTools.h"

#include "editor/SciUtil.h"
#include "app/Translation.h"
#include "help/HelpIndex.h"

#include "app/MainWindow.h"
#include "editor/ByteView.h"
#include "editor/CharInfo.h"
#include "editor/EditorChild.h"
#include "editor/Fade.h"
#include "editor/TextFile.h"
#include "features/FileSearch.h"
#include "features/LineDiff.h"
#include "features/Tags.h"
#include "guidance/Guidance.h"
#include "mcp/McpServer.h"
#include "session/SessionManager.h"
#include "session/SessionStore.h"
#include "prefs/Registry.h"
#include "projects/Project.h"
#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"
#include "tools/Output.h"
#include "tools/Tool.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QPointer>

namespace Mcp {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("Mcp", text);
}

QString optionType(Prefs::Type t)
{
    switch (t) {
    case Prefs::Type::Bool:
        return QStringLiteral("boolean");
    case Prefs::Type::Int:
        return QStringLiteral("integer");
    case Prefs::Type::String:
        return QStringLiteral("string");
    case Prefs::Type::Choice:
        return QStringLiteral("choice");
    }
    return QString();
}

QJsonObject describeOption(const Prefs::Option &o)
{
    auto &reg = Prefs::Registry::instance();
    QJsonObject j{{QStringLiteral("id"), o.id},
                  {QStringLiteral("label"), o.plainLabel()},
                  {QStringLiteral("type"), optionType(o.type)},
                  {QStringLiteral("value"), QJsonValue::fromVariant(reg.value(o.id))},
                  {QStringLiteral("default"), QJsonValue::fromVariant(o.def)},
                  {QStringLiteral("page"), o.page}};
    if (const Prefs::Page *p = reg.page(o.page))
        j.insert(QStringLiteral("pageTitle"), p->title);
    if (!o.group.isEmpty())
        j.insert(QStringLiteral("group"), QString(o.group).remove(QLatin1Char('&')));
    if (!o.help.isEmpty())
        j.insert(QStringLiteral("help"), o.help);
    if (o.type == Prefs::Type::Int) {
        j.insert(QStringLiteral("min"), o.min);
        j.insert(QStringLiteral("max"), o.max);
    }
    if (o.type == Prefs::Type::Choice) {
        QJsonArray choices;
        for (const Prefs::Choice &c : o.allChoices())
            choices.append(QJsonObject{{QStringLiteral("value"), QJsonValue::fromVariant(c.value)},
                                       {QStringLiteral("label"), QString(c.label).remove(QLatin1Char('&'))}});
        j.insert(QStringLiteral("choices"), choices);
    }
    if (!o.unavailable.isEmpty())
        j.insert(QStringLiteral("unavailable"), o.unavailable);
    return j;
}

QJsonObject describeNode(Projects::Node *n, int depth)
{
    static const char *kinds[] = {"project", "folder", "magicFolder", "file"};
    QJsonObject j{{QStringLiteral("type"), QString::fromLatin1(kinds[n->kind])},
                  {QStringLiteral("name"), n->displayName()}};
    if (!n->path.isEmpty())
        j.insert(QStringLiteral("path"), QDir::toNativeSeparators(n->path));
    if (n->kind == Projects::Node::MagicFolderNode && !n->filter.isEmpty())
        j.insert(QStringLiteral("filter"), n->filter);
    if (n->isFolder()) {
        if (n->kind == Projects::Node::MagicFolderNode && !n->scanned)
            Projects::scan(n);
        if (depth <= 0) {
            j.insert(QStringLiteral("children"), int(n->children.size()));
        } else {
            QJsonArray children;
            for (const auto &c : n->children)
                children.append(describeNode(c.get(), depth - 1));
            j.insert(QStringLiteral("children"), children);
        }
    }
    return j;
}

// The most a read tool takes from one file.
constexpr qint64 kMaxFileBytes = 64 * 1024 * 1024;

// Lines of a document or file for the diff tool.
bool sideLines(MainWindow *w, const QJsonValue &v, QList<QByteArray> *lines, QString *name, QString *error)
{
    QByteArray text;
    if (v.isDouble() || (v.isString() && !QFileInfo::exists(v.toString()))) {
        EditorChild *e = findDocument(w, v, error);
        if (!e)
            return false;
        text = documentText(e->editor());
        *name = e->isUntitled() ? e->displayName() : e->filePath();
    } else {
        const QString path = v.toString();
        bool ok = false;
        // An open document wins: its text as edited.
        for (EditorChild *e : w->editors())
            if (!e->isUntitled() && QFileInfo(e->filePath()) == QFileInfo(path)) {
                text = documentText(e->editor());
                ok = true;
            }
        if (!ok) {
            // Regular files of a sane size only: a pipe would block for
            // good, a device never ends.
            if (QFileInfo::exists(path) && !QFileInfo(path).isFile()) {
                *error = tr("%1 is not a regular file.").arg(path);
                return false;
            }
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) {
                *error = tr("Cannot read %1: %2").arg(path, f.errorString());
                return false;
            }
            text = f.read(kMaxFileBytes + 1);
            if (text.size() > kMaxFileBytes) {
                *error = tr("%1 is larger than %2 MB.").arg(path).arg(kMaxFileBytes / (1024 * 1024));
                return false;
            }
        }
        *name = path;
    }
    *lines = text.split('\n');
    if (!lines->isEmpty() && lines->last().isEmpty())
        lines->removeLast();
    for (QByteArray &l : *lines)
        if (l.endsWith('\r'))
            l.chop(1);
    return true;
}

} // namespace

QJsonObject docProp()
{
    return QJsonObject{
        {QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("string")}},
        {QStringLiteral("description"), tr("Document id from list_documents, a file path or a title; default: the active document")}};
}

QByteArray documentText(ScintillaEditBase *sci)
{
    return SciUtil::text(sci);
}

QString rangeText(ScintillaEditBase *sci, Sci_Position start, Sci_Position end)
{
    if (end <= start)
        return QString();
    QByteArray buf(int(end - start) + 1, '\0');
    Sci_TextRangeFull r{{start, end}, buf.data()};
    sci->send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&r));
    return QString::fromUtf8(buf.constData(), int(end - start));
}

// 1-based line and column (UTF-16 units) of a byte position.
QJsonObject location(ScintillaEditBase *sci, Sci_Position pos)
{
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, uptr_t(pos));
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, uptr_t(line));
    return QJsonObject{{QStringLiteral("line"), int(line) + 1},
                       {QStringLiteral("column"), int(rangeText(sci, start, pos).size()) + 1}};
}

int documentId(EditorChild *e)
{
    static int next = 1;
    QVariant v = e->property("pnqtMcpId");
    if (!v.isValid()) {
        v = next++;
        e->setProperty("pnqtMcpId", v);
    }
    return v.toInt();
}

EditorChild *findDocument(MainWindow *window, const QJsonValue &value, QString *error)
{
    if (value.isUndefined() || value.isNull() || (value.isString() && value.toString().isEmpty())) {
        EditorChild *e = window->activeEditor();
        if (!e && error)
            *error = tr("No document is open.");
        return e;
    }
    const QList<EditorChild *> all = window->editors();
    if (value.isDouble() || (value.isString() && value.toString().toInt() > 0)) {
        const int id = value.isDouble() ? value.toInt() : value.toString().toInt();
        for (EditorChild *e : all)
            if (documentId(e) == id)
                return e;
    }
    if (value.isString()) {
        const QString s = value.toString();
        for (EditorChild *e : all)
            if (!e->isUntitled() && QFileInfo(e->filePath()) == QFileInfo(s))
                return e;
        for (EditorChild *e : all)
            if (e->displayName() == s)
                return e;
    }
    if (error)
        *error = tr("No open document %1 (use list_documents for ids).")
                     .arg(QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact)).mid(1).chopped(1));
    return nullptr;
}

std::function<void(const QJsonObject &, const Reply &)> onDocument(MainWindow *window, DocumentRun run)
{
    return [window, run = std::move(run)](const QJsonObject &args, const Reply &reply) {
        QString error;
        EditorChild *e = findDocument(window, args.value(QStringLiteral("document")), &error);
        if (!e)
            return reply({}, error);
        run(e, args, reply);
    };
}

std::function<void(const QJsonObject &, const Reply &)> onEditable(MainWindow *window, DocumentRun run)
{
    return onDocument(window, [run = std::move(run)](EditorChild *e, const QJsonObject &args, const Reply &reply) {
        if (e->isReadOnly())
            return reply({}, tr("%1 is write-protected (File > Write Protect).").arg(e->displayName()));
        run(e, args, reply);
    });
}

QJsonObject describeDocument(MainWindow *window, EditorChild *e)
{
    ScintillaEditBase *sci = e->editor();
    QJsonObject j{{QStringLiteral("id"), documentId(e)},
                  {QStringLiteral("title"), e->displayName()},
                  {QStringLiteral("language"), e->schemeName()},
                  {QStringLiteral("modified"), e->isModified()},
                  {QStringLiteral("readOnly"), e->isReadOnly()},
                  {QStringLiteral("active"), window->activeEditor() == e},
                  {QStringLiteral("lines"), int(sci->send(SCI_GETLINECOUNT))},
                  {QStringLiteral("bytes"), int(sci->send(SCI_GETLENGTH))},
                  {QStringLiteral("encoding"), TextFile::encodingName(e->encoding())},
                  {QStringLiteral("lineEndings"), TextFile::eolName(e->eol())}};
    if (!e->isUntitled())
        j.insert(QStringLiteral("path"), QDir::toNativeSeparators(e->filePath()));
    // Where the window is (in the window area; see set_window_geometry).
    const QRect g = e->geometry();
    j.insert(QStringLiteral("window"),
             QJsonObject{{QStringLiteral("x"), g.x()}, {QStringLiteral("y"), g.y()},
                         {QStringLiteral("width"), g.width()}, {QStringLiteral("height"), g.height()},
                         {QStringLiteral("state"), e->isMaximized()   ? QStringLiteral("maximized")
                                                   : e->isMinimized() ? QStringLiteral("minimized")
                                                                      : QStringLiteral("normal")}});
    return j;
}

// ------------------------------------------------------------ the tools
//
// One function per tool: it returns the tool's name, title, description,
// input schema and run function. The lists after them (kReadTools,
// kHelpTools) are the order clients see them in.

namespace {

// The Encoding View (docs/hex-view.md): bytes, characters, suspects.
const QStringList &kindNames()
{
    static const QStringList names{QStringLiteral("plain"),   QStringLiteral("multiByte"), QStringLiteral("bom"),
                                   QStringLiteral("invalid"), QStringLiteral("lineEnd"),   QStringLiteral("tab"),
                                   QStringLiteral("control"), QStringLiteral("noBreakSpace"), QStringLiteral("invisible")};
    return names;
}

// A document position from line/column (1-based, column in characters) or
// from a file byte offset (the character that byte belongs to).
Sci_Position positionFrom(EditorChild *e, const QJsonObject &a, Bytes::Map &map, QString *error)
{
    ScintillaEditBase *sci = e->editor();
    if (a.contains(QStringLiteral("offset"))) {
        const qint64 off = qint64(a.value(QStringLiteral("offset")).toDouble());
        if (off < 0 || off >= map.size()) {
            *error = tr("Offset %1 is outside the file (0..%2).").arg(off).arg(map.size() - 1);
            return -1;
        }
        return map.unitAt(off).pos;
    }
    const int lines = int(sci->send(SCI_GETLINECOUNT));
    const int line = a.value(QStringLiteral("line")).toInt(0);
    if (line < 1 || line > lines) {
        *error = tr("Pass line (1..%1) and column, or offset.").arg(lines);
        return -1;
    }
    const Sci_Position start = sci->send(SCI_POSITIONFROMLINE, uptr_t(line - 1));
    const Sci_Position end = sci->send(SCI_GETLINEENDPOSITION, uptr_t(line - 1));
    const int column = std::max(1, a.value(QStringLiteral("column")).toInt(1));
    Sci_Position pos = start;
    for (int c = 1; c < column && pos < end; ++c)
        pos = sci->send(SCI_POSITIONAFTER, uptr_t(pos));
    return pos;
}

QJsonObject describeChar(EditorChild *e, Bytes::Map &map, Sci_Position pos)
{
    ScintillaEditBase *sci = e->editor();
    const CharInfo::Info ci = CharInfo::at(e, pos);
    const qint64 off = map.offsetOf(pos);
    const Bytes::Unit u = map.unitAt(off);
    QJsonObject j = location(sci, pos);
    j.insert(QStringLiteral("offset"), double(off));
    j.insert(QStringLiteral("bytes"), QString::fromLatin1(ci.bytes.toHex(' ').toUpper()));
    if (ci.codePoint >= 0) {
        j.insert(QStringLiteral("codePoint"), CharInfo::codePointText(ci.codePoint));
        j.insert(QStringLiteral("name"), ci.name);
        const QString ascii = CharInfo::asciiFor(ci.codePoint, !ci.warning.isEmpty());
        if (!ascii.isNull())
            j.insert(QStringLiteral("ascii"), ascii);
    }
    j.insert(QStringLiteral("kind"), kindNames().value(int(u.kind)));
    if (!ci.warning.isEmpty())
        j.insert(QStringLiteral("warning"), ci.warning);
    return j;
}

// What search_document and find_in_files both take.
QJsonObject searchProps()
{
    return QJsonObject{
    {QStringLiteral("pattern"), prop(QStringLiteral("string"), tr("Text or regular expression (PCRE) to find"))},
    {QStringLiteral("regex"), prop(QStringLiteral("boolean"), tr("pattern is a regular expression"))},
    {QStringLiteral("matchCase"), prop(QStringLiteral("boolean"), tr("Case-sensitive"))},
    {QStringLiteral("wholeWord"), prop(QStringLiteral("boolean"), tr("Whole words only"))},
    {QStringLiteral("maxResults"), prop(QStringLiteral("integer"), tr("Stop after this many lines (default 500)"))}};
}

FileSearch::Request searchRequest(const QJsonObject &a)
{
    FileSearch::Request r;
    r.findText = a.value(QStringLiteral("pattern")).toString();
    r.regex = a.value(QStringLiteral("regex")).toBool();
    r.matchCase = a.value(QStringLiteral("matchCase")).toBool();
    r.wholeWord = a.value(QStringLiteral("wholeWord")).toBool();
    return r;
}

QJsonObject matchJson(const FileSearch::Match &m, bool withFile)
{
    QJsonArray ranges;
    for (const auto &r : m.ranges)
        ranges.append(QJsonArray{r.first + 1, r.second});
    QJsonObject j{{QStringLiteral("line"), m.line}, {QStringLiteral("text"), m.text},
                  {QStringLiteral("column"), m.ranges.isEmpty() ? 1 : m.ranges.first().first + 1},
                  {QStringLiteral("ranges"), ranges}};
    if (withFile)
        j.insert(QStringLiteral("file"), QDir::toNativeSeparators(m.file));
    return j;
}

// highlight_ui and show_steps: shows the steps, or (perform) asks and then does them.
void startGuide(const Context &c, const QJsonArray &steps, bool perform, const Reply &reply)
{
    MainWindow *w = c.w;
    if (perform && c.server.access() != Access::Full)
        return reply({}, tr("perform runs the steps (commands, dialogs); that needs \"Full control\" in "
                            "Tools > Options > MCP Server. Without perform the user follows the highlights."));
    const auto show = [w, steps, perform, reply] {
        QList<Guidance::Step> list;
        for (const QJsonValue &v : steps) {
            const QJsonObject o = v.toObject();
            list.append({v.isString() ? v.toString() : o.value(QStringLiteral("target")).toString(),
                         o.value(QStringLiteral("text")).toString()});
        }
        QString error;
        if (!w->guide()->start(list, perform, &error, Guidance::Source::Assistant))
            return reply({}, error);
        QJsonArray shown;
        for (const Guidance::Step &s : w->guide()->steps())
            shown.append(QJsonObject{{QStringLiteral("target"), s.target}, {QStringLiteral("text"), s.text}});
        reply(QJsonObject{{QStringLiteral("steps"), shown},
                          {QStringLiteral("note"), perform ? tr("The steps run one by one while the user watches.")
                                                           : tr("The user follows the highlights; the guide moves on "
                                                                "when they do each step.")}},
              {});
    };
    if (!perform)
        return show();
    // Performing runs commands: a change like any write tool, so it is
    // asked about in the same way.
    Tool tool;
    tool.name = QStringLiteral("perform_steps");
    tool.title = tr("Perform steps");
    tool.description = tr("Runs the commands and opens the menus and dialogs of these steps while you watch.");
    confirmWrite(w, tool, QJsonObject{{QStringLiteral("steps"), steps}}, show, reply);
}

QJsonObject targetProp()
{
    return prop(QStringLiteral("string"), tr("Target id (list_ui_elements), e.g. command:edit.line.duplicate"));
}

// The help in the interface language, loaded when first asked for.
Help::Index &helpIndex()
{
    Help::Index &i = Help::Index::instance();
    if (i.pages().isEmpty() || i.language() != Translation::language())
        i.load();
    return i;
}

Tool getEditorInfoTool(const Context &c)
{
    return {QStringLiteral("get_editor_info"), tr("Editor info"),
            tr("PN-Qt version, MCP access level, active document, night/focus mode, config folder and project group."),
            schema(), false, [w = c.w, &server = c.server](const QJsonObject &, const Reply &reply) {
                QJsonObject j{{QStringLiteral("application"), QStringLiteral("PN-Qt")},
                              {QStringLiteral("version"), QCoreApplication::applicationVersion()},
                              {QStringLiteral("access"), server.access() == Access::Full ? QStringLiteral("full")
                                                                                         : QStringLiteral("read")},
                              {QStringLiteral("nightMode"), ThemeManager::instance().isNight()},
                              {QStringLiteral("focusMode"), w->command(QStringLiteral("view.focusMode"))
                                                                && w->command(QStringLiteral("view.focusMode"))->isChecked()},
                              {QStringLiteral("configDir"), QDir::toNativeSeparators(Settings::configDir())},
                              {QStringLiteral("documents"), int(w->editors().size())}};
                if (EditorChild *e = w->activeEditor())
                    j.insert(QStringLiteral("activeDocument"), describeDocument(w, e));
                if (!w->workspace()->fileName.isEmpty())
                    j.insert(QStringLiteral("projectGroup"), QDir::toNativeSeparators(w->workspace()->fileName));
                reply(j, {});
            }};
}

Tool getSessionTool(const Context &c)
{
    return {QStringLiteral("get_session"), tr("Get session"),
            tr("The current session (File > Sessions): its name, the saved and recent sessions, and the "
               "open windows in the order they were opened (kind, title, path, modified, window state, active; documents "
               "not shown yet are \"pending\": their text loads when used). No document text."),
            schema(), false, [w = c.w](const QJsonObject &, const Reply &reply) {
                auto *mdi = w->findChild<QMdiArea *>();
                QJsonArray windows;
                for (QMdiSubWindow *sub : mdi ? mdi->subWindowList() : QList<QMdiSubWindow *>()) {
                    QJsonObject j{{QStringLiteral("id"), SessionManager::windowId(sub)},
                                  {QStringLiteral("title"), sub->windowTitle()},
                                  {QStringLiteral("active"), sub == mdi->currentSubWindow()},
                                  {QStringLiteral("state"), sub->isMaximized()   ? QStringLiteral("maximized")
                                                            : sub->isMinimized() ? QStringLiteral("minimized")
                                                                                 : QStringLiteral("normal")}};
                    if (auto *e = qobject_cast<EditorChild *>(sub)) {
                        j.insert(QStringLiteral("kind"), QStringLiteral("document"));
                        if (!e->isUntitled())
                            j.insert(QStringLiteral("path"), QDir::toNativeSeparators(e->filePath()));
                        j.insert(QStringLiteral("modified"), e->isModified());
                        if (e->isPending())
                            j.insert(QStringLiteral("pending"), true);
                        if (e->isMissing())
                            j.insert(QStringLiteral("missing"), true);
                    } else {
                        j.insert(QStringLiteral("kind"), QStringLiteral("diff"));
                    }
                    windows.append(j);
                }
                SessionManager *sm = w->session();
                reply(QJsonObject{{QStringLiteral("session"), sm->name()},
                                  {QStringLiteral("sessions"), QJsonArray::fromStringList(SessionStore::names())},
                                  {QStringLiteral("recent"), QJsonArray::fromStringList(SessionManager::recent())},
                                  {QStringLiteral("windows"), windows}},
                      {});
            }};
}

Tool listDocumentsTool(const Context &c)
{
    return {QStringLiteral("list_documents"), tr("List documents"),
            tr("The open document windows: id, title, path, language (scheme), modified, read-only, "
               "active, size, encoding, line endings."),
            schema(), false, [w = c.w](const QJsonObject &, const Reply &reply) {
                QJsonArray docs;
                for (EditorChild *e : w->editors())
                    docs.append(describeDocument(w, e));
                reply(QJsonObject{{QStringLiteral("documents"), docs}}, {});
            }};
}

Tool readDocumentTool(const Context &c)
{
    return {QStringLiteral("read_document"), tr("Read document"),
            tr("Text of an open document as currently edited (unsaved changes included), optionally only lines "
               "startLine..endLine (1-based, inclusive). With lineNumbers each line starts with its number and a tab."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("startLine"), prop(QStringLiteral("integer"), tr("First line (1-based)"))},
                    {QStringLiteral("endLine"), prop(QStringLiteral("integer"), tr("Last line (inclusive)"))},
                    {QStringLiteral("lineNumbers"), prop(QStringLiteral("boolean"), tr("Prefix lines with their numbers"))}}),
            false, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                ScintillaEditBase *sci = e->editor();
                const int total = int(sci->send(SCI_GETLINECOUNT));
                const int first = std::clamp(a.value(QStringLiteral("startLine")).toInt(1), 1, total);
                const int last = std::clamp(a.value(QStringLiteral("endLine")).toInt(total), first, total);
                const sptr_t start = sci->send(SCI_POSITIONFROMLINE, uptr_t(first - 1));
                const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, uptr_t(last - 1));
                QString text = rangeText(sci, start, end);
                if (a.value(QStringLiteral("lineNumbers")).toBool()) {
                    QStringList lines = text.split(QRegularExpression(QStringLiteral("\r\n|\n|\r")));
                    for (int i = 0; i < lines.size(); ++i)
                        lines[i] = QString::number(first + i) + QLatin1Char('\t') + lines[i];
                    text = lines.join(QLatin1Char('\n'));
                }
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("startLine"), first);
                j.insert(QStringLiteral("endLine"), last);
                j.insert(QStringLiteral("text"), text);
                reply(j, {});
            })};
}

Tool readBytesTool(const Context &c)
{
    return {QStringLiteral("read_bytes"), tr("Read bytes"),
            tr("The bytes of a document as stored in its file (in its encoding, with the byte order mark, unsaved "
               "edits included), like View > Byte View: hex, and the characters they make up with their kind "
               "(bom, invalid, noBreakSpace, invisible, lineEnd, ...)."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("offset"), prop(QStringLiteral("integer"), tr("First byte (default 0)"))},
                    {QStringLiteral("length"), prop(QStringLiteral("integer"), tr("Bytes to read (default 256, up to 65536)"))}}),
            false, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                Bytes::Map map;
                map.reset(e->editor(), e->encoding());
                const qint64 size = map.size();
                const qint64 offset = std::clamp<qint64>(qint64(a.value(QStringLiteral("offset")).toDouble(0)), 0, size);
                const qint64 length = std::clamp<qint64>(qint64(a.value(QStringLiteral("length")).toDouble(256)), 0, 65536);
                const QByteArray bytes = map.bytes(offset, length);
                QJsonArray chars;
                for (const Bytes::Unit &u : map.units(offset, offset + bytes.size())) {
                    QJsonObject c{{QStringLiteral("offset"), double(u.offset)}, {QStringLiteral("length"), u.length},
                                  {QStringLiteral("kind"), kindNames().value(int(u.kind))}};
                    if (u.codePoint >= 0 && u.kind != Bytes::Kind::Bom)
                        c.insert(QStringLiteral("codePoint"), CharInfo::codePointText(u.codePoint));
                    chars.append(c);
                }
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("fileSize"), double(size));
                j.insert(QStringLiteral("offset"), double(offset));
                j.insert(QStringLiteral("length"), int(bytes.size()));
                j.insert(QStringLiteral("hex"), QString::fromLatin1(bytes.toHex(' ').toUpper()));
                j.insert(QStringLiteral("characters"), chars);
                reply(j, {});
            })};
}

Tool charInfoTool(const Context &c)
{
    return {QStringLiteral("char_info"), tr("Character info"),
            tr("What a character is: code point, Unicode name, bytes in the file's encoding and file offset, its "
               "kind, the ASCII it looks like, and a warning when it deserves a look (non-breaking space, zero-width, "
               "look-alike, invalid byte). Give line and column (1-based, characters) or a file byte offset."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("line"), prop(QStringLiteral("integer"), tr("1-based line"))},
                    {QStringLiteral("column"), prop(QStringLiteral("integer"), tr("1-based column in characters (default 1)"))},
                    {QStringLiteral("offset"), prop(QStringLiteral("integer"), tr("Byte offset in the file, instead of line and column"))}}),
            false, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                QString error;
                Bytes::Map map;
                map.reset(e->editor(), e->encoding());
                const Sci_Position pos = positionFrom(e, a, map, &error);
                if (pos < 0)
                    return reply({}, error);
                if (pos >= e->editor()->send(SCI_GETLENGTH))
                    return reply({}, tr("That is the end of the document."));
                reply(describeChar(e, map, pos), {});
            })};
}

Tool findSuspiciousCharactersTool(const Context &c)
{
    return {QStringLiteral("find_suspicious_characters"), tr("Find suspicious characters"),
            tr("Lists the characters of a document that may cause trouble and can't be seen in the text: invalid "
               "bytes, non-breaking and unusual spaces, zero-width and direction characters, control characters, "
               "look-alikes (curly quotes, dashes, Cyrillic letters in Latin words), and a byte order mark. Each with "
               "line, column, offset, code point, name and warning. Fix them with fix_characters."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("nonAscii"), prop(QStringLiteral("boolean"), tr("List every non-ASCII character instead"))},
                    {QStringLiteral("maxResults"), prop(QStringLiteral("integer"), tr("Default 200"))}}),
            false, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                ScintillaEditBase *sci = e->editor();
                Bytes::Map map;
                map.reset(sci, e->encoding());
                const QString mode = a.value(QStringLiteral("nonAscii")).toBool() ? QStringLiteral("nonAscii") : QStringLiteral("suspicious");
                const int max = std::clamp(a.value(QStringLiteral("maxResults")).toInt(200), 1, 5000);
                const QByteArray text = documentText(sci);
                QJsonArray found;
                int total = 0, prev = 0;
                for (qint64 i = 0; i < text.size();) {
                    const auto [cp, l] = Bytes::decodeUtf8(text.constData() + i, text.size() - i);
                    const int next = i + l < text.size() ? Bytes::decodeUtf8(text.constData() + i + l, text.size() - i - l).first : 0;
                    if ((cp < 0 || cp >= 0x80 || cp < 0x20 || cp == 0x7F) && CharInfo::Marks::marked(mode, cp, prev, next)) {
                        if (found.size() < max)
                            found.append(describeChar(e, map, i));
                        ++total;
                    }
                    prev = cp;
                    i += l;
                }
                QJsonObject j = describeDocument(w, e);
                if (map.bomLength() > 0)
                    j.insert(QStringLiteral("byteOrderMark"), QString::fromLatin1(map.bytes(0, map.bomLength()).toHex(' ').toUpper()));
                j.insert(QStringLiteral("total"), total);
                j.insert(QStringLiteral("characters"), found);
                reply(j, {});
            })};
}

// Follow mode (docs/follow-mode.md): watch a log with the user.
Tool getNewLinesTool(const Context &c)
{
    return {QStringLiteral("get_new_lines"), tr("Get new lines"),
            tr("Reads a file from disk from a byte offset on, e.g. a build or server log while it grows: call it again "
               "with the returned offset to get only what came since. Returns whole lines (up to maxBytes); "
               "truncated=true means the file got shorter (rotated or cleared) and was read from its start."),
            schema({{QStringLiteral("path"), prop(QStringLiteral("string"), tr("File path (or use document)"))},
                    {QStringLiteral("document"), docProp()},
                    {QStringLiteral("since"), prop(QStringLiteral("integer"), tr("Byte offset from the previous call (default 0: the start)"))},
                    {QStringLiteral("maxBytes"), prop(QStringLiteral("integer"), tr("At most this many bytes (default 65536, up to 1 MB)"))}}),
            false, [w = c.w](const QJsonObject &a, const Reply &reply) {
                QString path;
                std::optional<TextFile::Encoding> encoding;
                if (a.contains(QStringLiteral("path"))) {
                    path = QFileInfo(QDir::fromNativeSeparators(a.value(QStringLiteral("path")).toString())).absoluteFilePath();
                    QString ignored;
                    if (EditorChild *open = findDocument(w, path, &ignored))
                        encoding = open->encoding();
                } else {
                    QString error;
                    EditorChild *e = findDocument(w, a.value(QStringLiteral("document")), &error);
                    if (!e)
                        return reply({}, error);
                    if (e->isUntitled())
                        return reply({}, tr("%1 has no file.").arg(e->displayName()));
                    path = e->filePath();
                    encoding = e->encoding();
                }
                if (QFileInfo::exists(path) && !QFileInfo(path).isFile())
                    return reply({}, tr("%1 is not a regular file.").arg(path));
                QFile f(path);
                if (!f.open(QIODevice::ReadOnly))
                    return reply({}, tr("Cannot read %1: %2").arg(path, f.errorString()));
                if (!encoding)   // from the start of the file
                    encoding = TextFile::decode(f.read(64 * 1024), TextFile::Eol::Lf).encoding;
                const qint64 size = f.size();
                qint64 since = qint64(a.value(QStringLiteral("since")).toDouble(0));
                const bool truncated = since > size;
                if (truncated || since < 0)
                    since = 0;
                const qint64 maxBytes = std::clamp<qint64>(qint64(a.value(QStringLiteral("maxBytes")).toDouble(65536)), 1, 1024 * 1024);
                f.seek(since);
                QByteArray bytes = f.read(maxBytes);
                qint64 next = since + bytes.size();
                // Whole lines only, unless one line is longer than maxBytes.
                if (next < size) {
                    const qsizetype nl = bytes.lastIndexOf('\n');
                    if (nl >= 0) {
                        bytes.truncate(nl + 1);
                        next = since + bytes.size();
                    }
                }
                TextFile::StreamDecoder decoder(*encoding);
                const QString text = QString::fromUtf8(decoder.decode(bytes));
                QJsonObject j{{QStringLiteral("path"), QDir::toNativeSeparators(path)},
                              {QStringLiteral("offset"), double(next)},
                              {QStringLiteral("size"), double(size)},
                              {QStringLiteral("truncated"), truncated},
                              {QStringLiteral("more"), next < size},
                              {QStringLiteral("lines"), int(text.count(QLatin1Char('\n')))},
                              {QStringLiteral("text"), text}};
                reply(j, {});
            }};
}

Tool highlightChangesTool(const Context &c)
{
    return {QStringLiteral("highlight_changes"), tr("Highlight changes"),
            tr("Lights up lines of a document that then fade back to normal (the change highlight of Options > "
               "Visual Help), e.g. to show the user what you just changed. Edits through the editing tools light up "
               "by themselves."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("ranges"),
                     QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
                                 {QStringLiteral("items"),
                                  schema({{QStringLiteral("startLine"), prop(QStringLiteral("integer"), tr("First line (1-based)"))},
                                          {QStringLiteral("endLine"), prop(QStringLiteral("integer"), tr("Last line (inclusive; default startLine)"))}},
                                         {QStringLiteral("startLine")})},
                                 {QStringLiteral("description"), tr("Line ranges to light up")}}},
                    {QStringLiteral("duration"), prop(QStringLiteral("integer"), tr("Seconds until gone (default: the option, 4)"))}},
                   {QStringLiteral("ranges")}),
            false, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                if (!Prefs::flag(QStringLiteral("editor.fade")))
                    return reply({}, tr("Change highlights are turned off (Options > General > Visual Help > Highlight lines "
                                        "changed from outside)."));
                ScintillaEditBase *sci = e->editor();
                const int total = int(sci->send(SCI_GETLINECOUNT));
                const int duration = std::clamp(a.value(QStringLiteral("duration")).toInt(0), 0, 600) * 1000;
                int shown = 0, firstLine = -1;
                for (const QJsonValue &v : a.value(QStringLiteral("ranges")).toArray()) {
                    const QJsonObject r = v.toObject();
                    const int start = r.value(QStringLiteral("startLine")).toInt();
                    const int end = r.value(QStringLiteral("endLine")).toInt(start);
                    if (start < 1 || start > total || end < start)
                        return reply({}, tr("Lines %1..%2 are outside the document (1..%3).").arg(start).arg(end).arg(total));
                    Fade::lines(sci, start - 1, std::min(end, total) - 1, duration);
                    ++shown;
                    if (firstLine < 0)
                        firstLine = start - 1;
                }
                if (firstLine >= 0) {
                    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, uptr_t(firstLine));
                    sci->send(SCI_SCROLLRANGE, sci->send(SCI_POSITIONFROMLINE, uptr_t(firstLine)),
                              sci->send(SCI_POSITIONFROMLINE, uptr_t(firstLine)));
                }
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("highlighted"), shown);
                reply(j, {});
            })};
}

Tool getSelectionTool(const Context &c)
{
    return {QStringLiteral("get_selection"), tr("Get selection"),
            tr("Caret and selections of a document: selected text, start and end (1-based line, 1-based column in "
               "characters), and the visible lines."),
            schema({{QStringLiteral("document"), docProp()}}), false, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &, const Reply &reply) {
                ScintillaEditBase *sci = e->editor();
                QJsonArray sels;
                const int n = int(sci->send(SCI_GETSELECTIONS));
                for (int i = 0; i < n; ++i) {
                    const sptr_t s = sci->send(SCI_GETSELECTIONNSTART, uptr_t(i));
                    const sptr_t t = sci->send(SCI_GETSELECTIONNEND, uptr_t(i));
                    sels.append(QJsonObject{{QStringLiteral("start"), location(sci, s)},
                                            {QStringLiteral("end"), location(sci, t)},
                                            {QStringLiteral("text"), rangeText(sci, s, t)}});
                }
                const int firstVisible = int(sci->send(SCI_DOCLINEFROMVISIBLE, uptr_t(sci->send(SCI_GETFIRSTVISIBLELINE))));
                const int lastVisible = int(sci->send(SCI_DOCLINEFROMVISIBLE,
                                                      uptr_t(sci->send(SCI_GETFIRSTVISIBLELINE) + sci->send(SCI_LINESONSCREEN) - 1)));
                reply(QJsonObject{{QStringLiteral("id"), documentId(e)},
                                  {QStringLiteral("caret"), location(sci, sci->send(SCI_GETCURRENTPOS))},
                                  {QStringLiteral("selections"), sels},
                                  {QStringLiteral("rectangular"), sci->send(SCI_SELECTIONISRECTANGLE) != 0},
                                  {QStringLiteral("visibleLines"),
                                   QJsonObject{{QStringLiteral("first"), firstVisible + 1}, {QStringLiteral("last"), lastVisible + 1}}}},
                      {});
            })};
}

Tool searchDocumentTool(const Context &c)
{
    QJsonObject docSearchProps = searchProps();
    docSearchProps.insert(QStringLiteral("document"), docProp());
    return {QStringLiteral("search_document"), tr("Search document"),
            tr("Finds text or a regular expression in an open document. Returns matching lines with 1-based line, "
               "column and [column, length] ranges."),
            schema(docSearchProps, {QStringLiteral("pattern")}), false,
            onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                const FileSearch::Request r = searchRequest(a);
                if (r.findText.isEmpty())
                    return reply({}, tr("pattern is empty."));
                if (const QString bad = FileSearch::validate(r); !bad.isEmpty())
                    return reply({}, bad);
                const int max = a.value(QStringLiteral("maxResults")).toInt(500);
                const QVector<FileSearch::Match> found = FileSearch::searchText(r, e->filePath(), documentText(e->editor()));
                QJsonArray out;
                for (const FileSearch::Match &m : found) {
                    if (out.size() >= max)
                        break;
                    out.append(matchJson(m, false));
                }
                reply(QJsonObject{{QStringLiteral("id"), documentId(e)},
                                  {QStringLiteral("matches"), out},
                                  {QStringLiteral("total"), int(found.size())},
                                  {QStringLiteral("truncated"), found.size() > max}},
                      {});
            })};
}

Tool findInFilesTool(const Context &c)
{
    QJsonObject filesProps = searchProps();
    filesProps.insert(QStringLiteral("folder"), prop(QStringLiteral("string"),
        tr("Folder to search; default: the active project's folder, else "
        "the active document's folder")));
    filesProps.insert(QStringLiteral("files"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
        {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
        {QStringLiteral("description"), tr("Search these files instead of a folder")}});
    filesProps.insert(QStringLiteral("masks"), prop(QStringLiteral("string"), tr("File masks, e.g. \"*.cpp;*.h\" (default: all files)")));
    filesProps.insert(QStringLiteral("subfolders"), prop(QStringLiteral("boolean"), tr("Include subfolders (default true)")));
    filesProps.insert(QStringLiteral("includeHidden"), prop(QStringLiteral("boolean"), tr("Include hidden files and folders")));
    return {QStringLiteral("find_in_files"), tr("Find in files"),
            tr("Searches files on disk (open documents as edited) like Search > Find in Files. Binary and very large "
               "files are skipped. Does not change the Find Results pane. One search at a time: a second one is refused "
               "while the first runs."),
            schema(filesProps, {QStringLiteral("pattern")}), false,
            [w = c.w, &server = c.server, searching = std::make_shared<QPointer<FileSearch::Searcher>>()](
                const QJsonObject &a, const Reply &reply) {
                // One search at a time: each is a thread reading the disk, and
                // a client could start any number of them.
                if (*searching)
                    return reply({}, tr("Another find_in_files search is still running. Wait for its result, then ask again."));
                FileSearch::Request r = searchRequest(a);
                if (r.findText.isEmpty())
                    return reply({}, tr("pattern is empty."));
                if (const QString bad = FileSearch::validate(r); !bad.isEmpty())
                    return reply({}, bad);
                for (const QJsonValue &f : a.value(QStringLiteral("files")).toArray())
                    r.files << QDir::fromNativeSeparators(f.toString());
                QString folder = QDir::fromNativeSeparators(a.value(QStringLiteral("folder")).toString());
                if (folder.isEmpty() && r.files.isEmpty()) {
                    if (Projects::Project *p = w->workspace()->activeProject(); p && !p->fileName.isEmpty())
                        folder = QFileInfo(p->fileName).absolutePath();
                    else if (EditorChild *e = w->activeEditor(); e && !e->isUntitled())
                        folder = QFileInfo(e->filePath()).absolutePath();
                }
                if (folder.isEmpty() && r.files.isEmpty())
                    return reply({}, tr("No folder given, and there is no project or saved document to take it from."));
                if (!folder.isEmpty()) {
                    if (!QFileInfo(folder).isDir())
                        return reply({}, tr("Not a folder: %1").arg(folder));
                    r.folders << folder;
                }
                r.masks = a.value(QStringLiteral("masks")).toString();
                r.subfolders = a.value(QStringLiteral("subfolders")).toBool(true);
                r.includeHidden = a.value(QStringLiteral("includeHidden")).toBool();
                for (EditorChild *e : w->editors())
                    if (!e->isUntitled())
                        r.openDocuments.insert(e->filePath(), documentText(e->editor()));
                const int max = a.value(QStringLiteral("maxResults")).toInt(500);
                auto *searcher = new FileSearch::Searcher(w);
                *searching = searcher;
                // Nobody is left to hear the result: stop.
                if (QObject *client = server.caller())
                    QObject::connect(client, &QObject::destroyed, searcher, [searcher, searching, reply] {
                        *searching = nullptr;
                        searcher->cancel();
                        searcher->deleteLater();
                        reply({}, tr("Cancelled: the client went away."));
                    });
                auto out = std::make_shared<QJsonArray>();
                auto total = std::make_shared<int>(0);
                QObject::connect(searcher, &FileSearch::Searcher::matchesFound, searcher,
                                 [out, total, max](const QVector<FileSearch::Match> &ms) {
                                     for (const FileSearch::Match &m : ms) {
                                         ++*total;
                                         if (out->size() < max)
                                             out->append(matchJson(m, true));
                                     }
                                 });
                QObject::connect(searcher, &FileSearch::Searcher::finished, searcher,
                                 [searcher, searching, out, total, max, reply, folder](const FileSearch::Summary &s) {
                                     *searching = nullptr;
                                     QJsonObject j{{QStringLiteral("matches"), *out},
                                                   {QStringLiteral("total"), *total},
                                                   {QStringLiteral("truncated"), *total > max},
                                                   {QStringLiteral("files"), s.files},
                                                   {QStringLiteral("searched"), s.searched},
                                                   {QStringLiteral("milliseconds"), qint64(s.milliseconds)}};
                                     if (!folder.isEmpty())
                                         j.insert(QStringLiteral("folder"), QDir::toNativeSeparators(folder));
                                     if (!s.skipped.isEmpty())
                                         j.insert(QStringLiteral("skipped"), QJsonArray::fromStringList(s.skipped.mid(0, 50)));
                                     reply(j, {});
                                     searcher->deleteLater();
                                 });
                searcher->start(r);
            }};
}

Tool diffTool(const Context &c)
{
    return {QStringLiteral("diff"), tr("Diff"),
            tr("Unified diff (diff -u) between two documents or files. a and b: document id, file path (an open file "
               "is compared as edited) or title. Read-only: does not open the Diff window."),
            schema({{QStringLiteral("a"), QJsonObject{{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("string")}},
                                                      {QStringLiteral("description"), tr("Old side")}}},
                    {QStringLiteral("b"), QJsonObject{{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("string")}},
                                                      {QStringLiteral("description"), tr("New side")}}},
                    {QStringLiteral("context"), prop(QStringLiteral("integer"), tr("Context lines (default 3)"))},
                    {QStringLiteral("ignoreWhitespace"), prop(QStringLiteral("boolean"), tr("Ignore changes in spaces and tabs"))},
                    {QStringLiteral("ignoreCase"), prop(QStringLiteral("boolean"), tr("Ignore case"))}},
                   {QStringLiteral("a"), QStringLiteral("b")}),
            false, [w = c.w](const QJsonObject &a, const Reply &reply) {
                QList<QByteArray> la, lb;
                QString na, nb, error;
                if (!sideLines(w, a.value(QStringLiteral("a")), &la, &na, &error)
                    || !sideLines(w, a.value(QStringLiteral("b")), &lb, &nb, &error))
                    return reply({}, error);
                const bool ws = a.value(QStringLiteral("ignoreWhitespace")).toBool();
                const bool cs = a.value(QStringLiteral("ignoreCase")).toBool();
                const std::vector<LineDiff::Row> rows = LineDiff::align(LineDiff::comparable(la, ws, cs), LineDiff::comparable(lb, ws, cs));
                const QByteArray diff = LineDiff::unified(la, lb, rows, na, nb, a.value(QStringLiteral("context")).toInt(3));
                reply(QJsonObject{{QStringLiteral("identical"), diff.isEmpty()},
                                  {QStringLiteral("hunks"), LineDiff::hunkCount(rows)},
                                  {QStringLiteral("diff"), QString::fromUtf8(diff)}},
                      {});
            }};
}

Tool listCommandsTool(const Context &c)
{
    return {QStringLiteral("list_commands"), tr("List commands"),
            tr("Menu commands with their stable ids (for run_command), text, shortcuts, and whether they are enabled "
               "(with the reason when not)."),
            schema({{QStringLiteral("filter"), prop(QStringLiteral("string"), tr("Only ids or texts containing this"))}}), false,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString filter = a.value(QStringLiteral("filter")).toString();
                QList<QAction *> actions = w->commands();
                std::sort(actions.begin(), actions.end(),
                          [](QAction *x, QAction *y) { return x->objectName() < y->objectName(); });
                QJsonArray out;
                for (QAction *act : actions) {
                    const QString text = act->text().remove(QLatin1Char('&')).remove(QStringLiteral("..."));
                    if (!filter.isEmpty() && !act->objectName().contains(filter, Qt::CaseInsensitive)
                        && !text.contains(filter, Qt::CaseInsensitive))
                        continue;
                    QJsonObject j{{QStringLiteral("id"), act->objectName()}, {QStringLiteral("text"), text},
                                  {QStringLiteral("enabled"), act->isEnabled()}};
                    QStringList keys;
                    for (const QKeySequence &k : act->shortcuts())
                        keys << k.toString(QKeySequence::PortableText);
                    if (!keys.isEmpty())
                        j.insert(QStringLiteral("shortcuts"), QJsonArray::fromStringList(keys));
                    if (act->isCheckable())
                        j.insert(QStringLiteral("checked"), act->isChecked());
                    if (!act->isEnabled() && !act->property("pnqtReason").toString().isEmpty())
                        j.insert(QStringLiteral("disabledReason"), act->property("pnqtReason").toString());
                    const QString desc = act->property("pnqtDescription").toString();
                    if (!desc.isEmpty())
                        j.insert(QStringLiteral("description"), desc);
                    out.append(j);
                }
                reply(QJsonObject{{QStringLiteral("commands"), out}}, {});
            }};
}

Tool readOutputTool(const Context &c)
{
    return {QStringLiteral("read_output"), tr("Read output"),
            tr("Text of the Output pane (tool and script output), the last maxChars characters."),
            schema({{QStringLiteral("maxChars"), prop(QStringLiteral("integer"), tr("Default 20000"))}}), false,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString text = w->outputPane()->view()->text();
                const int max = a.value(QStringLiteral("maxChars")).toInt(20000);
                reply(QJsonObject{{QStringLiteral("text"), text.right(max)},
                                  {QStringLiteral("truncated"), text.size() > max}},
                      {});
            }};
}

Tool listProjectsTool(const Context &c)
{
    return {QStringLiteral("list_projects"), tr("List projects"),
            tr("The project group: projects with their folders and files (magic folders are read from disk). depth "
               "limits nesting (default 8)."),
            schema({{QStringLiteral("depth"), prop(QStringLiteral("integer"), tr("Levels below each project (default 8)"))}}),
            false, [w = c.w](const QJsonObject &a, const Reply &reply) {
                Projects::Workspace *ws = w->workspace();
                QJsonArray projects;
                for (const auto &p : ws->projects()) {
                    QJsonObject j = describeNode(p.get(), a.value(QStringLiteral("depth")).toInt(8));
                    j.insert(QStringLiteral("file"), QDir::toNativeSeparators(p->fileName));
                    j.insert(QStringLiteral("active"), ws->activeProject() == p.get());
                    j.insert(QStringLiteral("modified"), p->modified);
                    if (p->missing)
                        j.insert(QStringLiteral("loadError"), p->loadError);
                    projects.append(j);
                }
                QJsonObject j{{QStringLiteral("name"), ws->name}, {QStringLiteral("projects"), projects}};
                if (!ws->fileName.isEmpty())
                    j.insert(QStringLiteral("file"), QDir::toNativeSeparators(ws->fileName));
                reply(j, {});
            }};
}

Tool listSettingsTool(const Context &)
{
    return {QStringLiteral("list_settings"), tr("List settings"),
            tr("Options (Tools > Options) with ids, labels, current and default values, choices. filter matches id, "
               "label, help and search keywords; page limits to one page id."),
            schema({{QStringLiteral("filter"), prop(QStringLiteral("string"), tr("Text to look for"))},
                    {QStringLiteral("page"), prop(QStringLiteral("string"), tr("Page id, e.g. editor"))}}),
            false, [](const QJsonObject &a, const Reply &reply) {
                const QString filter = a.value(QStringLiteral("filter")).toString();
                const QString page = a.value(QStringLiteral("page")).toString();
                QJsonArray out;
                for (const Prefs::Option &o : Prefs::Registry::instance().options()) {
                    if (!page.isEmpty() && o.page != page && !o.page.startsWith(page + QLatin1Char('.')))
                        continue;
                    if (!filter.isEmpty()) {
                        bool hit = o.id.contains(filter, Qt::CaseInsensitive) || o.plainLabel().contains(filter, Qt::CaseInsensitive)
                                   || o.help.contains(filter, Qt::CaseInsensitive);
                        for (const QString &k : o.keywords)
                            hit = hit || k.contains(filter, Qt::CaseInsensitive);
                        if (!hit)
                            continue;
                    }
                    out.append(describeOption(o));
                }
                QJsonArray pages;
                if (filter.isEmpty() && page.isEmpty())
                    for (const Prefs::Page &p : Prefs::Registry::instance().pages())
                        pages.append(QJsonObject{{QStringLiteral("id"), p.id}, {QStringLiteral("title"), p.title},
                                                 {QStringLiteral("parent"), p.parent}});
                QJsonObject j{{QStringLiteral("settings"), out}};
                if (!pages.isEmpty())
                    j.insert(QStringLiteral("pages"), pages);
                reply(j, {});
            }};
}

Tool getSettingTool(const Context &)
{
    return {QStringLiteral("get_setting"), tr("Get setting"), tr("One option by id (see list_settings)."),
            schema({{QStringLiteral("id"), prop(QStringLiteral("string"), tr("Option id, e.g. editor.tabWidth"))}},
                   {QStringLiteral("id")}),
            false, [](const QJsonObject &a, const Reply &reply) {
                const Prefs::Option *o = Prefs::Registry::instance().option(a.value(QStringLiteral("id")).toString());
                if (!o)
                    return reply({}, tr("Unknown setting %1 (see list_settings).").arg(a.value(QStringLiteral("id")).toString()));
                reply(describeOption(*o), {});
            }};
}

Tool listToolsTool(const Context &c)
{
    return {QStringLiteral("list_tools"), tr("List tools"),
            tr("User tools of the Tools menu for the active document (global, its language's, project "
               "tools): name, command, parameters, folder."),
            schema(), false, [w = c.w](const QJsonObject &, const Reply &reply) {
                EditorChild *e = w->activeEditor();
                QJsonArray out;
                for (const Tools::Tool &t :
                     w->toolStore().menuTools(e ? e->schemeName() : QString(), !w->workspace()->isEmpty())) {
                    QJsonObject j{{QStringLiteral("name"), QString(t.name).remove(QLatin1Char('&'))},
                                  {QStringLiteral("command"), t.command},
                                  {QStringLiteral("parameters"), t.params}};
                    if (!t.folder.isEmpty())
                        j.insert(QStringLiteral("folder"), t.folder);
                    if (!t.shortcut.isEmpty())
                        j.insert(QStringLiteral("shortcut"), t.shortcut.toString(QKeySequence::PortableText));
                    out.append(j);
                }
                reply(QJsonObject{{QStringLiteral("tools"), out}}, {});
            }};
}

// ---------------------------------------------------------------- "show me how"
Tool listUiElementsTool(const Context &c)
{
    return {QStringLiteral("list_ui_elements"), tr("List UI elements"),
            tr("Things highlight_ui and show_steps can point at: commands (with their menu path), settings (with "
               "their Options page) and panes. Target ids look like command:window.tileHorizontal, "
               "setting:editor.tabWidth, pane:dock.output; also menu:View/Windows and widget:<objectName>."),
            schema({{QStringLiteral("filter"), prop(QStringLiteral("string"), tr("Only elements whose id, title or place contains this"))},
                    {QStringLiteral("kind"), enumProp({QStringLiteral("command"), QStringLiteral("setting"), QStringLiteral("pane")},
                                                      tr("Only this kind"))}}),
            false, [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString filter = a.value(QStringLiteral("filter")).toString();
                const QString kind = a.value(QStringLiteral("kind")).toString();
                QJsonArray out;
                for (const Guidance::Element &e : w->guide()->elements()) {
                    if (!kind.isEmpty() && e.kind != kind)
                        continue;
                    if (!filter.isEmpty() && !e.id.contains(filter, Qt::CaseInsensitive)
                        && !e.title.contains(filter, Qt::CaseInsensitive) && !e.where.contains(filter, Qt::CaseInsensitive))
                        continue;
                    out.append(QJsonObject{{QStringLiteral("id"), e.id}, {QStringLiteral("title"), e.title},
                                           {QStringLiteral("where"), e.where}});
                }
                reply(QJsonObject{{QStringLiteral("elements"), out}}, {});
            }};
}

Tool highlightUiTool(const Context &c)
{
    return {QStringLiteral("highlight_ui"), tr("Highlight UI"),
            tr("Shows the user where something is: highlights the real menu item, toolbar button, option or pane "
               "with a numbered callout. A command inside menus becomes the steps to get there; a setting shows "
               "Tools > Options and its control. Optional text replaces the generated explanation. The callout says "
               "that the assistant is showing this; the MCP Server options cannot be a target."),
            schema({{QStringLiteral("target"), targetProp()},
                    {QStringLiteral("text"), prop(QStringLiteral("string"), tr("Explanation shown in the callout"))},
                    {QStringLiteral("perform"), prop(QStringLiteral("boolean"), tr("Do it while the user watches (needs Full control)"))}},
                   {QStringLiteral("target")}),
            false, [c](const QJsonObject &a, const Reply &reply) {
                startGuide(c, QJsonArray{QJsonObject{{QStringLiteral("target"), a.value(QStringLiteral("target"))},
                                                  {QStringLiteral("text"), a.value(QStringLiteral("text"))}}},
                           a.value(QStringLiteral("perform")).toBool(), reply);
            }};
}

Tool showStepsTool(const Context &c)
{
    return {QStringLiteral("show_steps"), tr("Show steps"),
            tr("A numbered walk-through over the real UI: each step highlights a target with its text. The user "
               "follows (the guide moves on when they do a step, or with Next) or, with perform, the editor does each "
               "step while the user watches."),
            schema({{QStringLiteral("steps"),
                     QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
                                 {QStringLiteral("items"),
                                  // A step is {target, text}, or just the target as a string.
                                  [&] {
                                      QJsonObject step = schema({{QStringLiteral("target"), targetProp()},
                                                                 {QStringLiteral("text"), prop(QStringLiteral("string"), tr("What to do in this step"))}},
                                                                {QStringLiteral("target")});
                                      step.insert(QStringLiteral("type"), QJsonArray{QStringLiteral("object"), QStringLiteral("string")});
                                      return step;
                                  }()},
                                 {QStringLiteral("description"), tr("The steps in order")}}},
                    {QStringLiteral("perform"), prop(QStringLiteral("boolean"), tr("Do the steps (needs Full control)"))}},
                   {QStringLiteral("steps")}),
            false, [c](const QJsonObject &a, const Reply &reply) {
                startGuide(c, a.value(QStringLiteral("steps")).toArray(), a.value(QStringLiteral("perform")).toBool(), reply);
            }};
}

Tool clearGuidanceTool(const Context &c)
{
    return {QStringLiteral("clear_guidance"), tr("Clear guidance"), tr("Removes the highlight and callout."),
            schema(), false, [w = c.w](const QJsonObject &, const Reply &reply) {
                const bool was = w->guide()->isActive();
                w->guide()->stop();
                reply(QJsonObject{{QStringLiteral("cleared"), was}}, {});
            }};
}

Tool listLanguagesTool(const Context &)
{
    return {QStringLiteral("list_languages"), tr("List languages"),
            tr("Syntax highlighting schemes: name (for documents' language), title, file extensions and names."),
            schema(), false, [](const QJsonObject &, const Reply &reply) {
                QJsonArray out;
                for (const Scheme *s : SchemeRegistry::instance().schemes())
                    out.append(QJsonObject{{QStringLiteral("name"), s->name},
                                           {QStringLiteral("title"), s->title},
                                           {QStringLiteral("extensions"), QJsonArray::fromStringList(s->extensions)},
                                           {QStringLiteral("filenames"), QJsonArray::fromStringList(s->filenames)}});
                reply(QJsonObject{{QStringLiteral("languages"), out}}, {});
            }};
}

Tool listSymbolsTool(const Context &c)
{
    return {QStringLiteral("list_symbols"), tr("List symbols"),
            tr("Functions, classes, variables, ... of a document (universal-ctags): name, kind, 1-based line, scope, "
               "signature."),
            schema({{QStringLiteral("document"), docProp()}}), false, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &, const Reply &reply) {
                if (const QString why = Tags::unavailableReason(); !why.isEmpty())
                    return reply({}, why);
                QJsonArray out;
                for (const Tags::Tag &t : w->currentTags(e)) {
                    QJsonObject j{{QStringLiteral("name"), t.name}, {QStringLiteral("kind"), t.kind},
                                  {QStringLiteral("line"), t.line}};
                    if (t.end > 0)
                        j.insert(QStringLiteral("endLine"), t.end);
                    if (!t.scope.isEmpty())
                        j.insert(QStringLiteral("scope"), t.scope);
                    if (!t.signature.isEmpty())
                        j.insert(QStringLiteral("signature"), t.signature);
                    if (!t.typeRef.isEmpty())
                        j.insert(QStringLiteral("type"), t.typeRef);
                    out.append(j);
                }
                reply(QJsonObject{{QStringLiteral("id"), documentId(e)}, {QStringLiteral("symbols"), out}}, {});
            })};
}

const MakeTool kReadTools[] = {getEditorInfoTool, getSessionTool, listDocumentsTool, readDocumentTool, readBytesTool, charInfoTool, findSuspiciousCharactersTool, getNewLinesTool, highlightChangesTool, getSelectionTool, searchDocumentTool, findInFilesTool, diffTool, listCommandsTool, readOutputTool, listProjectsTool, listSettingsTool, getSettingTool, listToolsTool, listUiElementsTool, highlightUiTool, showStepsTool, clearGuidanceTool, listLanguagesTool, listSymbolsTool};

Tool helpSearchTool(const Context &)
{
    return {QStringLiteral("help_search"), tr("Search the help"),
            tr("Searches PN-Qt's built-in help (every menu command, dialog, pane, option, and guides) for "
               "words; returns pages and entries with a snippet. Use help_page to read one, and highlight_ui / "
               "show_steps to point at the real controls."),
            schema({{QStringLiteral("query"), prop(QStringLiteral("string"), tr("Words to find (all must match)"))},
                    {QStringLiteral("max"), prop(QStringLiteral("integer"), tr("At most this many hits (default 20)"))}},
                   {QStringLiteral("query")}),
            false, [](const QJsonObject &a, const Reply &reply) {
                QJsonArray hits;
                for (const Help::Hit &h : helpIndex().search(a.value(QStringLiteral("query")).toString(),
                                                         a.value(QStringLiteral("max")).toInt(20)))
                    hits.append(QJsonObject{{QStringLiteral("page"), h.page},
                                            {QStringLiteral("id"), h.id},
                                            {QStringLiteral("title"), h.title},
                                            {QStringLiteral("snippet"), h.snippet}});
                reply(QJsonObject{{QStringLiteral("language"), helpIndex().language()}, {QStringLiteral("hits"), hits}}, {});
            }};
}

Tool helpPageTool(const Context &)
{
    return {QStringLiteral("help_page"), tr("Read a help page"),
            tr("A page of the built-in help as Markdown: by page path (\"menus/edit\", \"guides/projects\"; "
               "\"index\" lists everything) or by the id of a command, option or control (its page). "
               "Without arguments: the list of pages."),
            schema({{QStringLiteral("page"), prop(QStringLiteral("string"), tr("Page path, e.g. dialogs/find"))},
                    {QStringLiteral("id"), prop(QStringLiteral("string"), tr("Command, option or control id"))}}),
            false, [](const QJsonObject &a, const Reply &reply) {
                Help::Index &i = helpIndex();
                QString path = a.value(QStringLiteral("page")).toString();
                const QString id = a.value(QStringLiteral("id")).toString();
                if (path.isEmpty() && !id.isEmpty()) {
                    if (const Help::Entry *e = i.entry(id))
                        path = e->page;
                    else if (const Help::Page *p = i.pageForUi(id))
                        path = p->path;
                }
                if (path.isEmpty()) {
                    QJsonArray pages;
                    for (const Help::Page *p : i.pages())
                        pages.append(QJsonObject{{QStringLiteral("page"), p->path},
                                                 {QStringLiteral("title"), p->title},
                                                 {QStringLiteral("category"), p->category}});
                    reply(QJsonObject{{QStringLiteral("pages"), pages}}, {});
                    return;
                }
                const Help::Page *p = i.page(path);
                if (!p) {
                    reply({}, tr("No help page \"%1\" (help_page without arguments lists them)").arg(path));
                    return;
                }
                reply(QJsonObject{{QStringLiteral("page"), p->path},
                                  {QStringLiteral("title"), p->title},
                                  {QStringLiteral("language"), p->language},
                                  {QStringLiteral("markdown"), Help::Index::displayMarkdown(p->markdown)}},
                      {});
            }};
}

Tool helpForUiTool(const Context &)
{
    return {QStringLiteral("help_for_ui"), tr("Help for a UI element"),
            tr("The help entry for one command, option or control id (as list_commands, get_settings or "
               "highlight_ui use them), with its page; for a dialog, pane or menu id the page's intro."),
            schema({{QStringLiteral("id"), prop(QStringLiteral("string"), tr("Command, option, control, dialog or pane id"))}},
                   {QStringLiteral("id")}),
            false, [](const QJsonObject &a, const Reply &reply) {
                Help::Index &i = helpIndex();
                const QString id = a.value(QStringLiteral("id")).toString();
                if (const Help::Entry *e = i.entry(id)) {
                    reply(QJsonObject{{QStringLiteral("id"), e->id},
                                      {QStringLiteral("title"), e->title},
                                      {QStringLiteral("text"), Help::Index::displayMarkdown(e->text)},
                                      {QStringLiteral("page"), e->page}},
                          {});
                    return;
                }
                if (const Help::Page *p = i.pageForUi(id)) {
                    const QString md = Help::Index::displayMarkdown(p->markdown);
                    reply(QJsonObject{{QStringLiteral("id"), id},
                                      {QStringLiteral("title"), p->title},
                                      {QStringLiteral("text"), md.left(1500)},
                                      {QStringLiteral("page"), p->path}},
                          {});
                    return;
                }
                reply({}, tr("No help for \"%1\" yet (help_search finds related pages)").arg(id));
            }};
}

const MakeTool kHelpTools[] = {helpSearchTool, helpPageTool, helpForUiTool};

} // namespace

void registerReadTools(Server &server, MainWindow *w)
{
    const Context c{w, server};
    for (MakeTool make : kReadTools)
        server.addTool(make(c));
}

void registerHelpTools(Server &server)
{
    const Context c{nullptr, server};
    for (MakeTool make : kHelpTools)
        server.addTool(make(c));
}

} // namespace Mcp
