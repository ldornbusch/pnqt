#include "testconfig.h"

#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "help/HelpContext.h"
#include "help/HelpIndex.h"
#include "help/HelpWindow.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "prefs/PreferencesDialog.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>

#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QDockWidget>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextBrowser>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

#ifndef PNQT_SOURCE_DIR
#define PNQT_SOURCE_DIR "."
#endif

using namespace Help;

namespace {

struct MenuItem {
    QString menu;   // the menu's object name
    QString id;
    QString text;
    QString shortcut;
    QString description;
};

QString plain(QString t)
{
    t.remove(QRegularExpression(QStringLiteral("&(?!&)")));
    if (t.endsWith(QLatin1String("...")))
        t.chop(3);
    return t.trimmed();
}

// Every command in the menus (dynamic lists such as Recent Files left out).
void collect(QMenu *menu, const QSet<QString> &commands, QList<MenuItem> *out)
{
    for (QAction *a : menu->actions()) {
        if (a->isSeparator())
            continue;
        if (a->menu()) {
            collect(a->menu(), commands, out);
            continue;
        }
        if (!commands.contains(a->objectName()))
            continue;
        out->append({menu->objectName(), a->objectName(), plain(a->text()),
                     a->shortcut().toString(QKeySequence::NativeText), a->property("pnqtDescription").toString()});
    }
}

// Sentences in an entry (". " / "! " / "? " / end), ignoring "e.g." and the like.
int sentences(const QString &markdown)
{
    QString t = Index::displayMarkdown(markdown);
    t.remove(QRegularExpression(QStringLiteral("`[^`]*`")));
    t.remove(QRegularExpression(QStringLiteral("\\]\\([^)]*\\)")));
    t.replace(QRegularExpression(QStringLiteral("\\b(e\\.g|i\\.e|z\\.B|d\\.h|bzw|etc|usw|ca|vs)\\.")), QStringLiteral("x"));
    t.replace(QRegularExpression(QStringLiteral("\\.{3}")), QStringLiteral("x"));
    const QStringList parts = t.split(QRegularExpression(QStringLiteral("[.!?](\\s|$)")), Qt::SkipEmptyParts);
    int n = 0;
    for (const QString &p : parts)
        if (p.trimmed().size() > 2)
            ++n;
    return n;
}

QStringList languages()
{
    return QDir(QStringLiteral(":/help")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
}

} // namespace

class TstHelp : public QObject {
    Q_OBJECT
    MainWindow *w = nullptr;
    QSet<QString> m_commands;
    QList<MenuItem> m_items;

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        w = new MainWindow;
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        w->newDocument();   // the Find dialog needs a document
        for (QAction *a : w->commands())
            m_commands.insert(a->objectName());
        for (QAction *a : w->menuBar()->actions())
            if (a->menu())
                collect(a->menu(), m_commands, &m_items);
        QVERIFY(m_items.size() > 100);
    }
    void cleanupTestCase()
    {
        for (EditorChild *e : w->editors())
            e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }

    // Every page of every language parses; English and German have the same
    // pages and entries.
    void pagesAndParity()
    {
        const QStringList langs = languages();
        QVERIFY(langs.contains("en"));
        QVERIFY(langs.contains("de"));
        QMap<QString, QMap<QString, QStringList>> ids;   // lang -> page -> entry ids
        for (const QString &lang : langs) {
            QDirIterator it(":/help/" + lang, {"*.md"}, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString file = it.next();
                QFile f(file);
                QVERIFY(f.open(QIODevice::ReadOnly));
                QString path = QDir(":/help/" + lang).relativeFilePath(file);
                path.chop(3);
                const Page page = Index::parse(path, QString::fromUtf8(f.readAll()));
                QVERIFY2(!page.title.isEmpty(), qPrintable(file));
                QStringList list;
                for (const Entry &e : page.entries) {
                    QVERIFY2(!e.text.isEmpty(), qPrintable(file + ": " + e.id + " has no text"));
                    QVERIFY2(!list.contains(e.id), qPrintable(file + ": " + e.id + " twice"));
                    list << e.id;
                }
                ids[lang][path] = list;
            }
        }
        for (const QString &lang : langs) {
            if (lang == "en")
                continue;
            QCOMPARE(ids[lang].keys(), ids["en"].keys());
            for (auto it = ids["en"].cbegin(); it != ids["en"].cend(); ++it)
                QVERIFY2(ids[lang][it.key()] == it.value(), qPrintable(lang + "/" + it.key() + ": other entries than English"));
        }
    }

