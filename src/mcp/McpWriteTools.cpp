// MCP tools that change things (Options > MCP Server > Full control):
// documents (open, new, save, close, edit, patch, select, undo), commands,
// user tools, Replace in Files, settings, the Options dialog, the Diff
// window and project files. Every edit is one undo step in the editor.

#include "mcp/McpTools.h"

#include "app/CommandLine.h"
#include "app/MainWindow.h"
#include "editor/ByteView.h"
#include "editor/EditorChild.h"
#include "editor/Fade.h"
#include "editor/TextFile.h"
#include "features/FileReplace.h"
#include "features/EncodingFixes.h"
#include "features/FileSearch.h"
#include "features/Follow.h"
#include "mcp/McpServer.h"
#include "mcp/Patch.h"
#include "prefs/Registry.h"
#include "projects/Project.h"
#include "session/SessionManager.h"
#include "tools/Output.h"
#include "tools/Tool.h"
#include "tools/ToolRunner.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMdiArea>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSet>
#include <QTimer>

namespace Mcp {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("Mcp", text);
}

QString eolText(EditorChild *e)
{
    switch (e->eol()) {
    case TextFile::Eol::CrLf:
        return QStringLiteral("\r\n");
    case TextFile::Eol::Cr:
        return QStringLiteral("\r");
    case TextFile::Eol::Lf:
        break;
    }
    return QStringLiteral("\n");
}

// "\n" in text from the assistant becomes the document's line ending.
QByteArray toDocument(EditorChild *e, QString text)
{
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    const QString eol = eolText(e);
    if (eol != QLatin1String("\n"))
        text.replace(QLatin1Char('\n'), eol);
    return text.toUtf8();
}

// Byte position of a 1-based line and column (UTF-16 units), clamped.
sptr_t positionOf(ScintillaEditBase *sci, int line, int column)
{
    const int lines = int(sci->send(SCI_GETLINECOUNT));
    line = std::clamp(line, 1, lines);
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, uptr_t(line - 1));
    const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, uptr_t(line - 1));
    if (column <= 1)
        return start;
    const QString text = rangeText(sci, start, end);
    return start + text.left(column - 1).toUtf8().size();
}

// Replaces [start, end) with `bytes` as one undo step, selects the new
// text and scrolls it into view so the user sees what changed.
QJsonObject replaceRange(MainWindow *w, EditorChild *e, sptr_t start, sptr_t end, const QByteArray &bytes, bool fade = true)
{
    ScintillaEditBase *sci = e->editor();
    sci->send(SCI_BEGINUNDOACTION);
    sci->send(SCI_SETTARGETRANGE, uptr_t(start), end);
    sci->send(SCI_REPLACETARGET, uptr_t(bytes.size()), reinterpret_cast<sptr_t>(bytes.constData()));
    sci->send(SCI_ENDUNDOACTION);
    const sptr_t newEnd = start + bytes.size();
    if (fade)
        Fade::range(sci, start, newEnd);   // the user sees what the assistant changed
    sci->send(SCI_SETSEL, uptr_t(start), newEnd);
    sci->send(SCI_SCROLLRANGE, uptr_t(newEnd), start);
    QJsonObject j = describeDocument(w, e);
    j.insert(QStringLiteral("changed"), QJsonObject{{QStringLiteral("start"), location(sci, start)},
                                                   {QStringLiteral("end"), location(sci, newEnd)}});
    return j;
}

void activate(MainWindow *w, EditorChild *e)
{
    if (e->isMinimized())
        e->showNormal();
    if (auto *mdi = w->findChild<QMdiArea *>())
        mdi->setActiveSubWindow(e);
}

// Options > MCP Server > "Ask before changes": a question per write tool
// (Allow, Allow for this session, Deny). Non-blocking: the reply follows
// the answer.
void confirmThen(MainWindow *w, const Tool &tool, const QJsonObject &args, const std::function<void()> &run,
                 const Reply &reply)
{
    // "Allow Until Restart" holds for the one tool it was given for, and
    // only as long as the access setting stays as it was.
    static QSet<QString> allowed;
    static QString allowedUnder;
    const QString access = Prefs::text(QStringLiteral("mcp.access"));
    if (access != allowedUnder) {
        allowed.clear();
        allowedUnder = access;
    }
    if (!Prefs::flag(QStringLiteral("mcp.confirmWrites")) || allowed.contains(tool.name)) {
        run();
        return;
    }
    // What is asked for, in the question itself: every argument with the
    // start of its value, so none can be pushed out of sight by another.
    // The whole of it is under Show Details.
    QStringList lines;
    for (auto it = args.begin(); it != args.end(); ++it) {
        QString value = it.value().isString()
                            ? it.value().toString()
                            : QString::fromUtf8(QJsonDocument(QJsonArray{it.value()}).toJson(QJsonDocument::Compact))
                                  .mid(1).chopped(1);
        value.replace(QLatin1Char('\n'), QStringLiteral("⏎"));
        if (value.size() > 160)
            value = value.left(160) + QStringLiteral("…");
        lines << QStringLiteral("%1: %2").arg(it.key(), value);
    }
    if (lines.size() > 12) {
        const int more = int(lines.size()) - 12;
        lines = lines.mid(0, 12);
        lines << QCoreApplication::translate("Mcp", "... and %n more (see Show Details)", nullptr, more);
    }
    QString detail = QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Indented));
    if (detail.size() > 20000)
        detail = detail.left(20000) + QStringLiteral("\n…");
    auto *box = new QMessageBox(QMessageBox::Question, tr("AI Assistant"),
                                tr("An AI assistant connected over MCP wants to: %1").arg(tool.title), QMessageBox::NoButton, w);
    box->setObjectName(QStringLiteral("dialog.mcpConfirm"));
    box->setTextFormat(Qt::PlainText);
    box->setInformativeText(lines.isEmpty() ? tool.description : tool.description + QStringLiteral("\n\n") + lines.join(QLatin1Char('\n')));
    box->setDetailedText(detail);
    QPushButton *allow = box->addButton(tr("Allow"), QMessageBox::AcceptRole);
    QPushButton *session = box->addButton(tr("Allow \"%1\" Until Restart").arg(tool.title), QMessageBox::AcceptRole);
    QPushButton *deny = box->addButton(tr("Deny"), QMessageBox::RejectRole);
    // Deny is what Enter and Escape do: the question opens when the
    // assistant decides, maybe while the user is typing.
    box->setDefaultButton(deny);
    box->setEscapeButton(deny);
    box->setAttribute(Qt::WA_DeleteOnClose);
    QObject::connect(box, &QMessageBox::finished, w, [box, allow, session, run, reply, tool, access] {
        QAbstractButton *b = box->clickedButton();
        if (b != allow && b != session) {
            reply({}, tr("The user denied \"%1\".").arg(tool.title));
            return;
        }
        // The access may have been taken back while the question was open.
        if (Prefs::text(QStringLiteral("mcp.access")) != access || access != QLatin1String("full")) {
            reply({}, tr("MCP access was changed while \"%1\" waited for an answer.").arg(tool.title));
            return;
        }
        if (b == session)
            allowed.insert(tool.name);
        run();
    });
    box->open();
}

