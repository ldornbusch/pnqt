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
class QTimer;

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

// The JSON-RPC error codes this server answers with. They are for messages
// that are not a valid call: a tool that ran and failed, or was refused
// (access, the user's "Deny", wrong arguments), is a normal result with
// isError = true, so the assistant reads the reason and can try again.
enum class Error {
    Parse = -32700,            // the body is not JSON
    InvalidRequest = -32600,   // not a JSON-RPC request (no method)
    MethodNotFound = -32601,   // a method this server does not have
    InvalidParams = -32602,    // tools/call for a tool that does not exist, or with arguments that are no object
    Unreachable = -32000,      // `pnqt --mcp`: the editor does not answer, or what answers is not it
};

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
    // `caller` stands for the client that sent it (the HTTP transport
    // passes the connection): it is gone when the client is.
    void handle(const QJsonObject &message, const std::function<void(const QJsonObject &)> &respond,
                QObject *caller = nullptr);
    // A request body (one message or a batch): `respond` gets the response
    // body, empty for notifications only.
    void handleBody(const QByteArray &body, const std::function<void(const QByteArray &)> &respond,
                    QObject *caller = nullptr);
    // While a tool's run function is being called: who asked (may be null).
    // A tool that keeps working after it returns watches this object to
    // stop when the client goes away.
    QObject *caller() const { return m_caller; }

    // What is wrong with a tool's arguments, measured against its input
    // schema: an argument it does not declare, a required one that is
    // missing, a value of another type than declared (string, integer,
    // number, boolean, array, object; also inside arrays and objects) or
    // outside its enum. Empty: nothing. null counts as "not given".
    static QString checkArguments(const Tool &tool, const QJsonObject &args);

    // The one place an error reply is made.
    static QJsonObject errorResponse(const QJsonValue &id, Error code, const QString &message);

signals:
    // A tool ran (for the status bar indicator and the log).
    void toolCalled(const QString &name, bool ok);

private:
    std::vector<Tool> m_tools;
    QHash<QString, size_t> m_index;
    Access m_access = Access::ReadOnly;
    QString m_instructions;
    QPointer<QObject> m_caller;
};

// "Streamable HTTP" transport on localhost: POST /mcp with a JSON-RPC body,
// answered with application/json (no SSE stream: GET is 405). Only
// requests from this machine are served; a browser Origin or Host other
// than localhost is refused (DNS rebinding), and so is a request without
// the token. Requests on one connection are answered one after the other;
// sizes, the number of connections and the time for a request to arrive
// are limited.
class HttpTransport : public QObject {
    Q_OBJECT
public:
    HttpTransport(Server *server, QObject *parent = nullptr);
    ~HttpTransport() override;

    // Requests must show that they know this token (empty: no check).
    void setToken(const QByteArray &token) { m_token = token; }
    bool listen(quint16 port, QString *error = nullptr);
    void close();
    bool isListening() const;
    quint16 port() const;
    QString url() const;   // http://127.0.0.1:<port>/mcp

private:
    struct Connection {
        QByteArray buffer;
        QTimer *idle = nullptr;   // runs while a request is incomplete
        bool busy = false;        // a request is being answered
        qint64 headerEnd = -1;    // of the request being read, once its header is complete
        qint64 length = 0;        // its Content-Length
        QByteArray method, path;
        QHash<QByteArray, QByteArray> headers;
    };
    void readyRead(QTcpSocket *socket);
    bool checkHeader(QTcpSocket *socket, Connection &c);
    void processRequest(QTcpSocket *socket, Connection &c, const QByteArray &body);
    void next(QTcpSocket *socket);
    void refuse(QTcpSocket *socket, int status, const QByteArray &why,
                const QList<QPair<QByteArray, QByteArray>> &extraHeaders = {});
    void send(QTcpSocket *socket, int status, const QByteArray &body,
              const QList<QPair<QByteArray, QByteArray>> &extraHeaders = {});

    Server *m_server;
    QTcpServer *m_tcp = nullptr;
    QHash<QTcpSocket *, Connection> m_connections;
    QString m_session;
    QByteArray m_token;
};

// The token of this user's server: 64 hex digits in <config>/mcp-token,
// readable by the user only, made when the server is first turned on. A
// client shows that it knows it, either with "Authorization: Bearer <token>"
// or signed (what `pnqt --mcp` does, see HttpTransport::processRequest).
// Without it another user of the machine could use the server, or take
// the port first and answer in its place.
QString tokenPath();
// <config>/mcp.log: one line per tool call (time, tool, arguments, outcome),
// so the user can see afterwards what a client read and changed.
QString logPath();
QByteArray readToken();           // empty: none yet
QByteArray loadOrCreateToken();   // empty: the file cannot be written

// `pnqt --mcp`: reads JSON-RPC messages (one per line) from stdin, posts
// them to the running editor's HTTP endpoint and writes the replies to
// stdout. Starts the editor (`program`) if nothing answers. Returns the
// exit code. Runs without a display.
int runStdioBridge(quint16 port, const QString &program);

} // namespace Mcp
