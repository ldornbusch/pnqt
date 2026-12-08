#include "testconfig.h"
#include "features/LineDiff.h"

#include <QTest>

using LineDiff::Row;

namespace {

QList<QByteArray> lines(const char *s)
{
    return QByteArray(s).split('\n');
}

// Compact form: one char per row: '=' same, '~' changed, '-' removed, '+' added.
QByteArray shape(const std::vector<Row> &rows)
{
    QByteArray out;
    for (const Row &r : rows)
        out += "=~-+"[r.kind];
    return out;
}

} // namespace

class TstLineDiff : public QObject {
    Q_OBJECT
private slots:
    // What "ignore white space" and "ignore case" compare: the same lines
    // for the Diff window and the MCP diff tool.
    void comparable()
    {
        const QList<QByteArray> lines{"  int  x = 1;\t", "Größe", "plain"};
        QCOMPARE(LineDiff::comparable(lines, false, false), lines);
        QCOMPARE(LineDiff::comparable(lines, true, false), (QList<QByteArray>{"intx=1;", "Größe", "plain"}));
        // Case by Unicode rules, not only A to Z.
        QCOMPARE(LineDiff::comparable({"ÄRGER", "Ärger"}, false, true), (QList<QByteArray>{"ärger", "ärger"}));
        QCOMPARE(LineDiff::comparable({" A b "}, true, true), (QList<QByteArray>{"ab"}));
    }

    void identical()
    {
        const auto rows = LineDiff::align(lines("a\nb\nc"), lines("a\nb\nc"));
        QCOMPARE(shape(rows), QByteArray("==="));
        QCOMPARE(LineDiff::hunkCount(rows), 0);
    }
    void insertedAtStart()
    {
        const auto rows = LineDiff::align(lines("a\nb"), lines("x\ny\na\nb"));
        QCOMPARE(shape(rows), QByteArray("++=="));
        QCOMPARE(rows[2].a, 0);
        QCOMPARE(rows[2].b, 2);
    }
    void removedInMiddle()
    {
        const auto rows = LineDiff::align(lines("a\nb\nc\nd"), lines("a\nd"));
        QCOMPARE(shape(rows), QByteArray("=--="));
    }
    void changedLinesShareARow()
    {
        const auto rows = LineDiff::align(lines("a\nold1\nold2\nold3\nz"), lines("a\nnew1\nnew2\nz"));
        QCOMPARE(shape(rows), QByteArray("=~~-="));
        QCOMPARE(rows[1].a, 1);
        QCOMPARE(rows[1].b, 1);
        QCOMPARE(LineDiff::hunkCount(rows), 1);
    }
    void severalHunks()
    {
        const auto rows = LineDiff::align(lines("1\n2\n3\n4\n5\n6"), lines("1\nX\n3\n4\n6\n7"));
        QCOMPARE(shape(rows), QByteArray("=~==-=+"));
        QCOMPARE(LineDiff::hunkCount(rows), 3);
    }
    void everyLineCovered()
    {
        QList<QByteArray> a, b;
        for (int i = 0; i < 500; ++i) {
            a << QByteArray::number(i % 37);
            b << QByteArray::number((i * 7) % 41);
        }
        const auto rows = LineDiff::align(a, b);
        int na = 0, nb = 0;
        for (const Row &r : rows) {
            if (r.a >= 0) QCOMPARE(r.a, na++);
            if (r.b >= 0) QCOMPARE(r.b, nb++);
            if (r.kind == Row::Same) QCOMPARE(a[r.a], b[r.b]);
        }
        QCOMPARE(na, 500);
        QCOMPARE(nb, 500);
    }

    void hunksAndUnified()
    {
        const QList<QByteArray> a{"1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
        const QList<QByteArray> b{"1", "2", "three", "4", "5", "6", "7", "8", "9", "10", "11"};
        const auto rows = LineDiff::align(a, b);
        const auto hs = LineDiff::hunks(rows);
        QCOMPARE(int(hs.size()), 2);
        QCOMPARE(hs[0].aStart, 2);
        QCOMPARE(hs[0].aEnd, 3);
        QCOMPARE(hs[0].bStart, 2);
        QCOMPARE(hs[0].bEnd, 3);
        QCOMPARE(hs[1].aStart, 10);   // insertion at the end: empty range on a
        QCOMPARE(hs[1].aEnd, 10);
        QCOMPARE(hs[1].bStart, 10);
        QCOMPARE(hs[1].bEnd, 11);

        QCOMPARE(QString::fromUtf8(LineDiff::unified(a, b, rows, "a/x", "b/x", 2)),
                 QString("--- a/x\n+++ b/x\n"
                         "@@ -1,5 +1,5 @@\n 1\n 2\n-3\n+three\n 4\n 5\n"
                         "@@ -9,2 +9,3 @@\n 9\n 10\n+11\n"));
        // Close hunks merge into one.
        QVERIFY(!LineDiff::unified(a, b, rows, "a", "b", 4).contains("@@ -9"));
        QVERIFY(LineDiff::unified(a, a, LineDiff::align(a, a), "a", "b").isEmpty());
    }

    void inlineWords()
    {
        const LineDiff::InlineChanges c = LineDiff::inlineChanges("int count = 1;", "long count = 12;");
        QCOMPARE(c.a, (QList<QPair<int, int>>{{0, 3}, {12, 1}}));
        QCOMPARE(c.b, (QList<QPair<int, int>>{{0, 4}, {13, 2}}));
        const LineDiff::InlineChanges u = LineDiff::inlineChanges("gr\xC3\xBCn", "gr\xC3\xBCne");
        QCOMPARE(u.a, (QList<QPair<int, int>>{{0, 5}}));   // the whole word, UTF-8 kept together
    }
};

QTEST_MAIN(TstLineDiff)
#include "tst_linediff.moc"