// run_tool: how long the answer waits for the tool to end, in seconds.
constexpr int kToolSeconds = 60;
constexpr int kToolSecondsMax = 3600;

Projects::Project *projectFor(MainWindow *w, const QJsonObject &a, QString *error)
{
    Projects::Workspace *ws = w->workspace();
    const QString name = a.value(QStringLiteral("project")).toString();
    if (name.isEmpty()) {
        if (Projects::Project *p = ws->activeProject())
            return p;
        *error = QCoreApplication::translate("Mcp", "No project is open (open one, or create it in the Projects pane).");
        return nullptr;
    }
    for (const auto &p : ws->projects())
        if (p->name == name || QFileInfo(p->fileName) == QFileInfo(name))
            return p.get();
    *error = QCoreApplication::translate("Mcp", "No open project %1 (see list_projects).").arg(name);
    return nullptr;
}

} // namespace

void confirmWrite(MainWindow *w, const Tool &tool, const QJsonObject &args, const std::function<void()> &run,
                  const Reply &reply)
{
    confirmThen(w, tool, args, run, reply);
}

// ------------------------------------------------------------ the tools
//
// One function per tool, as in McpTools.cpp; kWriteTools is their order.

namespace {

// Schema shorthands.
QJsonObject integer(const QString &d) { return prop(QStringLiteral("integer"), d); }
QJsonObject string(const QString &d) { return prop(QStringLiteral("string"), d); }
QJsonObject boolean(const QString &d) { return prop(QStringLiteral("boolean"), d); }
// Pixels as a number, or text like "30%".
QJsonObject size(const QString &d)
{
    return QJsonObject{{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("string")}},
                       {QStringLiteral("description"), d}};
}

// ---------------------------------------------------------------- documents
Tool openFileTool(const Context &c)
{
    return {QStringLiteral("open_file"), tr("Open file"),
            tr("Opens a file in a document window (or activates it if open), optionally at a line and column."),
            schema({{QStringLiteral("path"), string(tr("File path"))},
                    {QStringLiteral("line"), integer(tr("1-based line to go to"))},
                    {QStringLiteral("column"), integer(tr("1-based column"))},
                    {QStringLiteral("language"), string(tr("Scheme name (list_languages); default: from the file name"))},
                    {QStringLiteral("readOnly"), boolean(tr("Open write-protected"))}},
                   {QStringLiteral("path")}),
            true, [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString path = QFileInfo(QDir::fromNativeSeparators(a.value(QStringLiteral("path")).toString())).absoluteFilePath();
                if (!QFileInfo(path).isFile())
                    return reply({}, tr("No such file: %1").arg(path));
                CommandLine::Open o;
                o.file = path;
                o.line = a.value(QStringLiteral("line")).toInt();
                o.column = a.value(QStringLiteral("column")).toInt();
                o.scheme = a.value(QStringLiteral("language")).toString();
                o.readOnly = a.value(QStringLiteral("readOnly")).toBool();
                w->openRequested({o});
                QString error;
                EditorChild *e = findDocument(w, path, &error);
                if (!e)
                    return reply({}, tr("Could not open %1.").arg(path));
                reply(describeDocument(w, e), {});
            }};
}

Tool fixCharactersTool(const Context &c)
{
    return {QStringLiteral("fix_characters"), tr("Fix characters"),
            tr("Tools > Fix Characters on a document (the selection is ignored: the whole text), one undo step: "
               "spaces (non-breaking and unusual spaces -> space), invisible (remove zero-width, soft hyphen, BOM in "
               "the text, direction controls), lookAlikes (curly quotes, dashes, Cyrillic in Latin words -> ASCII), "
               "invalidReplace / invalidRemove / invalidAnsi (bytes that are not UTF-8 -> U+FFFD / removed / read as "
               "ANSI), lineEndings (every line ending the document's). Returns how many were changed."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("fix"), enumProp({QStringLiteral("spaces"), QStringLiteral("invisible"), QStringLiteral("lookAlikes"),
                                                      QStringLiteral("invalidReplace"), QStringLiteral("invalidRemove"),
                                                      QStringLiteral("invalidAnsi"), QStringLiteral("lineEndings")},
                                                     tr("What to fix"))}},
                   {QStringLiteral("fix")}),
            true, onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                QString error;
                const QString id = a.value(QStringLiteral("fix")).toString();
                e->editor()->send(SCI_SETEMPTYSELECTION, e->editor()->send(SCI_GETCURRENTPOS));
                int n = 0;
                if (id == QLatin1String("lineEndings")) {
                    n = EncodingFixes::normalizeLineEndings(e, &error);
                } else {
                    EncodingFixes::Fix fix;
                    if (!EncodingFixes::fixFromId(id, &fix))
                        return reply({}, tr("Unknown fix: %1").arg(id));
                    n = EncodingFixes::applyTo(e, fix, &error);
                }
                if (!error.isEmpty())
                    return reply({}, error);
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("changed"), n);
                reply(j, {});
            })};
}

Tool reinterpretEncodingTool(const Context &c)
{
    return {QStringLiteral("reinterpret_encoding"), tr("Reinterpret encoding"),
            tr("File > Encoding > Reinterpret As: reads the document's bytes (as they are in its current encoding) "
               "again as another encoding, e.g. utf8 for text that shows Ã© instead of é. The text changes, the bytes "
               "stay; one undo step. To convert a file to another encoding instead, use run_command with "
               "file.encoding.<name>."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("encoding"), enumProp({QStringLiteral("utf8"), QStringLiteral("utf16le"),
                                                           QStringLiteral("utf16be"), QStringLiteral("ansi")},
                                                          tr("How to read the bytes"))}},
                   {QStringLiteral("encoding")}),
            true, onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                QString error;
                const TextFile::Encoding to = TextFile::encodingFromName(a.value(QStringLiteral("encoding")).toString());
                if (!EncodingFixes::reinterpretAs(e, to, &error))
                    return reply({}, error);
                reply(describeDocument(w, e), {});
            })};
}

// Not a read tool although it changes no text: it brings a window to
// the front and selects in it, and what the user types next would go
// there and replace that selection.
Tool showBytesTool(const Context &c)
{
    return {QStringLiteral("show_bytes"), tr("Show bytes"),
            tr("Opens View > Byte View for a document and selects bytes there (and their characters in the text), "
               "to point the user at exactly these bytes."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("offset"), integer(tr("First byte"))},
                    {QStringLiteral("length"), integer(tr("Bytes to select (default 1)"))}},
                   {QStringLiteral("offset")}),
            true, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                activate(w, e);
                e->setByteViewVisible(true);
                ByteView *bv = e->byteView();
                const qint64 size = bv->map().size();
                const qint64 offset = qint64(a.value(QStringLiteral("offset")).toDouble());
                if (offset < 0 || offset >= size)
                    return reply({}, tr("Offset %1 is outside the file (0..%2).").arg(offset).arg(size - 1));
                const qint64 length = std::clamp<qint64>(qint64(a.value(QStringLiteral("length")).toDouble(1)), 1, size - offset);
                bv->setCaret(offset + length, offset);
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("offset"), double(offset));
                j.insert(QStringLiteral("length"), double(length));
                reply(j, {});
            })};
}

