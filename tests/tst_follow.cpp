#include "testconfig.h"
#include "app/CommandLine.h"
#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "editor/Fade.h"
#include "editor/TextFile.h"
#include "features/Follow.h"
#include "features/HighlightPatterns.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QLabel>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

// View > Follow File (docs/follow-mode.md).
class TstFollow : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

    static void set(const char *id, const QVariant &v) { Prefs::Registry::instance().setValue(QString::fromLatin1(id), v); }
    QString path(const char *name) const { return m_dir.filePath(QString::fromLatin1(name)); }
    static void write(const QString &p, const QByteArray &data, bool append = true)
    {
        QFile f(p);
        QVERIFY(f.open(append ? QIODevice::Append : QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(data);
    }
    static QByteArray text(EditorChild *e) { return EditorCommands::text(e->editor()); }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        set("follow.startLines", 1000);
        set("follow.maxLines", 0);
        set("follow.clearOnTruncate", false);
        set("follow.pollMs", 100);
    }

    void streamDecoder()
    {
        TextFile::StreamDecoder utf8(TextFile::Encoding::Utf8);
        // BOM skipped at the start, "ä" (C3 A4) cut between two pieces.
        QCOMPARE(utf8.decode(QByteArray("\xEF\xBB\xBFx\xC3", 5)), QByteArray("x"));
        QCOMPARE(utf8.decode(QByteArray("\xA4y", 2)), QByteArray("\xC3\xA4y"));
        QCOMPARE(utf8.decode(QByteArray("\xEF\xBB\xBF", 3)), QByteArray("\xEF\xBB\xBF"));   // not at the start
        utf8.reset();
        QCOMPARE(utf8.decode(QByteArray("\xEF", 1)), QByteArray());   // maybe a BOM: wait
        QCOMPARE(utf8.decode(QByteArray("\xBB\xBFz", 3)), QByteArray("z"));

        TextFile::StreamDecoder utf16(TextFile::Encoding::Utf16LE);
        QCOMPARE(utf16.decode(QByteArray("\xFF\xFEh\x00i", 5)), QByteArray("h"));
        QCOMPARE(utf16.decode(QByteArray("\x00", 1)), QByteArray("i"));
    }

    // The start: the last N lines with a note; read-only; appended lines
    // appear (an unfinished line is completed in place) and fade in; the
    // caret at the end follows them.
    void followsAGrowingFile()
    {
        const QString p = path("grow.log");
        write(p, "1\n2\n3\n4\n5\n", false);
        set("follow.startLines", 3);
        EditorChild e;
        e.resize(600, 300);
        e.show();
        QString error;
        QVERIFY(e.load(p, &error));
        e.setFollowing(true);
        QVERIFY(e.isFollowing());
        QVERIFY(e.isReadOnly());
        QVERIFY(!e.isModified());
        QVERIFY(text(&e).startsWith("\xE2\x80\x94 earlier lines not shown"));
        QVERIFY(text(&e).endsWith("\n3\n4\n5\n"));
        QCOMPARE(e.editor()->send(SCI_GETCURRENTPOS), e.editor()->send(SCI_GETLENGTH));

        write(p, "6\nseven");
        e.followSession()->poll();
        QVERIFY(text(&e).endsWith("5\n6\nseven"));
        write(p, " and more\n");
        e.followSession()->poll();
        QVERIFY(text(&e).endsWith("6\nseven and more\n"));
        QCOMPARE(e.editor()->send(SCI_GETCURRENTPOS), e.editor()->send(SCI_GETLENGTH));
        QVERIFY(Fade::active(e.editor()));
        QVERIFY(!e.isModified());
        // The watcher/timer read by themselves too.
        write(p, "8\n");
        QTRY_VERIFY(text(&e).endsWith("seven and more\n8\n"));

        // Saving never writes the shortened text over the file.
        QVERIFY(e.save());
        QCOMPARE(QFileInfo(p).size(), qint64(strlen("1\n2\n3\n4\n5\n6\nseven and more\n8\n")));

        // Off: the whole file again, editable.
        e.setFollowing(false);
        QVERIFY(!e.isFollowing());
        QCOMPARE(text(&e), QByteArray("1\n2\n3\n4\n5\n6\nseven and more\n8\n"));
        QVERIFY(!e.isReadOnly());
        QVERIFY(e.editor()->send(SCI_CANUNDO) == 0);
        set("follow.startLines", 1000);
    }

    // Truncation, replacement (log rotation) and deletion get a separator
    // line and the file is read from its start again.
    void truncateReplaceDelete()
    {
        const QString p = path("rot.log");
        write(p, "a\nb\n", false);
        EditorChild e;
        QString error;
        QVERIFY(e.load(p, &error));
        e.setFollowing(true);
        FollowSession *f = e.followSession();

        write(p, "c\n", false);   // shorter: truncated and rewritten
        f->poll();
        QVERIFY(text(&e).contains("file truncated"));
        QVERIFY(text(&e).endsWith("\xE2\x80\x94\nc\n"));

        // Lines written just before the rotation are not lost (Unix: the
        // old file is still open; Windows can't keep it open).
        write(p, "late\n");
        QVERIFY(QFile::rename(p, p + ".1"));
        write(p, "new\n", false);
        f->poll();
        QVERIFY(text(&e).contains("file replaced"));
        QVERIFY(text(&e).endsWith("\nnew\n"));
#ifdef Q_OS_UNIX
        QVERIFY(text(&e).contains("c\nlate\n\xE2\x80\x94 file replaced"));
#endif

        write(p, "last words\n");
        QVERIFY(QFile::remove(p));
        f->poll();
        QVERIFY(text(&e).contains("file deleted"));
#ifdef Q_OS_UNIX
        QVERIFY(text(&e).contains("new\nlast words\n\xE2\x80\x94 file deleted"));
#endif
        f->poll();
        QCOMPARE(text(&e).count("file deleted"), 1);   // said once
        write(p, "back\n", false);
        f->poll();
        QVERIFY(text(&e).contains("file created"));
        QVERIFY(text(&e).endsWith("\nback\n"));

        // Option: clear instead of a separator.
        set("follow.clearOnTruncate", true);
        write(p, "x\n", false);
        f->poll();
        QCOMPARE(text(&e), QByteArray("x\n"));
        set("follow.clearOnTruncate", false);
        e.setFollowing(false);
    }

    // At most N lines: the oldest go, a note in the first line says so.
    void maxLines()
    {
        const QString p = path("cap.log");
        write(p, "1\n2\n", false);
        set("follow.maxLines", 3);
        EditorChild e;
        QString error;
        QVERIFY(e.load(p, &error));
        e.setFollowing(true);
        write(p, "3\n4\n5\n");
        e.followSession()->poll();
        const QByteArray t = text(&e);
        QVERIFY(t.startsWith("\xE2\x80\x94 older lines removed"));
        QVERIFY(t.endsWith("\n3\n4\n5\n"));
        QCOMPARE(t.count('\n'), 4);

        // Paused: at most as many lines are held back; Resume says how many
        // were dropped.
        e.followSession()->setPaused(true);
        write(p, "6\n7\n8\n9\n10\n");
        e.followSession()->poll();
        e.followSession()->setPaused(false);
        QCOMPARE(text(&e), QByteArray("\xE2\x80\x94 older lines removed (Follow File keeps at most 3 line(s)) \xE2\x80\x94\n8\n9\n10\n"));
        // Without a limit, 100000 lines are held, and a note says how many
        // more were dropped.
        set("follow.maxLines", 0);
        e.followSession()->setPaused(true);
        write(p, QByteArray("x\n").repeated(100002));
        e.followSession()->poll();
        e.followSession()->setPaused(false);
        const QByteArray r = text(&e);
        QVERIFY(r.contains("10\n\xE2\x80\x94 2 line"));
        QVERIFY(r.contains("that came in while paused were dropped"));
        QCOMPARE(r.count("x\n"), 100000);
        e.setFollowing(false);
    }

    // Pause holds the lines back (counted in the marker); scrolled up, the
    // view stays and the marker counts; End jumps down.
    void pauseAndMarker()
    {
        const QString p = path("pause.log");
        QByteArray start;
        for (int i = 0; i < 200; ++i)
            start += "line " + QByteArray::number(i) + "\n";
        write(p, start, false);
        EditorChild e;
        e.resize(600, 300);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        QString error;
        QVERIFY(e.load(p, &error));
        e.setFollowing(true);
        FollowSession *f = e.followSession();
        ScintillaEditBase *sci = e.editor();

        f->setPaused(true);
        write(p, "held 1\nheld 2\n");
        f->poll();
        QVERIFY(!text(&e).contains("held"));
        QCOMPARE(f->newLines(), 2);
        QVERIFY(f->marker()->isVisible());
        QTest::keyClick(sci, Qt::Key_Pause);   // resume
        QVERIFY(!f->isPaused());
        QVERIFY(text(&e).endsWith("held 1\nheld 2\n"));
        QVERIFY(!f->marker()->isVisible());

        // Scrolled up: the view stays where it is.
        sci->send(SCI_GOTOPOS, 0);
        sci->send(SCI_SETFIRSTVISIBLELINE, 0);
        write(p, "more 1\nmore 2\nmore 3\n");
        f->poll();
        QCOMPARE(sci->send(SCI_GETFIRSTVISIBLELINE), 0);
        QCOMPARE(f->newLines(), 3);
        QVERIFY(f->marker()->isVisible());
        QVERIFY(f->marker()->text().contains("3"));
        QTest::keyClick(sci, Qt::Key_End);
        QCOMPARE(f->newLines(), 0);
        QVERIFY(!f->marker()->isVisible());
        QCOMPARE(sci->send(SCI_GETCURRENTPOS), sci->send(SCI_GETLENGTH));
        e.setFollowing(false);
    }

    // The filter hides the lines that don't match (separators stay); the
    // marker counts only matching new lines; highlight patterns colour lines
    // and are saved for the file.
    void filterAndPatterns()
    {
        const QString p = path("filter.log");
        QByteArray start;
        for (int i = 0; i < 100; ++i)
            start += (i % 10 == 0 ? "ERROR failed " : "INFO ok ") + QByteArray::number(i) + "\n";
        write(p, start, false);
        EditorChild e;
        e.resize(600, 300);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        QString error;
        QVERIFY(e.load(p, &error));
        e.setFollowing(true);
        QCOMPARE(e.schemeName(), QString("log"));
        FollowSession *f = e.followSession();
        ScintillaEditBase *sci = e.editor();
        auto visible = [sci](int line) { return sci->send(SCI_GETLINEVISIBLE, line) != 0; };

        f->setFilter("error");
        QCOMPARE(f->shownLines(), 10);
        QVERIFY(visible(10));
        QVERIFY(!visible(11));
        auto *count = f->bar()->findChild<QLabel *>("follow.count");
        QVERIFY(count);
        QTRY_VERIFY(count->isVisible());
        QCOMPARE(count->text(), QString("10 / 100 lines"));

        sci->send(SCI_GOTOPOS, 0);
        sci->send(SCI_SETFIRSTVISIBLELINE, 0);
        write(p, "INFO a\nERROR b\nINFO c\nERROR d\n");
        f->poll();
        QCOMPARE(f->shownLines(), 12);
        QVERIFY(!visible(100));
        QVERIFY(visible(101));
        QCOMPARE(count->text(), QString("12 / 104 lines"));
        // A line of the file that looks like a separator is filtered like
        // any other; a real separator always shows.
        write(p, "\xE2\x80\x94 INFO dashed\n");
        f->poll();
        QVERIFY(!visible(104));
        QCOMPARE(f->shownLines(), 12);
        write(p, "x\n", false);   // truncated: a separator
        f->poll();
        QVERIFY(text(&e).contains("file truncated"));
        const int sep = int(sci->send(SCI_GETLINECOUNT)) - 3;
        QVERIFY(visible(sep));
        QCOMPARE(f->shownLines(), 12);
        write(p, start, false);   // as it was, for the rest
        f->poll();
        e.setFollowing(false);
        e.setFollowing(true);
        f = e.followSession();
        count = f->bar()->findChild<QLabel *>("follow.count");   // the old bar is gone
        QVERIFY(count);
        f->setFilter("error");
        write(p, "INFO a\nERROR b\nINFO c\nERROR d\n");
        f->poll();

        // A regular expression; an unfinished one shows everything.
        f->setFilter("^INFO (a|c)$", true);
        QCOMPARE(f->shownLines(), 2);
        f->setFilter("(", true);
        QVERIFY(visible(11));
        QVERIFY(!count->isVisible());
        f->setFilter(QString());
        QVERIFY(visible(11));

        // Highlight patterns: the first matching pattern colours the line.
        f->setPatterns({{"error", QColor(255, 0, 0)}, {"ok 1", QColor(0, 0, 255)}});
        auto mark = [sci](int line) {
            return int(sci->send(SCI_INDICATORVALUEAT, HighlightPatterns::kIndicator, sci->send(SCI_POSITIONFROMLINE, line)));
        };
        QCOMPARE(mark(10), 0xff | SC_INDICVALUEBIT);
        QCOMPARE(mark(1), (255 << 16) | SC_INDICVALUEBIT);
        QCOMPARE(mark(2), 0);
        write(p, "ERROR new\n");
        f->poll();
        QCOMPARE(mark(104), 0xff | SC_INDICVALUEBIT);
        QCOMPARE(HighlightPatterns::load(p).size(), 2);
        e.setFollowing(false);
        // Next time the patterns are back.
        e.setFollowing(true);
        QCOMPARE(e.followSession()->patterns().size(), 2);
        e.followSession()->setPatterns({});
        QVERIFY(HighlightPatterns::load(p).isEmpty());
        e.setFollowing(false);
    }

    // The bar keeps its height when pausing.
    void barKeepsItsHeight()
    {
        const QString p = path("height.log");
        write(p, "1\n2\n", false);
        EditorChild e;
        e.resize(700, 500);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        QString error;
        QVERIFY(e.load(p, &error));
        e.setFollowing(true);
        QWidget *bar = e.followSession()->bar();
        QTRY_VERIFY(bar->isVisible());
        QTest::qWait(50);
        const int before = bar->height();
        QVERIFY(before < 60);
        e.followSession()->setPaused(true);
        QTest::qWait(50);
        QCOMPARE(bar->height(), before);
        e.resize(700, 700);
        QTest::qWait(50);
        QCOMPARE(bar->height(), before);
        e.followSession()->setPaused(false);
        e.setFollowing(false);
    }

    // Paused with new lines: the marker appears over the text, and the bar
    // keeps its height (the marker was once a pane of the text's splitter,
    // which squeezed the text and grew the bar to half the window).
    void barInMainWindow()
    {
        const QString p = path("height2.log");
        write(p, "1\n2\n", false);
        MainWindow w;
        w.resize(900, 600);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openFiles({p});
        w.command("view.follow")->trigger();
        EditorChild *e = w.activeEditor();
        QWidget *bar = e->followSession()->bar();
        QTRY_VERIFY(bar->isVisible());
        QTest::qWait(100);
        const int before = bar->height();
        bar->findChild<QToolButton *>("follow.pause")->click();
        write(p, "3\n4\n");
        e->followSession()->poll();
        QTest::qWait(200);
        QCOMPARE(bar->height(), before);
        // The marker floats over the bottom of the text, inside it.
        auto *marker = e->findChild<QToolButton *>("follow.marker");
        QVERIFY(marker && marker->isVisible());
        const QRect text(e->textArea()->mapTo(marker->parentWidget(), QPoint(0, 0)), e->textArea()->size());
        QVERIFY(text.contains(marker->geometry()));
        QVERIFY(marker->height() < 60);
        e->setFollowing(false);
    }

    // The command, the status bar and the command line.
    void command()
    {
        const QString p = path("cmd.log");
        write(p, "x\n", false);
        const CommandLine::Args a = CommandLine::parse({"--follow", p}, m_dir.path());
        QCOMPARE(a.files.size(), 1);
        QVERIFY(a.files.first().follow);

        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openFiles({p});
        EditorChild *e = w.activeEditor();
        QAction *follow = w.command("view.follow");
        QVERIFY(follow && follow->isEnabled() && !follow->isChecked());
        follow->trigger();
        QVERIFY(e->isFollowing());
        QVERIFY(follow->isChecked());
        auto *label = w.statusBar()->findChild<QLabel *>("status.following");
        QVERIFY(label && label->isVisible());
        follow->trigger();
        QVERIFY(!e->isFollowing());
        QVERIFY(!label->isVisible());
        // Untitled documents can't be followed.
        w.newDocument();
        QVERIFY(!follow->isEnabled());
        QVERIFY(!follow->property("pnqtReason").toString().isEmpty());
        // Open and Follow (File Browser / Projects); the window then closes
        // while following (that once crashed).
        w.openAndFollow({p});
        QVERIFY(e->isFollowing());
        QCOMPARE(w.activeEditor(), e);
    }
};

QTEST_MAIN(TstFollow)
#include "tst_follow.moc"
