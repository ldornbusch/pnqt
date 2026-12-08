#include "testconfig.h"

#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "editor/ByteView.h"
#include "editor/Fade.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "mcp/Patch.h"
#include "projects/Project.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "tools/Tool.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAbstractButton>
#include <QApplication>
#include <QAction>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QMessageAuthenticationCode>
#include <QMessageBox>
#include <QTimer>
#include <QJsonDocument>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

// MCP server: protocol, access levels, read tools, HTTP transport.
class TstMcp : public QObject {
    Q_OBJECT

    MainWindow *w = nullptr;
    Mcp::Server *server = nullptr;
    int nextId = 1;

    // One JSON-RPC request; waits for async tools.
    QJsonObject request(const QString &method, const QJsonObject &params = {})
    {
        QJsonObject reply;
        bool done = false;
        server->handle(QJsonObject{{"jsonrpc", "2.0"}, {"id", nextId++}, {"method", method}, {"params", params}},
                       [&](const QJsonObject &r) {
                           reply = r;
                           done = true;
                       });
        if (!QTest::qWaitFor([&] { return done; }, 10000))
            qWarning("no reply to %s", qPrintable(method));
        return reply;
    }
    // tools/call: the structured result, or the error text in `error`.
    QJsonObject call(const QString &tool, const QJsonObject &args = {}, QString *error = nullptr)
    {
        const QJsonObject r = request("tools/call", {{"name", tool}, {"arguments", args}}).value("result").toObject();
        if (r.value("isError").toBool()) {
            if (error)
                *error = r.value("content").toArray().first().toObject().value("text").toString();
            return {};
        }
        if (error)
            error->clear();
        return r.value("structuredContent").toObject();
    }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        // The expected texts use "\n"; the default for new documents is the platform's.
        Prefs::Registry::instance().setValue(QStringLiteral("editor.lineEndings"), QStringLiteral("lf"));
        // The write tests answer no dialogs, except the one that tests them.
        Prefs::Registry::instance().setValue(QStringLiteral("mcp.confirmWrites"), false);
        w = new MainWindow;
        w->show();
        server = new Mcp::Server(w);
        Mcp::registerReadTools(*server, w);
        Mcp::registerWriteTools(*server, w);
        server->addTool({"poke", "Poke", "A test tool that writes", Mcp::schema(), true,
                         [](const QJsonObject &, const Mcp::Reply &reply) { reply(QJsonObject{{"poked", true}}, {}); }});
        server->setAccess(Mcp::Access::ReadOnly);
    }
    void cleanupTestCase()
    {
        for (EditorChild *e : w->editors())
            e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }

    void protocol()
    {
        QJsonObject r = request("initialize", {{"protocolVersion", "2025-03-26"}, {"capabilities", QJsonObject()}});
        QCOMPARE(r.value("result").toObject().value("protocolVersion").toString(), QString("2025-03-26"));
        QVERIFY(r.value("result").toObject().value("capabilities").toObject().contains("tools"));
        r = request("initialize", {{"protocolVersion", "1999-01-01"}});
        QCOMPARE(r.value("result").toObject().value("protocolVersion").toString(), QString("2025-06-18"));
        QVERIFY(request("ping").contains("result"));
        QCOMPARE(request("no/such").value("error").toObject().value("code").toInt(), -32601);
        QCOMPARE(request("tools/call", {{"name", "nope"}}).value("error").toObject().value("code").toInt(), -32602);
        QCOMPARE(request("tools/call", {{"name", "list_documents"}, {"arguments", QJsonArray{1}}}).value("error").toObject().value("code").toInt(),
                 int(Mcp::Error::InvalidParams));
        QCOMPARE(int(Mcp::Error::Parse), -32700);
        // Notifications get no answer.
        bool answered = false;
        server->handle(QJsonObject{{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}},
                       [&](const QJsonObject &) { answered = true; });
        QVERIFY(!answered);
    }

    void accessLevels()
    {
        auto names = [this] {
            QStringList n;
            for (const QJsonValue &t : request("tools/list").value("result").toObject().value("tools").toArray())
                n << t.toObject().value("name").toString();
            return n;
        };
        QVERIFY(names().contains("list_documents"));
        QVERIFY(!names().contains("poke"));   // read only: write tools hidden ...
        QString error;
        call("poke", {}, &error);
        QVERIFY(error.contains("Full control"));   // ... and refused, with the way out
        server->setAccess(Mcp::Access::Full);
        QVERIFY(names().contains("poke"));
        QVERIFY(call("poke").value("poked").toBool());
        server->setAccess(Mcp::Access::ReadOnly);
        // Every read tool says so.
        for (const QJsonValue &t : request("tools/list").value("result").toObject().value("tools").toArray()) {
            const QJsonObject o = t.toObject();
            QVERIFY2(o.value("annotations").toObject().value("readOnlyHint").toBool(), qPrintable(o.value("name").toString()));
            QVERIFY(!o.value("description").toString().isEmpty());
            QCOMPARE(o.value("inputSchema").toObject().value("type").toString(), QString("object"));
        }
    }

    void documents()
    {
        EditorChild *e = w->newDocument("cpp");
        e->editor()->sends(SCI_SETTEXT, 0, "int main()\n{\n    return 0; // ä\n}\n");
        const int id = Mcp::documentId(e);
        const QJsonArray docs = call("list_documents").value("documents").toArray();
        QJsonObject doc;
        for (const QJsonValue &d : docs)
            if (d.toObject().value("id").toInt() == id)
                doc = d.toObject();
        QCOMPARE(doc.value("language").toString(), QString("cpp"));
        QVERIFY(doc.value("modified").toBool());
        QCOMPARE(doc.value("lines").toInt(), 5);

        QJsonObject r = call("read_document", {{"document", id}, {"startLine", 2}, {"endLine", 3}, {"lineNumbers", true}});
        QCOMPARE(r.value("text").toString(), QString("2\t{\n3\t    return 0; // ä"));
        QCOMPARE(call("read_document").value("text").toString(), QString("int main()\n{\n    return 0; // ä\n}\n"));
        QString error;
        call("read_document", {{"document", 9999}}, &error);
        QVERIFY(error.contains("9999"));

        // Selection: columns count characters (ä is two bytes).
        const sptr_t lineStart = e->editor()->send(SCI_POSITIONFROMLINE, 2);
        const sptr_t end = e->editor()->send(SCI_GETLINEENDPOSITION, 2);
        e->editor()->send(SCI_SETSEL, uptr_t(lineStart + 4), end);
        r = call("get_selection", {{"document", id}});
        const QJsonObject sel = r.value("selections").toArray().first().toObject();
        QCOMPARE(sel.value("text").toString(), QString("return 0; // ä"));
        QCOMPARE(sel.value("start").toObject().value("column").toInt(), 5);
        QCOMPARE(sel.value("end").toObject().value("column").toInt(), 19);
        QCOMPARE(r.value("caret").toObject().value("line").toInt(), 3);

        r = call("search_document", {{"pattern", "ret\\w+"}, {"regex", true}});
        QCOMPARE(r.value("total").toInt(), 1);
        QCOMPARE(r.value("matches").toArray().first().toObject().value("column").toInt(), 5);
        call("search_document", {{"pattern", "("}, {"regex", true}}, &error);
        QVERIFY(!error.isEmpty());
    }

    void filesAndDiff()
    {
        QTemporaryDir dir;
        auto write = [&](const QString &name, const QByteArray &text) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
        };
        write("a.txt", "one\ntwo\nthree\n");
        write("b.txt", "one\nTWO\nthree\nfour\n");
        write("c.md", "two words\n");
        QJsonObject r = call("find_in_files", {{"pattern", "two"}, {"folder", dir.path()}, {"masks", "*.txt"}});
        QCOMPARE(r.value("total").toInt(), 2);   // case-insensitive, only .txt
        QCOMPARE(r.value("files").toInt(), 2);
        r = call("find_in_files", {{"pattern", "two"}, {"folder", dir.path()}, {"matchCase", true}});
        QCOMPARE(r.value("total").toInt(), 2);   // a.txt and c.md
        QString error;
        call("find_in_files", {{"pattern", "x"}, {"folder", dir.filePath("missing")}}, &error);
        QVERIFY(error.contains("missing"));

        // One search at a time, and none for a client that is gone.
        {
            auto ask = [&](const std::function<void(const QJsonObject &)> &respond, QObject *client) {
                server->handle(QJsonObject{{"jsonrpc", "2.0"}, {"id", nextId++}, {"method", "tools/call"},
                                           {"params", QJsonObject{{"name", "find_in_files"},
                                                                  {"arguments", QJsonObject{{"pattern", "two"}, {"folder", dir.path()}}}}}},
                               respond, client);
            };
            QJsonObject first, second;
            ask([&](const QJsonObject &r) { first = r.value("result").toObject(); }, nullptr);
            ask([&](const QJsonObject &r) { second = r.value("result").toObject(); }, nullptr);
            QVERIFY(second.value("isError").toBool());   // at once: the first is still running
            QVERIFY(second.value("content").toArray().first().toObject().value("text").toString().contains("still running"));
            QTRY_VERIFY(!first.isEmpty());
            QVERIFY(!first.value("isError").toBool());
            // The client leaves before its answer: the search is stopped
            // and the next one can start right away.
            auto *client = new QObject;
            QJsonObject lost;
            ask([&](const QJsonObject &r) { lost = r.value("result").toObject(); }, client);
            delete client;
            QVERIFY(lost.value("isError").toBool());
            r = call("find_in_files", {{"pattern", "two"}, {"folder", dir.path()}, {"masks", "*.txt"}});
            QVERIFY(r.value("total").toInt() >= 1);
        }

        r = call("diff", {{"a", dir.filePath("a.txt")}, {"b", dir.filePath("b.txt")}});
        QVERIFY(!r.value("identical").toBool());
        const QString diff = r.value("diff").toString();
        QVERIFY(diff.contains("-two\n+TWO\n"));
        QVERIFY(diff.contains("+four\n"));
        r = call("diff", {{"a", dir.filePath("a.txt")}, {"b", dir.filePath("b.txt")}, {"ignoreCase", true}});
        QVERIFY(!r.value("diff").toString().contains("TWO"));
        // The same rule as the Diff window: case by Unicode, all white space.
        write("u1.txt", "Ärger  im\tText\n");
        write("u2.txt", "ärger im Text\n");
        r = call("diff", {{"a", dir.filePath("u1.txt")}, {"b", dir.filePath("u2.txt")}, {"ignoreCase", true}, {"ignoreWhitespace", true}});
        QVERIFY(r.value("identical").toBool());
        r = call("diff", {{"a", dir.filePath("u1.txt")}, {"b", dir.filePath("u2.txt")}, {"ignoreWhitespace", true}});
        QVERIFY(!r.value("identical").toBool());
        // An open document is compared as edited.
        w->openFiles({dir.filePath("a.txt")});
        EditorChild *e = w->activeEditor();
        e->editor()->send(SCI_DOCUMENTEND);
        e->editor()->sends(SCI_REPLACESEL, 0, "four\n");