Tool followFileTool(const Context &c)
{
    return {QStringLiteral("follow_file"), tr("Follow file"),
            tr("Follows a file like tail -f (View > Follow File): opens it if needed, shows new lines as they are "
               "written, read-only while following. on=false stops and loads the whole file again. Read what came in "
               "with get_new_lines."),
            schema({{QStringLiteral("path"), string(tr("File path (or use document)"))},
                    {QStringLiteral("document"), docProp()},
                    {QStringLiteral("on"), boolean(tr("Follow (default true) or stop following"))}}),
            true, [w = c.w](const QJsonObject &a, const Reply &reply) {
                const bool on = a.value(QStringLiteral("on")).toBool(true);
                EditorChild *e = nullptr;
                QString error;
                if (a.contains(QStringLiteral("path"))) {
                    const QString path = QFileInfo(QDir::fromNativeSeparators(a.value(QStringLiteral("path")).toString())).absoluteFilePath();
                    if (on && !QFileInfo(path).isFile())
                        return reply({}, tr("No such file: %1").arg(path));
                    if (on)
                        w->openFiles({path});
                    e = findDocument(w, path, &error);
                } else {
                    e = findDocument(w, a.value(QStringLiteral("document")), &error);
                }
                if (!e)
                    return reply({}, error.isEmpty() ? tr("The file is not open.") : error);
                if (e->isUntitled())
                    return reply({}, tr("%1 has no file to follow.").arg(e->displayName()));
                if (on && !e->isFollowing() && e->isModified())
                    return reply({}, tr("%1 has unsaved changes; save or revert it first.").arg(e->displayName()));
                e->setFollowing(on);
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("following"), e->isFollowing());
                if (FollowSession *f = e->followSession())
                    j.insert(QStringLiteral("offset"), double(f->offset()));
                reply(j, {});
            }};
}

Tool newDocumentTool(const Context &c)
{
    return {QStringLiteral("new_document"), tr("New document"), tr("Opens a new, unsaved document, optionally with text."),
            schema({{QStringLiteral("language"), string(tr("Scheme name (list_languages); default: plain text"))},
                    {QStringLiteral("text"), string(tr("Initial text"))}}),
            true, [w = c.w](const QJsonObject &a, const Reply &reply) {
                EditorChild *e = w->newDocument(a.value(QStringLiteral("language")).toString());
                if (!e)
                    return reply({}, tr("Could not create a document."));
                const QString text = a.value(QStringLiteral("text")).toString();
                if (!text.isEmpty())
                    replaceRange(w, e, 0, 0, toDocument(e, text), false);
                reply(describeDocument(w, e), {});
            }};
}

Tool activateDocumentTool(const Context &c)
{
    return {QStringLiteral("activate_document"), tr("Activate document"), tr("Brings a document window to the front."),
            schema({{QStringLiteral("document"), docProp()}}, {QStringLiteral("document")}), true,
            onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &, const Reply &reply) {
                activate(w, e);
                reply(describeDocument(w, e), {});
            })};
}

// ---------------------------------------------------------------- sessions
Tool saveSessionTool(const Context &c)
{
    return {QStringLiteral("save_session"), tr("Save session"),
            tr("Saves the open windows, layout and unsaved text as a named session (File > Sessions > Save Session "
               "As) and continues in it. Without a name: saves the current session now."),
            schema({{QStringLiteral("name"), string(tr("Session name: letters, digits, space, - _ ."))}}), true,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                SessionManager *sm = w->session();
                const QString name = a.value(QStringLiteral("name")).toString(sm->name()).trimmed();
                if (name.isEmpty())
                    return reply({}, tr("No session is open; give a name."));
                QString error;
                if (!sm->saveAs(name, &error))
                    return reply({}, error);
                reply(QJsonObject{{QStringLiteral("session"), name}}, {});
            }};
}

Tool openSessionTool(const Context &c)
{
    return {QStringLiteral("open_session"), tr("Open session"),
            tr("Saves the current session, closes all windows (their state is in that session) and opens a saved "
               "session (get_session lists them)."),
            schema({{QStringLiteral("name"), string(tr("Session name"))}}, {QStringLiteral("name")}), true,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString name = a.value(QStringLiteral("name")).toString();
                QString error;
                if (!w->session()->open(name, &error))
                    return reply({}, error);
                reply(QJsonObject{{QStringLiteral("session"), name},
                                  {QStringLiteral("documents"), int(w->editors().size())}},
                      {});
            }};
}

Tool setWindowGeometryTool(const Context &c)
{
    return {QStringLiteral("set_window_geometry"), tr("Set window geometry"),
            tr("Moves or resizes a document window inside the window area, or maximises/minimises it. Sizes are "
               "pixels (400) or percent of the window area (\"30%\"); omitted values stay as they are."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("x"), size(tr("Left edge: pixels or percent"))},
                    {QStringLiteral("y"), size(tr("Top edge: pixels or percent"))},
                    {QStringLiteral("width"), size(tr("Width: pixels or percent"))},
                    {QStringLiteral("height"), size(tr("Height: pixels or percent"))},
                    {QStringLiteral("state"),
                     enumProp({QStringLiteral("normal"), QStringLiteral("maximized"), QStringLiteral("minimized")},
                              tr("Window state (default: normal when a size or position is given)"))}}),
            true, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                auto *mdi = w->findChild<QMdiArea *>();
                if (!mdi)
                    return reply({}, tr("No window area."));
                const QSize area = mdi->viewport()->size();
                // "30%" of the area, or pixels; -1 when absent.
                auto value = [&](const char *key, int total, bool *ok) {
                    const QJsonValue v = a.value(QLatin1String(key));
                    *ok = true;
                    if (v.isUndefined() || v.isNull())
                        return -1;
                    if (v.isDouble())
                        return int(v.toDouble());
                    QString s = v.toString().trimmed();
                    const bool percent = s.endsWith('%');
                    if (percent)
                        s.chop(1);
                    const double n = s.trimmed().toDouble(ok);
                    if (!*ok || n < 0)
                        return *ok = false, -1;
                    return percent ? int(total * n / 100.0 + 0.5) : int(n);
                };
                bool ok[4];
                const int x = value("x", area.width(), &ok[0]);
                const int y = value("y", area.height(), &ok[1]);
                const int width = value("width", area.width(), &ok[2]);
                const int height = value("height", area.height(), &ok[3]);
                if (!(ok[0] && ok[1] && ok[2] && ok[3]))
                    return reply({}, tr("Sizes and positions are pixels (400) or percent (\"30%\")."));
                const QString state = a.value(QStringLiteral("state")).toString();
                const bool change = x >= 0 || y >= 0 || width >= 0 || height >= 0 || !state.isEmpty();
                if (!change) {
                    // Only asks: report without bringing the window to the front.
                } else if (state == QLatin1String("maximized")) {
                    e->showMaximized();
                } else if (state == QLatin1String("minimized")) {
                    e->showMinimized();
                } else {
                    if (e->isMaximized() || e->isMinimized())
                        e->showNormal();
                    QRect g = e->geometry();
                    if (x >= 0)
                        g.moveLeft(x);
                    if (y >= 0)
                        g.moveTop(y);
                    if (width >= 0)
                        g.setWidth(qMax(width, e->minimumSizeHint().width()));
                    if (height >= 0)
                        g.setHeight(qMax(height, e->minimumSizeHint().height()));
                    e->setGeometry(g);
                }
                if (change)
                    activate(w, e);
                QJsonObject j = describeDocument(w, e);
                const QRect g = e->geometry();
                j.insert(QStringLiteral("geometry"), QJsonObject{{QStringLiteral("x"), g.x()}, {QStringLiteral("y"), g.y()},
                                                                 {QStringLiteral("width"), g.width()},
                                                                 {QStringLiteral("height"), g.height()}});
                j.insert(QStringLiteral("area"), QJsonObject{{QStringLiteral("width"), area.width()},
                                                             {QStringLiteral("height"), area.height()}});
                reply(j, {});
            })};
}

