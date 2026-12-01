#include "testconfig.h"

#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QJsonArray>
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
        w = new MainWindow;
        w->show();
        server = new Mcp::Server(w);
        Mcp::registerReadTools(*server, w);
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

        r = call("diff", {{"a", dir.filePath("a.txt")}, {"b", dir.filePath("b.txt")}});
        QVERIFY(!r.value("identical").toBool());
        const QString diff = r.value("diff").toString();
        QVERIFY(diff.contains("-two\n+TWO\n"));
        QVERIFY(diff.contains("+four\n"));
        r = call("diff", {{"a", dir.filePath("a.txt")}, {"b", dir.filePath("b.txt")}, {"ignoreCase", true}});
        QVERIFY(!r.value("diff").toString().contains("TWO"));
        // An open document is compared as edited.
        w->openFiles({dir.filePath("a.txt")});
        EditorChild *e = w->activeEditor();
        e->editor()->send(SCI_DOCUMENTEND);
        e->editor()->sends(SCI_REPLACESEL, 0, "four\n");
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
            QTest::qWaitFor([&] {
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
        QVERIFY(send("GET /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 405"));
        QVERIFY(send("GET /other HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 404"));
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
