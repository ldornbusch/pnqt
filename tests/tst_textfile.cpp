#include "testconfig.h"
#include "editor/TextFile.h"
#include "prefs/Registry.h"

#include <QTest>

using namespace TextFile;

class TstTextFile : public QObject {
    Q_OBJECT
private slots:
    // PN's multi-byte support for ANSI files (Options > Defaults).
    void multiByteAnsi()
    {
        const auto pages = TextFile::multiByteCodePages();
        bool hasSjis = false;
        for (const auto &p : pages)
            hasSjis = hasSjis || p.second == QLatin1String("Shift_JIS");
        if (!hasSjis)
            QSKIP("no Shift-JIS codec");
        const QByteArray sjis("\x93\xfa\x96\x7b", 4);   // 日本
        Prefs::Registry::instance().setValue(QStringLiteral("editor.ansiCharset"), QStringLiteral("Shift_JIS"));
        const TextFile::Decoded d = TextFile::decode(sjis, TextFile::Eol::Lf);
        QCOMPARE(d.encoding, TextFile::Encoding::Ansi);
        QCOMPARE(QString::fromUtf8(d.utf8), QStringLiteral("\u65e5\u672c"));
        QCOMPARE(TextFile::encode(d.utf8, TextFile::Encoding::Ansi), sjis);
        Prefs::Registry::instance().reset(QStringLiteral("editor.ansiCharset"));
        QVERIFY(QString::fromUtf8(TextFile::decode(sjis, TextFile::Eol::Lf).utf8) != QStringLiteral("\u65e5\u672c"));
    }

    void utf8NoMark()
    {
        const QByteArray raw = "h\xC3\xA9llo\n";
        const Decoded d = decode(raw, Eol::CrLf);
        QCOMPARE(d.encoding, Encoding::Utf8);
        QCOMPARE(d.utf8, raw);
        QCOMPARE(d.eol, Eol::Lf);
        QCOMPARE(encode(d.utf8, d.encoding), raw);
    }

    void utf8Bom()
    {
        const QByteArray raw = "\xEF\xBB\xBFx\r\ny";
        const Decoded d = decode(raw, Eol::Lf);
        QCOMPARE(d.encoding, Encoding::Utf8Bom);
        QCOMPARE(d.utf8, QByteArray("x\r\ny"));
        QCOMPARE(d.eol, Eol::CrLf);
        QCOMPARE(encode(d.utf8, d.encoding), raw);
    }

    void utf16()
    {
        const QString text = QStringLiteral("aé中\r");
        for (Encoding enc : {Encoding::Utf16LE, Encoding::Utf16BE}) {
            const QByteArray raw = encode(text.toUtf8(), enc);
            QCOMPARE(raw.size(), 2 + 4 * 2);
            const Decoded d = decode(raw, Eol::Lf);
            QCOMPARE(d.encoding, enc);
            QCOMPARE(QString::fromUtf8(d.utf8), text);
            QCOMPARE(d.eol, Eol::Cr);
            QCOMPARE(encode(d.utf8, enc), raw);
        }
    }

    void ansiFallback()
    {
        // 0xE9 alone is invalid UTF-8: Windows-1252 'é'.
        const QByteArray raw = "caf\xE9";
        const Decoded d = decode(raw, Eol::Lf);
        QCOMPARE(d.encoding, Encoding::Ansi);
        QCOMPARE(QString::fromUtf8(d.utf8), QStringLiteral("café"));
        QCOMPARE(encode(d.utf8, Encoding::Ansi), raw);
        QVERIFY(canEncode(d.utf8, Encoding::Ansi));
#ifndef Q_OS_WIN
        QVERIFY(!canEncode(QStringLiteral("中").toUtf8(), Encoding::Ansi));
#endif
    }

    void utf8Validation_data()
    {
        QTest::addColumn<QByteArray>("raw");
        QTest::addColumn<bool>("utf8");
        QTest::newRow("ascii") << QByteArray("abc") << true;
        QTest::newRow("4-byte") << QByteArray("\xF0\x9F\x98\x80") << true;
        QTest::newRow("truncated") << QByteArray("a\xC3") << false;
        QTest::newRow("overlong") << QByteArray("\xC0\xAF") << false;
        QTest::newRow("surrogate") << QByteArray("\xED\xA0\x80") << false;
        QTest::newRow("too big") << QByteArray("\xF4\x90\x80\x80") << false;
        QTest::newRow("bad continuation") << QByteArray("\xE2\x82x") << false;
    }

    void utf8Validation()
    {
        QFETCH(QByteArray, raw);
        QFETCH(bool, utf8);
        QCOMPARE(decode(raw, Eol::Lf).encoding == Encoding::Utf8, utf8);
    }

    void eolDefault()
    {
        QCOMPARE(detectEol("no line break", Eol::CrLf), Eol::CrLf);
        QCOMPARE(detectEol("", Eol::Cr), Eol::Cr);
        QCOMPARE(detectEol("a\r\nb\n", Eol::Lf), Eol::CrLf);
    }

    // Not valid UTF-16: unpaired surrogates survive a round trip; a single
    // last byte is reported (saving leaves it out, after asking).
    void utf16Broken()
    {
        // a, lone high, b, lone low, emoji pair, high at the very end
        const QByteArray le("\xFF\xFE" "a\x00" "\x00\xD8" "b\x00" "\x01\xDC" "=\xD8\x00\xDE" "\x34\xDB", 16);
        Decoded d = decode(le, Eol::Lf);
        QCOMPARE(d.encoding, Encoding::Utf16LE);
        QCOMPARE(d.oddByte, -1);
        QCOMPARE(d.utf8, QByteArray("a\xED\xA0\x80" "b\xED\xB0\x81" "\xF0\x9F\x98\x80" "\xED\xAC\xB4"));
        QCOMPARE(encode(d.utf8, Encoding::Utf16LE), le);
        // Big endian, and decodeAs the same way.
        const QByteArray be("\xFE\xFF" "\xDC\x00" "\x00x", 6);
        d = decodeAs(be, Encoding::Utf16BE, Eol::Lf);
        QCOMPARE(encode(d.utf8, Encoding::Utf16BE), be);
        // An odd last byte.
        d = decode(QByteArray("\xFF\xFE" "a\x00\n", 5), Eol::Lf);
        QCOMPARE(d.utf8, QByteArray("a"));
        QCOMPARE(d.oddByte, int('\n'));
        // Other bytes that are not UTF-8 (typed, pasted) become U+FFFD, one per byte.
        QCOMPARE(encode("\xFF\xED\xA0", Encoding::Utf16LE), QByteArray("\xFF\xFE" "\xFD\xFF\xFD\xFF\xFD\xFF", 8));
        // In pieces (Follow File): a pair cut between pieces stays a pair,
        // a lone surrogate stays itself.
        StreamDecoder s(Encoding::Utf16LE);
        QCOMPARE(s.decode(QByteArray("\xFF\xFE" "=\xD8", 4)), QByteArray());
        QCOMPARE(s.decode(QByteArray("\x00", 1)), QByteArray());
        QCOMPARE(s.decode(QByteArray("\xDE" "\x00\xD8" "c", 4)), QByteArray("\xF0\x9F\x98\x80"));
        QCOMPARE(s.decode(QByteArray("\x00", 1)), QByteArray("\xED\xA0\x80" "c"));
    }

    void emptyFile()
    {
        const Decoded d = decode(QByteArray(), Eol::Lf);
        QCOMPARE(d.encoding, Encoding::Utf8);
        QVERIFY(d.utf8.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstTextFile)
#include "tst_textfile.moc"