Tool saveDocumentTool(const Context &c)
{
    return {QStringLiteral("save_document"), tr("Save document"),
            tr("Saves a document (keeping its encoding and line endings), or saves it under a new path. Unsaved new "
               "documents need a path."),
            schema({{QStringLiteral("document"), docProp()}, {QStringLiteral("path"), string(tr("Save as this file"))}}), true,
            onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                QString error;
                QString path = a.value(QStringLiteral("path")).toString();
                if (path.isEmpty() && e->isUntitled())
                    return reply({}, tr("%1 has never been saved: give a path.").arg(e->displayName()));
                if (path.isEmpty())
                    path = e->filePath();
                path = QFileInfo(QDir::fromNativeSeparators(path)).absoluteFilePath();
                if (!e->saveTo(path, &error))
                    return reply({}, error.isEmpty() ? tr("Could not save %1.").arg(path) : error);
                reply(describeDocument(w, e), {});
            })};
}

Tool closeDocumentTool(const Context &c)
{
    return {QStringLiteral("close_document"), tr("Close document"),
            tr("Closes a document window. A modified document is only closed with discardChanges (its changes are "
               "lost)."),
            schema({{QStringLiteral("document"), docProp()}, {QStringLiteral("discardChanges"), boolean(tr("Close without saving"))}}),
            true, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                if (e->isModified() && !a.value(QStringLiteral("discardChanges")).toBool())
                    return reply({}, tr("%1 has unsaved changes: save_document first, or pass discardChanges.").arg(e->displayName()));
                const int id = documentId(e);
                for (ScintillaEditBase *v : e->views())
                    v->send(SCI_SETSAVEPOINT);
                e->close();
                reply(QJsonObject{{QStringLiteral("closed"), id}}, {});
            })};
}

// ---------------------------------------------------------------- editing
Tool setTextTool(const Context &c)
{
    return {QStringLiteral("set_text"), tr("Set text"), tr("Replaces the whole text of a document (one undo step)."),
            schema({{QStringLiteral("document"), docProp()}, {QStringLiteral("text"), string(tr("The new text"))}},
                   {QStringLiteral("text")}),
            true, onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                // Only the lines that differ change (caret, folds and bookmarks
                // stay) and light up.
                const Fade::Changes c = Fade::replaceText(e->views(), toDocument(e, a.value(QStringLiteral("text")).toString()));
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("changes"), c.hunks);
                j.insert(QStringLiteral("linesAdded"), c.added);
                j.insert(QStringLiteral("linesRemoved"), c.removed);
                reply(j, {});
            })};
}

Tool insertTextTool(const Context &c)
{
    return {QStringLiteral("insert_text"), tr("Insert text"),
            tr("Inserts text at a 1-based line and column (default: at the caret, replacing the selection)."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("text"), string(tr("Text to insert; \\n becomes the document's line ending"))},
                    {QStringLiteral("line"), integer(tr("1-based line"))},
                    {QStringLiteral("column"), integer(tr("1-based column (default 1)"))}},
                   {QStringLiteral("text")}),
            true, onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                ScintillaEditBase *sci = e->editor();
                sptr_t start = sci->send(SCI_GETSELECTIONSTART), end = sci->send(SCI_GETSELECTIONEND);
                if (a.contains(QStringLiteral("line"))) {
                    const int lines = int(sci->send(SCI_GETLINECOUNT));
                    const int line = a.value(QStringLiteral("line")).toInt();
                    if (line > lines) {   // after the last line: append
                        start = end = sci->send(SCI_GETLENGTH);
                    } else {
                        start = end = positionOf(sci, line, a.value(QStringLiteral("column")).toInt(1));
                    }
                }
                reply(replaceRange(w, e, start, end, toDocument(e, a.value(QStringLiteral("text")).toString())), {});
            })};
}

Tool replaceLinesTool(const Context &c)
{
    return {QStringLiteral("replace_lines"), tr("Replace lines"),
            tr("Replaces lines startLine..endLine (1-based, inclusive) with text (one undo step). Empty text deletes "
               "the lines. endLine = startLine - 1 inserts before startLine; startLine = lines + 1 appends."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("startLine"), integer(tr("First line to replace"))},
                    {QStringLiteral("endLine"), integer(tr("Last line to replace (inclusive)"))},
                    {QStringLiteral("text"), string(tr("New lines (a final line break is optional)"))}},
                   {QStringLiteral("startLine"), QStringLiteral("endLine"), QStringLiteral("text")}),
            true, onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                ScintillaEditBase *sci = e->editor();
                const int lines = int(sci->send(SCI_GETLINECOUNT));
                const int first = a.value(QStringLiteral("startLine")).toInt();
                const int last = a.value(QStringLiteral("endLine")).toInt();
                if (first < 1 || first > lines + 1 || last < first - 1 || last > lines)
                    return reply({}, tr("Lines %1..%2 are outside the document (1..%3).").arg(first).arg(last).arg(lines));
                QString text = a.value(QStringLiteral("text")).toString();
                if (text.endsWith(QLatin1Char('\n')))
                    text.chop(1);
                const sptr_t length = sci->send(SCI_GETLENGTH);
                if (last == first - 1) {
                    // Insert before `first` (or append after the last line).
                    if (first > lines) {
                        const bool needBreak = length > 0 && sci->send(SCI_POSITIONFROMLINE, uptr_t(lines - 1)) != length;
                        return reply(replaceRange(w, e, length, length, toDocument(e, (needBreak ? QStringLiteral("\n") : QString()) + text)), {});
                    }
                    const sptr_t at = sci->send(SCI_POSITIONFROMLINE, uptr_t(first - 1));
                    return reply(replaceRange(w, e, at, at, toDocument(e, text + QLatin1Char('\n'))), {});
                }
                sptr_t start = sci->send(SCI_POSITIONFROMLINE, uptr_t(first - 1));
                sptr_t end = sci->send(SCI_GETLINEENDPOSITION, uptr_t(last - 1));
                if (text.isEmpty() && a.value(QStringLiteral("text")).toString().isEmpty()) {
                    // Delete the lines with their line break.
                    if (last < lines)
                        end = sci->send(SCI_POSITIONFROMLINE, uptr_t(last));
                    else if (first > 1)
                        start = sci->send(SCI_GETLINEENDPOSITION, uptr_t(first - 2));
                }
                reply(replaceRange(w, e, start, end, toDocument(e, text)), {});
            })};
}

