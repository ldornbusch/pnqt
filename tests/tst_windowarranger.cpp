#include "testconfig.h"

#include "app/WindowArranger.h"

#include <QTest>

using WindowArranger::Item;

// Window > Arrange Naturally: the layout itself (no widgets).
class TstWindowArranger : public QObject {
    Q_OBJECT

    static Item item(int lines, int columns)
    {
        Item it;
        it.lines = lines;
        it.columns = columns;
        it.lineHeight = 10;
        it.charWidth = 8;
        it.chrome = QSize(60, 40);
        return it;
    }
    static void checkInside(const QList<QRect> &rects, const QSize &area)
    {
        for (int i = 0; i < rects.size(); ++i) {
            QVERIFY2(QRect(QPoint(), area).contains(rects[i]), qPrintable(QString("window %1 outside").arg(i)));
            for (int j = i + 1; j < rects.size(); ++j)
                QVERIFY2(!rects[i].intersects(rects[j]), qPrintable(QString("windows %1 and %2 overlap").arg(i).arg(j)));
        }
    }
    static QList<QRect> tile(int n, const QSize &area, bool sideBySide)
    {
        QList<QRect> r;
        for (int i = 0; i < n; ++i)
            r << (sideBySide ? QRect(i * area.width() / n, 0, area.width() / n, area.height())
                             : QRect(0, i * area.height() / n, area.width(), area.height() / n));
        return r;
    }

private slots:
    void allFit()
    {
        // Everything fits: every window complete and only as tall as needed.
        const QList<Item> items{item(2, 20), item(30, 60), item(50, 80)};
        const QSize area(1600, 900);
        const QList<QRect> r = WindowArranger::arrange(items, area);
        checkInside(r, area);
        for (int i = 0; i < items.size(); ++i) {
            QCOMPARE(items[i].visibleLines(r[i].size()), items[i].lines);
            QCOMPARE(r[i].height(), items[i].natural().height());
            QVERIFY(r[i].width() >= items[i].natural().width());
        }
        // The two-line window is the smallest.
        QVERIFY(r[0].height() < r[1].height());
    }

    void someDontFit()
    {
        // A long file can't be shown completely; the small ones are, and the
        // long one gets the rest of the area.
        const QList<Item> items{item(2, 20), item(40, 70), item(500, 100), item(25, 60)};
        const QSize area(1400, 800);
        const QList<QRect> r = WindowArranger::arrange(items, area);
        checkInside(r, area);
        QCOMPARE(items[0].visibleLines(r[0].size()), 2);
        QCOMPARE(items[1].visibleLines(r[1].size()), 40);
        QCOMPARE(items[3].visibleLines(r[3].size()), 25);
        QVERIFY(items[2].visibleLines(r[2].size()) >= 70);   // most of the height
        // At least as good as plain tiling either way.
        const double s = WindowArranger::score(items, r);
        QVERIFY(s >= WindowArranger::score(items, tile(4, area, true)));
        QVERIFY(s >= WindowArranger::score(items, tile(4, area, false)));
    }

    void rowsWhenWide()
    {
        // Wide, short windows in a flat area are packed in rows.
        const QList<Item> items{item(10, 120), item(10, 120), item(12, 120), item(200, 100)};
        const QSize area(1100, 600);
        const QList<QRect> r = WindowArranger::arrange(items, area);
        checkInside(r, area);
        for (int i = 0; i < 3; ++i)
            QCOMPARE(items[i].visibleLines(r[i].size()), items[i].lines);
        const double s = WindowArranger::score(items, r);
        QVERIFY(s >= WindowArranger::score(items, tile(4, area, true)));
        QVERIFY(s >= WindowArranger::score(items, tile(4, area, false)));
    }

    void crowded()
    {
        // Far too many big windows: still inside the area, no overlaps.
        QList<Item> items;
        for (int i = 0; i < 12; ++i)
            items << item(300 + i, 120);
        const QSize area(1200, 700);
        const QList<QRect> r = WindowArranger::arrange(items, area);
        QCOMPARE(r.size(), items.size());
        checkInside(r, area);
    }

    void tinyArea()
    {
        // Nothing fits even at the minimum size: falls back to tiling.
        const QList<Item> items{item(100, 100), item(100, 100)};
        const QList<QRect> r = WindowArranger::arrange(items, QSize(150, 60));
        QCOMPARE(r.size(), 2);
        checkInside(r, QSize(150, 60));
    }
};

QTEST_MAIN(TstWindowArranger)
#include "tst_windowarranger.moc"
