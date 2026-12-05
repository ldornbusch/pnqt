#include "mcp/McpServer.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonDocument>
#include <QProcess>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QUuid>

#include <cstdio>
#include <iostream>
#include <memory>
#include <string>

namespace Mcp {

namespace {

const QStringList kProtocolVersions{QStringLiteral("2025-06-18"), QStringLiteral("2025-03-26"),
                                    QStringLiteral("2024-11-05")};

QJsonObject result(const QJsonValue &id, const QJsonObject &res)
{
    return QJsonObject{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")}, {QStringLiteral("id"), id},
                       {QStringLiteral("result"), res}};
}

QJsonObject toolResult(const QJsonObject &data, const QString &error)
{
    if (!error.isEmpty()) {
        return QJsonObject{{QStringLiteral("content"),
                            QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("text")},
                                                   {QStringLiteral("text"), error}}}},
                           {QStringLiteral("isError"), true}};
    }
    const QString text = QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Indented));
    return QJsonObject{{QStringLiteral("content"),
                        QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("text")},
                                               {QStringLiteral("text"), text}}}},
                       {QStringLiteral("structuredContent"), data},
                       {QStringLiteral("isError"), false}};
}

} // namespace

Access accessFromText(const QString &text)
{
    if (text == QLatin1String("full"))
        return Access::Full;
    if (text == QLatin1String("read"))
        return Access::ReadOnly;
    return Access::Off;
}

QString accessText(Access a)
{
    switch (a) {
    case Access::Full:
        return QCoreApplication::translate("Mcp", "full control");
    case Access::ReadOnly:
        return QCoreApplication::translate("Mcp", "read only");
    case Access::Off:
        break;
    }
    return QCoreApplication::translate("Mcp", "off");
}

QJsonObject schema(const QJsonObject &properties, const QStringList &required)
{
    QJsonObject s{{QStringLiteral("type"), QStringLiteral("object")}, {QStringLiteral("properties"), properties}};
    if (!required.isEmpty())
        s.insert(QStringLiteral("required"), QJsonArray::fromStringList(required));
    return s;
}

QJsonObject prop(const QString &type, const QString &description)
{
    return QJsonObject{{QStringLiteral("type"), type}, {QStringLiteral("description"), description}};
}

QJsonObject enumProp(const QStringList &values, const QString &description)
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                       {QStringLiteral("enum"), QJsonArray::fromStringList(values)},
                       {QStringLiteral("description"), description}};
}

// ------------------------------------------------------------ Server

Server::Server(QObject *parent) : QObject(parent) {}

void Server::addTool(Tool tool)
{
    Q_ASSERT(!m_index.contains(tool.name));
    m_index.insert(tool.name, m_tools.size());
    m_tools.push_back(std::move(tool));
}

const Tool *Server::tool(const QString &name) const
{
    const auto it = m_index.constFind(name);
    return it == m_index.constEnd() ? nullptr : &m_tools[*it];
}

QJsonObject Server::errorResponse(const QJsonValue &id, int code, const QString &message)
{
    return QJsonObject{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
                       {QStringLiteral("id"), id},
                       {QStringLiteral("error"),
                        QJsonObject{{QStringLiteral("code"), code}, {QStringLiteral("message"), message}}}};
}

