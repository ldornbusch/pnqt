#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>
#include <vector>

class QTcpServer;
class QTcpSocket;

// Built-in MCP server (Model Context Protocol, JSON-RPC 2.0).
//
// Server: the protocol (initialize, ping, tools/list, tools/call) and the
// tool table. Tools are marked read-only or writing; Options > MCP decides
// which ones are offered (Off / Read only / Full control).
// HttpTransport: "streamable HTTP" on 127.0.0.1 (POST /mcp, JSON replies).
// `pnqt --mcp` bridges stdio to it (see runStdioBridge).
namespace Mcp {

enum class Access { Off, ReadOnly, Full };
Access accessFromText(const QString &text);   // "off", "read", "full"
QString accessText(Access a);                 // for messages

// Completes a tool call: a JSON object result, or an error text (shown to
// the AI as a tool error, isError = true).
using Reply = std::function<void(const QJsonObject &result, const QString &error)>;

struct Tool {
    QString name;               // snake_case
    QString title;
    QString description;
    QJsonObject inputSchema;    // JSON schema of the arguments ("type": "object")
    bool writes = false;        // changes documents, files, settings or the UI
    // Runs the tool; call `reply` exactly once (now or later).
    std::function<void(const QJsonObject &args, const Reply &reply)> run;
};

// Small helpers for input schemas.
QJsonObject schema(const QJsonObject &properties = {}, const QStringList &required = {});
QJsonObject prop(const QString &type, const QString &description);
QJsonObject enumProp(const QStringList &values, const QString &description);

class Server : public QObject {
    Q_OBJECT
public:
    explicit Server(QObject *parent = nullptr);

    void addTool(Tool tool);
    const std::vector<Tool> &tools() const { return m_tools; }
    const Tool *tool(const QString &name) const;

    Access access() const { return m_access; }
    void setAccess(Access a) { m_access = a; }
    // Shown to clients in the initialize result.
    void setInstructions(const QString &text) { m_instructions = text; }

    // Handles one JSON-RPC message. `respond` receives the response (not
    // called for notifications); may be called later for async tools.
    void handle(const QJsonObject &message, const std::function<void(const QJsonObject &)> &respond);
    // A request body (one message or a batch): `respond` gets the response
    // body, empty for notifications only.
    void handleBody(const QByteArray &body, const std::function<void(const QByteArray &)> &respond);

    static QJsonObject errorResponse(const QJsonValue &id, int code, const QString &message);

signals:
    // A tool ran (for the status bar indicator and the log).
    void toolCalled(const QString &name, bool ok);

private:
    std::vector<Tool> m_tools;
    QHash<QString, size_t> m_index;
    Access m_access = Access::ReadOnly;
    QString m_instructions;
};

// "Streamable HTTP" transport on localhost: POST /mcp with a JSON-RPC body,
// answered with application/json (no SSE stream: GET is 405). Only
// requests from this machine are served; a browser Origin or Host other
// than localhost is refused (DNS rebinding).
class HttpTransport : public QObject {
    Q_OBJECT
public:
    HttpTransport(Server *server, QObject *parent = nullptr);
    ~HttpTransport() override;

    bool listen(quint16 port, QString *error = nullptr);
    void close();
    bool isListening() const;
    quint16 port() const;
    QString url() const;   // http://127.0.0.1:<port>/mcp

private:
    struct Connection {
        QByteArray buffer;
    };
    void readyRead(QTcpSocket *socket);
    void processRequest(QTcpSocket *socket, const QByteArray &method, const QByteArray &path,
                        const QHash<QByteArray, QByteArray> &headers, const QByteArray &body);
    void send(QTcpSocket *socket, int status, const QByteArray &body,
              const QList<QPair<QByteArray, QByteArray>> &extraHeaders = {});

    Server *m_server;
    QTcpServer *m_tcp = nullptr;
    QHash<QTcpSocket *, Connection> m_connections;
    QString m_session;
};

// `pnqt --mcp`: reads JSON-RPC messages (one per line) from stdin, posts
// them to the running editor's HTTP endpoint and writes the replies to
// stdout. Starts the editor (`program`) if nothing answers. Returns the
// exit code. Runs without a display.
int runStdioBridge(quint16 port, const QString &program);

} // namespace Mcp
