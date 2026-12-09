// View > Byte View (docs/hex-view.md): the bytes of the document in the
// file's encoding, linked to the text.
#include "testconfig.h"
#include "app/MainWindow.h"
#include "editor/ByteView.h"
#include "editor/CharInfo.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "editor/TextFile.h"
#include "features/EncodingFixes.h"
#include "help/HelpContext.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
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
        {
            // A lone surrogate is one code unit in the file, three bytes in the text.
            EditorChild e2;
            const QByteArray raw("\xFF\xFE" "\x00\xD8" "z\x00", 6);
            QVERIFY(e2.load(file("u16lone.txt", raw), &error));
            Bytes::Map m2;
            m2.reset(e2.editor(), e2.encoding());
            QCOMPARE(m2.size(), 6);
            QCOMPARE(m2.bytes(0, 6), raw);
            QCOMPARE(m2.offsetOf(3), 4);   // z
        }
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
        // F1 in the byte view: the guide about it.
        {
            QString page, id;
            QVERIFY(Help::Context::lookup(bv->viewport(), &page, &id));
            QCOMPARE(page, QString("guides/byte-view"));
        }
        // Saved in the session.
        QVERIFY(e->sessionState().value("byteView").toBool());
        toggle->trigger();
        QVERIFY(!e->byteView());
        QVERIFY(!toggle->isChecked());
        sci->send(SCI_SETSAVEPOINT);
    }

    // Names from the compressed table, ranges, control characters.
    void names()
    {
        QCOMPARE(CharInfo::name(0xE9), QString("LATIN SMALL LETTER E WITH ACUTE"));
        QCOMPARE(CharInfo::name(0x0A), QString("LINE FEED (LF)"));
        QCOMPARE(CharInfo::name(0x4E00), QString("CJK UNIFIED IDEOGRAPH-4E00"));
        QCOMPARE(CharInfo::name(0xAC00), QString("HANGUL SYLLABLE GA"));
        QCOMPARE(CharInfo::name(0x1F600), QString("GRINNING FACE"));
        QCOMPARE(CharInfo::name(0x10FFFF), QString());
        QCOMPARE(CharInfo::codePointText(0x41), QString("U+0041"));
        QCOMPARE(CharInfo::codePointText(0x1F600), QString("U+1F600"));
    }

    void lookAlikes()
    {
        QCOMPARE(CharInfo::asciiFor(0x201C), QString("\""));
        QCOMPARE(CharInfo::asciiFor(0x2013), QString("-"));
        QCOMPARE(CharInfo::asciiFor(0xA0), QString(" "));
        QVERIFY(CharInfo::asciiFor(0x200B).isEmpty() && !CharInfo::asciiFor(0x200B).isNull());
        QCOMPARE(CharInfo::asciiFor(0xFF21), QString("A"));
        QCOMPARE(CharInfo::asciiFor(0x0430), QString("a"));
        QVERIFY(CharInfo::asciiFor(0x0430, false).isNull());
        QVERIFY(CharInfo::asciiFor(0xE9).isNull());
        QVERIFY(CharInfo::warning(0xA0).contains("Non-breaking"));
        QVERIFY(CharInfo::warning(0x202E).contains("direction"));
        QVERIFY(CharInfo::warning(-1).contains("Invalid"));
        QVERIFY(CharInfo::warning(0xE9).isEmpty());
        QVERIFY(CharInfo::warning(0x0430, false).isEmpty());   // Russian text is fine
        using CharInfo::Marks::marked;
        QVERIFY(marked("suspicious", 0x201C, 'x', 'y'));
        QVERIFY(!marked("suspicious", 0xE9, 'x', 'y'));
        QVERIFY(marked("suspicious", 0x0430, 'p', 'p'));        // "pаypal"
        QVERIFY(!marked("suspicious", 0x0430, 0x0434, 0x0440)); // "дар"
        QVERIFY(marked("suspicious", 0x1B, ' ', ' '));          // ESC
        QVERIFY(marked("nonAscii", 0xE9, 'x', 'y'));
    }

    // The character at the caret: bytes in the file's encoding.
    void charAt()
    {
        EditorChild e;
        QString error;
        QVERIFY(e.load(file("info16.txt", QByteArray("\xFF\xFE" "a\x00\xA0\x00", 6)), &error));
        CharInfo::Info i = CharInfo::at(&e, 1);
        QCOMPARE(i.codePoint, 0xA0);
        QCOMPARE(i.bytes, QByteArray("\xA0\x00", 2));
        QCOMPARE(i.name, QString("NO-BREAK SPACE"));
        QVERIFY(!i.warning.isEmpty());
        QCOMPARE(CharInfo::summary(i), QString("U+00A0 NO-BREAK SPACE · A0 00"));
        QCOMPARE(CharInfo::at(&e, 3).codePoint, -2);
        // Mixed script: the Cyrillic а in "pаypal" gets a warning.
        e.editor()->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>("p\xD0\xB0ypal"));
        QVERIFY(CharInfo::at(&e, 1).warning.contains("Latin"));
        e.editor()->send(SCI_SETSAVEPOINT);
    }

    // Options > Visual Help > Mark characters; the status bar.
    void marksAndStatus()
    {
        Prefs::Registry::instance().setValue("editor.markCharacters", "off");
        MainWindow w;
        w.resize(800, 400);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openFiles({file("marks.txt", QByteArray("a\xC2\xA0" "b \xE2\x80\x9Cq\xE2\x80\x9D caf\xC3\xA9\n"))});
        EditorChild *e = w.activeEditor();
        ScintillaEditBase *sci = e->editor();
        auto mark = [sci](int pos) { return sci->send(SCI_INDICATORVALUEAT, CharInfo::Marks::kIndicator, pos) != 0; };
        QVERIFY(!mark(1));
        Prefs::Registry::instance().setValue("editor.markCharacters", "suspicious");
        QTRY_VERIFY(mark(1));       // NBSP
        QVERIFY(mark(5));           // “
        QVERIFY(!mark(0));
        QVERIFY(!mark(16));         // é is fine
        Prefs::Registry::instance().setValue("editor.markCharacters", "nonAscii");
        QTRY_VERIFY(mark(16));
        Prefs::Registry::instance().setValue("editor.markCharacters", "off");
        QTRY_VERIFY(!mark(1));

        auto *label = w.statusBar()->findChild<QLabel *>("status.character");
        QVERIFY(label);
        sci->send(SCI_GOTOPOS, 1);
        QTRY_VERIFY(label->text().startsWith("U+00A0"));
        QVERIFY(label->text().contains(QChar(0x26A0)));
        sci->send(SCI_GOTOPOS, 0);
        QTRY_COMPARE(label->text(), QString("U+0061"));
        // Double-click: Byte View, with the character's info below the bytes.
        QTest::mouseDClick(label, Qt::LeftButton);
        QVERIFY(e->byteView());
        sci->send(SCI_GOTOPOS, 16);
        auto *info = e->byteView()->findChild<QLabel *>("byteView.info");
        QVERIFY(info);
        QTRY_VERIFY(info->text().contains("LATIN SMALL LETTER E WITH ACUTE"));
        QVERIFY(info->text().contains("C3 A9"));
        sci->send(SCI_SETSAVEPOINT);
    }

    // One code point as text: Qt's fromUcs4 drops U+FEFF as a byte order
    // mark, CharInfo::text keeps it.
    void codePointText()
    {
        QCOMPARE(CharInfo::text(0xFEFF), QString(QChar(0xFEFF)));
        QCOMPARE(CharInfo::text(0xFEFF).toUtf8(), QByteArray("\xEF\xBB\xBF"));
        QCOMPARE(CharInfo::text(0x41), QString("A"));
        QCOMPARE(CharInfo::text(0x1F600), QString::fromUtf8("\xF0\x9F\x98\x80"));
        QCOMPARE(CharInfo::text(0), QString(QChar(0)));
        QVERIFY(CharInfo::text(-1).isEmpty());
        QVERIFY(CharInfo::text(0x110000).isEmpty());
    }

    // Lines longer than 2,000 characters are laid out by Scintilla with the
    // widths of the control characters' labels (NUL, SOH, ...). Setting up
    // the character marks once removed the label of NUL, and every such line
    // crashed: a minified file, a log, a movie dropped by accident.
    void longLines()
    {
        QByteArray text = "start\n";
        for (int i = 0; text.size() < 6 + 65537; ++i)
            text += char('a' + i % 26);
        text += "\nend\n";
        QByteArray binary = "start\n";
        for (int i = 0; binary.size() < 6 + 65537; ++i) {
            const char c = char(i * 7 % 256);
            binary += c == '\n' || c == '\r' ? '\0' : c;
        }
        binary += "\nend\n";
        for (const char *mode : {"off", "suspicious", "nonAscii"}) {
            Prefs::Registry::instance().setValue("editor.markCharacters", QString::fromLatin1(mode));
            MainWindow w;
            w.resize(800, 400);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            w.openFiles({file(QStringLiteral("long-%1.txt").arg(mode), text),
                         file(QStringLiteral("long-%1.bin").arg(mode), binary)});
            for (EditorChild *e : w.editors()) {
                ScintillaEditBase *sci = e->editor();
                QCOMPARE(sci->send(SCI_LINELENGTH, 1), 65538);
                // Laid out (the scroll width and the end of the long line).
                sci->send(SCI_GOTOLINE, 1);
                sci->send(SCI_LINEEND);
                QTest::qWait(50);
                QVERIFY(sci->send(SCI_POINTXFROMPOSITION, 0, sci->send(SCI_GETLINEENDPOSITION, 1)) != 0);
                QTRY_VERIFY(sci->send(SCI_GETSCROLLWIDTH) > 65537);
                // NUL keeps its label whatever the marks do.
                char label[16] = {};
                QCOMPARE(sci->send(SCI_GETREPRESENTATION, reinterpret_cast<uptr_t>(""), reinterpret_cast<sptr_t>(label)), 3);
                QCOMPARE(QByteArray(label), QByteArray("NUL"));
                const QByteArray bom = "\xEF\xBB\xBF";
                const sptr_t n = sci->send(SCI_GETREPRESENTATION, reinterpret_cast<uptr_t>(bom.constData()), 0);
                QCOMPARE(n, qstrcmp(mode, "off") == 0 ? 0 : 6);   // ZWNBSP
                sci->send(SCI_SETSAVEPOINT);
            }
        }
        Prefs::Registry::instance().setValue("editor.markCharacters", "off");
    }

    // Overwrite mode: hex digits and characters replace bytes, as one undo
    // step each; the length never changes.
    void overwrite()
    {
        MainWindow w;
        w.resize(800, 500);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openFiles({file("ovr.txt", QByteArray("abc caf\xC3\xA9\n"))});
        EditorChild *e = w.activeEditor();
        ScintillaEditBase *sci = e->editor();
        e->setByteViewVisible(true);
        ByteView *bv = e->byteView();
        bv->setFocus();
        QTRY_VERIFY(bv->hasFocus());
        auto *ins = w.statusBar()->findChild<QLabel *>("status.overtype");
        QTRY_COMPARE(ins->text(), QString("OVR"));
        auto doc = [sci] { return QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER)), int(sci->send(SCI_GETLENGTH))); };

        // Two hex digits make a byte; the caret moves on.
        bv->setCaret(1);
        QTest::keyClicks(bv, "4");
        QCOMPARE(doc(), QByteArray("abc caf\xC3\xA9\n"));   // waiting for the second digit
        QTest::keyClicks(bv, "2");
        QCOMPARE(doc(), QByteArray("aBc caf\xC3\xA9\n"));
        QCOMPARE(bv->caretOffset(), 2);
        QTest::keyClicks(bv, "z");                            // not a hex digit
        QVERIFY(bv->message().contains("hex"));
        // Ctrl+Z in the text undoes it.
        sci->send(SCI_UNDO);
        QCOMPARE(doc(), QByteArray("abc caf\xC3\xA9\n"));

        // Characters in the character column: as many bytes as they need.
        QTest::keyClick(bv, Qt::Key_Tab);
        QVERIFY(bv->typingCharacters());
        bv->setCaret(4);
        QKeyEvent ue(QEvent::KeyPress, 0, Qt::NoModifier, QString::fromUtf8("\xC3\xBC"));   // ü: two bytes over "ca"
        QApplication::sendEvent(bv, &ue);
        QCOMPARE(doc(), QByteArray("abc \xC3\xBC" "f\xC3\xA9\n"));
        QCOMPARE(bv->caretOffset(), 6);
        QVERIFY(bv->message().isEmpty());

        // Splitting é: its second byte becomes invalid, shown and said.
        bv->setCaret(7);
        QTest::keyClicks(bv, "x");
        QCOMPARE(doc(), QByteArray("abc \xC3\xBC" "fx\xA9\n"));
        QVERIFY(bv->message().contains("UTF-8"));
        QCOMPARE(bv->map().unitAt(8).kind, Bytes::Kind::Invalid);
        QCOMPARE(bv->map().size(), 10);   // the length never changes

        // Not past the end, not the BOM, not write-protected.
        QString error;
        QVERIFY(!bv->overwrite(10, "y", &error));
        QVERIFY(bv->overwrite(9, "yz", &error));   // cut to what fits
        QCOMPARE(doc().right(1), QByteArray("y"));
        e->setReadOnly(true);
        QVERIFY(!bv->overwrite(0, "Z", &error));
        QVERIFY(error.contains("write-protected"));
        e->setReadOnly(false);
        sci->send(SCI_SETSAVEPOINT);
    }

    // UTF-16: the bytes are re-decoded; bytes UTF-16 can't hold are refused.
    void overwriteUtf16()
    {
        EditorChild e;
        e.resize(600, 400);
        e.show();
        QString error;
        QVERIFY(e.load(file("ovr16.txt", QByteArray("\xFF\xFE" "a\x00" "b\x00", 6)), &error));
        e.setByteViewVisible(true);
        ByteView *bv = e.byteView();
        QVERIFY(!bv->overwrite(0, "\x00", &error));
        QVERIFY(error.contains("byte order mark"));
        QVERIFY(bv->overwrite(2, "c", &error));
        QCOMPARE(QByteArray(reinterpret_cast<const char *>(e.editor()->send(SCI_GETCHARACTERPOINTER))), QByteArray("cb"));
        QVERIFY(bv->overwrite(5, "\x01", &error));   // high byte of b: U+0162
        QCOMPARE(QString::fromUtf8(reinterpret_cast<const char *>(e.editor()->send(SCI_GETCHARACTERPOINTER))), QString("c\u0162"));
        // A lone low surrogate is kept, like invalid UTF-8 bytes, and marked.
        QVERIFY(bv->overwrite(5, "\xDC", &error));
        QCOMPARE(bv->map().bytes(2, 4), QByteArray("c\x00" "b\xDC", 4));
        QCOMPARE(bv->map().unitAt(4).kind, Bytes::Kind::Invalid);
        e.editor()->send(SCI_SETSAVEPOINT);
    }

    // Tools > Fix Characters, Normalize Line Endings, Reinterpret As.
    void fixes()
    {
        using EncodingFixes::Fix;
        const QByteArray text("a\xC2\xA0" "b\xE2\x80\x8B" "c \xE2\x80\x9Cq\xE2\x80\x9D \xE2\x80\x93 p\xD0\xB0y \xD0\xB4\xD0\xB0 \xFF\xE9");
        EncodingFixes::Result r = EncodingFixes::apply(Fix::Spaces, text);
        QCOMPARE(r.count, 1);
        QVERIFY(r.text.startsWith("a b"));
        r = EncodingFixes::apply(Fix::Invisible, text);
        QCOMPARE(r.count, 1);
        QVERIFY(r.text.contains("bc"));
        r = EncodingFixes::apply(Fix::LookAlikes, text);
        QCOMPARE(r.count, 4);   // “ ” – and the а in "pаy", not the one in "да"
        QVERIFY(r.text.contains("\"q\" - pay \xD0\xB4\xD0\xB0"));
        r = EncodingFixes::apply(Fix::InvalidReplace, text);
        QCOMPARE(r.count, 2);
        QVERIFY(r.text.endsWith("\xEF\xBF\xBD\xEF\xBF\xBD"));
        r = EncodingFixes::apply(Fix::InvalidRemove, text);
        QVERIFY(r.text.endsWith("\xD0\xB0 "));
        r = EncodingFixes::apply(Fix::InvalidAnsi, text);
        QVERIFY(r.text.endsWith("\xC3\xBF\xC3\xA9"));   // ÿé
        r = EncodingFixes::normalizeLineEndings("a\r\nb\nc\rd\n", TextFile::Eol::Lf);
        QCOMPARE(r.text, QByteArray("a\nb\nc\nd\n"));
        QCOMPARE(r.count, 2);
        // Mojibake: UTF-8 read as ANSI, reinterpreted as UTF-8.
        const QByteArray mojibake = QString::fromUtf8("Gr\xC3\x83\xC2\xBC\xC3\x83\xC5\xB8" "e").toUtf8();   // GrÃ¼ÃŸe
        QCOMPARE(EncodingFixes::reinterpret(mojibake, TextFile::Encoding::Ansi, TextFile::Encoding::Utf8),
                 QByteArray("Gr\xC3\xBC\xC3\x9F" "e"));

        // The commands: the selection or the whole document, one undo step.
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openFiles({file("fix.txt", QByteArray("x\xC2\xA0y\r\nz\xC2\xA0w\n"))});
        EditorChild *e = w.activeEditor();
        ScintillaEditBase *sci = e->editor();
        auto doc = [sci] { return QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER)), int(sci->send(SCI_GETLENGTH))); };
        sci->send(SCI_SETSEL, 0, 4);
        w.command("tools.fix.spaces")->trigger();
        QCOMPARE(doc(), QByteArray("x y\r\nz\xC2\xA0w\n"));
        sci->send(SCI_SETEMPTYSELECTION, 0);
        w.command("tools.fix.spaces")->trigger();
        QCOMPARE(doc(), QByteArray("x y\r\nz w\n"));
        sci->send(SCI_UNDO);
        QCOMPARE(doc(), QByteArray("x y\r\nz\xC2\xA0w\n"));
        w.command("tools.fix.lineEndings")->trigger();
        QCOMPARE(doc(), QByteArray("x y\r\nz\xC2\xA0w\r\n"));   // the document's CRLF
        QVERIFY(!w.command("file.reinterpret.utf8")->isEnabled());   // already UTF-8
        w.command("file.reinterpret.ansi")->trigger();
        QCOMPARE(e->encoding(), TextFile::Encoding::Ansi);
        QCOMPARE(doc(), QByteArray("x y\r\nz\xC3\x82\xC2\xA0w\r\n"));   // Â + NBSP
        w.command("file.reinterpret.utf8")->trigger();
        QCOMPARE(doc(), QByteArray("x y\r\nz\xC2\xA0w\r\n"));
        e->setReadOnly(true);
        QTRY_VERIFY(!w.command("tools.fix.spaces")->isEnabled());
        e->setReadOnly(false);
        sci->send(SCI_SETSAVEPOINT);
    }

    // Files that are not text open as bytes, write-protected; saving after
    // an overwrite changes exactly that byte.
    void binaryFiles()
    {
        QVERIFY(TextFile::looksBinary(QByteArray("PNG\x00\x01", 5)));
        QVERIFY(!TextFile::looksBinary("plain text\n"));
        QVERIFY(!TextFile::looksBinary(QByteArray("caf\xE9\r\n", 6)));   // ANSI text
        QVERIFY(TextFile::looksBinary(QByteArray("\x01\x02\x03\x04 ab", 7)));
        QByteArray raw;
        for (int i = 0; i < 256; ++i)
            raw += char(i);
        const TextFile::Decoded d = TextFile::decode(raw, TextFile::Eol::Lf);
        QVERIFY(d.binary);
        QCOMPARE(d.utf8, raw);

        const QString p = file("data.bin", raw);
        EditorChild e;
        e.resize(700, 500);
        e.show();
        QString error;
        QVERIFY(e.load(p, &error));
        QVERIFY(e.isReadOnly());
        QVERIFY(e.byteView());
        QVERIFY(e.infoBarVisible());
        QVERIFY(e.infoBarText().contains("not a text file"));
        QCOMPARE(e.byteView()->map().size(), 256);
        QCOMPARE(e.byteView()->map().bytes(0, 256), raw);
        QVERIFY(!e.byteView()->overwrite(0x41, "Z", &error));
        // Allow Overwriting (the info bar's button).
        auto *allow = e.infoBar()->findChild<QPushButton *>();
        QVERIFY(allow);
        allow->click();
        QVERIFY(!e.isReadOnly());
        QVERIFY(!e.infoBarVisible());
        QVERIFY(e.byteView()->overwrite(0x41, "Z", &error));
        QVERIFY(e.save());
        QFile f(p);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray expected = raw;
        expected[0x41] = 'Z';
        QCOMPARE(f.readAll(), expected);
    }

    // A transparent window (set before the window is shown, as when a session
    // is restored) shows its background through the byte view too, not a
    // gray mix with black.
    void transparentWindow()
    {
        QTemporaryDir dir;
        QImage img(64, 64, QImage::Format_RGB32);
        img.fill(QColor(255, 0, 0));
        const QString picture = dir.filePath("bg.png");
        QVERIFY(img.save(picture));
        auto &r = Prefs::Registry::instance();
        const QVariant oldMode = r.value("background.light.mode"), oldImage = r.value("background.light.image");
        r.setValue("background.light.mode", "image");
        r.setValue("background.light.image", picture);
        {
            MainWindow w;
            w.resize(900, 600);
            w.openFiles({file("transparent.txt", QByteArray("hello\n"))});
            EditorChild *e = w.activeEditor();
            e->showNormal();
            e->setGeometry(60, 40, 700, 420);
            e->setByteViewVisible(true);
            e->setTransparency(50);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QTest::qWait(200);
            ByteView *bv = e->byteView();
            const QPoint empty = bv->viewport()->mapTo(&w, QPoint(bv->viewport()->width() / 2, bv->viewport()->height() - 10));
            const QColor c = w.grab().toImage().pixelColor(empty * w.devicePixelRatioF());
            QVERIFY2(c.red() > c.green() + 60, qPrintable(c.name()));   // the red picture shines through
            e->setTransparency(0);
        }
        r.setValue("background.light.mode", oldMode);
        r.setValue("background.light.image", oldImage);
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
            Prefs::Registry::instance().setValue("editor.markCharacters", "suspicious");
            w.activeEditor()->setByteViewVisible(true);
            w.activeEditor()->editor()->send(SCI_SETSEL, 13, 15);
            QTest::qWait(200);
            w.grab().save(qEnvironmentVariable("PNQT_SHOT_DIR") + QString("/byteview-%1.png").arg(mode));
            w.activeEditor()->editor()->send(SCI_SETSAVEPOINT);
        }
        ThemeManager::instance().setMode(ThemeManager::Mode::Light);
        Prefs::Registry::instance().setValue("editor.markCharacters", "off");
    }

    // File > Revert keeps what is behind a NUL byte.
    void revertKeepsNulBytes()
    {
        const QByteArray bytes("one\0two\nthree\n", 14);
        EditorChild e;
        QString error;
        QVERIFY(e.load(file("nul.bin", bytes), &error));
        QCOMPARE(EditorCommands::text(e.editor()), bytes);
        QVERIFY(e.revert(&error));
        QCOMPARE(EditorCommands::text(e.editor()), bytes);
        QVERIFY(!e.isModified());
    }

    // Loading and Revert put the text in without undo collection: nothing to
    // undo afterwards, typing is undoable again, and a view that had
    // collection off (Follow Mode) keeps it off.
    void loadingLeavesNothingToUndo()
    {
        const QString p = file("undo.txt", "first line\nsecond line\n");
        EditorChild e;
        QString error;
        QVERIFY(e.load(p, &error));
        ScintillaEditBase *sci = e.editor();
        QVERIFY(!sci->send(SCI_CANUNDO));
        QVERIFY(sci->send(SCI_GETUNDOCOLLECTION));
        sci->send(SCI_ADDTEXT, 1, reinterpret_cast<sptr_t>("x"));
        QVERIFY(sci->send(SCI_CANUNDO));
        sci->send(SCI_UNDO);
        QVERIFY(!sci->send(SCI_CANUNDO));
        QCOMPARE(EditorCommands::text(sci), QByteArray("first line\nsecond line\n"));
        sci->send(SCI_ADDTEXT, 1, reinterpret_cast<sptr_t>("y"));
        QVERIFY(e.revert(&error));
        QVERIFY(!sci->send(SCI_CANUNDO));
        QVERIFY(sci->send(SCI_GETUNDOCOLLECTION));
        QVERIFY(!e.isModified());

        sci->send(SCI_SETUNDOCOLLECTION, 0);
        QVERIFY(e.load(p, &error));
        QVERIFY(!sci->send(SCI_GETUNDOCOLLECTION));
        sci->send(SCI_SETUNDOCOLLECTION, 1);
    }

    // Changed on disk: another size without reading the file, the same size
    // and time unchanged, otherwise the checksums.
    void changedOnDiskRule()
    {
        const QString p = file("disk.txt", "abc\n");
        auto setTime = [&p](int secs) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::ReadWrite));
            f.setFileTime(QDateTime::currentDateTime().addSecs(secs), QFileDevice::FileModificationTime);
        };
        auto write = [&p](const QByteArray &bytes) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bytes);
        };
        setTime(-100);
        const EditorChild::DiskState base = EditorChild::diskStateOf(p);
        QVERIFY(!EditorChild::changedOnDisk(p, base));
        setTime(10);                                  // only touched
        QVERIFY(!EditorChild::changedOnDisk(p, base));
        write("abd\n");                               // same size, other text
        setTime(20);
        QVERIFY(EditorChild::changedOnDisk(p, base));
        write("abcd\n");                              // another size
        QVERIFY(EditorChild::changedOnDisk(p, base));
        write("abc\n");
        setTime(30);
        EditorChild::DiskState noSum = base;
        noSum.sha1.clear();
        QVERIFY(EditorChild::changedOnDisk(p, noSum));   // can't tell: changed
        QVERIFY(QFile::remove(p));
        QVERIFY(EditorChild::changedOnDisk(p, base));
    }

    // A large file's checksum is computed in the background; whoever asks
    // gets the right one, a window closed or reloaded meanwhile is fine.
    void checksumInBackground()
    {
        QByteArray first = QByteArray("some text of a large file\n").repeated(220000);   // 5.7 MB
        QByteArray second = first;
        second[10] = 'X';
        const QString p = file("large.txt", first);
        const QByteArray sumFirst = QCryptographicHash::hash(first, QCryptographicHash::Sha1).toHex();
        const QByteArray sumSecond = QCryptographicHash::hash(second, QCryptographicHash::Sha1).toHex();
        {
            EditorChild closed;   // closed while the checksum runs
            QString error;
            QVERIFY(closed.load(p, &error));
        }
        EditorChild e;
        QString error;
        QVERIFY(e.load(p, &error));
        QCOMPARE(e.diskState().sha1, sumFirst);
        QCOMPARE(e.diskState().size, first.size());
        // Read again before the first checksum is done: the second one counts.
        QVERIFY(e.load(p, &error));
        {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(second);
        }
        QVERIFY(e.revert(&error));
        QCOMPARE(e.diskState().sha1, sumSecond);
        // Saving: the checksum of what was written.
        ScintillaEditBase *sci = e.editor();
        sci->send(SCI_SETTARGETRANGE, 10, 11);
        sci->send(SCI_REPLACETARGET, 1, reinterpret_cast<sptr_t>(first.constData() + 10));   // back to the first text
        QVERIFY(e.save());
        QCOMPARE(e.diskState().sha1, sumFirst);
        QVERIFY(!EditorChild::changedOnDisk(p, e.diskState()));
        // Small files as before, at once.
        const QString small = file("small.txt", "abc\n");
        QVERIFY(e.load(small, &error));
        QCOMPARE(e.diskState().sha1, QCryptographicHash::hash("abc\n", QCryptographicHash::Sha1).toHex());
    }

    // A file opened with a chosen encoding keeps it when it is read again
    // (Revert, a reload): it is not guessed anew.
    void revertKeepsTheChosenEncoding()
    {
        const QByteArray bytes("gr\xc3\xbc\xc3\x9f\n");   // valid UTF-8, opened as ANSI on purpose
        EditorChild e;
        QString error;
        QVERIFY(e.load(file("chosen.txt", bytes), &error, TextFile::Encoding::Ansi));
        QCOMPARE(e.encoding(), TextFile::Encoding::Ansi);
        const QByteArray asAnsi = EditorCommands::text(e.editor());
        QVERIFY(asAnsi != bytes);
        QVERIFY(e.revert(&error));
        QCOMPARE(e.encoding(), TextFile::Encoding::Ansi);
        QCOMPARE(EditorCommands::text(e.editor()), asAnsi);
        QVERIFY(e.loadDiskVersion(&error));
        QCOMPARE(e.encoding(), TextFile::Encoding::Ansi);
        QCOMPARE(EditorCommands::text(e.editor()), asAnsi);
    }
};

QTEST_MAIN(TstByteView)
#include "tst_byteview.moc"