void Server::handle(const QJsonObject &message, const std::function<void(const QJsonObject &)> &respond)
{
    const QString method = message.value(QStringLiteral("method")).toString();
    const bool isRequest = message.contains(QStringLiteral("id"));
    const QJsonValue id = message.value(QStringLiteral("id"));
    const QJsonObject params = message.value(QStringLiteral("params")).toObject();
    if (!isRequest)
        return;   // notifications (initialized, cancelled) and responses need no answer
    if (method.isEmpty()) {
        respond(errorResponse(id, -32600, QStringLiteral("Invalid request")));
        return;
    }

    if (method == QLatin1String("initialize")) {
        const QString wanted = params.value(QStringLiteral("protocolVersion")).toString();
        const QString version = kProtocolVersions.contains(wanted) ? wanted : kProtocolVersions.first();
        QJsonObject res{{QStringLiteral("protocolVersion"), version},
                        {QStringLiteral("capabilities"),
                         QJsonObject{{QStringLiteral("tools"), QJsonObject{{QStringLiteral("listChanged"), false}}}}},
                        {QStringLiteral("serverInfo"),
                         QJsonObject{{QStringLiteral("name"), QStringLiteral("pnqt")},
                                     {QStringLiteral("title"), QStringLiteral("PN-Qt")},
                                     {QStringLiteral("version"), QCoreApplication::applicationVersion()}}}};
        if (!m_instructions.isEmpty())
            res.insert(QStringLiteral("instructions"), m_instructions);
        respond(result(id, res));
        return;
    }
    if (method == QLatin1String("ping")) {
        respond(result(id, QJsonObject()));
        return;
    }
    if (method == QLatin1String("tools/list")) {
        QJsonArray list;
        for (const Tool &t : m_tools) {
            if (t.writes && m_access != Access::Full)
                continue;
            list.append(QJsonObject{
                {QStringLiteral("name"), t.name},
                {QStringLiteral("title"), t.title},
                {QStringLiteral("description"), t.description},
                {QStringLiteral("inputSchema"), t.inputSchema.isEmpty() ? schema() : t.inputSchema},
                {QStringLiteral("annotations"),
                 QJsonObject{{QStringLiteral("title"), t.title},
                             {QStringLiteral("readOnlyHint"), !t.writes},
                             {QStringLiteral("destructiveHint"), false},
                             {QStringLiteral("openWorldHint"), false}}}});
        }
        respond(result(id, QJsonObject{{QStringLiteral("tools"), list}}));
        return;
    }
    if (method == QLatin1String("tools/call")) {
        const QString name = params.value(QStringLiteral("name")).toString();
        const Tool *t = tool(name);
        if (!t) {
            respond(errorResponse(id, -32602, QStringLiteral("Unknown tool: %1").arg(name)));
            return;
        }
        if (t->writes && m_access != Access::Full) {
            respond(result(id, toolResult({}, QCoreApplication::translate("Mcp",
                                                                          "%1 changes documents or settings, but MCP access "
                                                                          "is \"%2\". The user can choose \"Full control\" "
                                                                          "in Tools > Options > MCP Server.")
                                                      .arg(name, accessText(m_access)))));
            emit toolCalled(name, false);
            return;
        }
        const QJsonObject args = params.value(QStringLiteral("arguments")).toObject();
        QPointer<Server> self(this);
        auto done = std::make_shared<bool>(false);
        t->run(args, [self, id, respond, name, done](const QJsonObject &data, const QString &error) {
            if (*done)
                return;
            *done = true;
            respond(result(id, toolResult(data, error)));
            if (self)
                emit self->toolCalled(name, error.isEmpty());
        });
        return;
    }
    respond(errorResponse(id, -32601, QStringLiteral("Method not found: %1").arg(method)));
}