    // Entries are short: at most four sentences, about three on average per page.
    void entriesAreShort()
    {
        for (const QString &lang : languages()) {
            Index::instance().load(lang);
            for (const Page *p : Index::instance().pages()) {
                if (p->category == "guides" || p->entries.isEmpty())
                    continue;
                int total = 0;
                for (const Entry &e : p->entries) {
                    const int n = sentences(e.text);
                    QVERIFY2(n <= 4, qPrintable(QString("%1/%2: %3 has %4 sentences (move details into a guide)")
                                                    .arg(lang, p->path, e.id).arg(n)));
                    total += n;
                }
                QVERIFY2(double(total) / p->entries.size() <= 3.0, qPrintable(lang + "/" + p->path + ": entries too long on average"));
            }
        }
    }

    // Relative links point at pages (and headings) that exist.
    void linksResolve()
    {
        static const QRegularExpression link(QStringLiteral("\\]\\(([^)\\s]+)\\)"));
        for (const QString &lang : languages()) {
            Index::instance().load(lang);
            const Index &index = Index::instance();
            for (const Page *p : index.pages()) {
                for (auto m = link.globalMatch(p->markdown); m.hasNext();) {
                    const QString target = m.next().captured(1);
                    if (target.startsWith("http") || target.startsWith("mailto:"))
                        continue;
                    QString path = target.section('#', 0, 0);
                    const QString anchor = target.section('#', 1);
                    if (!path.isEmpty()) {
                        const QString base = QFileInfo(p->path).path();
                        path = QDir::cleanPath((base == "." ? QString() : base + "/") + path);
                        path.chop(3);
                    } else {
                        path = p->path;
                    }
                    const Page *t = index.page(path);
                    QVERIFY2(t, qPrintable(QString("%1/%2: broken link %3").arg(lang, p->path, target)));
                    if (!anchor.isEmpty()) {
                        bool found = false;
                        for (const QString &line : t->markdown.split('\n'))
                            if (line.startsWith('#') && Index::anchor(line.section(' ', 1)) == anchor)
                                found = true;
                        QVERIFY2(found, qPrintable(QString("%1/%2: no heading for %3").arg(lang, p->path, target)));
                    }
                }
            }
        }
        Index::instance().load("en");
    }

    // Every id in the help exists in the app: a command, an option, a control
    // (in the dialogs and panes), a menu, a pane or an options page.
    void idsExist()
    {
        QSet<QString> known = m_commands;
        for (const Prefs::Option &o : Prefs::Registry::instance().options())
            known.insert(o.id);
        for (const Prefs::Page &p : Prefs::Registry::instance().pages())
            known.insert("prefs.page." + p.id);
        // Create the dialogs and panes so their controls exist.
        w->command("search.find")->trigger();
        w->command("view.windows.tags")->trigger();
        w->command("view.windows.project")->trigger();
        for (QWidget *top : QApplication::allWidgets())
            if (!top->objectName().isEmpty())
                known.insert(top->objectName());
        for (QMenu *m : w->findChildren<QMenu *>())
            known.insert(m->objectName());
        QStringList unknown;
        for (const QString &lang : languages()) {
            Index::instance().load(lang);
            for (const Page *p : Index::instance().pages()) {
                for (const Entry &e : p->entries)
                    if (!known.contains(e.id))
                        unknown << lang + "/" + p->path + ": " + e.id;
                for (const QString &u : p->ui)
                    if (!known.contains(u))
                        unknown << lang + "/" + p->path + ": ui " + u;
            }
        }
        Index::instance().load("en");
        w->command("view.windows.tags")->trigger();
        w->command("view.windows.project")->trigger();
        if (QWidget *find = w->findChild<QDialog *>("dialog.find"))
            find->hide();
        QVERIFY2(unknown.isEmpty(), qPrintable("Ids in the help that the app does not have:\n" + unknown.join('\n')));
    }

