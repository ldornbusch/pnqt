#pragma once

#include "mcp/McpServer.h"

#include <QJsonObject>
#include <QString>

#include <QByteArray>

#include <Sci_Position.h>

#include <functional>

class EditorChild;
class MainWindow;
class ScintillaEditBase;

namespace Mcp {

class Server;

// The editor's MCP tools. Read tools (documents, selection, search, find in
// files, diff, commands, output, projects, settings, schemes, tags) are
// always offered while the server runs; write tools only with "Full
// control" (Server::access()).
void registerReadTools(Server &server, MainWindow *window);
// help_search, help_page, help_for_ui: the built-in help (docs/help).
void registerHelpTools(Server &server);
// Editing, files, commands, tools, settings, projects (McpWriteTools.cpp).
void registerWriteTools(Server &server, MainWindow *window);

// Every tool is one function `Tool xTool(const Context &)` that returns its
// name, title, description, input schema and run function (McpTools.cpp,
// McpWriteTools.cpp). The register functions above go through lists of them.
struct Context {
    MainWindow *w;    // null for the help tools
    Server &server;
};
using MakeTool = Tool (*)(const Context &);

// Helpers shared by the tools.
QByteArray documentText(ScintillaEditBase *sci);
QString rangeText(ScintillaEditBase *sci, Sci_Position start, Sci_Position end);
// 1-based line and column (UTF-16 units) of a byte position.
QJsonObject location(ScintillaEditBase *sci, Sci_Position pos);

// Stable id of a document window for MCP (1, 2, ...; not reused).
int documentId(EditorChild *e);
// The document an argument names: id (number), file path or title; the
// active document when `value` is empty/absent. `error` says why not found.
EditorChild *findDocument(MainWindow *window, const QJsonValue &value, QString *error);

// Options > MCP Server > "Ask before changes": asks the user (unless that
// is off or was allowed until restart), then calls `run`; a denial is
// replied. Everything that changes something on behalf of the assistant
// goes through here: the write tools, and steps the guide performs.
void confirmWrite(MainWindow *window, const Tool &tool, const QJsonObject &args, const std::function<void()> &run,
                  const Reply &reply);

// The run function of a tool that works on one document: the document the
// argument "document" names is found (without it: the active one) and
// handed to `run`; when there is none the call is refused with the reason.
// onEditable also refuses a write-protected document.
using DocumentRun = std::function<void(EditorChild *document, const QJsonObject &args, const Reply &reply)>;
std::function<void(const QJsonObject &, const Reply &)> onDocument(MainWindow *window, DocumentRun run);
std::function<void(const QJsonObject &, const Reply &)> onEditable(MainWindow *window, DocumentRun run);

// The schema of the `document` argument most tools take.
QJsonObject docProp();

// A short description of a document (id, title, path, language, state).
QJsonObject describeDocument(MainWindow *window, EditorChild *e);

} // namespace Mcp
