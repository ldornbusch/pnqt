#include "testconfig.h"
#include "editor/TextFile.h"

#include <QTest>

using namespace TextFile;

class TstTextFile : public QObject {
    Q_OBJECT
private slots:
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

    void emptyFile()
    {
        const Decoded d = decode(QByteArray(), Eol::Lf);
        QCOMPARE(d.encoding, Encoding::Utf8);
        QVERIFY(d.utf8.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstTextFile)
#include "tst_textfile.moc"