#ifdef Q_OS_UNIX
        // Not a regular file: refused, not read (a device never ends, a pipe blocks).
        QString notAFile;
        call("diff", {{"a", "/dev/zero"}, {"b", dir.filePath("b.txt")}}, &notAFile);
        QVERIFY2(notAFile.contains("not a regular file"), qPrintable(notAFile));
        notAFile.clear();
        call("get_new_lines", {{"path", "/dev/zero"}}, &notAFile);
        QVERIFY2(notAFile.contains("not a regular file"), qPrintable(notAFile));
#endif
        r = call("diff", {{"a", dir.filePath("b.txt")}, {"b", dir.filePath("a.txt")}});   // a.txt as edited
        QVERIFY(r.value("diff").toString().contains("-TWO\n+two\n"));
        QVERIFY(!r.value("diff").toString().contains("+four") && !r.value("diff").toString().contains("-four"));
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void commandsAndSettings()
    {
        QJsonObject r = call("list_commands", {{"filter", "edit.line.duplicate"}});
        const QJsonObject c = r.value("commands").toArray().first().toObject();
        QCOMPARE(c.value("id").toString(), QString("edit.line.duplicate"));
        QCOMPARE(c.value("shortcuts").toArray().first().toString(), QString("Ctrl+D"));

        r = call("get_setting", {{"id", "editor.tabWidth"}});
        QCOMPARE(r.value("type").toString(), QString("integer"));
        QCOMPARE(r.value("value").toInt(), Prefs::number("editor.tabWidth"));
        r = call("list_settings", {{"filter", "tab"}});
        QVERIFY(r.value("settings").toArray().size() > 1);
        QVERIFY(call("list_settings").contains("pages"));
        r = call("get_setting", {{"id", "mcp.access"}});
        QVERIFY(r.value("choices").toArray().size() >= 2);
        QVERIFY(call("list_languages").value("languages").toArray().size() > 40);
        QVERIFY(call("get_editor_info").contains("version"));
        QVERIFY(call("list_projects").contains("projects"));
        QVERIFY(call("read_output").contains("text"));
    }

    void http()
    {
        Mcp::HttpTransport http(server);
        QString error;
        QVERIFY2(http.listen(0, &error), qPrintable(error));   // any free port
        auto send = [&](const QByteArray &raw) {
            QTcpSocket s;
            s.connectToHost(QHostAddress::LocalHost, http.port());
            if (!s.waitForConnected(2000))
                return QByteArray();
            s.write(raw);
            QByteArray all;
            (void)QTest::qWaitFor([&] {
                all += s.readAll();
                return all.contains("\r\n\r\n")
                       && all.size() >= all.indexOf("\r\n\r\n") + 4
                                            + all.mid(all.indexOf("Content-Length: ") + 16).split('\r').first().toInt();
            }, 5000);
            return all;
        };
        auto post = [&](const QByteArray &body, const QByteArray &extra = {}) {
            return send("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n" + extra
                        + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        };
        QByteArray r = post(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18"}})");
        QVERIFY(r.startsWith("HTTP/1.1 200"));
        QVERIFY(r.contains("Mcp-Session-Id: "));
        QVERIFY(r.contains("\"serverInfo\""));
        r = post(R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"list_documents"}})");
        QVERIFY(r.contains("documents"));
        QVERIFY(post(R"({"jsonrpc":"2.0","method":"notifications/initialized"})").startsWith("HTTP/1.1 202"));
        QVERIFY(post("{not json").contains("-32700"));
        QVERIFY(post("{}", "Origin: https://evil.example\r\n").startsWith("HTTP/1.1 403"));
        QVERIFY(post(R"({"jsonrpc":"2.0","id":3,"method":"ping"})", "Origin: http://localhost:3000\r\n").startsWith("HTTP/1.1 200"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: evil.example\r\nContent-Length: 2\r\n\r\n{}").startsWith("HTTP/1.1 403"));
        // Only local programs: names that merely start like a local one, a
        // sandboxed page (Origin: null), no Host, and anything that is not
        // JSON (what a web page can post without asking) are refused.
        const QByteArray json = "Content-Type: application/json\r\nContent-Length: 2\r\n\r\n{}";
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: localhost.evil.example\r\n" + json).startsWith("HTTP/1.1 403"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1.evil.example:80\r\n" + json).startsWith("HTTP/1.1 403"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\n" + json).startsWith("HTTP/1.1 403"));
        QVERIFY(post("{}", "Origin: null\r\n").startsWith("HTTP/1.1 403"));
        QVERIFY(post("{}", "Origin: http://localhost.evil.example\r\n").startsWith("HTTP/1.1 403"));
        QVERIFY(post(R"({"jsonrpc":"2.0","id":4,"method":"ping"})", "Origin: http://127.0.0.1:8080\r\n").startsWith("HTTP/1.1 200"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: localhost:1234\r\nContent-Type: text/plain\r\nContent-Length: 2\r\n\r\n{}")
                    .startsWith("HTTP/1.1 415"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: [::1]:1234\r\nContent-Type: application/json\r\nContent-Length: -5\r\n\r\n{}")
                    .startsWith("HTTP/1.1 400"));
        QVERIFY(send("GET /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 405"));
        QVERIFY(send("GET /other HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 404"));

        // Refused from the header alone, before any body is taken: too
        // large, a length that is no number, a transfer encoding.
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                     "Content-Length: 99999999999\r\n\r\n")
                    .startsWith("HTTP/1.1 413"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                     "Content-Length: 9223372036854775807\r\n\r\n")
                    .startsWith("HTTP/1.1 413"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                     "Transfer-Encoding: chunked\r\n\r\n2\r\n{}\r\n0\r\n\r\n")
                    .startsWith("HTTP/1.1 501"));
        QVERIFY(send("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nX-Fill: " + QByteArray(70000, 'x')).startsWith("HTTP/1.1 431"));

        // Many requests on one connection, sent at once: answered in order,
        // one after the other.
        {
            QByteArray many;
            const int count = 500;
            for (int i = 0; i < count; ++i) {
                const QByteArray body = "{\"jsonrpc\":\"2.0\",\"id\":" + QByteArray::number(i) + ",\"method\":\"ping\"}";
                many += "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nContent-Length: "
                        + QByteArray::number(body.size()) + "\r\n\r\n" + body;
            }
            QTcpSocket s;
            s.connectToHost(QHostAddress::LocalHost, http.port());
            QVERIFY(s.waitForConnected(2000));
            s.write(many);
            QByteArray all;
            QVERIFY(QTest::qWaitFor([&] {
                all += s.readAll();
                return all.count("HTTP/1.1 200") == count;
            }, 20000));
            QVERIFY(all.indexOf("\"id\":0,") < all.indexOf("\"id\":499,"));
        }

        // A batch: everything with an id is answered, also what has no method.
        r = post(R"([{"jsonrpc":"2.0","id":1,"method":"ping"},{"jsonrpc":"2.0","id":2},{"jsonrpc":"2.0","method":"notifications/initialized"}])");
        QVERIFY2(r.contains("\"id\":1") && r.contains("\"id\":2") && r.contains("-32600"), r.constData());
        QVERIFY(post(R"({"jsonrpc":"2.0","id":7})").contains("-32600"));

        // With a token: nothing without it, with it as "Bearer" or signed;
        // the signed form gets a proof that the server knows the token too.
        const QByteArray token(64, 'a');
        http.setToken(token);
        const QByteArray ping = R"({"jsonrpc":"2.0","id":3,"method":"ping"})";
        QVERIFY(post(ping).startsWith("HTTP/1.1 401"));
        QVERIFY(post(ping, "Authorization: Bearer " + QByteArray(64, 'b') + "\r\n").startsWith("HTTP/1.1 401"));
        QVERIFY(post(ping, "Authorization: Bearer " + token + "\r\n").startsWith("HTTP/1.1 200"));
        auto hmac = [](const QByteArray &key, const QByteArray &text) {
            return QMessageAuthenticationCode::hash(text, key, QCryptographicHash::Sha256).toHex();
        };
        const QByteArray nonce = "0123456789abcdef0123456789abcdef";
        r = post(ping, "Authorization: PNQt " + nonce + ' ' + hmac(token, nonce + '\n' + ping) + "\r\n");
        QVERIFY2(r.startsWith("HTTP/1.1 200"), r.constData());
        QVERIFY(r.contains("X-PNQt-Proof: " + hmac(token, "reply\n" + nonce)));
        // Signed for another body, or with another token: refused.
        QVERIFY(post(ping, "Authorization: PNQt " + nonce + ' ' + hmac(token, nonce + "\n{}") + "\r\n").startsWith("HTTP/1.1 401"));
        QVERIFY(post(ping, "Authorization: PNQt " + nonce + ' ' + hmac(QByteArray(64, 'b'), nonce + '\n' + ping) + "\r\n")
                    .startsWith("HTTP/1.1 401"));
        http.setToken({});
    }

    // The token file: made once, 64 hex digits, for the user only.
    void tokenFile()
    {
        QFile::remove(Mcp::tokenPath());
        QVERIFY(Mcp::readToken().isEmpty());
        const QByteArray token = Mcp::loadOrCreateToken();
        QCOMPARE(token.size(), 64);
        QCOMPARE(Mcp::readToken(), token);
        QCOMPARE(Mcp::loadOrCreateToken(), token);   // kept, not made again
#ifdef Q_OS_UNIX
        QCOMPARE(QFile::permissions(Mcp::tokenPath()) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
#endif
        QFile f(Mcp::tokenPath());
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("not a token");
        f.close();
        QVERIFY(Mcp::readToken().isEmpty());
        QVERIFY(Mcp::loadOrCreateToken() != token);
    }

    // Every tool call leaves a line in mcp.log: what was asked, not the text.
    void callsAreLogged()
    {
        QFile::remove(Mcp::logPath());
        call("list_documents");
        const QString secret = QString(300, QLatin1Char('s'));
        QString error;
        call("no_such_argument_tool_does_not_exist", {}, &error);   // unknown tool: a protocol error, not a call
        call("find_in_files", {{"pattern", "needle"}, {"nothing", secret}}, &error);
        QVERIFY(!error.isEmpty());
        QFile f(Mcp::logPath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 2);
        QVERIFY2(lines.at(0).contains(QStringLiteral("list_documents")) && lines.at(0).endsWith(QStringLiteral("-> ok")), qPrintable(lines.at(0)));
        QVERIFY2(lines.at(1).contains(QStringLiteral("pattern=\"needle\"")), qPrintable(lines.at(1)));
        QVERIFY(lines.at(1).contains(QStringLiteral("nothing=<300 characters>")));
        QVERIFY(lines.at(1).contains(QStringLiteral("refused:")));
        QVERIFY(!lines.at(1).contains(secret));
#ifdef Q_OS_UNIX
        QCOMPARE(QFile::permissions(Mcp::logPath()) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
#endif
    }

    void patch()
    {
        const QString text = "a\nb\nc\nd\ne\nf\n";
        // Exact, with headers.
        Patch::Result r = Patch::apply(text, "--- x\n+++ x\n@@ -2,3 +2,3 @@\n b\n-c\n+C\n d\n");
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.text, QString("a\nb\nC\nd\ne\nf\n"));
        // Wrong line numbers, missing numbers, two hunks.
        r = Patch::apply(text, "@@ -40,2 +40,2 @@\n e\n-f\n+F\n");
        QCOMPARE(r.text, QString("a\nb\nc\nd\ne\nF\n"));
        r = Patch::apply(text, "@@ @@\n-a\n+A\n@@ @@\n d\n+d2\n e\n");
        QCOMPARE(r.text, QString("A\nb\nc\nd\nd2\ne\nf\n"));
        QCOMPARE(r.hunks, 2);
        // CRLF documents keep CRLF; trailing blanks are tolerated.
        r = Patch::apply("x  \r\ny\r\n", "@@ -1,2 +1,2 @@\n x\n-y\n+z\n");
        QCOMPARE(r.text, QString("x  \r\nz\r\n"));
        // Empty context line without its space.
        r = Patch::apply("a\n\nb\n", "@@ -1,3 +1,3 @@\n a\n\n-b\n+B\n");
        QCOMPARE(r.text, QString("a\n\nB\n"));

        // A removed line that starts with "-- " (an SQL comment) is a removed
        // line, also as the last one before the next hunk.
        const QString sql = "select 1;\n-- old note\nselect 2;\n-- keep\nselect 3;\n";
        r = Patch::apply(sql, "@@ -1,2 +1,1 @@\n select 1;\n--- old note\n@@ -5,1 +4,1 @@\n-select 3;\n+select 4;\n");
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.text, QString("select 1;\nselect 2;\n-- keep\nselect 4;\n"));
        QCOMPARE(r.hunks, 2);
        // Without counts in the header too.
        r = Patch::apply(sql, "@@ @@\n select 1;\n--- old note\n@@ @@\n-select 3;\n+select 4;\n");
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.text, QString("select 1;\nselect 2;\n-- keep\nselect 4;\n"));
        // Replaced by a line that starts with "++ ": the counts say it is content.
        r = Patch::apply(sql, "@@ -2,1 +2,1 @@\n--- old note\n+++ new note\n");
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.text, QString("select 1;\n++ new note\nselect 2;\n-- keep\nselect 3;\n"));
        // A second file's header still ends the first file's hunk.
        r = Patch::apply(text, "--- x\n+++ x\n@@ -2,3 +2,3 @@\n b\n-c\n+C\n d\n--- y\n+++ y\n@@ -1 +1 @@\n-zzz\n+yyy\n");
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.text, QString("a\nb\nC\nd\ne\nf\n"));
        // No match: an explanation, nothing applied.
        r = Patch::apply(text, "@@ -1,1 +1,1 @@\n-zzz\n+y\n");
        QVERIFY(!r.ok);
        QVERIFY(r.error.contains("zzz"));
        QVERIFY(!Patch::apply(text, "just prose").ok);
    }

    // Follow mode: follow_file, get_new_lines, highlight_changes; edits by
    // the assistant light up.
    void followAndHighlight()
    {
        QTemporaryDir dir;
        const QString log = dir.filePath("app.log");
        auto append = [&log](const QByteArray &data) {
            QFile f(log);
            QVERIFY(f.open(QIODevice::Append));
            f.write(data);
        };
        append("one\ntwo\n");
        QString error;
        // get_new_lines works without opening the file, in whole lines.
        QJsonObject r = call("get_new_lines", {{"path", log}});
        QCOMPARE(r.value("text").toString(), QString("one\ntwo\n"));
        QCOMPARE(r.value("lines").toInt(), 2);
        const double offset = r.value("offset").toDouble();
        QCOMPARE(offset, 8.0);
        append("three\nfour");
        r = call("get_new_lines", {{"path", log}, {"since", offset}, {"maxBytes", 8}});
        QCOMPARE(r.value("text").toString(), QString("three\n"));
        QVERIFY(r.value("more").toBool());
        r = call("get_new_lines", {{"path", log}, {"since", r.value("offset").toDouble()}});
        QCOMPARE(r.value("text").toString(), QString("four"));
        r = call("get_new_lines", {{"path", log}, {"since", 1000}});
        QVERIFY(r.value("truncated").toBool());
        QVERIFY(r.value("text").toString().startsWith("one"));

        // follow_file needs Full control.
        call("follow_file", {{"path", log}}, &error);
        QVERIFY(!error.isEmpty());
        server->setAccess(Mcp::Access::Full);
        r = call("follow_file", {{"path", log}});
        QVERIFY(r.value("following").toBool());
        EditorChild *e = w->activeEditor();
        QVERIFY(e->isFollowing());
        r = call("follow_file", {{"path", log}, {"on", false}});
        QVERIFY(!r.value("following").toBool());
        QVERIFY(!e->isFollowing());

        // highlight_changes lights lines up; edits light up by themselves.
        r = call("new_document", {{"text", "a\nb\nc\nd\n"}});
        const int id = r.value("id").toInt();
        EditorChild *doc = w->activeEditor();
        QVERIFY(!Fade::active(doc->editor()));   // a new document doesn't light up
        r = call("highlight_changes", {{"document", id}, {"ranges", QJsonArray{QJsonObject{{"startLine", 2}, {"endLine", 3}}}},
                                       {"duration", 1}});
        QCOMPARE(r.value("highlighted").toInt(), 1);
        auto lit = [doc](int line) {
            return doc->editor()->send(SCI_INDICATORVALUEAT, Fade::kIdIndicator, doc->editor()->send(SCI_POSITIONFROMLINE, line)) != 0;
        };
        QVERIFY(lit(1) && lit(2) && !lit(0) && !lit(3));
        QTRY_VERIFY_WITH_TIMEOUT(!Fade::active(doc->editor()), 3000);
        call("highlight_changes", {{"document", id}, {"ranges", QJsonArray{QJsonObject{{"startLine", 9}}}}}, &error);
        QVERIFY(error.contains("outside"));
        call("replace_lines", {{"document", id}, {"startLine", 3}, {"endLine", 3}, {"text", "C"}});
        QVERIFY(lit(2) && !lit(1));
        // set_text changes only the lines that differ.
        Fade::clear(doc->editor());
        r = call("set_text", {{"document", id}, {"text", "a\nb\nC\nD\n"}});
        QCOMPARE(r.value("changes").toInt(), 1);
        QVERIFY(lit(3) && !lit(2));
        doc->editor()->send(SCI_SETSAVEPOINT);
        server->setAccess(Mcp::Access::ReadOnly);
    }

    // The Encoding View: read_bytes, char_info, find_suspicious_characters,
    // show_bytes; fix_characters and reinterpret_encoding (Full control).
    void encodingTools()
    {
        QTemporaryDir dir;
        const QString p = dir.filePath("enc.txt");
        {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("\xEF\xBB\xBF" "a\xC2\xA0" "b \xE2\x80\x9Cq\xE2\x80\x9D\n");
        }
        server->setAccess(Mcp::Access::Full);
        QString error;
        QJsonObject r = call("open_file", {{"path", p}});
        const int id = r.value("id").toInt();
        server->setAccess(Mcp::Access::ReadOnly);
        r = call("read_bytes", {{"document", id}, {"length", 6}});
        QCOMPARE(r.value("hex").toString(), QString("EF BB BF 61 C2 A0"));
        QCOMPARE(r.value("fileSize").toInt(), 16);
        const QJsonArray chars = r.value("characters").toArray();
        QCOMPARE(chars.first().toObject().value("kind").toString(), QString("bom"));
        QCOMPARE(chars.last().toObject().value("kind").toString(), QString("noBreakSpace"));
        r = call("char_info", {{"document", id}, {"line", 1}, {"column", 2}});
        QCOMPARE(r.value("codePoint").toString(), QString("U+00A0"));
        QCOMPARE(r.value("name").toString(), QString("NO-BREAK SPACE"));
        QCOMPARE(r.value("offset").toInt(), 4);
        QCOMPARE(r.value("bytes").toString(), QString("C2 A0"));
        QVERIFY(!r.value("warning").toString().isEmpty());
        r = call("char_info", {{"document", id}, {"offset", 5}});   // the second byte of the NBSP
        QCOMPARE(r.value("codePoint").toString(), QString("U+00A0"));
        r = call("find_suspicious_characters", {{"document", id}});
        QCOMPARE(r.value("total").toInt(), 3);   // NBSP, “ and ”
        QCOMPARE(r.value("byteOrderMark").toString(), QString("EF BB BF"));
        QCOMPARE(r.value("characters").toArray().at(1).toObject().value("ascii").toString(), QString("\""));
        // Showing bytes brings a window to the front and selects in it:
        // not for Read only.
        call("show_bytes", {{"document", id}, {"offset", 4}, {"length", 2}}, &error);
        QVERIFY(error.contains("Full control"));
        QVERIFY(!w->activeEditor()->byteViewVisible());
        error.clear();
        server->setAccess(Mcp::Access::Full);
        r = call("show_bytes", {{"document", id}, {"offset", 4}, {"length", 2}});
        server->setAccess(Mcp::Access::ReadOnly);
        EditorChild *e = w->activeEditor();
        QVERIFY(e->byteView());
        QCOMPARE(e->byteView()->selection(), std::make_pair(qint64(4), qint64(6)));
        QCOMPARE(e->editor()->send(SCI_GETSELECTIONSTART), 1);

        call("fix_characters", {{"document", id}, {"fix", "spaces"}}, &error);
        QVERIFY(!error.isEmpty());   // needs Full control
        server->setAccess(Mcp::Access::Full);
        r = call("fix_characters", {{"document", id}, {"fix", "lookAlikes"}});
        QCOMPARE(r.value("changed").toInt(), 2);
        r = call("fix_characters", {{"document", id}, {"fix", "spaces"}});
        QCOMPARE(r.value("changed").toInt(), 1);
        QCOMPARE(call("read_document", {{"document", id}}).value("text").toString(), QString("a b \"q\"\n"));
        call("fix_characters", {{"document", id}, {"fix", "nonsense"}}, &error);
        QVERIFY(error.contains("nonsense"));
        r = call("reinterpret_encoding", {{"document", id}, {"encoding", "ansi"}});
        QCOMPARE(r.value("encoding").toString(), QString("ANSI"));
        e->editor()->send(SCI_SETSAVEPOINT);
        server->setAccess(Mcp::Access::ReadOnly);
    }

    void writeTools()
    {
        server->setAccess(Mcp::Access::Full);
        QString error;
        QJsonObject r = call("new_document", {{"language", "cpp"}, {"text", "int a;\nint b;\nint c;\n"}});
        const int id = r.value("id").toInt();
        QVERIFY(id > 0);
        auto text = [&] { return call("read_document", {{"document", id}}).value("text").toString(); };
        QCOMPARE(text(), QString("int a;\nint b;\nint c;\n"));

        call("replace_text", {{"document", id}, {"find", "int"}, {"replace", "long"}}, &error);
        QVERIFY(error.contains("3 times"));   // must be unique without all
        r = call("replace_text", {{"document", id}, {"find", "int b"}, {"replace", "long b"}});
        QCOMPARE(r.value("replaced").toInt(), 1);
        r = call("replace_text", {{"document", id}, {"find", "int (\\w)"}, {"replace", "short $1"}, {"regex", true}, {"all", true}});
        QCOMPARE(r.value("replaced").toInt(), 2);
        QCOMPARE(text(), QString("short a;\nlong b;\nshort c;\n"));

        call("replace_lines", {{"document", id}, {"startLine", 2}, {"endLine", 2}, {"text", "x\ny"}});
        QCOMPARE(text(), QString("short a;\nx\ny\nshort c;\n"));
        call("replace_lines", {{"document", id}, {"startLine", 2}, {"endLine", 3}, {"text", ""}});
        QCOMPARE(text(), QString("short a;\nshort c;\n"));
        call("replace_lines", {{"document", id}, {"startLine", 1}, {"endLine", 0}, {"text", "// top"}});
        QCOMPARE(text(), QString("// top\nshort a;\nshort c;\n"));
        call("replace_lines", {{"document", id}, {"startLine", 9}, {"endLine", 9}, {"text", "x"}}, &error);
        QVERIFY(error.contains("outside"));

        call("insert_text", {{"document", id}, {"line", 2}, {"column", 7}, {"text", "int "}});
        QCOMPARE(text(), QString("// top\nshort int a;\nshort c;\n"));
        r = call("apply_patch", {{"document", id}, {"diff", "@@ -3,1 +3,2 @@\n short c;\n+short d;\n"}});
        QVERIFY2(r.value("hunks").toInt() == 1, qPrintable(error));

        // Window geometry: percent of the window area or pixels.
        r = call("set_window_geometry", {{"document", id}, {"x", 0}, {"y", "0"}, {"width", "30%"}, {"height", "100%"}});
        const QJsonObject area = r.value("area").toObject();
        const QJsonObject geo = r.value("geometry").toObject();
        QCOMPARE(geo.value("x").toInt(), 0);
        QCOMPARE(geo.value("height").toInt(), area.value("height").toInt());
        QVERIFY(qAbs(geo.value("width").toInt() - area.value("width").toInt() * 3 / 10) <= 1);
        call("set_window_geometry", {{"document", id}, {"width", "abc"}}, &error);
        QVERIFY(error.contains("percent"));
        call("set_window_geometry", {{"document", id}, {"state", "maximized"}});
        call("set_window_geometry", {{"document", id}, {"state", "normal"}});
        QCOMPARE(text(), QString("// top\nshort int a;\nshort c;\nshort d;\n"));
        call("apply_patch", {{"document", id}, {"diff", "@@ -1 +1 @@\n-nope\n+x\n"}}, &error);
        QVERIFY(error.contains("nope"));

        // The session: windows without text; save_session as a name.
        error.clear();
        r = call("get_session", {});
        QVERIFY(r.value("windows").toArray().size() >= 1);
        QVERIFY(r.value("windows").toArray().at(0).toObject().contains("kind"));
        r = call("save_session", {{"name", "mcp test"}});
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(call("get_session", {}).value("session").toString(), QString("mcp test"));
        QVERIFY(call("get_session", {}).value("sessions").toArray().contains(QJsonValue("mcp test")));
        call("save_session", {{"name", "../bad"}}, &error);
        QVERIFY(!error.isEmpty());
        error.clear();

        // Each tool call is one undo step.
        r = call("undo", {{"document", id}});
        QCOMPARE(r.value("undone").toInt(), 1);
        QCOMPARE(text(), QString("// top\nshort int a;\nshort c;\n"));

        r = call("select", {{"document", id}, {"startLine", 2}, {"startColumn", 7}, {"endColumn", 10}});
        QCOMPARE(r.value("text").toString(), QString("int"));

        call("set_text", {{"document", id}, {"text", "x"}});
        QCOMPARE(text(), QString("x"));

        // Save, close (refused while modified), open.
        QTemporaryDir dir;
        const QString path = dir.filePath("saved.cpp");
        call("close_document", {{"document", id}}, &error);
        QVERIFY(error.contains("unsaved"));
        r = call("save_document", {{"document", id}, {"path", path}});
        QCOMPARE(QDir::fromNativeSeparators(r.value("path").toString()), path);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("x"));
        QCOMPARE(call("close_document", {{"document", id}}).value("closed").toInt(), id);
        r = call("open_file", {{"path", path}, {"readOnly", true}});
        QVERIFY(r.value("readOnly").toBool());
        call("set_text", {{"document", r.value("id").toInt()}, {"text", "y"}}, &error);
        QVERIFY(error.contains("write-protected"));
        call("close_document", {{"document", r.value("id").toInt()}});

        // Commands: disabled ones say why; enabled ones run after the reply.
        EditorChild *e = w->newDocument();
        e->editor()->sends(SCI_SETTEXT, 0, "line\n");
        r = call("run_command", {{"id", "edit.line.duplicate"}});
        QVERIFY(r.value("triggered").toBool());
        QTRY_COMPARE(QString::fromUtf8(Mcp::documentText(e->editor())), QString("line\nline\n"));
        call("run_command", {{"id", "no.such"}}, &error);
        QVERIFY(error.contains("no.such"));

        // Settings (not the MCP ones).
        const int tab = Prefs::number("editor.tabWidth");
        r = call("set_setting", {{"id", "editor.tabWidth"}, {"value", tab + 1}});
        QCOMPARE(Prefs::number("editor.tabWidth"), tab + 1);
        call("set_setting", {{"id", "editor.tabWidth"}, {"value", QJsonValue()}});
        QCOMPARE(Prefs::number("editor.tabWidth"), tab);
        call("set_setting", {{"id", "mcp.access"}, {"value", "off"}}, &error);
        QVERIFY(error.contains("user"));
        call("set_setting", {{"id", "editor.tabWidth"}, {"value", 9999}}, &error);
        QVERIFY(error.contains("between"));

        // Replace in Files: preview, then apply; an open document changes in the editor.
        QFile g(dir.filePath("r.txt"));
        QVERIFY(g.open(QIODevice::WriteOnly));
        g.write("alpha beta\r\nalpha\r\n");
        g.close();
        r = call("replace_in_files", {{"pattern", "alpha"}, {"replacement", "gamma"}, {"folder", dir.path()}, {"masks", "*.txt"}});
        QCOMPARE(r.value("changes").toInt(), 2);
        QVERIFY(!r.value("applied").toBool());
        QVERIFY(g.open(QIODevice::ReadOnly));
        QCOMPARE(g.readAll(), QByteArray("alpha beta\r\nalpha\r\n"));   // preview only
        g.close();
        r = call("replace_in_files", {{"pattern", "alpha"}, {"replacement", "gamma"}, {"folder", dir.path()}, {"masks", "*.txt"},
                                      {"apply", true}});
        QCOMPARE(r.value("replaced").toInt(), 2);
        QVERIFY(g.open(QIODevice::ReadOnly));
        QCOMPARE(g.readAll(), QByteArray("gamma beta\r\ngamma\r\n"));   // CRLF kept
        g.close();
        QVERIFY(w->command("search.undoReplaceInFiles") == nullptr || w->command("search.undoReplaceInFiles")->isEnabled());

        // Projects.
        auto project = std::make_unique<Projects::Project>();
        project->name = "MCP";
        Projects::Project *p = w->workspace()->addProject(std::move(project));
        r = call("add_to_project", {{"files", QJsonArray{path}}, {"folder", "src/sub"}});
        QCOMPARE(r.value("added").toArray().size(), 1);
        QVERIFY(Projects::findFile(p, path));
        call("remove_from_project", {{"path", path}});
        QVERIFY(!Projects::findFile(p, path));
        w->workspace()->removeProject(p);

        // Ask before changes: Deny refuses the call.
        Prefs::Registry::instance().setValue("mcp.confirmWrites", true);
        QTimer::singleShot(100, [] {
            for (QWidget *top : QApplication::topLevelWidgets())
                if (auto *box = qobject_cast<QMessageBox *>(top); box && box->isVisible())
                    for (QAbstractButton *b : box->buttons())
                        if (b->text() == "Deny")
                            b->click();
        });
        call("set_text", {{"text", "denied"}}, &error);
        QVERIFY(error.contains("denied"));
        // The question names what is asked for, Deny is what Enter does,
        // and Allow runs it (as long as the access is still "full").
        auto answer = [](const QString &button, QString *seen) {
            QTimer::singleShot(100, [button, seen] {
                for (QWidget *top : QApplication::topLevelWidgets())
                    if (auto *box = qobject_cast<QMessageBox *>(top); box && box->isVisible()) {
                        *seen = box->informativeText();
                        if (button.isEmpty()) {
                            QTest::keyClick(box, Qt::Key_Return);
                            continue;
                        }
                        for (QAbstractButton *b : box->buttons())
                            if (b->text() == button)
                                b->click();
                    }
            });
        };
        QString seen;
        Prefs::Registry::instance().setValue("mcp.access", "full");
        answer(QString(), &seen);
        error.clear();
        call("set_text", {{"text", "by enter\nsecond line"}}, &error);
        QVERIFY2(error.contains("denied"), qPrintable(error));
        QVERIFY2(seen.contains("text: by enter"), qPrintable(seen));
        answer("Allow", &seen);
        error.clear();
        call("set_text", {{"text", "allowed"}}, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(e->editor()->send(SCI_GETLENGTH), sptr_t(7));
        // Allowed, but the access was taken back meanwhile: not run.
        QTimer::singleShot(50, [] { Prefs::Registry::instance().setValue("mcp.access", "read"); });
        answer("Allow", &seen);
        error.clear();
        call("set_text", {{"text", "too late"}}, &error);
        QVERIFY2(error.contains("was changed"), qPrintable(error));
        QCOMPARE(e->editor()->send(SCI_GETLENGTH), sptr_t(7));
        Prefs::Registry::instance().reset("mcp.access");
        Prefs::Registry::instance().setValue("mcp.confirmWrites", false);
        // Arguments a tool does not declare are refused, missing ones named.
        error.clear();
        call("set_text", {{"text", "x"}, {"padding", "y"}}, &error);
        QVERIFY2(error.contains("no argument \"padding\""), qPrintable(error));
        error.clear();
        call("set_setting", {{"id", "editor.tabWidth"}}, &error);
        QVERIFY2(error.contains("needs the argument"), qPrintable(error));
        // So is a value of another type than declared, also inside arrays
        // and objects; the message names the argument. Nothing has run.
        const QByteArray textBefore = Mcp::documentText(e->editor());
        const struct {
            const char *tool;
            QJsonObject args;
            const char *expect;
        } wrong[] = {
            {"set_text", {{"text", 5}}, "\"text\" must be a string, not a number"},
            {"replace_lines", {{"startLine", "1"}, {"endLine", 1}, {"text", "x"}}, "\"startLine\" must be an integer, not a string"},
            {"replace_lines", {{"startLine", 1.5}, {"endLine", 1}, {"text", "x"}}, "\"startLine\" must be an integer"},
            {"replace_text", {{"find", "a"}, {"replace", "b"}, {"all", "yes"}}, "\"all\" must be a boolean, not a string"},
            {"set_text", {{"text", "x"}, {"document", true}}, "\"document\" must be an integer or a string, not a boolean"},
            {"replace_in_files", {{"pattern", "a"}, {"replacement", "b"}, {"files", "a.txt"}}, "\"files\" must be an array, not a string"},
            {"replace_in_files", {{"pattern", "a"}, {"replacement", "b"}, {"files", QJsonArray{"a.txt", 3}}}, "\"files[1]\" must be a string"},
            {"highlight_changes", {{"ranges", QJsonArray{QJsonObject{{"startLine", 1}}, QJsonObject{{"endLine", 2}}}}}, "needs the argument \"ranges[1].startLine\""},
            {"highlight_changes", {{"ranges", QJsonArray{QJsonObject{{"startLine", 1}, {"colour", "red"}}}}}, "no argument \"ranges[0].colour\""},
            {"set_window_geometry", {{"state", "huge"}}, "\"state\" must be one of: normal, maximized, minimized"},
        };
        for (const auto &c : wrong) {
            error.clear();
            call(c.tool, c.args, &error);
            QVERIFY2(error.contains(c.expect), qPrintable(error));
            QVERIFY2(error.startsWith(c.tool), qPrintable(error));
        }
        QCOMPARE(Mcp::documentText(e->editor()), textBefore);
        // What is declared loosely is taken loosely, and null is "not given".
        error.clear();
        call("set_window_geometry", {{"x", 10}, {"y", "5%"}, {"width", QJsonValue::Null}}, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        call("read_document", {{"document", Mcp::documentId(e)}, {"startLine", 1.0}}, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));

        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
        server->setAccess(Mcp::Access::ReadOnly);
    }

    // run_tool answers when the tool ends, or after its time limit: a tool
    // that never ends must not leave the client without an answer.
    void runToolTimeLimit()
    {
#ifndef Q_OS_UNIX
        QSKIP("uses echo and sleep");
#else
        Tools::Tool quick, slow;
        quick.name = "Quick";
        quick.command = "/bin/echo";
        quick.params = "done-quickly";
        slow.name = "Slow";
        slow.command = "/bin/sleep";
        slow.params = "30";
        Tools::Store store;
        store.groups[Tools::kGlobal] = {quick, slow};
        w->setToolStore(store);
        server->setAccess(Mcp::Access::Full);
        QString error;
        QJsonObject r = call("run_tool", {{"name", "Quick"}}, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(r.value("exitCode").toInt(), 0);
        QVERIFY(r.value("output").toString().contains("done-quickly"));
        QVERIFY(!r.contains("running"));
        QElapsedTimer t;
        t.start();
        r = call("run_tool", {{"name", "Slow"}, {"timeout", 1}}, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(t.elapsed() < 8000);
        QVERIFY(r.value("running").toBool());
        QVERIFY(!r.contains("exitCode"));
        w->command("tools.stopTools")->trigger();
        w->setToolStore({});
        server->setAccess(Mcp::Access::ReadOnly);
#endif
    }

    void mainWindowServer()
    {
        // Options > MCP Server starts and stops the real server.
        auto &reg = Prefs::Registry::instance();
        reg.setValue("mcp.port", 17000 + QCoreApplication::applicationPid() % 1000);
        reg.setValue("mcp.access", "read");
        QVERIFY(!w->mcpUrl().isEmpty());
        QVERIFY(w->mcpServer()->access() == Mcp::Access::ReadOnly);
        reg.setValue("mcp.access", "off");
        QVERIFY(w->mcpUrl().isEmpty());
        reg.reset("mcp.access");
        reg.reset("mcp.port");
    }
};

QTEST_MAIN(TstMcp)
#include "tst_mcp.moc"