void Server::handleBody(const QByteArray &body, const std::function<void(const QByteArray &)> &respond)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &err);
    if (err.error != QJsonParseError::NoError || (!doc.isObject() && !doc.isArray())) {
        respond(QJsonDocument(errorResponse(QJsonValue::Null, -32700, QStringLiteral("Parse error: %1").arg(err.errorString())))
                    .toJson(QJsonDocument::Compact));
        return;
    }
    if (doc.isObject()) {
        if (!doc.object().contains(QStringLiteral("id")) || !doc.object().contains(QStringLiteral("method"))) {
            handle(doc.object(), [](const QJsonObject &) {});
            respond(QByteArray());
            return;
        }
        handle(doc.object(), [respond](const QJsonObject &r) { respond(QJsonDocument(r).toJson(QJsonDocument::Compact)); });
        return;
    }
    // Batch (older protocol versions): answer once every request is done.
    const QJsonArray batch = doc.array();
    struct State {
        QJsonArray replies;
        int pending = 0;
    };
    auto state = std::make_shared<State>();
    for (const QJsonValue &v : batch)
        if (v.toObject().contains(QStringLiteral("id")) && v.toObject().contains(QStringLiteral("method")))
            ++state->pending;
    if (state->pending == 0) {
        for (const QJsonValue &v : batch)
            handle(v.toObject(), [](const QJsonObject &) {});
        respond(QByteArray());
        return;
    }
    for (const QJsonValue &v : batch) {
        handle(v.toObject(), [state, respond](const QJsonObject &r) {
            state->replies.append(r);
            if (--state->pending == 0)
                respond(QJsonDocument(state->replies).toJson(QJsonDocument::Compact));
        });
    }
}

// ------------------------------------------------------------ HTTP

HttpTransport::HttpTransport(Server *server, QObject *parent) : QObject(parent), m_server(server) {}

HttpTransport::~HttpTransport()
{
    close();
}

bool HttpTransport::listen(quint16 port, QString *error)
{
    close();
    m_tcp = new QTcpServer(this);
    if (!m_tcp->listen(QHostAddress::LocalHost, port)) {
        if (error)
            *error = m_tcp->errorString();
        delete m_tcp;
        m_tcp = nullptr;
        return false;
    }
    m_session = QUuid::createUuid().toString(QUuid::WithoutBraces);
    connect(m_tcp, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket *s = m_tcp->nextPendingConnection()) {
            // Only programs on this machine (the server listens on
            // 127.0.0.1; this is the second lock on the same door).
            if (!s->peerAddress().isLoopback()) {
                s->abort();
                s->deleteLater();
                continue;
            }
            m_connections.insert(s, {});
            connect(s, &QTcpSocket::readyRead, this, [this, s] { readyRead(s); });
            connect(s, &QTcpSocket::disconnected, this, [this, s] {
                m_connections.remove(s);
                s->deleteLater();
            });
        }
    });
    return true;
}

void HttpTransport::close()
{
    if (!m_tcp)
        return;
    for (QTcpSocket *s : m_connections.keys()) {
        s->disconnect(this);
        s->abort();
        s->deleteLater();
    }
    m_connections.clear();
    m_tcp->close();
    delete m_tcp;
    m_tcp = nullptr;
}

bool HttpTransport::isListening() const
{
    return m_tcp && m_tcp->isListening();
}

quint16 HttpTransport::port() const
{
    return m_tcp ? m_tcp->serverPort() : 0;
}

QString HttpTransport::url() const
{
    return QStringLiteral("http://127.0.0.1:%1/mcp").arg(port());
}

void HttpTransport::readyRead(QTcpSocket *socket)
{
    auto it = m_connections.find(socket);
    if (it == m_connections.end())
        return;
    it->buffer += socket->readAll();
    QByteArray &buf = it->buffer;
    if (buf.size() > 32 * 1024 * 1024) {
        send(socket, 413, "request too large");
        socket->disconnectFromHost();
        return;
    }
    const int headerEnd = int(buf.indexOf("\r\n\r\n"));
    if (headerEnd < 0)
        return;
    const QList<QByteArray> lines = buf.left(headerEnd).split('\n');
    const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
    QHash<QByteArray, QByteArray> headers;
    for (int i = 1; i < lines.size(); ++i) {
        const int colon = int(lines[i].indexOf(':'));
        if (colon > 0)
            headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
    }
    bool lengthOk = false;
    const qint64 length = headers.value("content-length", "0").toLongLong(&lengthOk);
    if (!lengthOk || length < 0) {
        send(socket, 400, "bad Content-Length");
        socket->disconnectFromHost();
        return;
    }
    if (buf.size() < headerEnd + 4 + length)
        return;   // wait for the rest of the body
    const QByteArray body = buf.mid(headerEnd + 4, int(length));
    buf.remove(0, headerEnd + 4 + int(length));
    processRequest(socket, requestLine.value(0), requestLine.value(1), headers, body);
}

