#include "diff/DiffWindow.h"
#include "editor/EditorCommands.h"
#include "editor/EditorView.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <QFile>
#include <QLabel>
#include <QTemporaryDir>
#include <QTest>

namespace {

QByteArray text(EditorView *v)
{
    return EditorCommands::text(v);
}

bool hasMarker(EditorView *v, int line, int marker)
{
    return v->send(SCI_MARKERGET, line) & (1 << marker);
}

} // namespace

class TstDiffWindow : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        qputenv("PNQT_CONFIG_DIR", QByteArray(QDir::tempPath().toUtf8() + "/pnqt-tst-diffwindow"));
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
    }

    void coloursAndAlignment()
    {
        DiffWindow w(DiffWindow::fromText("old", "one\ntwo\nthree\nfour\n"),
                     DiffWindow::fromText("new", "one\n2\nthree\nfour\nfive\n"));
        QCOMPARE(w.changeCount(), 2);
        QCOMPARE(w.summary(), QString("2 changes: +2 −1"));
        EditorView *l = w.view(DiffWindow::Left), *r = w.view(DiffWindow::Right);
        QVERIFY(hasMarker(l, 1, 22) && hasMarker(r, 1, 22));   // changed: both sides
        QVERIFY(hasMarker(r, 4, 20));                          // added: right
        QVERIFY(!hasMarker(l, 0, 22));
        // Inline change: the whole word "two" / "2".
        QVERIFY(l->send(SCI_INDICATORVALUEAT, 9, l->send(SCI_POSITIONFROMLINE, 1)));
        QVERIFY(!l->send(SCI_INDICATORVALUEAT, 9, 0));
        // Spacer for "five" below "four" on the left: one annotation line.
        QCOMPARE(int(l->send(SCI_ANNOTATIONGETLINES, 3)), 1);
        QCOMPARE(w.windowTitle(), QString("Diff: old ⇄ new"));
        QVERIFY(w.unifiedDiff().contains("-two\n+2\n"));
    }

    void navigateAndCopy()
    {
        DiffWindow w(DiffWindow::fromText("a", "1\n2\nx\n4\n5\n6\n7\n"), DiffWindow::fromText("b", "1\n2\n3\n4\n5\n6\n7\n8"));
        EditorView *l = w.view(DiffWindow::Left), *r = w.view(DiffWindow::Right);
        QCOMPARE(w.changeCount(), 2);
        QCOMPARE(w.currentChange(), -1);
        QString reason;
        QVERIFY(!w.canCopyTo(DiffWindow::Left, &reason));
        QVERIFY(reason.contains("caret"));
        w.nextChange();
        QCOMPARE(w.currentChange(), 0);
        w.nextChange();
        QCOMPARE(w.currentChange(), 1);   // "8": only on the right
        w.nextChange();
        QCOMPARE(w.currentChange(), 0);   // wraps
        w.previousChange();
        QCOMPARE(w.currentChange(), 1);

        // Copy "8" to the left: the left had no final line break.
        w.copyChangeTo(DiffWindow::Left);
        QCOMPARE(text(l), QByteArray("1\n2\nx\n4\n5\n6\n7\n8"));
        QCOMPARE(w.changeCount(), 1);
        w.goToChange(0);
        w.copyChangeTo(DiffWindow::Right);   // "x" replaces "3"
        QCOMPARE(text(r), QByteArray("1\n2\nx\n4\n5\n6\n7\n8"));
        QCOMPARE(w.changeCount(), 0);
        QCOMPARE(w.summary(), QString("The documents are identical"));
        // One undo step each.
        r->send(SCI_UNDO);
        QCOMPARE(text(r), QByteArray("1\n2\n3\n4\n5\n6\n7\n8"));
        w.recompare();
        QCOMPARE(w.changeCount(), 1);

        // Removing trailing lines keeps "no final line break".
        DiffWindow t(DiffWindow::fromText("a", "a\nb"), DiffWindow::fromText("b", "a\nb\nc"));
        t.goToChange(0);
        t.copyChangeTo(DiffWindow::Right);
        QCOMPARE(text(t.view(DiffWindow::Right)), QByteArray("a\nb"));
    }

    void options()
    {
        DiffWindow w(DiffWindow::fromText("a", "int  x = 1;\nFoo\n"), DiffWindow::fromText("b", "int x=1;\nfoo\n"));
        QCOMPARE(w.changeCount(), 1);
        w.setIgnoreWhitespace(true);
        QCOMPARE(w.removedLines(), 1);   // only Foo/foo left
        w.setIgnoreCase(true);
        QCOMPARE(w.changeCount(), 0);
        w.copyAllTo(DiffWindow::Left);
        QCOMPARE(text(w.view(DiffWindow::Left)), QByteArray("int x=1;\nfoo\n"));
    }

    void saveAndSwap()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("u16.txt");
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(TextFile::encode("a\r\nb\r\n", TextFile::Encoding::Utf16LE));
        }
        QString error;
        DiffWindow w(DiffWindow::fromFile(path, &error), DiffWindow::fromText("clipboard", "a\nB\n"));
        QVERIFY(error.isEmpty());
        QVERIFY(w.findChild<QLabel *>("diff.leftTitle")->text().contains("u16.txt"));
        QString reason;
        QVERIFY(!w.canSave(DiffWindow::Left, &reason));
        QVERIFY(reason.contains("No changes"));
        QVERIFY(!w.canSave(DiffWindow::Right, &reason));
        QVERIFY(reason.contains("no file"));
        w.goToChange(0);
        w.copyChangeTo(DiffWindow::Left);
        QVERIFY(w.isModified(DiffWindow::Left));
        QVERIFY(w.windowTitle().endsWith(" *"));
        QVERIFY(w.save(DiffWindow::Left, &error));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), TextFile::encode("a\r\nB\r\n", TextFile::Encoding::Utf16LE));   // encoding + CRLF kept
        QVERIFY(!w.isModified(DiffWindow::Left));

        w.swapSides();
        QCOMPARE(w.source(DiffWindow::Left).title, QString("clipboard"));
        QCOMPARE(w.windowTitle(), QString("Diff: clipboard ⇄ u16.txt"));
        QCOMPARE(w.changeCount(), 0);
    }
};

QTEST_MAIN(TstDiffWindow)
#include "tst_diffwindow.moc"