    // What is written so far is complete: every command of a menu with a
    // page, every option of an options page with one, every control of the
    // Find dialog and the Tags pane. The rest is reported, not failed.
    void coverage()
    {
        Index &index = Index::instance();
        index.load("en");
        QStringList missing;
        int total = 0, covered = 0;
        for (const MenuItem &i : std::as_const(m_items)) {
            ++total;
            const QString top = i.menu.section('.', 0, 1);
            if (index.entry(i.id)) {
                ++covered;
                continue;
            }
            if (index.pageForUi(top))
                missing << i.id + " (" + top + ")";
        }
        for (const Prefs::Option &o : Prefs::Registry::instance().options()) {
            ++total;
            if (index.entry(o.id)) {
                ++covered;
                continue;
            }
            if (index.pageForUi("prefs.page." + o.page))
                missing << o.id + " (options " + o.page + ")";
        }
        w->command("search.find")->trigger();
        auto *find = w->findChild<QDialog *>("dialog.find");
        QVERIFY(find);
        for (QWidget *c : find->findChildren<QWidget *>())
            if (c->objectName().startsWith("find.") && c->objectName() != "find.tabs" && !index.entry(c->objectName()))
                missing << c->objectName() + " (Find dialog)";
        find->hide();
        qInfo("Help coverage: %d of %d commands and options have an entry", covered, total);
        QVERIFY2(missing.isEmpty(), qPrintable("Missing help entries:\n" + missing.join('\n')));
    }

    void helpWindow()
    {
        Prefs::Registry::instance().setValue("interface.language", "en");
        HelpWindow *hw = HelpWindow::open("menus/edit", "edit.line.duplicate");
        QVERIFY(hw && hw->isVisible());
        QCOMPARE(hw->currentPage(), QStringLiteral("menus/edit"));
        QVERIFY(hw->browser()->toPlainText().contains("Duplicate Line"));
        QVERIFY(hw->contents()->topLevelItemCount() >= 4);
        // A relative link with an anchor.
        emit hw->browser()->anchorClicked(QUrl("../dialogs/find.md#match-case"));
        QCOMPARE(hw->currentPage(), QStringLiteral("dialogs/find"));
        QVERIFY(hw->browser()->textCursor().block().text().contains("Match case"));
        if (qEnvironmentVariableIsSet("PNQT_SHOTS"))
            hw->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/help-find.png");
        // Back.
        hw->findChild<QToolButton *>("help.back")->click();
        QCOMPARE(hw->currentPage(), QStringLiteral("menus/edit"));
        // Search.
        hw->searchBox()->setText("duplicate line");
        QVERIFY(hw->contents()->topLevelItemCount() >= 1);
        QVERIFY(hw->contents()->topLevelItem(0)->text(0).contains("Duplicate"));
        hw->searchBox()->clear();
        QCOMPARE(HelpWindow::wikiUrl("menus/edit", "de"), QStringLiteral("https://github.com/ldornbusch/pnqt/wiki/de-menus-edit"));
        QCOMPARE(HelpWindow::wikiUrl("options/editor.visualHelp", "en"),
                 QStringLiteral("https://github.com/ldornbusch/pnqt/wiki/options-editor-visualHelp"));
        QCOMPARE(HelpWindow::wikiUrl("index", "en"), QStringLiteral("https://github.com/ldornbusch/pnqt/wiki/Home"));
        // German.
        Prefs::Registry::instance().setValue("interface.language", "de");
        hw = HelpWindow::open("menus/edit");
        QVERIFY(hw->browser()->toPlainText().contains("Zeile verdoppeln"));
        Prefs::Registry::instance().reset("interface.language");
        hw->close();
        QTRY_VERIFY(!HelpWindow::instance());
    }

