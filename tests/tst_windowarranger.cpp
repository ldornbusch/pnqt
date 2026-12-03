#include "testconfig.h"

#include "app/WindowArranger.h"

#include <QElapsedTimer>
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

    void variants()
    {
        // Trade-offs: a long file, a wide file and two small ones in too
        // little room. Pressing again shows other weighings.
        const QList<Item> items{item(300, 70), item(40, 160), item(8, 30), item(12, 40)};
        const QSize area(1000, 600);
        const QList<WindowArranger::Variant> v = WindowArranger::variants(items, area, 0);
        QVERIFY(v.size() >= 2);   // only real compromises are offered
        QCOMPARE(v.first().name, QString("Balanced"));
        QCOMPARE(v.first().rects, WindowArranger::arrange(items, area));
        for (int i = 0; i < v.size(); ++i) {
            checkInside(v[i].rects, area);
            for (int j = i + 1; j < v.size(); ++j)
                QVERIFY2(v[i].rects != v[j].rects, qPrintable(v[i].name + " = " + v[j].name));
        }
        // The variants keep their promises.
        auto find = [&v](const char *name) -> const QList<QRect> * {
            for (const WindowArranger::Variant &x : v)
                if (x.name == name)
                    return &x.rects;
            return nullptr;
        };
        auto lines = [&items](const QList<QRect> &r, int i) { return items[i].visibleLines(r[i].size()); };
        if (const QList<QRect> *a = find("Active window first"))
            QVERIFY(lines(*a, 0) >= lines(v.first().rects, 0));
        if (const QList<QRect> *m = find("Most lines")) {
            int sm = 0, sb = 0;
            for (int i = 0; i < items.size(); ++i) {
                sm += lines(*m, i);
                sb += lines(v.first().rects, i);
            }
            QVERIFY(sm >= sb);
        }
        // No active window: no "Active window first".
        for (const WindowArranger::Variant &x : WindowArranger::variants(items, area))
            QVERIFY(x.name != "Active window first");
        // Ten windows stay quick (every subset is tried).
        QList<Item> many;
        for (int i = 0; i < 10; ++i)
            many << item(20 + 37 * i % 200, 40 + 13 * i % 90);
        QElapsedTimer t;
        t.start();
        const QList<WindowArranger::Variant> mv = WindowArranger::variants(many, QSize(1600, 900), 3);
        QVERIFY2(t.elapsed() < 1500, qPrintable(QString::number(t.elapsed())));
        for (const WindowArranger::Variant &x : mv)
            checkInside(x.rects, QSize(1600, 900));
        qInfo() << "10 windows:" << t.elapsed() << "ms," << mv.size() << "variants";
    }
};

QTEST_MAIN(TstWindowArranger)
#include "tst_windowarranger.moc"
