// View > Byte View (docs/hex-view.md): the bytes of the document in the
// file's encoding, linked to the text.
#include "testconfig.h"
#include "app/MainWindow.h"
#include "editor/ByteView.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "editor/TextFile.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

class TstByteView : public QObject {
    Q_OBJECT

    QTemporaryDir m_dir;

    QString file(const QString &name, const QByteArray &bytes)
    {
        const QString p = m_dir.filePath(name);
        QFile f(p);
        f.open(QIODevice::WriteOnly);
        f.write(bytes);
        return p;
    }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
    }

    void decodeUtf8()
    {
        using Bytes::decodeUtf8;
        QCOMPARE(decodeUtf8("A", 1), std::make_pair(0x41, 1));
        QCOMPARE(decodeUtf8("\xC3\xA9", 2), std::make_pair(0xE9, 2));
        QCOMPARE(decodeUtf8("\xE2\x82\xAC", 3), std::make_pair(0x20AC, 3));
        QCOMPARE(decodeUtf8("\xF0\x9F\x98\x80", 4), std::make_pair(0x1F600, 4));
        QCOMPARE(decodeUtf8("\xC3", 1), std::make_pair(-1, 1));          // cut off
        QCOMPARE(decodeUtf8("\xC0\x80", 2), std::make_pair(-1, 1));      // overlong
        QCOMPARE(decodeUtf8("\xED\xA0\x80", 3), std::make_pair(-1, 1));  // surrogate
        QCOMPARE(decodeUtf8("\xA9", 1), std::make_pair(-1, 1));          // continuation alone
        QCOMPARE(Bytes::classify(0xA0, 2), Bytes::Kind::NoBreakSpace);
        QCOMPARE(Bytes::classify(0x200B, 3), Bytes::Kind::Invisible);
        QCOMPARE(Bytes::classify(0x0D, 1), Bytes::Kind::LineEnd);
        QCOMPARE(Bytes::classify(0xE9, 2), Bytes::Kind::MultiByte);
        QCOMPARE(Bytes::classify('a', 1), Bytes::Kind::Plain);
    }

    // UTF-8 with BOM: the BOM comes first, then the document bytes as they are.
    void utf8Map()
    {
        const QString p = file("bom.txt", QByteArray("\xEF\xBB\xBF" "a\xC3\xA9\r\n", 8));
        EditorChild e;
        QString error;
        QVERIFY(e.load(p, &error));
        QCOMPARE(e.encoding(), TextFile::Encoding::Utf8Bom);
        Bytes::Map m;
        m.reset(e.editor(), e.encoding());
        QVERIFY(m.direct());
        QCOMPARE(m.size(), 8);
        QCOMPARE(m.bytes(0, 8), QByteArray("\xEF\xBB\xBF" "a\xC3\xA9\r\n", 8));
        const QVector<Bytes::Unit> us = m.units(0, 8);
        QCOMPARE(us.size(), 5);
        QCOMPARE(us[0].kind, Bytes::Kind::Bom);
        QCOMPARE(us[2].codePoint, 0xE9);
        QCOMPARE(us[2].offset, 4);
        QCOMPARE(us[2].length, 2);
        QCOMPARE(us[2].pos, 1);
        QCOMPARE(us[3].kind, Bytes::Kind::LineEnd);
        // A range that starts inside a character still gets the whole one.
        QCOMPARE(m.units(5, 6).first().offset, 4);
        QCOMPARE(m.unitAt(5).codePoint, 0xE9);
        QCOMPARE(m.offsetOf(1), 4);
        QCOMPARE(m.offsetOf(5), 8);
    }

    // UTF-16 and ANSI: the bytes of the file, not the UTF-8 of the document.
    void otherEncodings()
    {
        EditorChild e;
        QString error;
        QVERIFY(e.load(file("u16.txt", QByteArray("\xFF\xFE" "a\x00\xE9\x00=\xD8\x00\xDE", 10)), &error));
        QCOMPARE(e.encoding(), TextFile::Encoding::Utf16LE);
        Bytes::Map m;
        m.reset(e.editor(), e.encoding());
        QVERIFY(!m.direct());
        QCOMPARE(m.size(), 10);
        QCOMPARE(m.bytes(0, 10), QByteArray("\xFF\xFE" "a\x00\xE9\x00=\xD8\x00\xDE", 10));
        const Bytes::Unit emoji = m.unitAt(7);
        QCOMPARE(emoji.codePoint, 0x1F600);
        QCOMPARE(emoji.offset, 6);
        QCOMPARE(emoji.length, 4);
        QCOMPARE(emoji.pos, 3);   // a (1) + é (2)
        QCOMPARE(m.offsetOf(1), 4);
        QCOMPARE(m.offsetOf(3), 6);
        // Typing changes the bytes.
        e.editor()->send(SCI_APPENDTEXT, 1, reinterpret_cast<sptr_t>("b"));
        m.invalidate();
        QCOMPARE(m.size(), 12);
        QCOMPARE(m.bytes(10, 2), QByteArray("b\x00", 2));

        EditorChild ansi;
        QVERIFY(ansi.load(file("ansi.txt", QByteArray("caf\xE9", 4)), &error));
        QCOMPARE(ansi.encoding(), TextFile::Encoding::Ansi);
        m.reset(ansi.editor(), ansi.encoding());
        QCOMPARE(m.size(), 4);
        QCOMPARE(m.unitAt(3).codePoint, 0xE9);
        QCOMPARE(m.unitAt(3).length, 1);
        QCOMPARE(m.unitAt(3).pos, 3);
        QCOMPARE(m.unitAt(3).posLength, 2);
    }

    // The view: opened from View > Byte View; caret and selection go both ways.
    void linkedToTheText()
    {
        MainWindow w;
        w.resize(900, 600);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openFiles({file("link.txt", QByteArray("x = \"caf\xC3\xA9\"\n"))});
        EditorChild *e = w.activeEditor();
        QAction *toggle = w.command("view.byteView");
        QVERIFY(toggle);
        toggle->trigger();
        ByteView *bv = e->byteView();
        QVERIFY(bv);
        QVERIFY(toggle->isChecked());
        QTRY_VERIFY(bv->isVisible());
        ScintillaEditBase *sci = e->editor();

        // Caret before é in the text: the byte view's caret is on C3.
        sci->send(SCI_GOTOPOS, 8);
        QTRY_COMPARE(bv->caretOffset(), 8);
        // Selecting "é" in the text selects C3 A9.
        sci->send(SCI_SETSEL, 8, 10);
        QTRY_COMPARE(bv->selection(), std::make_pair(qint64(8), qint64(10)));
        // A byte inside é: the text selects the whole character... or puts
        // the caret before it; the byte caret stays on A9.
        bv->setCaret(9);
        QCOMPARE(sci->send(SCI_GETCURRENTPOS), 8);
        QTest::qWait(50);
        QCOMPARE(bv->caretOffset(), 9);
        bv->setCaret(10, 9);   // the byte A9 selected: the whole é in the text
        QCOMPARE(sci->send(SCI_GETSELECTIONSTART), 8);
        QCOMPARE(sci->send(SCI_GETSELECTIONEND), 10);
        // A click on a byte puts the text caret before its character.
        const QRect r = bv->byteRect(4);
        QTest::mouseClick(bv->viewport(), Qt::LeftButton, {}, r.center());
        QCOMPARE(sci->send(SCI_GETCURRENTPOS), 4);
        QCOMPARE(bv->offsetAt(r.center()), 4);
        // Keys move by byte.
        bv->setFocus();
        QTest::keyClick(bv, Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(sci->send(SCI_GETSELECTIONEND), 5);
        // Ctrl+C copies the bytes as hex.
        bv->setCaret(10, 8);
        QTest::keyClick(bv, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QApplication::clipboard()->text(), QString("C3 A9"));
        // Editing in the text updates the bytes.
        sci->send(SCI_GOTOPOS, 0);
        sci->send(SCI_REPLACESEL, 0, reinterpret_cast<sptr_t>("\xE2\x82\xAC"));   // €
        QCOMPARE(bv->map().size(), 15);
        QCOMPARE(bv->map().bytes(0, 3), QByteArray("\xE2\x82\xAC"));
        // Rows of 8, 16 or 32 bytes.
        Prefs::Registry::instance().setValue("byteView.rowBytes", "8");
        QCOMPARE(bv->rowBytes(), 8);
        Prefs::Registry::instance().setValue("byteView.rowBytes", "16");
        // The encoding changes: the view shows the new bytes.
        e->setEncoding(TextFile::Encoding::Utf16LE);
        QTRY_COMPARE(bv->map().bytes(0, 2), QByteArray("\xFF\xFE"));
        // Saved in the session.
        QVERIFY(e->sessionState().value("byteView").toBool());
        toggle->trigger();
        QVERIFY(!e->byteView());
        QVERIFY(!toggle->isChecked());
        sci->send(SCI_SETSAVEPOINT);
    }

    void screenshot()
    {
        if (qEnvironmentVariableIsEmpty("PNQT_SHOT_DIR"))
            QSKIP("set PNQT_SHOT_DIR to save pictures");
        for (const char *mode : {"light", "night"}) {
            ThemeManager::instance().setMode(QString(mode) == "light" ? ThemeManager::Mode::Light : ThemeManager::Mode::Night);
            MainWindow w;
            w.resize(820, 420);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            w.openFiles({file("shot.txt", QByteArray("\xEF\xBB\xBF" "name = \"Caf\xC3\xA9\xC2\xA0" "Gr\xC3\xBC\xC3\x9F" "e\"\r\n"
                                                      "zero\xE2\x80\x8Bwidth \xE2\x80\x9Cquotes\xE2\x80\x9D \xF0\x9F\x98\x80\r\n"
                                                      "bad \xFF byte\r\n"))});
            w.activeEditor()->setByteViewVisible(true);
            w.activeEditor()->editor()->send(SCI_SETSEL, 13, 15);
            QTest::qWait(200);
            w.grab().save(qEnvironmentVariable("PNQT_SHOT_DIR") + QString("/byteview-%1.png").arg(mode));
            w.activeEditor()->editor()->send(SCI_SETSAVEPOINT);
        }
        ThemeManager::instance().setMode(ThemeManager::Mode::Light);
    }
};

QTEST_MAIN(TstByteView)
#include "tst_byteview.moc"