Tool replaceTextTool(const Context &c)
{
    return {QStringLiteral("replace_text"), tr("Replace text"),
            tr("Finds text (or a PCRE regex, with $1 / \\1 groups in the replacement) in a document and replaces it, "
               "one undo step. Without all the match must be unique, so the change lands where intended."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("find"), string(tr("Text or regular expression"))},
                    {QStringLiteral("replace"), string(tr("Replacement"))},
                    {QStringLiteral("regex"), boolean(tr("find is a regular expression"))},
                    {QStringLiteral("matchCase"), boolean(tr("Case-sensitive (default true)"))},
                    {QStringLiteral("all"), boolean(tr("Replace every match (default: exactly one must exist)"))}},
                   {QStringLiteral("find"), QStringLiteral("replace")}),
            true, onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                FileSearch::Request r;
                r.findText = a.value(QStringLiteral("find")).toString();
                r.replaceText = a.value(QStringLiteral("replace")).toString();
                r.regex = a.value(QStringLiteral("regex")).toBool();
                r.matchCase = a.value(QStringLiteral("matchCase")).toBool(true);
                if (r.findText.isEmpty())
                    return reply({}, tr("find is empty."));
                if (const QString bad = FileSearch::validate(r); !bad.isEmpty())
                    return reply({}, bad);
                ScintillaEditBase *sci = e->editor();
                const QString text = QString::fromUtf8(documentText(sci));
                const QVector<FileSearch::Hit> hits = FileSearch::findHits(r, text);
                if (hits.isEmpty())
                    return reply({}, tr("Not found in %1.").arg(e->displayName()));
                const bool all = a.value(QStringLiteral("all")).toBool();
                if (!all && hits.size() > 1)
                    return reply({}, tr("Found %1 times; add surrounding text to make it unique, or pass all.").arg(hits.size()));
                const QString eol = eolText(e);
                sci->send(SCI_BEGINUNDOACTION);
                sptr_t firstStart = -1, lastEnd = 0;
                for (int i = int(hits.size()) - 1; i >= 0; --i) {   // back to front: positions stay valid
                    const FileSearch::Hit &h = hits[i];
                    const sptr_t start = text.left(h.start).toUtf8().size();
                    const sptr_t end = start + text.mid(h.start, h.length).toUtf8().size();
                    QString rep = h.replacement;
                    rep.replace(QLatin1String("\r\n"), QLatin1String("\n"));
                    if (eol != QLatin1String("\n"))
                        rep.replace(QLatin1Char('\n'), eol);
                    const QByteArray bytes = rep.toUtf8();
                    sci->send(SCI_SETTARGETRANGE, uptr_t(start), end);
                    sci->send(SCI_REPLACETARGET, uptr_t(bytes.size()), reinterpret_cast<sptr_t>(bytes.constData()));
                    Fade::range(sci, start, start + bytes.size());
                    if (i == int(hits.size()) - 1)
                        lastEnd = start + bytes.size();
                    firstStart = start;
                }
                sci->send(SCI_ENDUNDOACTION);
                if (hits.size() == 1)
                    sci->send(SCI_SETSEL, uptr_t(firstStart), lastEnd);
                sci->send(SCI_SCROLLRANGE, uptr_t(lastEnd), firstStart);
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("replaced"), int(hits.size()));
                j.insert(QStringLiteral("firstChange"), location(sci, firstStart));
                reply(j, {});
            })};
}

Tool applyPatchTool(const Context &c)
{
    return {QStringLiteral("apply_patch"), tr("Apply patch"),
            tr("Applies a unified diff (diff -u) to a document as one undo step. Hunks are found near their stated "
               "line numbers (or anywhere after the previous hunk), so small offsets do not matter. All or nothing."),
            schema({{QStringLiteral("document"), docProp()}, {QStringLiteral("diff"), string(tr("Unified diff for this document"))}},
                   {QStringLiteral("diff")}),
            true, onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                QString error;
                ScintillaEditBase *sci = e->editor();
                const QString before = QString::fromUtf8(documentText(sci));
                const Patch::Result p = Patch::apply(before, a.value(QStringLiteral("diff")).toString());
                if (!p.ok)
                    return reply({}, p.error);
                // Replace only the changed middle part, so markers and folds elsewhere stay.
                const QByteArray oldBytes = before.toUtf8(), newBytes = p.text.toUtf8();
                int head = 0;
                while (head < oldBytes.size() && head < newBytes.size() && oldBytes[head] == newBytes[head])
                    ++head;
                int tail = 0;
                while (tail < oldBytes.size() - head && tail < newBytes.size() - head
                       && oldBytes[oldBytes.size() - 1 - tail] == newBytes[newBytes.size() - 1 - tail])
                    ++tail;
                // Whole UTF-8 characters only.
                while (head > 0 && head < oldBytes.size() && (uchar(oldBytes[head]) & 0xC0) == 0x80)
                    --head;
                while (tail > 0 && (uchar(oldBytes[oldBytes.size() - tail]) & 0xC0) == 0x80)
                    --tail;
                QJsonObject j = replaceRange(w, e, head, oldBytes.size() - tail, newBytes.mid(head, newBytes.size() - tail - head));
                j.insert(QStringLiteral("hunks"), p.hunks);
                reply(j, {});
            })};
}

