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
};

QTEST_MAIN(TstLineDiff)
#include "tst_linediff.moc"