void HttpTransport::processRequest(QTcpSocket *socket, const QByteArray &method, const QByteArray &path,
                                   const QHash<QByteArray, QByteArray> &headers, const QByteArray &body)
{
    // Only programs on this machine. Host must be exactly a loopback name
    // (a web page reaching us through DNS rebinding sends its own host
    // name, also one that merely starts with "localhost"), and a browser
    // page may only talk to us from a local origin ("null", a sandboxed
    // page, is not one).
    auto local = [](QByteArray h) {
        h = h.trimmed().toLower();
        if (h.startsWith('[')) {
            const int end = int(h.indexOf(']'));
            if (end < 0)
                return false;
            const QByteArray port = h.mid(end + 1);
            return h.left(end + 1) == "[::1]" && (port.isEmpty() || port.startsWith(':'));
        }
        const int colon = int(h.indexOf(':'));
        if (colon >= 0)
            h.truncate(colon);
        return h == "127.0.0.1" || h == "localhost";
    };
    if (!local(headers.value("host"))) {
        send(socket, 403, "forbidden host");
        return;
    }
    if (headers.contains("origin")) {
        const QByteArray origin = headers.value("origin");
        const int scheme = int(origin.indexOf("://"));
        if (scheme < 0 || !local(origin.mid(scheme + 3))) {
            send(socket, 403, "forbidden origin");
            return;
        }
    }
    const QByteArray p = path.left(path.indexOf('?') < 0 ? path.size() : path.indexOf('?'));
    if (p != "/mcp" && p != "/mcp/" && p != "/") {
        send(socket, 404, "not found: use /mcp");
        return;
    }
    if (method == "DELETE") {
        send(socket, 200, QByteArray());
        return;
    }
    if (method != "POST") {
        send(socket, 405, "use POST (no event stream)", {{"Allow", "POST, DELETE"}});
        return;
    }
    // JSON only: a web page cannot send this type across origins without
    // asking first (CORS preflight), and we never answer that.
    if (!headers.value("content-type").trimmed().toLower().startsWith("application/json")) {
        send(socket, 415, "use Content-Type: application/json");
        return;
    }
    QPointer<QTcpSocket> s(socket);
    const bool close = headers.value("connection").toLower() == "close";
    const bool initialize = body.contains("\"initialize\"");
    m_server->handleBody(body, [this, s, close, initialize](const QByteArray &reply) {
        if (!s)
            return;
        QList<QPair<QByteArray, QByteArray>> extra;
        if (initialize)
            extra.append({"Mcp-Session-Id", m_session.toUtf8()});
        if (reply.isEmpty())
            send(s, 202, QByteArray(), extra);
        else
            send(s, 200, reply, extra + QList<QPair<QByteArray, QByteArray>>{{"Content-Type", "application/json"}});
        if (close)
            s->disconnectFromHost();
        else if (m_connections.contains(s) && !m_connections.value(s).buffer.isEmpty())
            readyRead(s);   // pipelined requests
    });
}

void HttpTransport::send(QTcpSocket *socket, int status, const QByteArray &body,
                         const QList<QPair<QByteArray, QByteArray>> &extraHeaders)
{
    static const QHash<int, QByteArray> reasons{{200, "OK"},          {202, "Accepted"},         {400, "Bad Request"},
                                                {403, "Forbidden"},   {404, "Not Found"},        {405, "Method Not Allowed"},
                                                {415, "Unsupported Media Type"},
                                                {413, "Payload Too Large"}};
    QByteArray out = "HTTP/1.1 " + QByteArray::number(status) + ' ' + reasons.value(status, "Error") + "\r\n";
    bool hasType = false;
    for (const auto &h : extraHeaders) {
        out += h.first + ": " + h.second + "\r\n";
        hasType = hasType || h.first == "Content-Type";
    }
    if (!hasType && !body.isEmpty())
        out += "Content-Type: text/plain; charset=utf-8\r\n";
    out += "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    socket->write(out);
}