Tool selectTool(const Context &c)
{
    return {QStringLiteral("select"), tr("Select"),
            tr("Activates a document and selects a range (or puts the caret at a line/column), scrolled into view. "
               "Useful to show the user a place."),
            schema({{QStringLiteral("document"), docProp()},
                    {QStringLiteral("startLine"), integer(tr("1-based line"))},
                    {QStringLiteral("startColumn"), integer(tr("1-based column (default 1)"))},
                    {QStringLiteral("endLine"), integer(tr("End line (default: startLine)"))},
                    {QStringLiteral("endColumn"), integer(tr("End column (default: startColumn; 0 = line end)"))}},
                   {QStringLiteral("startLine")}),
            true, onDocument(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                ScintillaEditBase *sci = e->editor();
                const int sl = a.value(QStringLiteral("startLine")).toInt();
                const int sc = a.value(QStringLiteral("startColumn")).toInt(1);
                const int el = a.value(QStringLiteral("endLine")).toInt(sl);
                const int ec = a.value(QStringLiteral("endColumn")).toInt(el == sl ? sc : 1);
                const sptr_t start = positionOf(sci, sl, sc);
                const sptr_t end = ec == 0 ? sci->send(SCI_GETLINEENDPOSITION, uptr_t(std::max(0, el - 1)))
                                           : positionOf(sci, el, ec);
                activate(w, e);
                sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, uptr_t(std::max(0, sl - 1)));
                sci->send(SCI_SETSEL, uptr_t(start), end);
                sci->send(SCI_SCROLLRANGE, uptr_t(end), start);
                reply(QJsonObject{{QStringLiteral("id"), documentId(e)},
                                  {QStringLiteral("start"), location(sci, start)},
                                  {QStringLiteral("end"), location(sci, end)},
                                  {QStringLiteral("text"), rangeText(sci, std::min(start, end), std::max(start, end)).left(2000)}},
                      {});
            })};
}

Tool undoTool(const Context &c)
{
    return {QStringLiteral("undo"), tr("Undo"), tr("Undoes the last change in a document (Edit > Undo), steps times."),
            schema({{QStringLiteral("document"), docProp()}, {QStringLiteral("steps"), integer(tr("How many (default 1)"))}}), true,
            onEditable(c.w, [w = c.w](EditorChild *e, const QJsonObject &a, const Reply &reply) {
                ScintillaEditBase *sci = e->editor();
                int done = 0;
                for (int i = 0; i < a.value(QStringLiteral("steps")).toInt(1) && sci->send(SCI_CANUNDO); ++i, ++done)
                    sci->send(SCI_UNDO);
                QJsonObject j = describeDocument(w, e);
                j.insert(QStringLiteral("undone"), done);
                reply(j, {});
            })};
}

// ---------------------------------------------------------------- commands and tools
Tool runCommandTool(const Context &c)
{
    return {QStringLiteral("run_command"), tr("Run command"),
            tr("Runs a menu command by id (list_commands), as if the user chose it, on the active document. "
               "Commands that open a dialog leave it open for the user; the reply comes first."),
            schema({{QStringLiteral("id"), string(tr("Command id, e.g. edit.line.duplicate"))}}, {QStringLiteral("id")}), true,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString id = a.value(QStringLiteral("id")).toString();
                QAction *act = w->command(id);
                if (!act)
                    return reply({}, tr("Unknown command %1 (see list_commands).").arg(id));
                if (!act->isEnabled()) {
                    const QString why = act->property("pnqtReason").toString();
                    return reply({}, tr("%1 is disabled%2").arg(id, why.isEmpty() ? QStringLiteral(".") : QStringLiteral(": ") + why));
                }
                // After the reply: a command may open a modal dialog.
                reply(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("triggered"), true}}, {});
                QPointer<QAction> p(act);
                QTimer::singleShot(0, w, [p] {
                    if (p && p->isEnabled())
                        p->trigger();
                });
            }};
}

Tool runToolTool(const Context &c)
{
    return {QStringLiteral("run_tool"), tr("Run tool"),
            tr("Runs a user tool (Tools menu; list with list_tools) for the active document and returns its exit code "
               "and the output it wrote to the Output pane. Tools that ask for parameters ask the user. A tool that "
               "has not ended after timeout seconds keeps running: the reply then has running=true and the output so "
               "far, read_output shows the rest, and run_command tools.stopTools ends it."),
            schema({{QStringLiteral("name"), string(tr("Tool name as in the Tools menu"))},
                    {QStringLiteral("timeout"), integer(tr("Seconds to wait for the tool to end (default 60, up to 3600)"))}},
                   {QStringLiteral("name")}),
            true,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString name = a.value(QStringLiteral("name")).toString();
                EditorChild *e = w->activeEditor();
                const QList<Tools::Tool> tools =
                    w->toolStore().menuTools(e ? e->schemeName() : QString(), !w->workspace()->isEmpty());
                const Tools::Tool *tool = nullptr;
                for (const Tools::Tool &t : tools)
                    if (QString(t.name).remove(QLatin1Char('&')) == QString(name).remove(QLatin1Char('&')))
                        tool = &t;
                if (!tool)
                    return reply({}, tr("No tool %1 for the active document (see list_tools).").arg(name));
                OutputView *out = w->outputPane()->view();
                const int before = int(out->text().size());
                ToolRun *run = w->runTool(*tool);
                if (!run)
                    return reply({}, tr("%1 was not started (cancelled, or saving first failed).").arg(name));
                QPointer<OutputView> outp(out);
                const auto written = [outp, before] {
                    const QString text = outp ? outp->text() : QString();
                    return (text.size() >= before ? text.mid(before) : text).right(20000);
                };
                // One answer: when the tool ends, or when it has taken too long
                // (a server, a tool waiting for input: it would never come).
                auto answered = std::make_shared<bool>(false);
                QObject::connect(run, &ToolRun::finished, w, [reply, written, name, answered](int code, bool ok) {
                    if (*answered)
                        return;
                    *answered = true;
                    reply(QJsonObject{{QStringLiteral("tool"), name},
                                      {QStringLiteral("exitCode"), code},
                                      {QStringLiteral("ok"), ok},
                                      {QStringLiteral("output"), written()}},
                          {});
                });
                const int seconds = std::clamp(a.value(QStringLiteral("timeout")).toInt(kToolSeconds), 1, kToolSecondsMax);
                QTimer::singleShot(seconds * 1000, run, [reply, written, name, answered, seconds] {
                    if (*answered)
                        return;
                    *answered = true;
                    reply(QJsonObject{{QStringLiteral("tool"), name},
                                      {QStringLiteral("running"), true},
                                      {QStringLiteral("seconds"), seconds},
                                      {QStringLiteral("output"), written()},
                                      {QStringLiteral("note"), tr("Still running: it was not stopped. read_output shows what it "
                                                                  "writes; run_command tools.stopTools ends it.")}},
                          {});
                });
            }};
}

