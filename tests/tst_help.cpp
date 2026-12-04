#include "testconfig.h"

#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "help/HelpContext.h"
#include "help/HelpIndex.h"
#include "help/HelpWindow.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "prefs/PreferencesDialog.h"
#include "app/SaveModifiedDialog.h"
#include "clips/ClipsPane.h"
#include "projects/Project.h"
#include "projects/ProjectsPane.h"
#include "tools/ToolDialogs.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>

#include <QDialog>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QAbstractSlider>
#include <QGroupBox>
#include <QScrollBar>
#include <QAbstractItemView>
#include <QComboBox>
#include <QFileSystemModel>
#include <QLabel>
#include <QLocale>
#include <QSysInfo>
#include <ctime>
#include <functional>
#include <QFileDialog>
#include <QTemporaryDir>
#include <QClipboard>
#include <QMdiArea>
#include <QTimer>
#include <QStandardPaths>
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
    QString top;    // the top menu's object name ("menu.file")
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
void collect(QMenu *menu, const QString &top, const QSet<QString> &commands, QList<MenuItem> *out)
{
    for (QAction *a : menu->actions()) {
        if (a->isSeparator())
            continue;
        if (a->menu()) {
            collect(a->menu(), top, commands, out);
            continue;
        }
        if (!commands.contains(a->objectName()))
            continue;
        out->append({top, menu->objectName(), a->objectName(), plain(a->text()),
                     a->shortcut().toString(QKeySequence::NativeText), a->property("pnqtDescription").toString()});
    }
}

