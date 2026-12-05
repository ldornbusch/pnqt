#include "testconfig.h"
#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "editor/Fade.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QDateTime>
#include <QLabel>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>

// Fading change highlights and the reload that changes only the lines that
// differ (docs/follow-mode.md, stages 1 and 2).
class TstFade : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

    static void setText(ScintillaEditBase *sci, const QByteArray &text)
    {
        sci->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
    }
    static int lineValue(ScintillaEditBase *sci, int indicator, int line)
    {
        return int(sci->send(SCI_INDICATORVALUEAT, indicator, sci->send(SCI_POSITIONFROMLINE, line)));
    }
    static void set(const char *id, const QVariant &v) { Prefs::Registry::instance().setValue(QString::fromLatin1(id), v); }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        set("editor.fade", true);
        set("editor.fadeSeconds", 1);
        set("editor.fadeSmooth", true);
    }

    void splitLines()
    {
        using L = QList<QByteArray>;
        QCOMPARE(Fade::splitLines("a\nb"), (L{"a\n", "b"}));
        QCOMPARE(Fade::splitLines("a\r\nb\r\n"), (L{"a\r\n", "b\r\n", ""}));
        QCOMPARE(Fade::splitLines("a\rb\n\n"), (L{"a\r", "b\n", "\n", ""}));
        QCOMPARE(Fade::splitLines(""), (L{""}));
    }

    // Only the lines that differ change: one undo step, the caret stays in
    // its line, the changed lines light up and the highlight fades away.
    void replaceTextChangesOnlyDifferences()
    {
        EditorChild e;
        e.resize(600, 400);
        e.show();
        ScintillaEditBase *sci = e.editor();
        setText(sci, "one\ntwo\nthree\nfour\nfive\n");
        sci->send(SCI_EMPTYUNDOBUFFER);
        sci->send(SCI_GOTOPOS, sci->send(SCI_POSITIONFROMLINE, 3) + 2);   // "fo|ur"
        sci->send(SCI_MARKERADD, 4, 1);                                    // bookmark on "five"

        const Fade::Changes c = Fade::replaceText(e.views(), "zero\none\nTWO\nthree\nfour\nfive\n");
        QCOMPARE(EditorCommands::text(sci), QByteArray("zero\none\nTWO\nthree\nfour\nfive\n"));
        QCOMPARE(c.hunks, 2);
        QCOMPARE(c.added, 2);
        QCOMPARE(c.removed, 1);
        // The caret moved down with its line, same column; the bookmark too.
        QCOMPARE(sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS)), 4);
        QCOMPARE(sci->send(SCI_GETCOLUMN, sci->send(SCI_GETCURRENTPOS)), 2);
        QCOMPARE(sci->send(SCI_MARKERNEXT, 0, 1 << 1), 5);
        // Highlighted: the new and the changed line, not the others.
        QVERIFY(lineValue(sci, Fade::kIdIndicator, 0));
        QVERIFY(lineValue(sci, Fade::kIdIndicator, 2));
        QVERIFY(!lineValue(sci, Fade::kIdIndicator, 1));
        QVERIFY(!lineValue(sci, Fade::kIdIndicator, 3));
        QVERIFY(lineValue(sci, Fade::kLineIndicator, 2) & SC_INDICVALUEBIT);
        QVERIFY(Fade::active(sci));
        // It fades: the colour moves towards the background, then it's gone.
        const int first = lineValue(sci, Fade::kLineIndicator, 2);
        QTRY_VERIFY(lineValue(sci, Fade::kLineIndicator, 2) != first);
        QTRY_VERIFY_WITH_TIMEOUT(!Fade::active(sci), 3000);
        QVERIFY(!lineValue(sci, Fade::kLineIndicator, 2));
        // One undo step brings the old text back.
        sci->send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(sci), QByteArray("one\ntwo\nthree\nfour\nfive\n"));
        QVERIFY(!sci->send(SCI_CANUNDO));
        sci->send(SCI_SETSAVEPOINT);
    }

    // Removed lines leave a mark; nothing to do when nothing changed;
    // with the option off nothing lights up.
    void removedMarkAndOptionOff()
    {
        EditorChild e;
        ScintillaEditBase *sci = e.editor();
        setText(sci, "a\nb\nc\n");
        QCOMPARE(Fade::replaceText(e.views(), "a\nb\nc\n").hunks, 0);
        QVERIFY(!Fade::active(sci));
        Fade::replaceText(e.views(), "a\nc\n");
        QVERIFY(lineValue(sci, Fade::kRemovedIndicator, 0));
        QVERIFY(!lineValue(sci, Fade::kLineIndicator, 0));
        Fade::clear(sci);
        QVERIFY(!Fade::active(sci));

        set("editor.fade", false);
        Fade::replaceText(e.views(), "a\nB\nc\n");
        QCOMPARE(EditorCommands::text(sci), QByteArray("a\nB\nc\n"));
        QVERIFY(!Fade::active(sci));
        set("editor.fade", true);
        sci->send(SCI_SETSAVEPOINT);
    }

    // A file changed by another program: with "reload without asking" an
    // unmodified document follows by itself (watched, no activation needed),
    // the status bar offers the changes, and its link opens a Diff window.
    void autoReloadWatchesFiles()
    {
        set("general.autoReload", true);
        const QString path = m_dir.filePath("watched.txt");
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("alpha\nbeta\ngamma\n");
        }
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openFiles({path});
        EditorChild *e = w.activeEditor();
        QVERIFY(e);
        QSignalSpy reloaded(e, &EditorChild::reloaded);
        QTest::qWait(400);   // the watcher is set up
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("alpha\nBETA\ngamma\ndelta\n");
            f.flush();
            f.setFileTime(QDateTime::currentDateTime().addSecs(5), QFileDevice::FileModificationTime);
        }
        QTRY_COMPARE(EditorCommands::text(e->editor()), QByteArray("alpha\nBETA\ngamma\ndelta\n"));
        QCOMPARE(reloaded.count(), 1);
        QVERIFY(!e->isModified());
        auto *label = w.statusBar()->findChild<QLabel *>("status.reloaded");
        QVERIFY(label && label->isVisible());
        QVERIFY(label->text().contains("Reloaded: 2 change(s) (+2 \u22121)"));
        const int windows = w.findChildren<QMdiSubWindow *>().size();
        emit label->linkActivated("diff");
        QCOMPARE(w.findChildren<QMdiSubWindow *>().size(), windows + 1);
        QVERIFY(!label->isVisible());
        set("general.autoReload", false);
    }
};

QTEST_MAIN(TstFade)
#include "tst_fade.moc"