Tool replaceInFilesTool(const Context &c)
{
    QJsonObject rifProps{
        {QStringLiteral("pattern"), string(tr("Text or regular expression (PCRE) to find"))},
        {QStringLiteral("replacement"), string(tr("Replacement ($1 or \\1 for groups with regex)"))},
        {QStringLiteral("regex"), boolean(tr("pattern is a regular expression"))},
        {QStringLiteral("matchCase"), boolean(tr("Case-sensitive"))},
        {QStringLiteral("wholeWord"), boolean(tr("Whole words only"))},
        {QStringLiteral("folder"), string(tr("Folder (default: the active project's folder)"))},
        {QStringLiteral("files"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
        {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
        {QStringLiteral("description"), tr("These files instead of a folder")}}},
        {QStringLiteral("masks"), string(tr("File masks, e.g. \"*.cpp;*.h\""))},
        {QStringLiteral("subfolders"), boolean(tr("Include subfolders (default true)"))},
        {QStringLiteral("apply"), boolean(tr("false (default): only preview the changes; true: replace"))},
        {QStringLiteral("backups"), boolean(tr("Write <file>.bak before changing a file"))}};
    return {QStringLiteral("replace_in_files"), tr("Replace in files"),
            tr("Replace in Files: first a preview (each change's line before and after), then with apply=true the "
               "replacement. Open documents are changed in the editor (unsaved); other files keep their encoding and "
               "line endings. Search > Undo Replace in Files can restore everything."),
            schema(rifProps, {QStringLiteral("pattern"), QStringLiteral("replacement")}), true,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                FileSearch::Request r;
                r.findText = a.value(QStringLiteral("pattern")).toString();
                r.replaceText = a.value(QStringLiteral("replacement")).toString();
                r.regex = a.value(QStringLiteral("regex")).toBool();
                r.matchCase = a.value(QStringLiteral("matchCase")).toBool();
                r.wholeWord = a.value(QStringLiteral("wholeWord")).toBool();
                r.preview = true;
                if (r.findText.isEmpty())
                    return reply({}, tr("pattern is empty."));
                if (const QString bad = FileSearch::validate(r); !bad.isEmpty())
                    return reply({}, bad);
                for (const QJsonValue &f : a.value(QStringLiteral("files")).toArray())
                    r.files << QDir::fromNativeSeparators(f.toString());
                QString folder = QDir::fromNativeSeparators(a.value(QStringLiteral("folder")).toString());
                if (folder.isEmpty() && r.files.isEmpty())
                    if (Projects::Project *p = w->workspace()->activeProject(); p && !p->fileName.isEmpty())
                        folder = QFileInfo(p->fileName).absolutePath();
                if (folder.isEmpty() && r.files.isEmpty())
                    return reply({}, tr("Give a folder or files."));
                if (!folder.isEmpty()) {
                    if (!QFileInfo(folder).isDir())
                        return reply({}, tr("Not a folder: %1").arg(folder));
                    r.folders << folder;
                }
                r.masks = a.value(QStringLiteral("masks")).toString();
                r.subfolders = a.value(QStringLiteral("subfolders")).toBool(true);
                for (EditorChild *e : w->editors())
                    r.openDocuments.insert(e->isUntitled() ? e->displayName() : e->filePath(), documentText(e->editor()));
                const bool apply = a.value(QStringLiteral("apply")).toBool();
                const bool backups = a.value(QStringLiteral("backups")).toBool();
                auto *searcher = new FileSearch::Searcher(w);
                auto changes = std::make_shared<QVector<FileSearch::FileChanges>>();
                QObject::connect(searcher, &FileSearch::Searcher::changesFound, searcher,
                                 [changes](const FileSearch::FileChanges &c) { changes->append(c); });
                QObject::connect(searcher, &FileSearch::Searcher::finished, searcher,
                                 [w, searcher, changes, r, apply, backups, reply](const FileSearch::Summary &) {
                                     searcher->deleteLater();
                                     int total = 0;
                                     QJsonArray files;
                                     QVector<FileReplace::Selection> selections;
                                     for (const FileSearch::FileChanges &fc : std::as_const(*changes)) {
                                         QJsonArray list;
                                         FileReplace::Selection sel{fc.file, fc.fingerprint, {}};
                                         for (int i = 0; i < fc.changes.size(); ++i) {
                                             const FileSearch::Change &c = fc.changes[i];
                                             sel.changes << i;
                                             ++total;
                                             if (list.size() < 200)
                                                 list.append(QJsonObject{{QStringLiteral("line"), c.line},
                                                                         {QStringLiteral("before"), c.before},
                                                                         {QStringLiteral("after"), c.after}});
                                         }
                                         selections << sel;
                                         files.append(QJsonObject{{QStringLiteral("file"), QDir::toNativeSeparators(fc.file)},
                                                                  {QStringLiteral("changes"), list}});
                                     }
                                     QJsonObject j{{QStringLiteral("changes"), total}, {QStringLiteral("files"), files},
                                                   {QStringLiteral("applied"), false}};
                                     if (apply && total > 0) {
                                         FileReplace::Options opt;
                                         opt.backups = backups;
                                         opt.openDocument = [w](const QString &file) { return w->openDocumentEditor(file); };
                                         const FileReplace::Outcome o = FileReplace::apply(r, selections, opt);
                                         w->recordReplaceInFiles(o.batch);
                                         j.insert(QStringLiteral("applied"), true);
                                         j.insert(QStringLiteral("replaced"), o.replaced);
                                         j.insert(QStringLiteral("filesChanged"), o.files);
                                         j.insert(QStringLiteral("openDocumentsChanged"), o.openDocuments);
                                         if (!o.skipped.isEmpty())
                                             j.insert(QStringLiteral("skipped"), QJsonArray::fromStringList(o.skipped));
                                     }
                                     reply(j, {});
                                 });
                searcher->start(r);
            }};
}

// ---------------------------------------------------------------- settings, dialogs, diff
Tool setSettingTool(const Context &)
{
    return {QStringLiteral("set_setting"), tr("Set setting"),
            tr("Changes an option by id (list_settings). It applies immediately, like in Tools > Options. A null "
               "value resets it to the default."),
            schema({{QStringLiteral("id"), string(tr("Option id"))},
                    {QStringLiteral("value"), QJsonObject{{QStringLiteral("description"), tr("New value (boolean, integer, string or choice value); null resets")}}}},
                   {QStringLiteral("id"), QStringLiteral("value")}),
            true, [](const QJsonObject &a, const Reply &reply) {
                auto &reg = Prefs::Registry::instance();
                const QString id = a.value(QStringLiteral("id")).toString();
                const Prefs::Option *o = reg.option(id);
                if (!o)
                    return reply({}, tr("Unknown setting %1 (see list_settings).").arg(id));
                if (id.startsWith(QLatin1String("mcp.")))
                    return reply({}, tr("MCP settings can only be changed by the user."));
                if (!o->unavailable.isEmpty())
                    return reply({}, o->unavailable);
                const QJsonValue v = a.value(QStringLiteral("value"));
                if (v.isNull()) {
                    reg.reset(id);
                } else {
                    if (o->type == Prefs::Type::Choice) {
                        bool known = false;
                        for (const Prefs::Choice &c : o->allChoices())
                            known = known || c.value.toString() == v.toVariant().toString();
                        if (!known)
                            return reply({}, tr("%1 is not a choice of %2 (see get_setting).").arg(v.toVariant().toString(), id));
                    }
                    if (o->type == Prefs::Type::Int && (v.toInt() < o->min || v.toInt() > o->max))
                        return reply({}, tr("%1 must be between %2 and %3.").arg(id).arg(o->min).arg(o->max));
                    reg.setValue(id, v.toVariant());
                }
                reply(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("value"), QJsonValue::fromVariant(reg.value(id))}}, {});
            }};
}

