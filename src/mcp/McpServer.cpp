#include "mcp/McpServer.h"

#include "settings/Settings.h"

#include <QDateTime>
#include <QFileInfo>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QFile>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QTimer>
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

void logCall(const QString &name, const QJsonObject &args, const QString &error);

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

// ------------------------------------------------------------ arguments

namespace {

QString typeOf(const QJsonValue &v)
{
    switch (v.type()) {
    case QJsonValue::Bool:
        return QStringLiteral("a boolean");
    case QJsonValue::Double:
        return QStringLiteral("a number");
    case QJsonValue::String:
        return QStringLiteral("a string");
    case QJsonValue::Array:
        return QStringLiteral("an array");
    case QJsonValue::Object:
        return QStringLiteral("an object");
    default:
        break;
    }
    return QStringLiteral("null");
}

bool hasType(const QJsonValue &v, const QString &type)
{
    if (type == QLatin1String("string"))
        return v.isString();
    if (type == QLatin1String("boolean"))
        return v.isBool();
    if (type == QLatin1String("number"))
        return v.isDouble();
    if (type == QLatin1String("integer")) {
        const double d = v.toDouble();
        return v.isDouble() && d == double(qint64(d));
    }
    if (type == QLatin1String("array"))
        return v.isArray();
    if (type == QLatin1String("object"))
        return v.isObject();
    return true;   // a type we do not know is not judged
}

QString typeText(const QStringList &types)
{
    QStringList out;
    for (const QString &t : types)
        out << (t == QLatin1String("integer") || t == QLatin1String("array") || t == QLatin1String("object")
                    ? QStringLiteral("an ") + t
                    : QStringLiteral("a ") + t);
    return out.join(QStringLiteral(" or "));
}

// `value` against `schema`; `name` is how the message calls it
// ("ranges[0].startLine"), empty for the arguments as a whole.
QString checkValue(const QString &tool, const QString &name, const QJsonValue &value, const QJsonObject &schema)
{
    if (value.isNull() || value.isUndefined())
        return {};
    const QJsonValue type = schema.value(QStringLiteral("type"));
    QStringList types;
    if (type.isString())
        types << type.toString();
    for (const QJsonValue &t : type.toArray())
        types << t.toString();
    bool fits = types.isEmpty();
    for (const QString &t : std::as_const(types))
        fits = fits || hasType(value, t);
    if (!fits)
        return QStringLiteral("%1: the argument \"%2\" must be %3, not %4.").arg(tool, name, typeText(types), typeOf(value));
    const QJsonArray choices = schema.value(QStringLiteral("enum")).toArray();
    if (!choices.isEmpty() && !choices.contains(value)) {
        QStringList names;
        for (const QJsonValue &c : choices)
            names << c.toVariant().toString();
        return QStringLiteral("%1: the argument \"%2\" must be one of: %3 (not \"%4\").")
            .arg(tool, name, names.join(QStringLiteral(", ")), value.toVariant().toString().left(40));
    }
    if (value.isObject() && schema.contains(QStringLiteral("properties"))) {
        // Only what is declared, and all that is required: what the user
        // is asked to allow is then all there is.
        const QJsonObject declared = schema.value(QStringLiteral("properties")).toObject();
        const QJsonObject object = value.toObject();
        const QString prefix = name.isEmpty() ? QString() : name + QLatin1Char('.');
        for (auto it = object.begin(); it != object.end(); ++it)
            if (!declared.contains(it.key()))
                return QStringLiteral("%1 has no argument \"%2\" (it takes: %3).")
                    .arg(tool, prefix + it.key(), declared.isEmpty() ? QStringLiteral("none") : declared.keys().join(QStringLiteral(", ")));
        for (const QJsonValue &r : schema.value(QStringLiteral("required")).toArray())
            if (!object.contains(r.toString()))
                return QStringLiteral("%1 needs the argument \"%2\".").arg(tool, prefix + r.toString());
        for (auto it = object.begin(); it != object.end(); ++it)
            if (const QString wrong = checkValue(tool, prefix + it.key(), it.value(), declared.value(it.key()).toObject());
                !wrong.isEmpty())
                return wrong;
    }
    if (value.isArray() && schema.contains(QStringLiteral("items"))) {
        const QJsonObject items = schema.value(QStringLiteral("items")).toObject();
        const QJsonArray array = value.toArray();
        for (int i = 0; i < array.size(); ++i)
            if (const QString wrong = checkValue(tool, QStringLiteral("%1[%2]").arg(name).arg(i), array.at(i), items);
                !wrong.isEmpty())
                return wrong;
    }
    return {};
}

} // namespace

