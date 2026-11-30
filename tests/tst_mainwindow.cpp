#include "app/DocumentTabBar.h"
#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QMenuBar>
#include <QSet>
#include <QTemporaryDir>
#include <QTest>
#include <QToolBar>
#include <QMdiArea>
#include <QCheckBox>
#include <QLabel>
#include <QWidgetAction>
#include <QScreen>
#include <QSlider>

namespace {

QStringList menuTitles(QMenuBar *bar)
{
    QStringList out;
    for (QAction *a : bar->actions())
        out << a->text().remove(QLatin1Char('&'));
    return out;
}

void setText(ScintillaEditBase *sci, const char *t)
{
    sci->sends(SCI_SETTEXT, 0, t);
    sci->send(SCI_GOTOPOS, 0);
}

} // namespace

class TstMainWindow : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    MainWindow *w = nullptr;

    QString writeFile(const QString &name, const QByteArray &content)
    {
        const QString path = m_dir.filePath(name);
        QFile f(path);
        f.open(QIODevice::WriteOnly);
        f.write(content);
        return path;
    }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        w = new MainWindow;
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        w->activateWindow();
    }
    void cleanupTestCase()
    {
        for (EditorChild *e : w->editors())
            e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }

    void pnMenus()
    {
        QCOMPARE(menuTitles(w->menuBar()),
                 QStringList({"File", "Edit", "Search", "View", "Tools", "Window", "Help"}));
    }

    void commandIdsUnique()
    {
        QSet<QString> ids;
        for (QAction *a : w->commands()) {
            QVERIFY2(!a->objectName().isEmpty(), qPrintable(a->text()));
            QVERIFY2(!ids.contains(a->objectName()), qPrintable(a->objectName()));
            ids.insert(a->objectName());
        }
        QVERIFY(ids.size() > 120);
        QCOMPARE(w->command("edit.line.duplicate")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_D));
    }

    void shortcutsBeatScintillaKeymap()
    {
        EditorChild *e = w->newDocument();
        ScintillaEditBase *sci = e->editor();
        sci->setFocus();
        QTRY_VERIFY(sci->hasFocus());
        setText(sci, "abc\ndef");
        // Ctrl+D: PN duplicates the line (Scintilla's default would duplicate the selection).
        QTest::keyClick(sci, Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(EditorCommands::text(sci), QByteArray("abc\nabc\ndef"));
        // Ctrl+Shift+L deletes the line, Ctrl+U lowercases, Ctrl+Shift+U uppercases.
        QTest::keyClick(sci, Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(EditorCommands::text(sci), QByteArray("abc\ndef"));
        sci->send(SCI_SETSEL, 0, 3);
        QTest::keyClick(sci, Qt::Key_U, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(EditorCommands::text(sci), QByteArray("ABC\ndef"));
        // Ctrl+K 4 sets numbered bookmark 4, Ctrl+Q 4 jumps back to it.
        sci->send(SCI_GOTOLINE, 1);
        QTest::keySequence(sci, QKeySequence(QStringLiteral("Ctrl+K, 4")));
        sci->send(SCI_GOTOLINE, 0);
        QTest::keySequence(sci, QKeySequence(QStringLiteral("Ctrl+Q, 4")));
        QCOMPARE(e->caretLine(), 2);
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void splitSharesDocument()
    {
        EditorChild *e = w->newDocument();
        setText(e->editor(), "shared");
        w->command("window.splitVertical")->trigger();
        QCOMPARE(e->views().size(), 2);
        QCOMPARE(EditorCommands::text(e->views().at(1)), QByteArray("shared"));
        e->views().at(1)->sends(SCI_APPENDTEXT, 1, "!");
        QCOMPARE(EditorCommands::text(e->views().at(0)), QByteArray("shared!"));
        w->command("window.closeView")->trigger();
        QTRY_COMPARE(e->views().size(), 1);
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void recentFilesAndViewToggles()
    {
        const QString path = writeFile("a.cpp", "int a;\n");
        w->openFiles({path});
        EditorChild *e = w->activeEditor();
        QVERIFY(e);
        QCOMPARE(e->schemeName(), QStringLiteral("cpp"));
        const QStringList recent = Settings::ini().value("files/recent").toStringList();
        QVERIFY(!recent.isEmpty());
        QCOMPARE(recent.first(), QFileInfo(path).absoluteFilePath());

        w->command("view.wordWrap")->trigger();
        QVERIFY(e->viewOptions().wordWrap);
        QCOMPARE(int(e->editor()->send(SCI_GETWRAPMODE)), SC_WRAP_WORD);
        w->command("view.lineNumbers")->trigger();
        QCOMPARE(int(e->editor()->send(SCI_GETMARGINWIDTHN, 0)), 0);
        w->command("file.writeProtect")->trigger();
        QVERIFY(e->isReadOnly());
        QVERIFY(e->windowTitle().contains("read only"));
        w->command("file.writeProtect")->trigger();
        w->command("edit.comments.line")->trigger();
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("// int a;\n"));
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void everyToolbarItemHasATooltip()
    {
        // UI rule (CLAUDE.md): every toolbar item names its function in a
        // tooltip; disabled ones also say why (second line).
        EditorChild *a = w->newDocument();
        EditorChild *b = w->newDocument();
        QApplication::processEvents();
        for (QToolBar *tb : w->findChildren<QToolBar *>()) {
            for (QAction *act : tb->actions()) {
                if (act->isSeparator())
                    continue;
                if (auto *wa = qobject_cast<QWidgetAction *>(act)) {
                    QWidget *widget = tb->widgetForAction(act);
                    QVERIFY2(widget && !widget->toolTip().isEmpty(),
                             qPrintable(tb->objectName() + ": widget " + (widget ? widget->metaObject()->className() : "?")));
                    continue;
                }
                QVERIFY2(!act->toolTip().isEmpty(), qPrintable(act->objectName()));
                if (!act->isEnabled())
                    QVERIFY2(act->toolTip().contains('\n'), qPrintable(act->objectName() + ": no reason: " + act->toolTip()));
            }
        }
        // Commands: shortcut in the tooltip; disabled later-milestone items explain themselves.
        QVERIFY(w->command("edit.line.duplicate")->toolTip().contains("Ctrl+D"));
        QVERIFY(w->command("search.findInFiles")->toolTip().contains("milestone 3"));
        a->editor()->send(SCI_EMPTYUNDOBUFFER);
        w->command("search.find");   // no-op, just make sure states refresh
        a->editor()->send(SCI_SETSEL, 0, 0);
        QApplication::processEvents();
        for (EditorChild *e : {a, b}) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
    }

    void findAcrossDocuments()
    {
        EditorChild *a = w->newDocument();
        setText(a->editor(), "nothing here");
        EditorChild *b = w->newDocument();
        setText(b->editor(), "the needle");
        auto *tabs = w->findChild<DocumentTabBar *>();
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), w->editors().size());
        QCOMPARE(tabs->editorAt(tabs->currentIndex()), b);
        tabs->setCurrentIndex(tabs->indexOf(a));   // clicking a tab activates its window
        QCOMPARE(w->activeEditor(), a);
        tabs->setCurrentIndex(tabs->indexOf(b));
        QCOMPARE(w->activeEditor(), b);
        w->command("window.cascade")->trigger();
        QApplication::processEvents();
        // Find Next Current Word stays in the document...
        b->editor()->send(SCI_GOTOPOS, 5);
        w->command("search.findNextCurrentWord")->trigger();
        QCOMPARE(int(b->editor()->send(SCI_GETSELECTIONSTART)), 4);
        for (EditorChild *e : {a, b}) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
        QTRY_COMPARE(tabs->count(), w->editors().size());
    }
};

QTEST_MAIN(TstMainWindow)
#include "tst_mainwindow.moc"