Tool openOptionsTool(const Context &c)
{
    return {QStringLiteral("open_options"), tr("Open Options"),
            tr("Opens Tools > Options for the user, at an option id or page id (the option is highlighted)."),
            schema({{QStringLiteral("id"), string(tr("Option or page id"))}}), true,
            [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString id = a.value(QStringLiteral("id")).toString();
                auto &reg = Prefs::Registry::instance();
                if (!id.isEmpty() && !reg.option(id) && !reg.page(id))
                    return reply({}, tr("Unknown option or page %1.").arg(id));
                reply(QJsonObject{{QStringLiteral("opened"), true}}, {});
                QTimer::singleShot(0, w, [w, id] { w->optionsDialog(id); });   // modal: after the reply
            }};
}

Tool showDiffTool(const Context &c)
{
    return {QStringLiteral("show_diff"), tr("Show diff"),
            tr("Opens the Diff Result window for two files (open files as edited) so the user can review changes "
               "side by side."),
            schema({{QStringLiteral("a"), string(tr("Old file"))}, {QStringLiteral("b"), string(tr("New file"))}},
                   {QStringLiteral("a"), QStringLiteral("b")}),
            true, [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString left = QDir::fromNativeSeparators(a.value(QStringLiteral("a")).toString());
                const QString right = QDir::fromNativeSeparators(a.value(QStringLiteral("b")).toString());
                for (const QString &f : {left, right})
                    if (!QFileInfo(f).isFile())
                        return reply({}, tr("No such file: %1").arg(f));
                w->compareFiles(left, right);
                reply(QJsonObject{{QStringLiteral("opened"), true}}, {});
            }};
}

// ---------------------------------------------------------------- projects
Tool addToProjectTool(const Context &c)
{
    return {QStringLiteral("add_to_project"), tr("Add to project"),
            tr("Adds files to a project (default: the active one), optionally into a folder path like \"src/ui\" "
               "(created if missing), and saves the project."),
            schema({{QStringLiteral("files"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
                                                         {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
                                                         {QStringLiteral("description"), tr("Files to add")}}},
                    {QStringLiteral("project"), string(tr("Project name or .pnproj path"))},
                    {QStringLiteral("folder"), string(tr("Folder inside the project, e.g. src/ui"))}},
                   {QStringLiteral("files")}),
            true, [w = c.w](const QJsonObject &a, const Reply &reply) {
                QString error;
                Projects::Project *p = projectFor(w, a, &error);
                if (!p)
                    return reply({}, error);
                Projects::Node *parent = p;
                for (const QString &name : a.value(QStringLiteral("folder")).toString().split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
                    Projects::Node *next = nullptr;
                    for (const auto &c : parent->children)
                        if (c->isFolder() && c->name == name)
                            next = c.get();
                    if (next && next->inMagicFolder())
                        return reply({}, tr("%1 is a magic folder: its files come from disk.").arg(name));
                    if (!next) {
                        auto f = std::make_unique<Projects::Node>();
                        f->kind = Projects::Node::FolderNode;
                        f->name = name;
                        next = parent->add(std::move(f));
                    }
                    parent = next;
                }
                QJsonArray added;
                for (const QJsonValue &v : a.value(QStringLiteral("files")).toArray()) {
                    const QString path = QFileInfo(QDir::fromNativeSeparators(v.toString())).absoluteFilePath();
                    if (Projects::findFile(p, path))
                        continue;
                    auto n = std::make_unique<Projects::Node>();
                    n->kind = Projects::Node::FileNode;
                    n->path = path;
                    n->name = QFileInfo(path).fileName();
                    parent->add(std::move(n));
                    added.append(QDir::toNativeSeparators(path));
                }
                p->modified = true;
                w->workspace()->notifyChanged();
                if (!p->fileName.isEmpty() && !p->save(&error))
                    return reply({}, error);
                reply(QJsonObject{{QStringLiteral("project"), p->name}, {QStringLiteral("added"), added}}, {});
            }};
}

Tool removeFromProjectTool(const Context &c)
{
    return {QStringLiteral("remove_from_project"), tr("Remove from project"),
            tr("Removes a file from its project (not from disk) and saves the project."),
            schema({{QStringLiteral("path"), string(tr("File path"))}, {QStringLiteral("project"), string(tr("Project (default: any)"))}},
                   {QStringLiteral("path")}),
            true, [w = c.w](const QJsonObject &a, const Reply &reply) {
                const QString path = QFileInfo(QDir::fromNativeSeparators(a.value(QStringLiteral("path")).toString())).absoluteFilePath();
                const QString only = a.value(QStringLiteral("project")).toString();
                for (const auto &p : w->workspace()->projects()) {
                    if (!only.isEmpty() && p->name != only && QFileInfo(p->fileName) != QFileInfo(only))
                        continue;
                    Projects::Node *n = Projects::findFile(p.get(), path);
                    if (!n)
                        continue;
                    if (n->inMagicFolder())
                        return reply({}, tr("%1 is in a magic folder: it is listed because it is on disk.").arg(path));
                    n->parent->take(n);
                    p->modified = true;
                    w->workspace()->notifyChanged();
                    QString error;
                    if (!p->fileName.isEmpty() && !p->save(&error))
                        return reply({}, error);
                    return reply(QJsonObject{{QStringLiteral("project"), p->name}, {QStringLiteral("removed"), QDir::toNativeSeparators(path)}}, {});
                }
                reply({}, tr("%1 is not in a project.").arg(path));
            }};
}

const MakeTool kWriteTools[] = {openFileTool, fixCharactersTool, reinterpretEncodingTool, showBytesTool, followFileTool, newDocumentTool, activateDocumentTool, saveSessionTool, openSessionTool, setWindowGeometryTool, saveDocumentTool, closeDocumentTool, setTextTool, insertTextTool, replaceLinesTool, replaceTextTool, applyPatchTool, selectTool, undoTool, runCommandTool, runToolTool, replaceInFilesTool, setSettingTool, openOptionsTool, showDiffTool, addToProjectTool, removeFromProjectTool};

} // namespace

void registerWriteTools(Server &server, MainWindow *w)
{
    const Context c{w, server};
    for (MakeTool make : kWriteTools) {
        // Every write tool goes through confirmThen (Ask before changes).
        Tool t = make(c);
        auto run = t.run;
        auto copy = std::make_shared<Tool>(t);
        t.writes = true;
        t.run = [w, run, copy](const QJsonObject &a, const Reply &reply) {
            confirmThen(w, *copy, a, [run, a, reply] { run(a, reply); }, reply);
        };
        server.addTool(std::move(t));
    }
}

} // namespace Mcp
