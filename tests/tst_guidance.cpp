#include "testconfig.h"
#include "prefs/Registry.h"

#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "guidance/Guidance.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "prefs/PreferencesDialog.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QApplication>
#include <QJsonArray>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QTest>
#include <QTimer>
#include <QToolBar>

// "Show me how": step expansion, follow-along, perform, search, MCP.
class TstGuidance : public QObject {
    Q_OBJECT

    MainWindow *w = nullptr;
    Guidance::Guide *g = nullptr;

    static QStringList targets(const QList<Guidance::Step> &steps)
    {
        QStringList t;
        for (const Guidance::Step &s : steps)
            t << s.target;
        return t;
    }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        // The expected texts use "\n"; the default for new documents is the platform's.
        Prefs::Registry::instance().setValue(QStringLiteral("editor.lineEndings"), QStringLiteral("lf"));
        w = new MainWindow;
        w->resize(1000, 700);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        g = w->guide();
    }
    void cleanupTestCase()
    {
        g->stop();
        for (EditorChild *e : w->editors())
            e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }

    void expand()
    {
        QString error;
        // A command in a submenu: open the menus, then choose it.
        QStringList t = targets(g->expand("edit.line.duplicate", {}, &error));
        QVERIFY2(!t.isEmpty(), qPrintable(error));
        QVERIFY(t.first().startsWith("menu:Edit"));
        QCOMPARE(t.last(), QString("command:edit.line.duplicate"));
        QVERIFY(g->menuPath(w->command("edit.line.duplicate")).startsWith("Edit > "));
        // A visible toolbar button: one step.
        QAction *save = w->command("file.save");
        bool onToolbar = false;
        for (QToolBar *tb : w->findChildren<QToolBar *>())
            onToolbar = onToolbar || (tb->isVisible() && tb->widgetForAction(save));
        if (onToolbar)
            QCOMPARE(targets(g->expand("command:file.save", {}, &error)), QStringList{"command:file.save"});
        // A setting: Tools > Options, then the control.
        t = targets(g->expand("setting:editor.tabWidth", {}, &error));
        QCOMPARE(t.last(), QString("option:editor.tabWidth"));
        QVERIFY(t.contains("command:tools.options"));
        // A hidden pane: how to open it, then the pane.
        t = targets(g->expand("pane:output", {}, &error));
        QCOMPARE(t.last(), QString("pane:dock.output"));
        QVERIFY(t.contains("command:view.output"));
        // Generated texts say what to do; unknown targets explain.
        const QList<Guidance::Step> steps = g->expand("edit.line.duplicate", {}, &error);
        QVERIFY(steps.first().text.contains("Edit"));
        QVERIFY(steps.last().text.contains("Ctrl+D"));
        QVERIFY(g->expand("command:no.such", {}, &error).isEmpty());
        QVERIFY(error.contains("no.such"));
        QVERIFY(g->expand("bogus:x", {}, &error).isEmpty());
    }

    void followAlong()
    {
        // Point mode: the user opens the menu and chooses the item; the guide follows.
        EditorChild *e = w->newDocument();
        e->editor()->sends(SCI_SETTEXT, 0, "x\n");
        QString error;
        QVERIFY2(g->start({{"command:window.tileHorizontal", "Tile the windows"}}, false, &error), qPrintable(error));
        QVERIFY(g->isActive());
        QCOMPARE(g->current(), 0);
        const QRect title = g->highlightedRect();
        QVERIFY(!title.isNull());                         // the Window menu title
        QVERIFY(w->menuBar()->rect().translated(w->menuBar()->mapToGlobal(QPoint())).intersects(title));
        QVERIFY(g->callout()->isVisible());
        // Opening the menu moves on; the item is highlighted inside it.
        QMenu *windowMenu = nullptr;
        for (QAction *a : w->menuBar()->actions())
            if (a->menu() && a->text().remove('&') == "Window")
                windowMenu = a->menu();
        QVERIFY(windowMenu);
        w->menuBar()->setActiveAction(windowMenu->menuAction());
        QTRY_COMPARE(g->current(), 1);
        QTRY_VERIFY(windowMenu->isVisible());
        QTRY_VERIFY(windowMenu->geometry().intersects(g->highlightedRect()));
        QCOMPARE(g->callout()->text(), QString("Tile the windows"));
        // Choosing it finishes.
        windowMenu->close();
        w->command("window.tileHorizontal")->trigger();
        QTRY_VERIFY(!g->isActive());
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void settingInOptions()
    {
        QString error;
        QVERIFY(g->start({{"setting:editor.tabWidth", QString()}}, false, &error));
        bool sawControl = false;
        int stepInDialog = -1;
        QTimer::singleShot(0, w, [&] { w->command("tools.options")->trigger(); });   // the user opens Options
        QTimer::singleShot(800, w, [&] {
            QDialog *dlg = w->optionsDialogWindow();
            if (!dlg)
                return;
            auto *prefs = qobject_cast<Prefs::PreferencesDialog *>(dlg);
            stepInDialog = g->current();
            QWidget *c = prefs ? prefs->control("editor.tabWidth") : nullptr;
            sawControl = c && c->isVisible()
                         && QRect(c->mapToGlobal(QPoint()), c->size()).intersects(g->highlightedRect());
            dlg->reject();
        });
        QTRY_VERIFY_WITH_TIMEOUT(stepInDialog >= 0, 5000);
        QCOMPARE(g->steps().at(stepInDialog).target, QString("option:editor.tabWidth"));
        QVERIFY(sawControl);
        g->next();   // Done
        QVERIFY(!g->isActive());
    }

    void perform()
    {
        // Perform mode: the editor opens the menus and runs the command itself.
        EditorChild *e = w->newDocument();
        e->editor()->sends(SCI_SETTEXT, 0, "line\n");
        e->editor()->setFocus();
        QString error;
        QVERIFY(g->start({{"command:edit.line.duplicate", QString()}}, true, &error));
        QTRY_VERIFY_WITH_TIMEOUT(!g->isActive(), 15000);
        QTRY_COMPARE(QString::fromUtf8(Mcp::documentText(e->editor())), QString("line\nline\n"));
        QVERIFY(!QApplication::activePopupWidget());   // menus closed again
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void escapeAndSearch()
    {
        QString error;
        QVERIFY(g->start({{"pane:dock.output", QString()}}, false, &error));
        QTest::keyClick(w, Qt::Key_Escape);
        QVERIFY(!g->isActive());

        Guidance::ShowMeHowDialog dlg(g, w);
        dlg.searchBox()->setText("tile horiz");
        QVERIFY(dlg.list()->count() > 0);
        QCOMPARE(dlg.list()->item(0)->data(Qt::UserRole).toString(), QString("command:window.tileHorizontal"));
        dlg.searchBox()->setText("tab width");
        QVERIFY(dlg.list()->count() > 0);
        QCOMPARE(dlg.list()->item(0)->data(Qt::UserRole).toString(), QString("setting:editor.tabWidth"));
        dlg.searchBox()->setText("zzzqqq");
        QCOMPARE(dlg.list()->count(), 0);
        // Help > Show Me How... is a command with a shortcut.
        QCOMPARE(w->command("help.showMeHow")->shortcut(), QKeySequence(Qt::SHIFT | Qt::Key_F1));
    }

    void mcpTools()
    {
        Mcp::Server server;
        Mcp::registerReadTools(server, w);
        server.setAccess(Mcp::Access::ReadOnly);
        auto call = [&](const QString &name, const QJsonObject &args) {
            QJsonObject out;
            server.handle(QJsonObject{{"jsonrpc", "2.0"}, {"id", 1}, {"method", "tools/call"},
                                      {"params", QJsonObject{{"name", name}, {"arguments", args}}}},
                          [&](const QJsonObject &r) { out = r.value("result").toObject(); });
            return out;
        };
        QJsonObject r = call("list_ui_elements", {{"filter", "tabWidth"}});
        QVERIFY(r.value("structuredContent").toObject().value("elements").toArray().size() >= 1);
        r = call("highlight_ui", {{"target", "command:edit.line.duplicate"}, {"text", "Duplicates the line"}});
        QVERIFY(!r.value("isError").toBool());
        QVERIFY(g->isActive());
        QCOMPARE(g->steps().last().text, QString("Duplicates the line"));
        r = call("show_steps", {{"steps", QJsonArray{QJsonObject{{"target", "pane:output"}}, "setting:editor.tabWidth"}}});
        QVERIFY(!r.value("isError").toBool());
        QVERIFY(g->count() >= 4);
        // What an assistant shows says so; what the user asked for does not.
        QVERIFY(g->callout() && g->callout()->isFromAssistant());
        // The options that decide what an assistant may do are no target,
        // however they are named.
        for (const char *target : {"setting:mcp.access", "mcp.access", "option:mcp.confirmWrites", "widget:mcp.access.full",
                                   "widget:mcp.access", "widget:prefs.page.mcp"}) {
            r = call("highlight_ui", {{"target", target}, {"text", "Choose Full control"}});
            QVERIFY2(r.value("isError").toBool(), target);
        }
        r = call("show_steps", {{"steps", QJsonArray{QJsonObject{{"target", "pane:output"}},
                                                     QJsonObject{{"target", "setting:mcp.access"}, {"text", "x"}}}}});
        QVERIFY(r.value("isError").toBool());
        QString err;
        QVERIFY(g->start({{"setting:mcp.access", QString()}}, false, &err));   // the user's own Show Me How may
        QVERIFY(g->callout() && !g->callout()->isFromAssistant());
        g->stop();
        r = call("highlight_ui", {{"target", "command:edit.line.duplicate"}, {"perform", true}});
        QVERIFY(r.value("isError").toBool());   // perform needs full control
        r = call("clear_guidance", {});
        QVERIFY(!g->isActive());
    }
};

QTEST_MAIN(TstGuidance)
#include "tst_guidance.moc"
