#include "testconfig.h"

#include "app/DocumentTabBar.h"
#include "app/MainWindow.h"
#include "features/FindResultsPane.h"
#include "diff/DiffWindow.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "session/SessionManager.h"
#include "session/SessionStore.h"
#include "settings/Settings.h"
#include "prefs/Registry.h"
#include "editor/TextFile.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QSettings>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTest>
#include <QElapsedTimer>
#include <QPushButton>
#include <QStatusBar>
#include <QSysInfo>
#include <QTimer>
#include <QMessageBox>
#include <QAbstractButton>
#include <QApplication>
#include <QPointer>

// Session restore (docs/session-restore.md).
class TstSession : public QObject {
    Q_OBJECT

    QTemporaryDir m_files;

    QString writeFile(const QString &name, const QByteArray &bytes)
    {
        const QString path = m_files.filePath(name);
        QFile f(path);
        f.open(QIODevice::WriteOnly);
        f.write(bytes);
        return path;
    }
    static QMdiArea *mdi(MainWindow *w) { return w->findChild<QMdiArea *>(); }
    static void closeAll(MainWindow *w)
    {
        for (EditorChild *e : w->editors())
            e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }
    static SessionManager *session(MainWindow *w) { return w->findChild<SessionManager *>(); }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        QVERIFY(m_files.isValid());
    }

    void init()
    {
        QDir(SessionStore::root()).removeRecursively();
    }

    void roundTrip()
    {
        QByteArray cpp;
        for (int i = 0; i < 200; ++i)
            cpp += "int f" + QByteArray::number(i) + "() {\n    return " + QByteArray::number(i) + ";\n}\n";
        const QString a = writeFile("a.cpp", cpp);
        const QString b = writeFile("b.txt", "one\ntwo\nthree\nfour\n");

        auto *w = new MainWindow;
        w->resize(1200, 800);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        w->openFiles({a, b});
        EditorChild *ea = w->findEditor(a);
        EditorChild *eb = w->findEditor(b);
        QVERIFY(ea && eb);
        ea->showNormal();
        eb->showNormal();
        ea->setGeometry(10, 20, 600, 400);
        eb->setGeometry(300, 200, 500, 300);
        ScintillaEditBase *sa = ea->editor();
        sa->send(SCI_SETZOOM, 3);
        sa->send(SCI_SETSELECTION, 120, 100);
        sa->send(SCI_MARKERADD, 5, EditorCommands::kBookmarkMarker);
        sa->send(SCI_MARKERADD, 9, EditorCommands::kNumberedBookmarkFirst + 3);
        sa->send(SCI_COLOURISE, 0, -1);
        sa->send(SCI_FOLDLINE, 0, SC_FOLDACTION_CONTRACT);
        sa->send(SCI_SETFIRSTVISIBLELINE, 40);
        ea->setMinimapVisible(true);
        EditorChild::ViewOptions vo = ea->viewOptions();
        vo.whitespace = true;
        ea->setViewOptions(vo);
        ea->split(Qt::Vertical);
        eb->setReadOnly(true);
        // Multiple selections in b.
        eb->editor()->send(SCI_SETSELECTION, 1, 0);
        eb->editor()->send(SCI_ADDSELECTION, 6, 4);
        // A diff of the two files.
        QString error;
        DiffWindow *d = w->openDiff(DiffWindow::fromEditor(eb), DiffWindow::fromFile(a, &error));
        QVERIFY(d);
        d->showNormal();
        d->setGeometry(50, 60, 400, 300);
        mdi(w)->setActiveSubWindow(eb);
        const QString selA = QString::number(sa->send(SCI_GETSELECTIONSTART)) + "," + QString::number(sa->send(SCI_GETCURRENTPOS));
        const sptr_t firstA = sa->send(SCI_DOCLINEFROMVISIBLE, sa->send(SCI_GETFIRSTVISIBLELINE));

        QVERIFY(session(w)->save());
        QVERIFY(QFile::exists(SessionStore::dir("default") + "/session.json"));
        closeAll(w);

        // A new window restores it.
        auto *w2 = new MainWindow;
        w2->resize(1200, 800);
        w2->show();
        QVERIFY(QTest::qWaitForWindowExposed(w2));
        QCOMPARE(w2->restoreSession(), 2);
        EditorChild *ra = w2->findEditor(a);
        EditorChild *rb = w2->findEditor(b);
        QVERIFY(ra && rb);
        QCOMPARE(ra->geometry(), QRect(10, 20, 600, 400));
        QCOMPARE(rb->geometry(), QRect(300, 200, 500, 300));
        QCOMPARE(mdi(w2)->currentSubWindow(), static_cast<QMdiSubWindow *>(rb));
        QVERIFY(ra->minimapVisible());
        QVERIFY(!rb->minimapVisible());
        QVERIFY(ra->viewOptions().whitespace);
        QVERIFY(ra->isSplit());
        QVERIFY(rb->isReadOnly());
        ScintillaEditBase *ra0 = ra->views().first();
        QCOMPARE(ra0->send(SCI_GETZOOM), sptr_t(3));
        QCOMPARE(QString::number(ra0->send(SCI_GETSELECTIONSTART)) + "," + QString::number(ra0->send(SCI_GETCURRENTPOS)), selA);
        QCOMPARE(ra0->send(SCI_DOCLINEFROMVISIBLE, ra0->send(SCI_GETFIRSTVISIBLELINE)), firstA);
        QCOMPARE(ra0->send(SCI_MARKERNEXT, 0, 1 << EditorCommands::kBookmarkMarker), sptr_t(5));
        QCOMPARE(ra0->send(SCI_MARKERNEXT, 0, 1 << (EditorCommands::kNumberedBookmarkFirst + 3)), sptr_t(9));
        QVERIFY(!ra0->send(SCI_GETFOLDEXPANDED, 0));
        QVERIFY(ra0->send(SCI_GETFOLDEXPANDED, 3));
        QCOMPARE(rb->editor()->send(SCI_GETSELECTIONS), sptr_t(2));
        // The diff window came back, recomputed, with its geometry.
        DiffWindow *rd = w2->findChild<DiffWindow *>();
        QVERIFY(rd);
        QCOMPARE(rd->geometry(), QRect(50, 60, 400, 300));
        QVERIFY(rd->changeCount() > 0);
        QCOMPARE(rd->source(0).editor.data(), rb);
        closeAll(w2);
    }

    void maximizedAndTabs()
    {
        const QString a = writeFile("m1.txt", "1\n");
        const QString b = writeFile("m2.txt", "2\n");
        const QString c = writeFile("m3.txt", "3\n");
        auto *w = new MainWindow;
        w->show();
        w->openFiles({a, b, c});
        auto *tabs = w->findChild<DocumentTabBar *>();
        tabs->moveTab(2, 0);   // m3 first
        mdi(w)->setActiveSubWindow(w->findEditor(b));
        w->findEditor(b)->showMaximized();
        QVERIFY(session(w)->save());
        closeAll(w);

        auto *w2 = new MainWindow;
        w2->show();
        QCOMPARE(w2->restoreSession(), 3);
        auto *tabs2 = w2->findChild<DocumentTabBar *>();
        QCOMPARE(tabs2->editorAt(0), static_cast<QMdiSubWindow *>(w2->findEditor(c)));
        QCOMPARE(mdi(w2)->currentSubWindow(), static_cast<QMdiSubWindow *>(w2->findEditor(b)));
        QVERIFY(w2->findEditor(b)->isMaximized());
        closeAll(w2);
    }

    void corruptFallsBackToBackup()
    {
        const QString a = writeFile("c1.txt", "x\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        QVERIFY(session(w)->save());
        QVERIFY(session(w)->save());   // second save: the first becomes .bak
        closeAll(w);
        const QString json = SessionStore::dir("default") + "/session.json";
        QVERIFY(QFile::exists(json + ".bak"));
        QFile f(json);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ not json");
        f.close();
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);
        QVERIFY(w2->findEditor(a));
        closeAll(w2);
    }

    // session.json names files in the session's folder: nothing it says
    // leads out of there, neither for reading nor for writing.
    void namesStayInTheSessionFolder()
    {
        QVERIFY(SessionStore::isFileName("3f2a-1.txt"));
        for (const char *bad : {"", "../x.txt", "..", "a/b.txt", "a\\b.txt", "C:x.txt", ".hidden", "a..b"})
            QVERIFY2(!SessionStore::isFileName(bad), bad);
        const QString secret = SessionStore::root() + "/secret.txt";
        QDir().mkpath(SessionStore::dir("default") + "/buffers");
        {
            QFile f(secret);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("secret");
        }
        bool ok = true;
        QVERIFY(SessionStore::readBuffer("default", "../../secret.txt", &ok).isEmpty());
        QVERIFY(!ok);
        QString error;
        QVERIFY(!SessionStore::writeBuffer("default", "../../secret.txt", "changed", &error));
        QVERIFY(!error.isEmpty());

        // A window id from the file that is no file name: a new one is made,
        // so the buffers of the next save stay where they belong.
        auto *w = new MainWindow;
        EditorChild *n = w->newDocument();
        n->editor()->sends(SCI_REPLACESEL, 0, "text");
        QVERIFY(session(w)->save());
        closeAll(w);
        const QString json = SessionStore::dir("default") + "/session.json";
        QFile f(json);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray bytes = f.readAll();
        f.close();
        const QByteArray id = QJsonDocument::fromJson(bytes).object().value("windows").toArray().at(0).toObject().value("id").toString().toUtf8();
        QVERIFY(!id.isEmpty());
        bytes.replace('"' + id + '"', "\"../../../out\"");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(bytes);
        f.close();
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);
        QVERIFY(SessionStore::isFileName(SessionManager::windowId(mdi(w2)->subWindowList().first())));
        w2->editors().first()->editor()->sends(SCI_REPLACESEL, 0, "more");
        QVERIFY(session(w2)->save());
        QVERIFY(QDir(SessionStore::root()).entryList(QDir::Files) == QStringList{"secret.txt"});
        QFile s2(secret);
        QVERIFY(s2.open(QIODevice::ReadOnly));
        QCOMPARE(s2.readAll(), QByteArray("secret"));
        closeAll(w2);
    }

    void migrationFromIni()
    {
        // Version 0: open files in pnqt.ini.
        const QString a = writeFile("v0.txt", "old\n");
        QSettings &ini = Settings::ini();
        ini.setValue("session/files", QStringList{a});
        ini.setValue("session/active", a);
        auto *w = new MainWindow;
        QCOMPARE(w->restoreSession(), 1);
        QVERIFY(w->findEditor(a));
        ini.remove("session");
        closeAll(w);
    }

    void unsavedBuffers()
    {
        // A UTF-16 LE file with CRLF, edited; a new document; NUL bytes.
        QByteArray utf16("\xff\xfe", 2);
        for (char c : QByteArray("line one\r\nline two\r\n"))
            utf16 += QByteArray(1, c) + QByteArray(1, '\0');
        const QString a = writeFile("u16.txt", utf16);
        auto *w = new MainWindow;
        w->openFiles({a});
        EditorChild *ea = w->findEditor(a);
        QVERIFY(ea);
        QCOMPARE(ea->encoding(), TextFile::Encoding::Utf16LE);
        ea->editor()->send(SCI_DOCUMENTEND);
        ea->editor()->sends(SCI_REPLACESEL, 0, "line three\r\n");
        QVERIFY(ea->isModified());
        const QByteArray editedA = EditorCommands::text(ea->editor());
        EditorChild *n = w->newDocument();
        const QByteArray withNul("hello\0world\n", 12);
        n->editor()->send(SCI_ADDTEXT, withNul.size(), reinterpret_cast<sptr_t>(withNul.constData()));
        const int number = n->untitledNumber();
        QVERIFY(session(w)->save());
        QVERIFY(QDir(SessionStore::dir("default") + "/buffers").count() >= 4);
        closeAll(w);

        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 2);
        QCOMPARE(session(w2)->restoredUnsaved(), 2);
        EditorChild *ra = w2->findEditor(a);
        QVERIFY(ra);
        QVERIFY(ra->isModified());
        QCOMPARE(EditorCommands::text(ra->editor()), editedA);
        QCOMPARE(ra->encoding(), TextFile::Encoding::Utf16LE);
        QCOMPARE(ra->eol(), TextFile::Eol::CrLf);
        // Undo goes back to the file as on disk.
        ra->editor()->send(SCI_UNDO);
        QVERIFY(!ra->isModified());
        EditorChild *rn = nullptr;
        for (EditorChild *e : w2->editors())
            if (e->isUntitled())
                rn = e;
        QVERIFY(rn);
        QCOMPARE(rn->untitledNumber(), number);
        QCOMPARE(EditorCommands::text(rn->editor()), withNul);
        QVERIFY(rn->isModified());
        // Saved and closed buffers disappear with the next session save.
        ra->editor()->send(SCI_REDO);
        QString error;
        QVERIFY(ra->saveTo(a, &error));
        rn->editor()->send(SCI_SETSAVEPOINT);
        rn->close();
        QVERIFY(session(w2)->save());
        QCOMPARE(QDir(SessionStore::dir("default") + "/buffers").entryList(QDir::Files).size(), 0);
        closeAll(w2);
    }

    void undoHistory()
    {
        Prefs::Registry::instance().setValue("general.storeUndo", true);
        const QString a = writeFile("undo.txt", "base\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        ScintillaEditBase *sci = w->findEditor(a)->editor();
        sci->send(SCI_DOCUMENTEND);
        for (const char *t : {"one\n", "two\n", "three\n"}) {
            sci->sends(SCI_REPLACESEL, 0, t);
            sci->send(SCI_SETSAVEPOINT);   // separate steps
            sci->send(SCI_BEGINUNDOACTION);
            sci->send(SCI_ENDUNDOACTION);
        }
        sci->sends(SCI_REPLACESEL, 0, "four\n");
        QVERIFY(session(w)->save());
        closeAll(w);
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);
        ScintillaEditBase *r = w2->findEditor(a)->editor();
        QCOMPARE(EditorCommands::text(r), QByteArray("base\none\ntwo\nthree\nfour\n"));
        QVERIFY(w2->findEditor(a)->isModified());
        r->send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(r), QByteArray("base\none\ntwo\nthree\n"));
        QVERIFY(!w2->findEditor(a)->isModified());   // the save point came back too
        r->send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(r), QByteArray("base\none\ntwo\n"));
        Prefs::Registry::instance().reset("general.storeUndo");
        closeAll(w2);
    }

    void hotExitAsksNothing()
    {
        const QString a = writeFile("hot.txt", "x\n");
        auto *w = new MainWindow;
        w->show();
        w->openFiles({a});
        w->findEditor(a)->editor()->sends(SCI_APPENDTEXT, 2, "y\n");
        w->newDocument()->editor()->sends(SCI_SETTEXT, 0, "new text");
        bool asked = false;
        QTimer watch;
        QObject::connect(&watch, &QTimer::timeout, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                asked = true;
                box->reject();
            }
        });
        watch.start(50);
        QVERIFY(w->close());
        QVERIFY(!asked);
        delete w;
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 2);
        QCOMPARE(session(w2)->restoredUnsaved(), 2);
        closeAll(w2);
    }

    void exitDiscard()
    {
        const QString a = writeFile("discard.txt", "disk\n");
        auto *w = new MainWindow;
        w->show();
        w->openFiles({a});
        w->findEditor(a)->editor()->sends(SCI_SETTEXT, 0, "edited\n");
        w->newDocument()->editor()->sends(SCI_SETTEXT, 0, "scratch");
        QTimer::singleShot(100, [] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                box->button(QMessageBox::Discard)->click();
        });
        QPointer<MainWindow> guard(w);
        w->command("file.exit.discard")->trigger();
        QVERIFY(!w->isVisible());
        delete w;
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);   // the new document is gone
        EditorChild *ra = w2->findEditor(a);
        QVERIFY(ra && !ra->isModified());
        QCOMPARE(EditorCommands::text(ra->editor()), QByteArray("disk\n"));
        closeAll(w2);
    }

    void autosaveOnlyWhenChanged()
    {
        const QString a = writeFile("auto.txt", "a\n");
        auto *w = new MainWindow;
        w->restoreSession();   // takes the lock, starts autosaving
        w->openFiles({a});
        SessionManager *sm = session(w);
        sm->autosave();
        sm->waitForWriter();
        const int first = sm->autosaveCount();
        QVERIFY(first >= 1);
        sm->autosave();   // nothing changed: no write
        sm->waitForWriter();
        QCOMPARE(sm->autosaveCount(), first);
        w->findEditor(a)->editor()->sends(SCI_APPENDTEXT, 2, "b\n");
        sm->autosave();
        sm->waitForWriter();
        QCOMPARE(sm->autosaveCount(), first + 1);
        QCOMPARE(QDir(SessionStore::dir("default") + "/buffers").entryList(QDir::Files).size(), 1);
        closeAll(w);
    }

    void crashRecovery()
    {
        const QString a = writeFile("crash.txt", "saved\n");
        auto *w = new MainWindow;
        w->restoreSession();
        w->openFiles({a});
        w->findEditor(a)->editor()->sends(SCI_SETTEXT, 0, "typed before the crash\n");
        session(w)->autosave();
        session(w)->waitForWriter();
        closeAll(w);   // no clean exit: the lock stays
        // As if another process had held it and died.
        QFile lock(SessionStore::dir("default") + "/session.lock");
        QVERIFY(lock.open(QIODevice::WriteOnly));
        lock.write("4194300\n" + QSysInfo::machineHostName().toUtf8() + "\n");
        lock.close();
        QCOMPARE(SessionStore::lockState("default"), SessionStore::Lock::Stale);
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);
        QVERIFY(session(w2)->recoveredAfterCrash());
        QVERIFY(w2->statusBar()->currentMessage().contains("Recovered 1"));
        QCOMPARE(EditorCommands::text(w2->findEditor(a)->editor()), QByteArray("typed before the crash\n"));
        // A clean exit removes the lock.
        w2->show();
        QVERIFY(w2->close());
        QCOMPARE(SessionStore::lockState("default"), SessionStore::Lock::Free);
        QVERIFY(!QFile::exists(SessionStore::dir("default") + "/session.lock"));
        delete w2;
    }

    void heldByAnotherInstance()
    {
        const QString a = writeFile("held.txt", "x\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        QVERIFY(session(w)->save());
        closeAll(w);
#ifndef Q_OS_WIN
        // PID 1 always runs.
        QFile lock(SessionStore::dir("default") + "/session.lock");
        QVERIFY(lock.open(QIODevice::WriteOnly));
        lock.write("1\n" + QSysInfo::machineHostName().toUtf8() + "\n");
        lock.close();
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 0);
        QVERIFY(session(w2)->name().isEmpty());
        closeAll(w2);
        QFile::remove(SessionStore::dir("default") + "/session.lock");
#endif
    }

    void largeBuffersOnlyOnQuit()
    {
        Prefs::Registry::instance().setValue("general.maxBufferMB", 1);
        auto *w = new MainWindow;
        w->restoreSession();
        EditorChild *big = w->newDocument();
        const QByteArray text(1536 * 1024, 'x');
        big->editor()->send(SCI_ADDTEXT, text.size(), reinterpret_cast<sptr_t>(text.constData()));
        session(w)->autosave();
        session(w)->waitForWriter();
        QCOMPARE(QDir(SessionStore::dir("default") + "/buffers").entryList(QDir::Files).size(), 0);
        QVERIFY(w->statusBar()->currentMessage().contains("only when quitting"));
        QVERIFY(session(w)->save());   // as when quitting
        QCOMPARE(QDir(SessionStore::dir("default") + "/buffers").entryList(QDir::Files).size(), 1);
        Prefs::Registry::instance().reset("general.maxBufferMB");
        closeAll(w);
    }

    void lazyLoading()
    {
        QStringList files;
        for (int i = 0; i < 50; ++i)
            files << writeFile(QString("lazy%1.txt").arg(i), QByteArray("file ") + QByteArray::number(i) + "\n");
        auto *w = new MainWindow;
        w->openFiles(files);
        mdi(w)->currentSubWindow()->showMaximized();
        QVERIFY(session(w)->save());
        closeAll(w);

        auto *w2 = new MainWindow;
        w2->show();
        QElapsedTimer timer;
        timer.start();
        QCOMPARE(w2->restoreSession(), 50);
        const qint64 ms = timer.elapsed();
        auto countPending = [&] {
            int n = 0;
            for (QMdiSubWindow *sub : mdi(w2)->subWindowList())
                if (auto *e = qobject_cast<EditorChild *>(sub); e && e->isPending())
                    ++n;
            return n;
        };
        const int pending = countPending();
        qInfo() << "restored 50 documents in" << ms << "ms," << pending << "still pending";
        QVERIFY(pending >= 45);
        QVERIFY(session(w2)->save());   // saving does not load them
        QCOMPARE(countPending(), pending);
        EditorChild *e = w2->findEditor(files.at(3));
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("file 3\n"));
        QVERIFY(!e->isPending());
        closeAll(w2);
    }

    void namedSessions()
    {
        const QString a = writeFile("named-a.txt", "a\n");
        const QString b = writeFile("named-b.txt", "b\n");
        auto *w = new MainWindow;
        w->restoreSession();
        w->openFiles({a});
        EditorChild *untitled = w->newDocument();
        untitled->editor()->sends(SCI_SETTEXT, 0, "kept in work\n");
        SessionManager *sm = session(w);
        QString error;
        QVERIFY2(sm->saveAs("work", &error), qPrintable(error));
        QCOMPARE(sm->name(), QString("work"));
        QVERIFY(SessionStore::exists("work"));
        QCOMPARE(SessionStore::lockState("default"), SessionStore::Lock::Free);
        QVERIFY(!sm->saveAs("../x", &error));
        // Saving fails: still "work", still locked, "broken" untouched.
        QVERIFY(QDir().mkpath(SessionStore::dir("broken") + "/session.json"));
        QVERIFY(!sm->saveAs("broken", &error));
        QCOMPARE(sm->name(), QString("work"));
        QCOMPARE(SessionStore::lockState("broken"), SessionStore::Lock::Free);
        QVERIFY(QFileInfo::exists(SessionStore::dir("broken")));
        QVERIFY(!QFileInfo::exists(SessionStore::dir("broken") + "/session.lock"));
        QVERIFY(QFileInfo::exists(SessionStore::dir("work") + "/session.lock"));
        QVERIFY(QDir(SessionStore::dir("broken")).removeRecursively());

        // Close Session: all windows go without asking, no session after.
        QVERIFY(w->command("file.session.close")->isEnabled());
        QVERIFY2(sm->close(&error), qPrintable(error));
        QVERIFY(sm->name().isEmpty());
        QCOMPARE(mdi(w)->subWindowList().size(), 0);
        QVERIFY(!w->command("file.session.close")->isEnabled());
        QVERIFY(!w->command("file.session.close")->toolTip().isEmpty());

        // Another session, then back to work.
        w->openFiles({b});
        QVERIFY(sm->saveAs("other", &error));
        QVERIFY2(sm->open("work", &error), qPrintable(error));
        QCOMPARE(sm->name(), QString("work"));
        QVERIFY(w->findEditor(a));
        QVERIFY(!w->findEditor(b));
        bool found = false;
        for (QMdiSubWindow *sub : mdi(w)->subWindowList())
            if (auto *e = qobject_cast<EditorChild *>(sub); e && e->isUntitled())
                found = EditorCommands::text(e->editor()) == "kept in work\n";
        QVERIFY(found);
        QCOMPARE(SessionManager::recent().first(), QString("work"));
        QVERIFY(SessionManager::recent().contains("other"));
        QVERIFY(!sm->open("does not exist", &error));
        // The sessions menu lists them.
        w->updateSessionsMenu();
        closeAll(w);
    }

    void findResultsRestored()
    {
        Prefs::Registry::instance().setValue("general.restoreFindResults", true);
        auto *w = new MainWindow;
        FindResultsPane *pane = w->findResultsPane();
        QJsonObject saved{{"find", "needle"}, {"base", "/tmp"}, {"status", "2 matches"},
                          {"matches", QJsonArray{QJsonObject{{"file", "/tmp/x.c"}, {"line", 3}, {"text", "a needle"},
                                                             {"ranges", QJsonArray{QJsonArray{2, 8}}}}}}};
        pane->restoreResults(saved);
        QCOMPARE(pane->model()->rowCount(), 1);
        QVERIFY(session(w)->save());
        closeAll(w);
        auto *w2 = new MainWindow;
        w2->restoreSession();
        QCOMPARE(w2->findResultsPane()->model()->rowCount(), 1);
        QCOMPARE(w2->findResultsPane()->model()->match(0).line, 3);
        QCOMPARE(w2->findResultsPane()->statusText(), QString("2 matches"));
        Prefs::Registry::instance().reset("general.restoreFindResults");
        closeAll(w2);
    }

    static QPushButton *infoButton(EditorChild *e, const QString &text)
    {
        if (!e->infoBar())
            return nullptr;
        for (QPushButton *b : e->infoBar()->findChildren<QPushButton *>())
            if (b->text() == text)
                return b;
        return nullptr;
    }

    void changedOnDisk()
    {
        const QString a = writeFile("conflict.txt", "original\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        w->findEditor(a)->editor()->sends(SCI_SETTEXT, 0, "mine\n");
        QVERIFY(session(w)->save());
        closeAll(w);
        writeFile("conflict.txt", "theirs\n");   // changed while PN-Qt was closed

        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);
        EditorChild *e = w2->findEditor(a);
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("mine\n"));
        QVERIFY(e->infoBarVisible());
        QVERIFY(e->infoBarText().contains("changed on disk"));
        QVERIFY(e->property("pnqtDiskWarning").toBool());
        auto *tabs = w2->findChild<DocumentTabBar *>();
        QVERIFY(!tabs->tabIcon(tabs->indexOf(e)).isNull());
        // Compare opens a Diff Result of mine vs disk.
        infoButton(e, "Compare")->click();
        DiffWindow *d = w2->findChild<DiffWindow *>();
        QVERIFY(d);
        QVERIFY(d->changeCount() > 0);
        // Load Disk Version: the file's text, unmodified; undo brings mine back.
        infoButton(e, "Load Disk Version")->click();
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("theirs\n"));
        QVERIFY(!e->isModified());
        QVERIFY(!e->infoBarVisible());
        QVERIFY(!e->property("pnqtDiskWarning").toBool());
        e->editor()->send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("mine\n"));
        closeAll(w2);

        // Keep Mine: the bar goes, the text stays.
        writeFile("conflict.txt", "theirs again\n");
        auto *w3 = new MainWindow;
        w3->openFiles({a});
        w3->findEditor(a)->editor()->sends(SCI_SETTEXT, 0, "mine 2\n");
        QVERIFY(session(w3)->save());
        closeAll(w3);
        writeFile("conflict.txt", "theirs 3\n");
        auto *w4 = new MainWindow;
        w4->restoreSession();
        EditorChild *e4 = w4->findEditor(a);
        QVERIFY(e4->infoBarVisible());
        infoButton(e4, "Keep Mine")->click();
        QVERIFY(!e4->infoBarVisible());
        QCOMPARE(EditorCommands::text(e4->editor()), QByteArray("mine 2\n"));
        QCOMPARE(e4->diskState().sha1, EditorChild::diskStateOf(a).sha1);
        closeAll(w4);
    }

    void unchangedOnDiskNoBar()
    {
        const QString a = writeFile("same.txt", "same\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        w->findEditor(a)->editor()->sends(SCI_SETTEXT, 0, "edit\n");
        QVERIFY(session(w)->save());
        closeAll(w);
        auto *w2 = new MainWindow;
        w2->restoreSession();
        QVERIFY(!w2->findEditor(a)->infoBarVisible());
        closeAll(w2);
    }

    void missingFilePlaceholder()
    {
        const QString a = writeFile("gone.txt", "bye\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        w->findEditor(a)->editor()->send(SCI_SETZOOM, 2);
        QVERIFY(session(w)->save());
        closeAll(w);
        QFile::rename(a, a + ".away");
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);
        EditorChild *e = w2->findEditor(a);
        QVERIFY(e);
        QVERIFY(e->isMissing());
        QVERIFY(e->windowTitle().contains("not found"));
        QVERIFY(e->infoBarText().contains("File not found"));
        QVERIFY(infoButton(e, "Locate..."));
        // The placeholder keeps its state across sessions.
        QVERIFY(session(w2)->save());
        // The file is back (a drive was mounted): activating loads it.
        QFile::rename(a + ".away", a);
        auto *other = w2->newDocument();
        QMdiArea *area = mdi(w2);
        area->setActiveSubWindow(other);
        area->setActiveSubWindow(e);
        QVERIFY(!e->isMissing());
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("bye\n"));
        QCOMPARE(e->editor()->send(SCI_GETZOOM), sptr_t(2));
        QVERIFY(!e->isReadOnly());
        QVERIFY(!e->infoBarVisible());
        closeAll(w2);
        // Options: leave missing files out.
        QFile::rename(a, a + ".away");
        Prefs::Registry::instance().setValue("general.missingFiles", "drop");
        auto *w3 = new MainWindow;
        QCOMPARE(w3->restoreSession(), 0);
        Prefs::Registry::instance().reset("general.missingFiles");
        closeAll(w3);
    }

    void missingFileWithUnsavedText()
    {
        const QString a = writeFile("deleted.txt", "on disk\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        w->findEditor(a)->editor()->sends(SCI_SETTEXT, 0, "unsaved\n");
        QVERIFY(session(w)->save());
        closeAll(w);
        QFile::remove(a);
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 1);
        EditorChild *e = w2->findEditor(a);
        QVERIFY(e && !e->isMissing());
        QVERIFY(e->isModified());
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("unsaved\n"));
        QVERIFY(e->infoBarText().contains("no longer exists"));
        infoButton(e, "Save")->click();
        QVERIFY(QFile::exists(a));
        QVERIFY(!e->infoBarVisible());
        closeAll(w2);
    }
};

QTEST_MAIN(TstSession)
#include "tst_session.moc"
