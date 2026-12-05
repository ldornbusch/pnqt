#include "testconfig.h"
#include "diff/DiffWindow.h"
#include "diff/OverviewBar.h"
#include "editor/EditorCommands.h"
#include "editor/EditorView.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <QFile>
#include <QSettings>
#include <QGraphicsOpacityEffect>
#include <QSlider>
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
        Settings::ini().remove("diff");   // view mode / transparency from an earlier run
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
        // Overview bar: one mark per change, over the aligned rows.
        QCOMPARE(w.overviewBar()->rows(), 6);   // incl. the empty line after the last break
        QCOMPARE(int(w.overviewBar()->marks().size()), 2);
        QCOMPARE(w.overviewBar()->marks()[1].first, 4);
        emit w.overviewBar()->rowRequested(4);   // a click there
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

    void overlayView()
    {
        DiffWindow w(DiffWindow::fromText("old", "one\ntwo\nthree\n"), DiffWindow::fromText("new", "one\n2\nthree\nfour\n"));
        w.addTransparencyControl();
        w.resize(800, 500);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        EditorView *l = w.view(DiffWindow::Left), *r = w.view(DiffWindow::Right);
        auto *slider = w.findChild<QSlider *>("diff.transparency");
        QVERIFY(slider && !slider->isVisible());

        w.setViewMode(DiffWindow::ViewMode::Overlay);
        QVERIFY(w.findChild<QWidget *>("diff.overlay")->isVisible());
        QVERIFY(!w.findChild<QWidget *>("diff.splitter")->isVisible());
        QTRY_VERIFY(slider->isVisible());   // the toolbar lays out on the next pass
        // Same place, the right (active) side on top and transparent.
        QCOMPARE(l->mapTo(&w, QPoint()), r->mapTo(&w, QPoint()));
        QCOMPARE(w.topSide(), int(DiffWindow::Right));
        QVERIFY(qobject_cast<QGraphicsOpacityEffect *>(r->graphicsEffect()));
        QVERIFY(!l->graphicsEffect());
        QVERIFY(l->testAttribute(Qt::WA_TransparentForMouseEvents));
        QCOMPARE(l->focusPolicy(), Qt::NoFocus);
        // Changed row: red under green (no yellow marker), so they blend.
        QVERIFY(hasMarker(l, 1, 21) && !hasMarker(l, 1, 22));
        QVERIFY(hasMarker(r, 1, 20) && !hasMarker(r, 1, 22));
        QVERIFY(w.findChild<QLabel *>("diff.rightTitle")->text().contains("on top"));

        w.flipOverlay();
        QCOMPARE(w.topSide(), int(DiffWindow::Left));
        QCOMPARE(w.activeSide(), int(DiffWindow::Left));
        QVERIFY(l->graphicsEffect() && !r->graphicsEffect());
        QVERIFY(!l->testAttribute(Qt::WA_TransparentForMouseEvents));

        w.setTransparency(200);
        QCOMPARE(w.transparency(), 90);
        QCOMPARE(slider->value(), 90);
        slider->setValue(30);
        QCOMPARE(w.transparency(), 30);
        QCOMPARE(qobject_cast<QGraphicsOpacityEffect *>(l->graphicsEffect())->opacity(), 0.7);

        // F7 keeps the top side; copying works on it.
        w.nextChange();
        QCOMPARE(w.activeSide(), int(DiffWindow::Left));
        QCOMPARE(w.currentChange(), 0);

        // Swap while overlaid: stays overlaid, the same document on top.
        w.swapSides();
        QCOMPARE(w.viewMode(), DiffWindow::ViewMode::Overlay);
        QCOMPARE(w.source(w.topSide()).title, QString("old"));

        // Back to side by side: the views are in their panels again, opaque.
        w.setViewMode(DiffWindow::ViewMode::SideBySide);
        QVERIFY(w.findChild<QWidget *>("diff.splitter")->isVisible());
        QVERIFY(!l->graphicsEffect() && !r->graphicsEffect());
        QVERIFY(!l->testAttribute(Qt::WA_TransparentForMouseEvents) && !r->testAttribute(Qt::WA_TransparentForMouseEvents));
        QVERIFY(l->isVisible() && r->isVisible());
        QVERIFY(l->mapTo(&w, QPoint()) != r->mapTo(&w, QPoint()));
        QVERIFY(hasMarker(w.view(DiffWindow::Left), 1, 22));

        // The view mode is remembered for the next Diff window.
        w.setViewMode(DiffWindow::ViewMode::Overlay);
        DiffWindow next(DiffWindow::fromText("a", "x\n"), DiffWindow::fromText("b", "y\n"));
        QCOMPARE(next.viewMode(), DiffWindow::ViewMode::Overlay);
        QCOMPARE(next.transparency(), 30);
        w.setViewMode(DiffWindow::ViewMode::SideBySide);
        w.setTransparency(50);
    }

    // Bytes behind a NUL are compared too; such a file cannot be changed here.
    void notTextIsWriteProtected()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("data.bin");
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QByteArray("a\0b\nc\n", 6));
        }
        QString error;
        DiffWindow w(DiffWindow::fromFile(path, &error), DiffWindow::fromText("text", "x\n"));
        QCOMPARE(text(w.view(DiffWindow::Left)), QByteArray("a\0b\nc\n", 6));
        QVERIFY(!w.source(DiffWindow::Left).readOnlyReason.isEmpty());
        QVERIFY(w.view(DiffWindow::Left)->send(SCI_GETREADONLY));
    }

    // Save does not write over a file that changed after it was compared.
    void saveRefusesChangedSource()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("a.txt");
        const auto write = [&](const QByteArray &bytes) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bytes);
        };
        write("a\nb\n");
        QString error;
        DiffWindow w(DiffWindow::fromFile(path, &error), DiffWindow::fromText("other", "a\nB\n"));
        write("a\nb\nnew line\n");
        w.goToChange(0);
        w.copyChangeTo(DiffWindow::Left);
        QVERIFY(!w.save(DiffWindow::Left, &error));
        QVERIFY2(error.contains("changed since"), qPrintable(error));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("a\nb\nnew line\n"));
    }
};

QTEST_MAIN(TstDiffWindow)
#include "tst_diffwindow.moc"