QString Server::checkArguments(const Tool &tool, const QJsonObject &args)
{
    QJsonObject s = tool.inputSchema.isEmpty() ? schema() : tool.inputSchema;
    s.remove(QStringLiteral("type"));   // the arguments are an object: that is how they arrive
    return checkValue(tool.name, QString(), args, s);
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

QJsonObject Server::errorResponse(const QJsonValue &id, Error code, const QString &message)
{
    return QJsonObject{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
                       {QStringLiteral("id"), id},
                       {QStringLiteral("error"),
                        QJsonObject{{QStringLiteral("code"), int(code)}, {QStringLiteral("message"), message}}}};
}

void Server::handle(const QJsonObject &message, const std::function<void(const QJsonObject &)> &respond, QObject *caller)
{
    const QString method = message.value(QStringLiteral("method")).toString();
    const bool isRequest = message.contains(QStringLiteral("id"));
    const QJsonValue id = message.value(QStringLiteral("id"));
    const QJsonObject params = message.value(QStringLiteral("params")).toObject();
    if (!isRequest)
        return;   // notifications (initialized, cancelled) and responses need no answer
    if (method.isEmpty()) {
        respond(errorResponse(id, Error::InvalidRequest, QStringLiteral("Invalid request")));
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
            respond(errorResponse(id, Error::InvalidParams, QStringLiteral("Unknown tool: %1").arg(name)));
            return;
        }
        if (t->writes && m_access != Access::Full) {
            respond(result(id, toolResult({}, QCoreApplication::translate("Mcp",
                                                                          "%1 changes documents or settings, but MCP access "
                                                                          "is \"%2\". The user can choose \"Full control\" "
                                                                          "in Tools > Options > MCP Server.")
                                                      .arg(name, accessText(m_access)))));
            logCall(name, params.value(QStringLiteral("arguments")).toObject(), QStringLiteral("access is not Full control"));
            emit toolCalled(name, false);
            return;
        }
        const QJsonValue given = params.value(QStringLiteral("arguments"));
        if (!given.isObject() && !given.isUndefined() && !given.isNull()) {
            respond(errorResponse(id, Error::InvalidParams, QStringLiteral("The arguments of %1 must be an object").arg(name)));
            return;
        }
        const QJsonObject args = given.toObject();
        const QString wrong = checkArguments(*t, args);
        if (!wrong.isEmpty()) {
            respond(result(id, toolResult({}, wrong)));
            logCall(name, args, wrong);
            emit toolCalled(name, false);
            return;
        }
        QPointer<Server> self(this);
        auto done = std::make_shared<bool>(false);
        m_caller = caller;
        t->run(args, [self, id, respond, name, args, done](const QJsonObject &data, const QString &error) {
            if (*done)
                return;
            *done = true;
            respond(result(id, toolResult(data, error)));
            logCall(name, args, error);
            if (self)
                emit self->toolCalled(name, error.isEmpty());
        });
        if (self)
            m_caller = nullptr;
        return;
    }
    respond(errorResponse(id, Error::MethodNotFound, QStringLiteral("Method not found: %1").arg(method)));
}