    // F1 on a control, the Help button, the "?" on panes, menus.
    void contextHelp()
    {
        Prefs::Registry::instance().setValue("interface.language", "en");
        w->command("search.find")->trigger();
        auto *find = w->findChild<QDialog *>("dialog.find");
        QVERIFY(find && find->isVisible());
        QWidget *matchCase = find->findChild<QWidget *>("find.matchCase");
        QString page, id;
        QVERIFY(Context::lookup(matchCase, &page, &id));
        QCOMPARE(page, QStringLiteral("dialogs/find"));
        QCOMPARE(id, QStringLiteral("find.matchCase"));
        matchCase->setFocus();
        QTest::keyClick(matchCase, Qt::Key_F1);
        QTRY_VERIFY(HelpWindow::instance() && HelpWindow::instance()->isVisible());
        QCOMPARE(HelpWindow::instance()->currentPage(), QStringLiteral("dialogs/find"));
        HelpWindow::instance()->close();
        QTRY_VERIFY(!HelpWindow::instance());
        auto *help = find->findChild<QPushButton *>("dialog.help");
        QVERIFY(help);
        if (qEnvironmentVariableIsSet("PNQT_SHOTS"))
            find->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/help-finddialog.png");
        QVERIFY(!help->toolTip().isEmpty());
        help->click();
        QTRY_VERIFY(HelpWindow::instance());
        QCOMPARE(HelpWindow::instance()->currentPage(), QStringLiteral("dialogs/find"));
        HelpWindow::instance()->close();
        find->hide();
        // A control on an options page: its entry.
        {
            Prefs::PreferencesDialog dlg;
            QWidget *c = dlg.control("editor.highlightLine");
            QVERIFY(c);
            QVERIFY(Context::lookup(c, &page, &id));
            QCOMPARE(id, QStringLiteral("editor.highlightLine"));
            // Another control on that page: the page.
            dlg.showPage("editor.visualHelp");
            QVERIFY(Context::lookup(dlg.pageWidget("editor.visualHelp"), &page, &id));
            QCOMPARE(page, QStringLiteral("options/editor.visualHelp"));
        }
        // The Tags pane: "?" in its title bar.
        w->command("view.windows.tags")->trigger();
        auto *tags = w->findChild<QDockWidget *>("dock.tags");
        QVERIFY(tags && tags->isVisible());
        auto *q = tags->findChild<QToolButton *>("dock.tags.help");
        QVERIFY(q);
        QVERIFY(q->toolTip().contains("Tags"));
        if (qEnvironmentVariableIsSet("PNQT_SHOTS"))
            tags->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/help-tagspane.png");
        q->click();
        QTRY_VERIFY(HelpWindow::instance());
        QCOMPARE(HelpWindow::instance()->currentPage(), QStringLiteral("panes/tags"));
        HelpWindow::instance()->close();
        QVERIFY(tags->findChild<QToolButton *>("dock.tags.close"));
        w->command("view.windows.tags")->trigger();
        // A menu with the highlighted item.
        auto *edit = w->findChild<QMenu *>("menu.edit");
        QVERIFY(edit);
        edit->popup(QPoint(10, 10));
        QTRY_VERIFY(edit->isVisible());
        edit->setActiveAction(w->command("edit.selectAll"));
        QCOMPARE(edit->activeAction(), w->command("edit.selectAll"));
        QVERIFY(Context::lookup(nullptr, &page, &id));
        QCOMPARE(page, QStringLiteral("menus/edit"));
        QCOMPARE(id, QStringLiteral("edit.selectAll"));
        // F1 in the menu opens it.
        QTest::keyClick(edit, Qt::Key_F1);
        QTRY_VERIFY(HelpWindow::instance());
        QCOMPARE(HelpWindow::instance()->currentPage(), QStringLiteral("menus/edit"));
        HelpWindow::instance()->close();
        edit->hide();
        Prefs::Registry::instance().reset("interface.language");
    }

