#pragma once

#include <QJsonObject>
#include <QString>

class EditorChild;
class MainWindow;

namespace Mcp {

class Server;

// The editor's MCP tools. Read tools (documents, selection, search, find in
// files, diff, commands, output, projects, settings, schemes, tags) are
// always offered while the server runs; write tools only with "Full
// control" (Server::access()).
void registerReadTools(Server &server, MainWindow *window);

// Stable id of a document window for MCP (1, 2, ...; not reused).
int documentId(EditorChild *e);
// The document an argument names: id (number), file path or title; the
// active document when `value` is empty/absent. `error` says why not found.
EditorChild *findDocument(MainWindow *window, const QJsonValue &value, QString *error);

// A short description of a document (id, title, path, language, state).
QJsonObject describeDocument(MainWindow *window, EditorChild *e);

} // namespace Mcp
