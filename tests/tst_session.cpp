#include "testconfig.h"

#include "app/DocumentTabBar.h"
#include "app/MainWindow.h"
#include "diff/DiffWindow.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "session/SessionManager.h"
#include "session/SessionStore.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QSettings>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTest>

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

    void missingFileSkipped()
    {
        const QString a = writeFile("gone.txt", "bye\n");
        auto *w = new MainWindow;
        w->openFiles({a});
        QVERIFY(session(w)->save());
        closeAll(w);
        QFile::remove(a);
        auto *w2 = new MainWindow;
        QCOMPARE(w2->restoreSession(), 0);
        closeAll(w2);
    }
};

QTEST_MAIN(TstSession)
#include "tst_session.moc"