    void mcpTools()
    {
        Prefs::Registry::instance().setValue("interface.language", "en");
        Mcp::Server server;
        Mcp::registerHelpTools(server);
        auto call = [&server](const QString &name, const QJsonObject &args) {
            QJsonObject result;
            QString error;
            server.tool(name)->run(args, [&](const QJsonObject &r, const QString &e) {
                result = r;
                error = e;
            });
            return std::pair{result, error};
        };
        auto [hits, e1] = call("help_search", {{"query", "duplicate line"}});
        QVERIFY(e1.isEmpty());
        QCOMPARE(hits.value("hits").toArray().first().toObject().value("id").toString(), QStringLiteral("edit.line.duplicate"));
        auto [entry, e2] = call("help_for_ui", {{"id", "find.regex"}});
        QVERIFY(e2.isEmpty());
        QCOMPARE(entry.value("page").toString(), QStringLiteral("dialogs/find"));
        QVERIFY(entry.value("text").toString().contains("regular expression"));
        auto [page, e3] = call("help_page", {{"id", "edit.undo"}});
        QVERIFY(page.value("markdown").toString().contains("# Edit menu"));
        QVERIFY(!page.value("markdown").toString().contains("<!--"));
        auto [list, e4] = call("help_page", {});
        QVERIFY(list.value("pages").toArray().size() >= 6);
        auto [none, e5] = call("help_for_ui", {{"id", "no.such.thing"}});
        QVERIFY(!e5.isEmpty());
        Prefs::Registry::instance().reset("interface.language");
    }

    // PNQT_HELP_SKELETON=<dir>: writes stub pages for every menu and options
    // page (the starting point for writing the help); else skipped.
    void skeleton()
    {
        const QString dir = qEnvironmentVariable("PNQT_HELP_SKELETON");
        if (dir.isEmpty())
            QSKIP("PNQT_HELP_SKELETON not set");
        QMap<QString, QString> menus;   // top menu object name -> text
        for (const MenuItem &i : std::as_const(m_items)) {
            const QString top = i.menu.section(QLatin1Char('.'), 0, 1);
            QString &md = menus[top];
            if (md.isEmpty())
                md = QStringLiteral("<!-- ui: %1 -->\n# %2 menu\n\n").arg(top, top.section(QLatin1Char('.'), 1));
            md += QStringLiteral("<!-- id: %1 -->\n### %2\n%3%4\n\n")
                      .arg(i.id, i.text, i.description.isEmpty() ? QStringLiteral("TODO") : i.description,
                           i.shortcut.isEmpty() ? QString() : QStringLiteral(" (`%1`)").arg(i.shortcut));
        }
        QDir().mkpath(dir + QStringLiteral("/menus"));
        for (auto it = menus.cbegin(); it != menus.cend(); ++it) {
            QFile f(dir + QStringLiteral("/menus/") + it.key().section(QLatin1Char('.'), 1) + QStringLiteral(".md"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(it.value().toUtf8());
        }
        QDir().mkpath(dir + QStringLiteral("/options"));
        for (const Prefs::Page &p : Prefs::Registry::instance().pages()) {
            QString md = QStringLiteral("<!-- ui: prefs.page.%1 -->\n# %2\n\n").arg(p.id, p.title);
            QString group;
            for (const Prefs::Option *o : Prefs::Registry::instance().pageOptions(p.id)) {
                if (o->group != group && !o->group.isEmpty())
                    md += QStringLiteral("## %1\n\n").arg(o->group);
                group = o->group;
                md += QStringLiteral("<!-- id: %1 -->\n### %2\n%3\n\n").arg(o->id, o->plainLabel(), o->help.isEmpty() ? QStringLiteral("TODO") : o->help);
            }
            QFile f(dir + QStringLiteral("/options/") + p.id + QStringLiteral(".md"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(md.toUtf8());
        }
    }
};

QTEST_MAIN(TstHelp)
#include "tst_help.moc"