// Sentences in an entry (". " / "! " / "? " / end), ignoring "e.g." and the like.
int sentences(const QString &markdown)
{
    QString t = Index::displayMarkdown(markdown);
    // Bullet lists are reference material for looking things up, not prose.
    t.remove(QRegularExpression(QStringLiteral("^\\s*[-*] .*$"), QRegularExpression::MultilineOption));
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

    // The time shown for the demo files in screenshots (no real dates).
    static QDateTime demoTime() { return QDateTime(QDate(2026, 1, 15), QTime(10, 30), Qt::UTC); }

    // Screenshots show the demo home as /home/user: replaces the real demo
    // path in every label, line edit and combo box of `top`.
    static void maskPaths(QWidget *top, const QString &home)
    {
        const auto fix = [&](QString t) { return t.replace(home, QStringLiteral("/home/user")); };
        for (QLabel *l : top->findChildren<QLabel *>())
            if (l->text().contains(home))
                l->setText(fix(l->text()));
        for (QLineEdit *e : top->findChildren<QLineEdit *>())
            if (e->text().contains(home))
                e->setText(fix(e->text()));
        for (QComboBox *c : top->findChildren<QComboBox *>())
            for (int i = 0; i < c->count(); ++i)
                if (c->itemText(i).contains(home))
                    c->setItemText(i, fix(c->itemText(i)));
    }

    // Every text a screenshot of `top` can show: labels, edits, combo boxes,
    // buttons and the visible cells of item views.
    static QStringList visibleTexts(QWidget *top)
    {
        QStringList out;
        for (QLabel *l : top->findChildren<QLabel *>())
            if (l->isVisible())
                out << l->text();
        for (QLineEdit *e : top->findChildren<QLineEdit *>())
            if (e->isVisible())
                out << e->text();
        for (QComboBox *c : top->findChildren<QComboBox *>())
            if (c->isVisible())
                out << c->currentText();
        for (QAbstractButton *b : top->findChildren<QAbstractButton *>())
            if (b->isVisible())
                out << b->text();
        for (QAbstractItemView *v : top->findChildren<QAbstractItemView *>()) {
            if (!v->isVisible() || !v->model())
                continue;
            std::function<void(const QModelIndex &)> walk = [&](const QModelIndex &parent) {
                const QAbstractItemModel *m = v->model();
                for (int r = 0; r < qMin(m->rowCount(parent), 200); ++r)
                    for (int c = 0; c < m->columnCount(parent); ++c) {
                        const QModelIndex i = m->index(r, c, parent);
                        out << i.data(Qt::DisplayRole).toString();
                        if (c == 0 && m->hasChildren(i) && !qobject_cast<QFileSystemModel *>(const_cast<QAbstractItemModel *>(m)))
                            walk(i);
                    }
            };
            walk(v->rootIndex());
        }
        return out;
    }

    // A small C++ file in `dir` (for Jump To, the Diff window, screenshots).
    static QString writeExample(const QString &dir)
    {
        QDir().mkpath(dir);
        const QString file = dir + "/example.cpp";
        QFile f(file);
        if (f.open(QIODevice::WriteOnly))
            f.write("#include <cstdio>\n\nstruct Point {\n    int x, y;\n    int length() const;\n};\n\n"
                    "int Point::length() const\n{\n    return x * x + y * y;\n}\n\nint main()\n{\n"
                    "    Point p{3, 4};\n    std::printf(\"%d\\n\", p.length());\n}\n");
        return file;
    }

    // Opens every dialog in turn (modal or not) and calls `fn` while it shows,
    // then closes it. `home` is used for the file dialogs' sidebar.
    void forEachDialog(const QString &home, const std::function<void(QWidget *, const QString &)> &fn)
    {
        auto run = [&](const std::function<void()> &open, const QString &name, const QString &png) {
            bool done = false;
            QTimer poll;
            poll.setInterval(20);
            connect(&poll, &QTimer::timeout, this, [&] {
                for (QWidget *top : QApplication::topLevelWidgets())
                    if (top->isVisible() && top->objectName() == name) {
                        poll.stop();
                        if (auto *fd = qobject_cast<QFileDialog *>(top))
                            fd->setSidebarUrls({QUrl::fromLocalFile(home), QUrl::fromLocalFile(home + "/projects")});
                        QApplication::processEvents();
                        fn(top, png);
                        if (auto *d = qobject_cast<QDialog *>(top))
                            d->reject();
                        else
                            top->hide();
                        done = true;
                        return;
                    }
            });
            poll.start();
            open();
            QTRY_VERIFY2_WITH_TIMEOUT(done, qPrintable(name), 5000);
            poll.stop();
        };
        auto command = [this](const char *id) { return [this, id] { w->command(id)->trigger(); }; };
        run(command("tools.options"), "dialog.preferences", "options");
        run(command("file.printSetup"), "dialog.pageSetup", "page-setup");
        run(command("tools.compareFiles"), "dialog.compare", "compare");
        run(command("tools.customizeToolbar"), "dialog.customizeToolbar", "customize-toolbar");
        run(command("file.properties"), "dialog.fileProperties", "file-properties");
        run(command("file.new.project"), "dialog.newProject", "new-project");
        run(command("file.open"), "dialog.open", "open");
        run(command("file.saveAs"), "dialog.saveAs", "save-as");
        run(command("tools.addTools"), "dialog.tools", "tools");
        run(command("help.showMeHow"), "showMeHow", "show-me-how");
        run(command("help.about"), "dialog.about", "about");
        if (!QStandardPaths::findExecutable("ctags").isEmpty())
            run(command("edit.jumpTo"), "dialog.jumpTo", "jump-to");
        run([this] {
            SaveModifiedDialog d({{"example.cpp", "/home/user/projects/example.cpp", demoTime(), {}},
                                  {"notes.txt", "New File: Plain Text", {}, {}}}, w);
            d.exec();
        }, "dialog.saveModified", "save-modified");
        run([this] {
            TextClips::Clip clip;
            clip.name = "for loop";
            clip.shortcut = "for";
            clip.text = "for (int ${1:i} = 0; $1 < ${2:count}; ++$1) {\n    $0\n}\n";
            ClipEditorDialog d(clip, "cpp", w);
            d.exec();
        }, "dialog.textClip", "text-clip");
        run([this, home] {
            Projects::Project p;
            p.name = "Example";
            p.fileName = home + "/projects/example.pnproj";
            NodePropertiesDialog d(&p, w);
            d.exec();
        }, "dialog.projectProperties", "project-properties");
        run([this, home] {
            Projects::Project p;
            p.name = "Example";
            p.fileName = home + "/projects/example.pnproj";
            auto magic = std::make_unique<Projects::Node>();
            magic->kind = Projects::Node::MagicFolderNode;
            magic->name = "src";
            magic->path = home + "/projects";
            magic->filter = "*.cpp;*.h";
            Projects::Node *node = p.add(std::move(magic));
            NodePropertiesDialog d(node, w);
            d.exec();
        }, "dialog.projectProperties", "magic-folder-properties");
        run([this] {
            Tools::Tool tool;
            tool.name = "Make";
            tool.command = "make";
            tool.params = "-C %d";
            ToolEditorDialog d(tool, false, [](const QKeySequence &) { return QString(); }, w);
            d.exec();
        }, "dialog.tool", "tool");
    }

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
                collect(a->menu(), a->menu()->objectName(), m_commands, &m_items);
        QVERIFY(m_items.size() > 100);
    }
    void cleanupTestCase()
    {
        for (EditorChild *e : w->editors())
            e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }

    // Every page of every language parses; every language has the same pages
    // and entries as English. No page is left with a TODO.
    void pagesAndParity()
    {
        const QStringList langs = languages();
        QVERIFY(langs.contains("en"));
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
                QVERIFY2(!page.markdown.contains("TODO"), qPrintable(file + " still has a TODO"));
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

    // Entries stay short: at most five sentences, a little more for an entry
    // that covers several commands; anything longer belongs in a guide.
    void entriesAreShort()
    {
        for (const QString &lang : languages()) {
            Index::instance().load(lang);
            for (const Page *p : Index::instance().pages()) {
                if (p->category == "guides")
                    continue;
                QHash<QString, int> group;   // heading -> number of ids it covers
                for (const Entry &e : p->entries)
                    ++group[e.title];
                for (const Entry &e : p->entries) {
                    const int n = sentences(e.text);
                    QVERIFY2(n <= qMax(5, group[e.title] + 2), qPrintable(QString("%1/%2: %3 has %4 sentences (move details into a guide)")
                                                    .arg(lang, p->path, e.id).arg(n)));
                }
            }
        }
    }

    // One entry for several ids ("<!-- id: a, b -->").
    void groupedEntries()
    {
        const Page page = Index::parse("menus/x", "# X\n\n<!-- id: a.left, a.right -->\n### Left and Right\nMoves **left** or **right**.\n\n"
                                                 "<!-- id: b -->\n### B\nText b.\n");
        QCOMPARE(page.entries.size(), 3);
        QCOMPARE(page.entries[0].id, QStringLiteral("a.left"));
        QCOMPARE(page.entries[1].id, QStringLiteral("a.right"));
        QCOMPARE(page.entries[1].title, QStringLiteral("Left and Right"));
        QCOMPARE(page.entries[0].text, page.entries[1].text);
        QCOMPARE(page.entries[2].text, QStringLiteral("Text b."));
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
                    if (target.endsWith(".png")) {   // images: files next to the pages
                        const QString img = QDir::cleanPath(":/help/" + lang + "/" + QFileInfo(p->path).path() + "/" + target);
                        QVERIFY2(QFile::exists(img), qPrintable(QString("%1/%2: missing image %3").arg(lang, p->path, target)));
                        continue;
                    }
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
        // Create the dialogs, panes, bars and options pages so their controls exist.
        QTemporaryDir tmp;
        w->openFiles({writeExample(tmp.path())});
        QApplication::processEvents();
        EditorChild *example = w->activeEditor();
        QVERIFY(example && example->filePath().endsWith("example.cpp"));
        example->activateCommandBar();
        if (!w->command("view.minimap")->isChecked())
            w->command("view.minimap")->trigger();
        if (!w->command("view.output")->isChecked())
            w->command("view.output")->trigger();
        QApplication::clipboard()->setText("int main() {}\n");
        w->command("tools.compareClipboard")->trigger();
        QApplication::processEvents();
        if (QStandardPaths::findExecutable("ctags").isEmpty())   // Jump To needs ctags
            known << "dialog.jumpTo" << "jumpTo.filter" << "jumpTo.list";
        // Message boxes, only there while they ask (EditorChild).
        known << "dialog.fileChanged" << "dialog.saveReadOnly";
        if (auto *mdi = w->findChild<QMdiArea *>())
            mdi->setActiveSubWindow(example);
        QApplication::processEvents();
        if (!w->command("view.individualOutput")->isChecked())
            w->command("view.individualOutput")->trigger();
        w->command("search.find")->trigger();
        for (QAction *a : w->commands())
            if (a->objectName().startsWith("view.windows.") && a->isCheckable() && !a->isChecked())
                a->trigger();
        auto collect = [&known](QWidget *top) {
            known.insert(top->objectName());
            for (QWidget *c : top->findChildren<QWidget *>())
                if (!c->objectName().isEmpty())
                    known.insert(c->objectName());
        };
        forEachDialog(QDir::tempPath(), [&](QWidget *dlg, const QString &) {
            if (auto *prefs = qobject_cast<Prefs::PreferencesDialog *>(dlg))
                for (const Prefs::Page &p : Prefs::Registry::instance().pages())
                    prefs->pageWidget(p.id);
            collect(dlg);
        });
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
        if (QWidget *find = w->findChild<QDialog *>("dialog.find"))
            find->hide();
        for (const QString &u : std::as_const(unknown))
            qInfo("unknown id: %s", qPrintable(u));
        QVERIFY2(unknown.isEmpty(), qPrintable(QString("%1 ids in the help that the app does not have").arg(unknown.size())));
    }

    // Every greyed-out command and control says why in its hover text (the
    // tooltip rule in CLAUDE.md). Runs after idsExist, which opened the panes.
    void disabledHaveReasons()
    {
        QStringList missing;
        int commands = 0, controls = 0;
        auto plain = [](QString t) { return t.remove('&').remove(QStringLiteral("...")).trimmed(); };
        // Commands (menus, toolbar, command bar): as things are now, and again
        // with a document open.
        auto checkCommands = [&] {
            for (QAction *a : w->commands()) {
                if (a->isEnabled() || !a->isVisible())
                    continue;
                ++commands;
                // The reason is set with setCommandEnabled/later and shown in
                // the tooltip below the description.
                const QString reason = a->property("pnqtReason").toString();
                if (reason.isEmpty() || !a->toolTip().contains(reason))
                    missing << "command " + a->objectName() + " (" + plain(a->text()) + ")";
            }
        };
        checkCommands();
        QTemporaryDir tmp;
        w->openFiles({writeExample(tmp.path())});
        QApplication::processEvents();
        checkCommands();
        // Controls: the first tooltip up the parent chain is what hovering shows.
        auto tipOf = [](QWidget *c, QWidget *top) {
            for (QWidget *p = c; p; p = p->parentWidget()) {
                if (!p->toolTip().isEmpty())
                    return p->toolTip();
                if (p == top)
                    break;
            }
            return QString();
        };
        auto check = [&](QWidget *top, const QString &where) {
            for (QWidget *c : top->findChildren<QWidget *>()) {
                if (c->isEnabled() || !c->isVisibleTo(top))
                    continue;
                // Only the outermost greyed-out control counts, and only real controls.
                if (c->parentWidget() && !c->parentWidget()->isEnabled() && c->parentWidget() != top
                    && !qobject_cast<QAbstractScrollArea *>(c->parentWidget()))
                    continue;
                if (!qobject_cast<QAbstractButton *>(c) && !qobject_cast<QLineEdit *>(c) && !qobject_cast<QComboBox *>(c)
                    && !qobject_cast<QAbstractSpinBox *>(c) && !qobject_cast<QAbstractSlider *>(c)
                    && !qobject_cast<QAbstractItemView *>(c) && !qobject_cast<QGroupBox *>(c))
                    continue;
                if (qobject_cast<QScrollBar *>(c) || c->objectName().startsWith(QLatin1String("qt_")))
                    continue;
                ++controls;
                QString text;
                if (auto *b = qobject_cast<QAbstractButton *>(c))
                    text = b->text();
                const QString tip = tipOf(c, top);
                if (tip.isEmpty() || plain(tip) == plain(text))
                    missing << where + ": " + QString::fromLatin1(c->metaObject()->className()) + " "
                                   + (c->objectName().isEmpty() ? plain(text) : c->objectName());
            }
        };
        for (QDockWidget *d : w->findChildren<QDockWidget *>())
            if (d->isVisible())
                check(d, d->objectName());
        for (QWidget *top : QApplication::topLevelWidgets())
            if (top->isVisible() && top != w)
                check(top, top->objectName());
        check(w, QStringLiteral("main window"));
        forEachDialog(QDir::tempPath(), [&](QWidget *dlg, const QString &png) {
            if (auto *prefs = qobject_cast<Prefs::PreferencesDialog *>(dlg)) {
                for (const Prefs::Page &p : Prefs::Registry::instance().pages()) {
                    prefs->showPage(p.id);
                    QApplication::processEvents();
                    check(dlg, "options " + p.id);
                }
            } else {
                check(dlg, png);
            }
        });
        missing.removeDuplicates();
        qInfo("Greyed out: %d commands and %d controls checked", commands, controls);
        QVERIFY2(missing.isEmpty(), qPrintable("\n" + missing.join('\n')));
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
            const QString &top = i.top;
            if (index.entry(i.id)) {
                ++covered;
                continue;
            }
            missing << i.id + " (" + top + ")";
        }
        for (const Prefs::Option &o : Prefs::Registry::instance().options()) {
            ++total;
            if (index.entry(o.id)) {
                ++covered;
                continue;
            }
            missing << o.id + " (options " + o.page + ")";
        }
        w->command("search.find")->trigger();
        auto *find = w->findChild<QDialog *>("dialog.find");
        QVERIFY(find);
        for (QWidget *c : find->findChildren<QWidget *>())
            if (c->objectName().startsWith("find.") && c->objectName() != "find.tabs" && !index.entry(c->objectName()))
                missing << c->objectName() + " (Find dialog)";
        find->hide();
        // Every pane, options page and dialog has a page.
        QStringList pages;
        for (QDockWidget *d : w->findChildren<QDockWidget *>())
            pages << d->objectName();
        for (const Prefs::Page &p : Prefs::Registry::instance().pages())
            pages << "prefs.page." + p.id;
        pages << "dialog.find" << "dialog.preferences" << "dialog.pageSetup" << "dialog.compare" << "dialog.customizeToolbar"
              << "dialog.fileProperties" << "dialog.jumpTo" << "dialog.newProject" << "dialog.projectProperties"
              << "dialog.open" << "dialog.saveAs" << "dialog.saveModified" << "dialog.fileChanged" << "dialog.textClip"
              << "dialog.tools" << "dialog.tool" << "showMeHow" << "dialog.about";
        for (const QString &ui : std::as_const(pages))
            if (!ui.isEmpty() && !index.pageForUi(ui))
                missing << "no page for " + ui;
        qInfo("Help coverage: %d of %d commands and options have an entry", covered, total);
        for (const QString &m : std::as_const(missing))
            qInfo("missing: %s", qPrintable(m));
        QVERIFY2(missing.isEmpty(), qPrintable(QString("%1 help entries missing").arg(missing.size())));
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
        emit hw->browser()->anchorClicked(QUrl("../dialogs/find.md#search-options"));
        QCOMPARE(hw->currentPage(), QStringLiteral("dialogs/find"));
        QVERIFY(hw->browser()->textCursor().block().text().contains("Search options"));
        if (qEnvironmentVariableIsSet("PNQT_SHOTS"))
            hw->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/help-find.png");
        // Back.
        hw->findChild<QToolButton *>("help.back")->click();
        QCOMPARE(hw->currentPage(), QStringLiteral("menus/edit"));
        // Search.
        hw->searchBox()->setText("duplicate line");
        QVERIFY(hw->contents()->topLevelItemCount() >= 1);
        QStringList found;
        for (int i = 0; i < hw->contents()->topLevelItemCount(); ++i)
            found << hw->contents()->topLevelItem(i)->text(0);
        QVERIFY2(found.first().startsWith("Line"), qPrintable(found.join(" | ")));
        hw->searchBox()->clear();
        QCOMPARE(HelpWindow::wikiUrl("menus/edit", "de"), QStringLiteral("https://github.com/ldornbusch/pnqt/wiki/de-menus-edit"));
        QCOMPARE(HelpWindow::wikiUrl("options/editor.visualHelp", "en"),
                 QStringLiteral("https://github.com/ldornbusch/pnqt/wiki/options-editor-visualHelp"));
        QCOMPARE(HelpWindow::wikiUrl("index", "en"), QStringLiteral("https://github.com/ldornbusch/pnqt/wiki/Home"));
        // Images next to the pages load.
        hw = HelpWindow::open("menus/edit");
        QVERIFY(!hw->browser()->document()->resource(QTextDocument::ImageResource, QUrl("../images/menus/edit.png")).isNull());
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
            // An id with entries on two pages: the options page here ...
            QWidget *minimap = dlg.control("view.minimap");
            QVERIFY(minimap);
            QVERIFY(Context::lookup(minimap, &page, &id));
            QCOMPARE(id, QStringLiteral("view.minimap"));
            QCOMPARE(page, QStringLiteral("options/editor"));
            // ... the View menu in the menu.
            QCOMPARE(Index::instance().entry("view.minimap", {"menu.view"})->page, QStringLiteral("menus/view"));
            dlg.showPage("editor.visualHelp");
            QVERIFY(Context::lookup(dlg.pageWidget("editor.visualHelp"), &page, &id));
            QCOMPARE(page, QStringLiteral("options/editor.visualHelp"));
        }
        // The Tags pane: "?" in its title bar.
        if (!w->command("view.windows.tags")->isChecked())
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
        QVERIFY(entry.value("text").toString().contains("Regular expression"));
        auto [page, e3] = call("help_page", {{"id", "edit.undo"}});
        QVERIFY(page.value("markdown").toString().contains("# Edit menu"));
        QVERIFY(!page.value("markdown").toString().contains("<!--"));
        auto [list, e4] = call("help_page", {});
        QVERIFY(list.value("pages").toArray().size() >= 6);
        auto [none, e5] = call("help_for_ui", {{"id", "no.such.thing"}});
        QVERIFY(!e5.isEmpty());
        Prefs::Registry::instance().reset("interface.language");
    }

    // PNQT_HELP_SHOTS=<docs/help/en/images>: screenshots of every menu and
    // dialog for the help pages (light theme); else skipped.
    void screenshots()
    {
        const QString dir = qEnvironmentVariable("PNQT_HELP_SHOTS");
        if (dir.isEmpty())
            QSKIP("PNQT_HELP_SHOTS not set");
        QDir().mkpath(dir + "/menus");
        QDir().mkpath(dir + "/dialogs");
        Prefs::Registry::instance().setValue("view.nightMode", "light");
        // A demo home (shown as /home/user), a fixed file date and UTC, so no
        // real folders, names, dates or time zone appear.
        const QString home = "/tmp/pnqt-help/user";
        const QByteArray realTz = qgetenv("TZ");
        qputenv("TZ", "UTC");
        tzset();
        QDir(home).removeRecursively();
        QDir().mkpath(home + "/projects");
        const QByteArray realHome = qgetenv("HOME");
        qputenv("HOME", home.toUtf8());
        const QString file = writeExample(home + "/projects");
        {
            QFile f(file);
            f.open(QIODevice::ReadWrite);
            f.setFileTime(demoTime(), QFileDevice::FileModificationTime);
        }
        w->openFiles({file});
        QApplication::processEvents();
        if (EditorChild *e = w->activeEditor())
            e->editor()->send(SCI_SETSEL, 21, 26);   // "Point": Cut, Copy, ... enabled
        QApplication::processEvents();
        // Menus: each top menu opened under the menu bar.
        for (QAction *a : w->menuBar()->actions()) {
            QMenu *m = a->menu();
            if (!m || m->objectName().isEmpty())
                continue;
            m->popup(w->mapToGlobal(w->menuBar()->actionGeometry(a).bottomLeft()));
            QTRY_VERIFY(m->isVisible());
            QApplication::processEvents();
            m->grab().save(dir + "/menus/" + m->objectName().section('.', 1) + ".png");
            m->hide();
        }
        // Dialogs.
        // Nothing personal may show: user and host name, the real home, the
        // temporary folder, today's date or the local time zone.
        QStringList forbidden = {QString::fromLocal8Bit(realHome), QStringLiteral("/tmp"), QSysInfo::machineHostName(),
                                 QLocale().toString(QDate::currentDate(), QLocale::ShortFormat),
                                 QLocale().toString(QDate::currentDate(), QLocale::LongFormat),
                                 QDate::currentDate().toString(QStringLiteral("d MMM yyyy"))};
        const QString user = qEnvironmentVariable("USER");
        if (user.size() > 2)
            forbidden << user;
        forbidden.removeAll(QString());
        QStringList leaks;
        forEachDialog(home, [&dir, &home, &forbidden, &leaks](QWidget *dlg, const QString &png) {
            if (png == "about")   // the About dialog stays a surprise
                return;
            maskPaths(dlg, home);
            QApplication::processEvents();
            for (const QString &t : visibleTexts(dlg))
                for (const QString &f : forbidden)
                    if (t.contains(f, Qt::CaseInsensitive))
                        leaks << png + ": " + t;
            dlg->grab().save(dir + "/dialogs/" + png + ".png");
        });
        Prefs::Registry::instance().reset("view.nightMode");
        for (EditorChild *e : w->editors())
            if (e->filePath() == file)
                e->close();
        qputenv("HOME", realHome);
        if (realTz.isNull())
            qunsetenv("TZ");
        else
            qputenv("TZ", realTz);
        tzset();
        QDir("/tmp/pnqt-help").removeRecursively();
        QVERIFY2(leaks.isEmpty(), qPrintable("\n" + leaks.join('\n')));
    }

    // PNQT_HELP_SKELETON=<dir>: writes stub pages for every menu and options
    // page (the starting point for writing the help); else skipped.
    void skeleton()
    {
        const QString dir = qEnvironmentVariable("PNQT_HELP_SKELETON");
        if (dir.isEmpty())
            QSKIP("PNQT_HELP_SKELETON not set");
        QMap<QString, QString> menus;   // top menu object name -> text
        QMap<QString, QString> lastMenu;
        QMap<QString, QString> menuTitles;
        for (QMenu *m : w->findChildren<QMenu *>())
            menuTitles[m->objectName()] = plain(m->title());
        for (const MenuItem &i : std::as_const(m_items)) {
            const QString &top = i.top;
            QString &md = menus[top];
            const QString name = top.section(QLatin1Char('.'), 1);
            if (md.isEmpty())
                md = QStringLiteral("<!-- ui: %1 -->\n# %2 menu\n\n![The %2 menu](../images/menus/%3.png)\n\nTODO intro\n\n")
                         .arg(top, menuTitles.value(top), name);
            if (i.menu != top && lastMenu[top] != i.menu)
                md += QStringLiteral("<!-- ui: %1 -->\n## %2\n\n").arg(i.menu, menuTitles.value(i.menu));
            lastMenu[top] = i.menu;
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
            QString md = QStringLiteral("<!-- ui: prefs.page.%1 -->\n# %2\n\nTODO intro\n\n").arg(p.id, p.title);
            QString group;
            for (const Prefs::Option *o : Prefs::Registry::instance().pageOptions(p.id)) {
                if (o->group != group && !o->group.isEmpty())
                    md += QStringLiteral("## %1\n\n").arg(o->group);
                group = o->group;
                QString label = o->plainLabel();
                if (label.isEmpty())
                    label = o->group;
                md += QStringLiteral("<!-- id: %1 -->\n### %2\n%3\n\n").arg(o->id, label, o->help.isEmpty() ? QStringLiteral("TODO") : "TODO " + o->help);
            }
            QFile f(dir + QStringLiteral("/options/") + p.id + QStringLiteral(".md"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(md.toUtf8());
        }
    }
};

QTEST_MAIN(TstHelp)
#include "tst_help.moc"
