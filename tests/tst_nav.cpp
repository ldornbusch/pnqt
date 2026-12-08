#include "testconfig.h"
#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "editor/SciUtil.h"
#include "features/NavHistory.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <QMdiArea>
#include <QTest>

using Nav::History;
using Nav::Location;

// Navigate Backward / Forward and Go to Last Edit: what the history keeps
// (features/NavHistory) and that the main window feeds it and jumps.
class TstNav : public QObject {
    Q_OBJECT

    QObject a, b;   // two documents
    Location at(QObject *doc, qint64 line) const { return {doc, line * 10, line}; }
    static QList<qint64> lines(const History &h)
    {
        QList<qint64> out;
        for (const Location &l : h.entries())
            out << l.line;
        return out;
    }

    MainWindow *w = nullptr;
    EditorChild *document(int lineCount)
    {
        EditorChild *e = w->newDocument();
        QByteArray text;
        for (int i = 0; i < lineCount; ++i)
            text += "line " + QByteArray::number(i) + "\n";
        e->editor()->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        e->editor()->send(SCI_SETSAVEPOINT);   // as loaded from a file: not an edit
        e->editor()->send(SCI_GOTOPOS, 0);
        settle();
        return e;
    }
    // Scintilla reports caret changes when it is idle: until the history
    // has seen where the caret of the active window is now.
    void settle()
    {
        (void)QTest::qWaitFor([this] {
            EditorChild *e = w->activeEditor();
            const Nav::Location seen = w->navSeenAt();
            return !e || (seen.doc == e && seen.pos == qint64(e->editor()->send(SCI_GETCURRENTPOS)));
        }, 2000);
    }
    static int line(EditorChild *e)
    {
        return int(e->editor()->send(SCI_LINEFROMPOSITION, e->editor()->send(SCI_GETCURRENTPOS)));
    }
    void closeAll()
    {
        for (EditorChild *e : w->editors()) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QTRY_VERIFY(w->editors().isEmpty());
        w->navHistory()->clear();
    }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        w = new MainWindow;
        w->resize(900, 600);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        w->navHistory()->setTransitMs(0);
    }
    void cleanupTestCase()
    {
        closeAll();
        delete w;
    }

    // ---- The history alone

    void ordinaryMovementIsNotRecorded()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 10), at(&a, 11));
        h.jump(at(&a, 11), at(&a, 11 + History::kNear));
        QVERIFY(h.entries().isEmpty());
        QVERIFY(!h.canGoBack(at(&a, 16)));
    }

    void jumpKeepsBothEnds()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 0), at(&a, 100));
        QCOMPARE(lines(h), (QList<qint64>{0, 100}));
        QVERIFY(h.canGoBack(at(&a, 100)));
        QVERIFY(!h.canGoForward());
        QCOMPARE(h.back(at(&a, 100)).line, 0);
        QVERIFY(h.canGoForward());
        QVERIFY(!h.canGoBack(at(&a, 0)));
        QCOMPARE(h.forward().line, 100);
        QVERIFY(!h.forward().isValid());
    }

    // Leaving from a few lines beside the last entry moves that entry
    // instead of adding one.
    void nearPositionsMerge()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 0), at(&a, 100));
        h.jump(at(&a, 103), at(&a, 200));
        QCOMPARE(lines(h), (QList<qint64>{0, 103, 200}));
        // Far from the last entry: where the caret left from is kept too.
        h.jump(at(&a, 260), at(&a, 400));
        QCOMPARE(lines(h), (QList<qint64>{0, 103, 200, 260, 400}));
        // Jumping back onto the place before: no second entry for it.
        h.jump(at(&a, 400), at(&a, 262));
        QCOMPARE(lines(h), (QList<qint64>{0, 103, 200, 260, 400, 262}));
        h.jump(at(&a, 262), at(&a, 401));
        QCOMPARE(lines(h), (QList<qint64>{0, 103, 200, 260, 400, 262, 401}));
    }

    void backFromAnUnrecordedPlaceComesBackToIt()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 0), at(&a, 100));
        // The caret walked from 100 to 150 line by line: not in the history.
        QCOMPARE(h.back(at(&a, 150)).line, 100);
        QCOMPARE(h.back(at(&a, 100)).line, 0);
        QCOMPARE(h.forward().line, 100);
        QCOMPARE(h.forward().line, 150);
    }

    void newJumpDropsTheForwardPart()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 0), at(&a, 100));
        h.jump(at(&a, 100), at(&a, 200));
        QCOMPARE(h.back(at(&a, 200)).line, 100);
        h.jump(at(&a, 100), at(&b, 7));
        QCOMPARE(lines(h), (QList<qint64>{0, 100, 7}));
        QVERIFY(!h.canGoForward());
    }

    // Held Page Down, or a window switch followed at once by the jump in
    // that window: only where it ended.
    void passedThroughPlacesAreReplaced()
    {
        History h;
        h.setTransitMs(60000);
        h.jump(at(&a, 0), at(&a, 40));
        h.jump(at(&a, 40), at(&a, 80));
        h.jump(at(&a, 80), at(&b, 0));
        h.jump(at(&b, 0), at(&b, 500));
        QCOMPARE(lines(h), (QList<qint64>{0, 500}));
        // Something was done there: it stays.
        h.edited(at(&b, 500));
        h.jump(at(&b, 500), at(&b, 900));
        QCOMPARE(lines(h), (QList<qint64>{0, 500, 900}));
    }

    void windowSwitchIsAJump()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 3), at(&b, 3));
        QCOMPARE(h.entries().size(), 2);
        QCOMPARE(h.back(at(&b, 3)).doc, &a);
    }

    void editsAreRecorded()
    {
        History h;
        h.setTransitMs(0);
        QVERIFY(!h.hasEdits());
        h.edited(at(&a, 50));
        h.edited(at(&a, 52));   // typing on: the same place
        QCOMPARE(lines(h), (QList<qint64>{52}));
        h.edited(at(&a, 300));
        h.edited(at(&b, 9));
        QCOMPARE(lines(h), (QList<qint64>{52, 300, 9}));
        // Go to Last Edit: the latest; from there the one before, round and round.
        QCOMPARE(h.lastEdit(at(&a, 0)).line, 9);
        QCOMPARE(h.lastEdit(at(&b, 9)).line, 300);
        QCOMPARE(h.lastEdit(at(&a, 300)).line, 52);
        QCOMPARE(h.lastEdit(at(&a, 52)).line, 9);
    }

    void positionsMoveWithTheText()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 10), at(&a, 100));
        h.edited(at(&a, 100));
        h.jump(at(&a, 100), at(&b, 100));
        // 3 lines (30 bytes) inserted at line 50 of a: only what follows moves.
        h.textChanged(&a, 500, 50, 30, 3, true);
        QCOMPARE(lines(h), (QList<qint64>{10, 103, 100}));
        QCOMPARE(h.entries().at(1).pos, 1030);
        QCOMPARE(h.lastEdit({}).line, 103);
        // Lines 95..109 deleted: the place inside moves to where they were.
        h.textChanged(&a, 950, 95, 150, -15, false);
        QCOMPARE(lines(h), (QList<qint64>{10, 95, 100}));
        QCOMPARE(h.entries().at(1).pos, 950);
        // Deleted before: moves up.
        h.textChanged(&a, 0, 0, 50, -5, false);
        QCOMPARE(lines(h), (QList<qint64>{5, 90, 100}));
        // Typed at the place itself: it stays in front of the new text.
        const qint64 pos = h.entries().at(1).pos;
        h.textChanged(&a, pos, 90, 20, 2, true);
        QCOMPARE(lines(h), (QList<qint64>{5, 90, 100}));
        QCOMPARE(h.entries().at(1).pos, pos);
    }

    void closedWindowsAreSkipped()
    {
        History h;
        h.setTransitMs(0);
        h.jump(at(&a, 0), at(&b, 0));
        h.edited(at(&b, 0));
        h.jump(at(&b, 0), at(&a, 200));
        QCOMPARE(h.entries().size(), 3);
        h.closed(&b);
        // The two places in a are far apart: both stay, Back goes between them.
        QCOMPARE(lines(h), (QList<qint64>{0, 200}));
        QCOMPARE(h.back(at(&a, 200)).line, 0);
        QVERIFY(!h.hasEdits());
        h.closed(&a);
        QVERIFY(h.entries().isEmpty());
        QVERIFY(!h.canGoBack({}));
    }

    void oldestEntriesGo()
    {
        History h;
        h.setTransitMs(0);
        for (int i = 0; i < History::kMaxEntries + 50; ++i)
            h.jump(at(&a, i * 100), at(&a, (i + 1) * 100));
        QCOMPARE(int(h.entries().size()), int(History::kMaxEntries));
        QCOMPARE(h.index(), History::kMaxEntries - 1);
        QCOMPARE(h.entries().last().line, (History::kMaxEntries + 50) * 100);
    }

    // ---- In the main window

    void commandsSayWhyTheyAreDisabled()
    {
        closeAll();
        for (const char *id : {"nav.back", "nav.forward", "nav.lastEdit"}) {
            QAction *c = w->command(QString::fromLatin1(id));
            QVERIFY2(c, id);
            QVERIFY2(!c->isEnabled(), id);
            QVERIFY2(!c->property("pnqtReason").toString().isEmpty(), id);
        }
        // On the standard toolbar, with icons of their own.
        QVERIFY(MainWindow::defaultToolbarItems().contains("nav.back"));
        QVERIFY(MainWindow::defaultToolbarItems().contains("nav.forward"));
        QVERIFY(!w->command("nav.back")->icon().isNull());
        QVERIFY(w->command("nav.back")->icon().cacheKey() != w->command("diff.copyToLeft")->icon().cacheKey());
        QCOMPARE(w->command("nav.back")->shortcut(), QKeySequence(Qt::ALT | Qt::Key_Left));
        QCOMPARE(w->command("nav.forward")->shortcut(), QKeySequence(Qt::ALT | Qt::Key_Right));
    }

    void backAndForwardInOneWindow()
    {
        closeAll();
        EditorChild *e = document(600);
        e->editor()->send(SCI_GOTOLINE, 200);
        settle();
        QVERIFY(w->command("nav.back")->isEnabled());
        QVERIFY(!w->command("nav.forward")->isEnabled());
        e->editor()->send(SCI_DOCUMENTEND);   // Ctrl+End
        settle();
        // Arrow keys: not recorded.
        const int before = int(w->navHistory()->entries().size());
        for (int i = 0; i < 3; ++i) {
            e->editor()->send(SCI_LINEUP);
            settle();
        }
        QCOMPARE(int(w->navHistory()->entries().size()), before);
        w->command("nav.back")->trigger();
        QCOMPARE(line(e), 200);
        w->command("nav.back")->trigger();
        QCOMPARE(line(e), 0);
        QVERIFY(!w->command("nav.back")->isEnabled());
        w->command("nav.forward")->trigger();
        QCOMPARE(line(e), 200);
        w->command("nav.forward")->trigger();
        QVERIFY(line(e) >= 597);
        QVERIFY(!w->command("nav.forward")->isEnabled());
        // Going back and forward added nothing.
        settle();
        QCOMPARE(int(w->navHistory()->entries().size()), before);
    }

    // A jump the editor has not reported yet (no idle time since) counts.
    void backRightAfterAJump()
    {
        closeAll();
        EditorChild *e = document(600);
        e->editor()->send(SCI_GOTOLINE, 300);
        w->navigateBack();
        QCOMPARE(line(e), 0);
        w->navigateForward();
        QCOMPARE(line(e), 300);
    }

    void acrossWindows()
    {
        closeAll();
        EditorChild *one = document(300);
        one->editor()->send(SCI_GOTOLINE, 120);
        settle();
        EditorChild *two = document(300);
        two->editor()->send(SCI_GOTOLINE, 250);
        settle();
        QCOMPARE(w->activeEditor(), two);
        w->command("nav.back")->trigger();
        QCOMPARE(w->activeEditor(), two);
        QCOMPARE(line(two), 0);
        w->command("nav.back")->trigger();
        QCOMPARE(w->activeEditor(), one);
        QCOMPARE(line(one), 120);
        w->command("nav.forward")->trigger();
        QCOMPARE(w->activeEditor(), two);
        w->command("nav.forward")->trigger();
        QCOMPARE(line(two), 250);

        // A closed window is skipped.
        two->editor()->send(SCI_SETSAVEPOINT);
        two->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QTRY_COMPARE(int(w->editors().size()), 1);
        settle();
        for (const Location &l : w->navHistory()->entries())
            QCOMPARE(l.doc, one);
        one->editor()->send(SCI_GOTOLINE, 5);
        w->command("nav.back")->trigger();
        QCOMPARE(w->activeEditor(), one);
        QCOMPARE(line(one), 120);
    }

    void positionsFollowEdits()
    {
        closeAll();
        EditorChild *e = document(600);
        e->editor()->send(SCI_GOTOLINE, 200);
        settle();
        e->editor()->send(SCI_GOTOLINE, 500);
        settle();
        // Ten lines inserted at the top: "line 200" is now on line 210.
        e->editor()->send(SCI_INSERTTEXT, 0, reinterpret_cast<sptr_t>("a\nb\nc\nd\ne\nf\ng\nh\ni\nj\n"));
        w->command("nav.back")->trigger();
        QCOMPARE(line(e), 210);
        const sptr_t start = e->editor()->send(SCI_POSITIONFROMLINE, 210);
        QCOMPARE(SciUtil::text(e->editor()).mid(start, 8), QByteArray("line 200"));
    }

    void goToLastEdit()
    {
        closeAll();
        EditorChild *one = document(600);
        QVERIFY(!w->command("nav.lastEdit")->isEnabled());
        one->editor()->send(SCI_GOTOLINE, 400);
        settle();
        one->editor()->send(SCI_REPLACESEL, 0, reinterpret_cast<sptr_t>("edited "));
        settle();
        QVERIFY(w->command("nav.lastEdit")->isEnabled());
        one->editor()->send(SCI_GOTOLINE, 100);
        settle();
        one->editor()->send(SCI_REPLACESEL, 0, reinterpret_cast<sptr_t>("too "));
        settle();
        EditorChild *two = document(50);
        w->command("nav.lastEdit")->trigger();
        QCOMPARE(w->activeEditor(), one);
        QCOMPARE(line(one), 100);
        w->command("nav.lastEdit")->trigger();   // again: the edit before
        QCOMPARE(line(one), 400);
        // It is a jump: Back returns to where it was called.
        w->command("nav.back")->trigger();
        QCOMPARE(line(one), 100);
        w->command("nav.back")->trigger();
        QCOMPARE(w->activeEditor(), two);
    }

    void mouseButtons()
    {
        closeAll();
        EditorChild *e = document(600);
        e->editor()->send(SCI_GOTOLINE, 300);
        settle();
        QTest::mouseClick(e->editor()->viewport(), Qt::BackButton);
        QCOMPARE(line(e), 0);
        QTest::mouseClick(e->editor()->viewport(), Qt::ForwardButton);
        QCOMPARE(line(e), 300);
        // The second of two fast clicks arrives as a double click.
        QTest::mouseDClick(e->editor()->viewport(), Qt::BackButton);
        QCOMPARE(line(e), 0);
    }

    // Deleting the text between two edits brings them onto one place: Go to
    // Last Edit still gets past them to the older ones.
    void lastEditPassesOverMergedPlaces()
    {
        Nav::History h;
        QObject doc;
        auto at = [&doc](int line) { return Nav::Location{&doc, qint64(line) * 10, line}; };
        h.edited(at(10));
        h.edited(at(100));
        h.edited(at(200));
        // Lines 101..199 go: the edits of line 100 and 200 are neighbours now.
        h.textChanged(&doc, 1010, 101, 990, -99, false);
        const Nav::Location latest = h.lastEdit({});
        const Nav::Location before = h.lastEdit(latest);
        QCOMPARE(before.line, qint64(10));
        QVERIFY(Nav::History::nearby(h.lastEdit(before), latest));
    }

    // From a window without a place of its own (a Diff window): back goes
    // to the latest place, not past it.
    void backFromNowhereGoesToTheLatestPlace()
    {
        Nav::History h;
        QObject doc;
        h.jump({&doc, 0, 0}, {&doc, 1000, 100});
        QVERIFY(h.canGoBack({}));
        QCOMPARE(h.back({}).line, qint64(100));
        QCOMPARE(h.back({&doc, 1000, 100}).line, qint64(0));
    }

    // An Undo back to the saved state moves the caret far away: Navigate
    // Backward returns to where it was.
    void undoToTheSavedStateIsAJump()
    {
        closeAll();
        EditorChild *e = document(300);
        ScintillaEditBase *sci = e->editor();
        sci->send(SCI_GOTOLINE, 10);
        settle();
        sci->send(SCI_INSERTTEXT, sci->send(SCI_GETCURRENTPOS), reinterpret_cast<sptr_t>("x"));
        settle();
        sci->send(SCI_GOTOLINE, 250);
        settle();
        sci->send(SCI_UNDO);
        settle();
        QVERIFY(!e->isModified());
        QVERIFY(line(e) < 20);
        w->command("nav.back")->trigger();
        QCOMPARE(line(e), 250);
    }

    // Find Results, Output: the window switch and the jump in the new
    // window are one step back.
    void openAtIsOneStep()
    {
        closeAll();
        // "Passed through" is a matter of time: a short one here, and the
        // places before are each stayed on for longer than that.
        w->navHistory()->setTransitMs(60);
        EditorChild *one = document(300);
        one->editor()->send(SCI_GOTOLINE, 120);
        settle();
        QTest::qWait(90);
        EditorChild *two = document(300);
        QTest::qWait(90);
        w->findChild<QMdiArea *>()->setActiveSubWindow(one);
        settle();
        QTest::qWait(90);
        const int before = int(w->navHistory()->entries().size());
        // What a click on a hit does: activate the window, select the hit.
        w->findChild<QMdiArea *>()->setActiveSubWindow(two);
        two->editor()->send(SCI_GOTOLINE, 222);
        settle();
        QCOMPARE(int(w->navHistory()->entries().size()), before + 1);
        w->navHistory()->setTransitMs(0);
        w->command("nav.back")->trigger();
        QCOMPARE(w->activeEditor(), one);
        QCOMPARE(line(one), 120);
    }
};

QTEST_MAIN(TstNav)
#include "tst_nav.moc"