void Server::handleBody(const QByteArray &body, const std::function<void(const QByteArray &)> &respond, QObject *caller)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &err);
    if (err.error != QJsonParseError::NoError || (!doc.isObject() && !doc.isArray())) {
        respond(QJsonDocument(errorResponse(QJsonValue::Null, Error::Parse, QStringLiteral("Parse error: %1").arg(err.errorString())))
                    .toJson(QJsonDocument::Compact));
        return;
    }
    if (doc.isObject()) {
        // Without an id it is a notification: nothing is answered.
        if (!doc.object().contains(QStringLiteral("id"))) {
            handle(doc.object(), [](const QJsonObject &) {});
            respond(QByteArray());
            return;
        }
        handle(doc.object(), [respond](const QJsonObject &r) { respond(QJsonDocument(r).toJson(QJsonDocument::Compact)); },
               caller);
        return;
    }
    // Batch (older protocol versions): answer once every request is done.
    const QJsonArray batch = doc.array();
    struct State {
        QJsonArray replies;
        int pending = 0;
    };
    auto state = std::make_shared<State>();
    // Everything with an id is answered (also "no method": an error), so
    // that is what is counted.
    for (const QJsonValue &v : batch)
        if (v.toObject().contains(QStringLiteral("id")))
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
        }, caller);
    }
}

// ------------------------------------------------------------ HTTP