// ------------------------------------------------------------ stdio bridge

namespace {

struct HttpReply {
    bool connected = false;
    int status = 0;
    QByteArray body;
    QByteArray session;
};

HttpReply post(quint16 port, const QByteArray &body, const QByteArray &session)
{
    HttpReply r;
    QTcpSocket s;
    s.connectToHost(QHostAddress::LocalHost, port);
    if (!s.waitForConnected(1500))
        return r;
    r.connected = true;
    QByteArray req = "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(port)
                     + "\r\nContent-Type: application/json\r\nAccept: application/json, text/event-stream\r\n"
                     + "Connection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n";
    if (!session.isEmpty())
        req += "Mcp-Session-Id: " + session + "\r\n";
    req += "\r\n" + body;
    s.write(req);
    s.waitForBytesWritten(5000);
    QByteArray all;
    // Tools may take a while (find in files, ctags): wait up to 5 minutes.
    QElapsedTimer t;
    t.start();
    while (s.state() == QAbstractSocket::ConnectedState && t.elapsed() < 300000) {
        if (s.waitForReadyRead(1000))
            all += s.readAll();
    }
    all += s.readAll();
    const int headerEnd = int(all.indexOf("\r\n\r\n"));
    if (headerEnd < 0)
        return r;
    const QList<QByteArray> lines = all.left(headerEnd).split('\n');
    r.status = lines.value(0).split(' ').value(1).toInt();
    for (const QByteArray &l : lines)
        if (l.toLower().startsWith("mcp-session-id:"))
            r.session = l.mid(l.indexOf(':') + 1).trimmed();
    r.body = all.mid(headerEnd + 4);
    return r;
}

} // namespace

int runStdioBridge(quint16 port, const QString &program)
{
    QByteArray session;
    bool started = false;
    std::string line;
    while (std::getline(std::cin, line)) {
        const QByteArray body = QByteArray::fromStdString(line).trimmed();
        if (body.isEmpty())
            continue;
        HttpReply r = post(port, body, session);
        if (!r.connected && !started && !program.isEmpty()) {
            // Nothing is listening: start the editor and give it a moment.
            started = true;
            // Not attached to our stdin/stdout: the client waits for those to close.
            QProcess p;
            p.setProgram(program);
            p.setStandardInputFile(QProcess::nullDevice());
            p.setStandardOutputFile(QProcess::nullDevice());
            p.setStandardErrorFile(QProcess::nullDevice());
            p.startDetached();
            QElapsedTimer t;
            t.start();
            while (!r.connected && t.elapsed() < 15000) {
                QThread::msleep(300);
                r = post(port, body, session);
            }
        }
        if (!r.session.isEmpty())
            session = r.session;
        QByteArray out = r.body.trimmed();
        if (!r.connected || (r.status != 200 && r.status != 202)) {
            const QJsonObject msg = QJsonDocument::fromJson(body).object();
            if (!msg.contains(QStringLiteral("id")))
                continue;
            const QString why = r.connected
                                    ? QStringLiteral("PN-Qt answered HTTP %1: %2").arg(r.status).arg(QString::fromUtf8(r.body))
                                    : QStringLiteral("PN-Qt's MCP server is not reachable on 127.0.0.1:%1. Start PN-Qt and "
                                                     "turn it on in Tools > Options > MCP Server.")
                                          .arg(port);
            out = QJsonDocument(Server::errorResponse(msg.value(QStringLiteral("id")), -32000, why))
                      .toJson(QJsonDocument::Compact);
        }
        if (out.isEmpty())
            continue;
        std::fwrite(out.constData(), 1, size_t(out.size()), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
    }
    return 0;
}

} // namespace Mcp