namespace {

// Limits of one HTTP exchange.
constexpr int kMaxConnections = 64;
constexpr qint64 kMaxHeader = 64 * 1024;
constexpr qint64 kMaxBody = 32 * 1024 * 1024;
constexpr int kIdleMs = 30000;   // for a request to arrive completely

QByteArray mac(const QByteArray &token, const QByteArray &text)
{
    return QMessageAuthenticationCode::hash(text, token, QCryptographicHash::Sha256).toHex();
}

// Compared in full, whatever differs: the time says nothing about where.
bool same(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    unsigned char diff = 0;
    for (qsizetype i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

} // namespace

QString logPath()
{
    return Settings::configDir() + QStringLiteral("/mcp.log");
}

// One line per tool call: time, tool, arguments, outcome. Short argument
// values as they are (paths, patterns, names); long ones, which is where
// document text travels, only as their length. Kept under 1 MB: the file
// before that is mcp.log.1.
void logCall(const QString &name, const QJsonObject &args, const QString &error)
{
    const QString path = logPath();
    if (QFileInfo(path).size() > 1024 * 1024) {
        QFile::remove(path + QStringLiteral(".1"));
        QFile::rename(path, path + QStringLiteral(".1"));
    }
    QStringList parts;
    for (auto it = args.begin(); it != args.end(); ++it) {
        QString v;
        if (it->isString()) {
            const QString s = it->toString();
            v = s.size() > 120 || s.contains(QLatin1Char('\n'))
                    ? QStringLiteral("<%1 characters>").arg(s.size())
                    : QLatin1Char('"') + s + QLatin1Char('"');
        } else if (it->isArray() || it->isObject()) {
            v = it->isArray() ? QStringLiteral("<%1 items>").arg(it->toArray().size()) : QStringLiteral("<object>");
        } else {
            v = it->toVariant().toString();
        }
        parts << it.key() + QLatin1Char('=') + v;
    }
    QString outcome = QStringLiteral("ok");
    if (!error.isEmpty())
        outcome = QStringLiteral("refused: ") + error.left(120).replace(QLatin1Char('\n'), QLatin1Char(' '));
    QFile f(path);
    const bool fresh = !f.exists();
    if (!f.open(QIODevice::Append))
        return;
    if (fresh)
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    f.write(QStringLiteral("%1  %2  %3  -> %4\n")
                .arg(QDateTime::currentDateTime().toString(Qt::ISODate), name, parts.join(QLatin1Char(' ')), outcome)
                .toUtf8());
}

QString tokenPath()
{
    return Settings::configDir() + QStringLiteral("/mcp-token");
}

QByteArray readToken()
{
    QFile f(tokenPath());
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray token = f.read(200).trimmed();
    static const QByteArray hex("0123456789abcdef");
    if (token.size() != 64)
        return {};
    for (char c : token)
        if (!hex.contains(c))
            return {};
    return token;
}

QByteArray loadOrCreateToken()
{
    QByteArray token = readToken();
    if (token.isEmpty()) {
        quint32 words[8];
        QRandomGenerator::system()->fillRange(words);
        token = QByteArray(reinterpret_cast<const char *>(words), sizeof words).toHex();
        QSaveFile f(tokenPath());
        if (!f.open(QIODevice::WriteOnly))
            return {};
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        f.write(token + '\n');
        if (!f.commit())
            return {};
    }
    // Also an older file: only its owner may read it.
    QFile::setPermissions(tokenPath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return token;
}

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
            // 127.0.0.1; this is the second lock on the same door), and
            // not more of them than any real use needs.
            if (!s->peerAddress().isLoopback() || m_connections.size() >= kMaxConnections) {
                s->abort();
                s->deleteLater();
                continue;
            }
            Connection c;
            // A request that does not arrive completely in time is dropped.
            c.idle = new QTimer(s);
            c.idle->setSingleShot(true);
            c.idle->setInterval(kIdleMs);
            connect(c.idle, &QTimer::timeout, s, [s] { s->abort(); });
            c.idle->start();
            m_connections.insert(s, c);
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

// An answer that ends the conversation: nothing more is read from this
// connection, whatever else it sent.
void HttpTransport::refuse(QTcpSocket *socket, int status, const QByteArray &why,
                           const QList<QPair<QByteArray, QByteArray>> &extraHeaders)
{
    auto it = m_connections.find(socket);
    if (it != m_connections.end()) {
        it->busy = true;
        it->buffer.clear();
        it->idle->stop();
    }
    send(socket, status, why, extraHeaders + QList<QPair<QByteArray, QByteArray>>{{"Connection", "close"}});
    socket->disconnectFromHost();
}

// What can be said from the header alone, before any body is accepted.
// Returns false when the request was refused.
bool HttpTransport::checkHeader(QTcpSocket *socket, Connection &c)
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
    const auto &headers = c.headers;
    if (!local(headers.value("host"))) {
        refuse(socket, 403, "forbidden host");
        return false;
    }
    if (headers.contains("origin")) {
        const QByteArray origin = headers.value("origin");
        const int scheme = int(origin.indexOf("://"));
        if (scheme < 0 || !local(origin.mid(scheme + 3))) {
            refuse(socket, 403, "forbidden origin");
            return false;
        }
    }
    if (headers.contains("transfer-encoding")) {
        refuse(socket, 501, "send a Content-Length, not a Transfer-Encoding");
        return false;
    }
    bool lengthOk = false;
    c.length = headers.value("content-length", "0").toLongLong(&lengthOk);
    if (!lengthOk || c.length < 0) {
        refuse(socket, 400, "bad Content-Length");
        return false;
    }
    if (c.length > kMaxBody) {
        refuse(socket, 413, "request too large");
        return false;
    }
    const QByteArray p = c.path.left(c.path.indexOf('?') < 0 ? c.path.size() : c.path.indexOf('?'));
    if (p != "/mcp" && p != "/mcp/" && p != "/") {
        refuse(socket, 404, "not found: use /mcp");
        return false;
    }
    if (c.method != "POST" && c.method != "DELETE") {
        refuse(socket, 405, "use POST (no event stream)", {{"Allow", "POST, DELETE"}});
        return false;
    }
    // JSON only: a web page cannot send this type across origins without
    // asking first (CORS preflight), and we never answer that.
    if (c.method == "POST" && !headers.value("content-type").trimmed().toLower().startsWith("application/json")) {
        refuse(socket, 415, "use Content-Type: application/json");
        return false;
    }
    // The token (see McpServer.h). "Bearer <token>" can be judged now, the
    // signed form needs the body.
    if (!m_token.isEmpty()) {
        const QByteArray auth = headers.value("authorization");
        const bool bearer = auth.left(7).toLower() == "bearer ";
        const bool signedForm = auth.left(5).toLower() == "pnqt ";
        if ((!bearer && !signedForm) || (bearer && !same(auth.mid(7).trimmed(), m_token))) {
            refuse(socket, 401, "this server needs its token: see docs/mcp.md",
                   {{"WWW-Authenticate", "Bearer"}});
            return false;
        }
    }
    return true;
}

void HttpTransport::readyRead(QTcpSocket *socket)
{
    auto it = m_connections.find(socket);
    if (it == m_connections.end())
        return;
    Connection &c = *it;
    c.buffer += socket->readAll();
    // One request at a time: what follows waits in the buffer (but not
    // without end) until the answer is out.
    if (c.busy) {
        if (c.buffer.size() > kMaxHeader + kMaxBody)
            socket->abort();
        return;
    }
    if (c.headerEnd < 0) {
        const int headerEnd = int(c.buffer.indexOf("\r\n\r\n"));
        if (headerEnd < 0) {
            if (c.buffer.size() > kMaxHeader)
                refuse(socket, 431, "header too large");
            else if (!c.buffer.isEmpty() && !c.idle->isActive())
                c.idle->start();
            return;
        }
        if (headerEnd > kMaxHeader) {
            refuse(socket, 431, "header too large");
            return;
        }
        const QList<QByteArray> lines = c.buffer.left(headerEnd).split('\n');
        const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
        c.method = requestLine.value(0);
        c.path = requestLine.value(1);
        c.headers.clear();
        for (int i = 1; i < lines.size(); ++i) {
            const int colon = int(lines[i].indexOf(':'));
            if (colon > 0)
                c.headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
        }
        c.headerEnd = headerEnd;
        if (!checkHeader(socket, c))
            return;
    }
    if (c.buffer.size() < c.headerEnd + 4 + c.length)
        return;   // wait for the rest of the body
    const QByteArray body = c.buffer.mid(c.headerEnd + 4, int(c.length));
    c.buffer.remove(0, c.headerEnd + 4 + int(c.length));
    c.headerEnd = -1;
    c.idle->stop();
    processRequest(socket, c, body);
}

void HttpTransport::processRequest(QTcpSocket *socket, Connection &c, const QByteArray &body)
{
    // The signed form: "PNQt <nonce> <HMAC-SHA256(token, nonce \n body)>".
    // The token itself is not sent, and our answer proves that we know it
    // too (X-PNQt-Proof): `pnqt --mcp` uses it, so a program that took our
    // port first learns nothing and is not believed.
    QList<QPair<QByteArray, QByteArray>> proof;
    const QByteArray auth = c.headers.value("authorization");
    if (!m_token.isEmpty() && auth.left(5).toLower() == "pnqt ") {
        const QList<QByteArray> parts = auth.mid(5).trimmed().split(' ');
        const QByteArray nonce = parts.value(0);
        if (parts.size() != 2 || nonce.size() < 16 || !same(parts.value(1), mac(m_token, nonce + '\n' + body))) {
            refuse(socket, 401, "this server needs its token: see docs/mcp.md", {{"WWW-Authenticate", "Bearer"}});
            return;
        }
        proof.append({"X-PNQt-Proof", mac(m_token, "reply\n" + nonce)});
    }
    if (c.method == "DELETE") {
        send(socket, 200, QByteArray(), proof);
        next(socket);
        return;
    }
    QPointer<QTcpSocket> s(socket);
    const bool close = c.headers.value("connection").toLower() == "close";
    const bool initialize = body.contains("\"initialize\"");
    c.busy = true;
    m_server->handleBody(body, [this, s, close, initialize, proof](const QByteArray &reply) {
        if (!s)
            return;
        QList<QPair<QByteArray, QByteArray>> extra = proof;
        if (initialize)
            extra.append({"Mcp-Session-Id", m_session.toUtf8()});
        if (reply.isEmpty())
            send(s, 202, QByteArray(), extra);
        else
            send(s, 200, reply, extra + QList<QPair<QByteArray, QByteArray>>{{"Content-Type", "application/json"}});
        if (close)
            s->disconnectFromHost();
        else
            next(s);
    }, socket);
}

// The answer is out: on to a request that arrived meanwhile (pipelining).
// Queued, not called: a long row of small requests must not pile up on
// the stack.
void HttpTransport::next(QTcpSocket *socket)
{
    auto it = m_connections.find(socket);
    if (it == m_connections.end())
        return;
    it->busy = false;
    if (it->buffer.isEmpty())
        return;
    it->idle->start();
    QPointer<QTcpSocket> s(socket);
    QMetaObject::invokeMethod(this, [this, s] {
        if (s)
            readyRead(s);
    }, Qt::QueuedConnection);
}

void HttpTransport::send(QTcpSocket *socket, int status, const QByteArray &body,
                         const QList<QPair<QByteArray, QByteArray>> &extraHeaders)
{
    static const QHash<int, QByteArray> reasons{{200, "OK"},          {202, "Accepted"},         {400, "Bad Request"},
                                                {403, "Forbidden"},   {404, "Not Found"},        {405, "Method Not Allowed"},
                                                {415, "Unsupported Media Type"},
                                                {413, "Payload Too Large"},
                                                {401, "Unauthorized"},
                                                {431, "Request Header Fields Too Large"},
                                                {501, "Not Implemented"}};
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
    bool proven = false;   // the answer came from a server that knows the token
};

HttpReply post(quint16 port, const QByteArray &body, const QByteArray &session, const QByteArray &token)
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
    // Signed with the token, which itself stays here (see HttpTransport).
    const QByteArray nonce = QUuid::createUuid().toByteArray(QUuid::Id128);
    if (!token.isEmpty())
        req += "Authorization: PNQt " + nonce + ' ' + mac(token, nonce + '\n' + body) + "\r\n";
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
    for (const QByteArray &l : lines) {
        if (l.toLower().startsWith("mcp-session-id:"))
            r.session = l.mid(l.indexOf(':') + 1).trimmed();
        if (!token.isEmpty() && l.toLower().startsWith("x-pnqt-proof:"))
            r.proven = same(l.mid(l.indexOf(':') + 1).trimmed(), mac(token, "reply\n" + nonce));
    }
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
        // The token is written when the server is first turned on.
        QByteArray token = readToken();
        HttpReply r = post(port, body, session, token);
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
                token = readToken();
                r = post(port, body, session, token);
            }
        }
        // Whatever answers there without knowing the token is not our
        // editor (another program, or another user's PN-Qt, on that port):
        // nothing it says is passed on.
        const bool stranger = r.connected && r.status != 401 && !r.proven;
        if (!r.session.isEmpty())
            session = r.session;
        QByteArray out = r.body.trimmed();
        if (!r.connected || stranger || (r.status != 200 && r.status != 202)) {
            const QJsonObject msg = QJsonDocument::fromJson(body).object();
            if (!msg.contains(QStringLiteral("id")))
                continue;
            const QString why = stranger
                                    ? QStringLiteral("The program answering on 127.0.0.1:%1 is not your PN-Qt (it does not "
                                                     "know the token in %2). Choose another port in Tools > Options > MCP "
                                                     "Server.")
                                          .arg(port)
                                          .arg(tokenPath())
                                    : r.connected
                                    ? QStringLiteral("PN-Qt answered HTTP %1: %2").arg(r.status).arg(QString::fromUtf8(r.body))
                                    : QStringLiteral("PN-Qt's MCP server is not reachable on 127.0.0.1:%1. Start PN-Qt and "
                                                     "turn it on in Tools > Options > MCP Server.")
                                          .arg(port);
            out = QJsonDocument(Server::errorResponse(msg.value(QStringLiteral("id")), Error::Unreachable, why))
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
