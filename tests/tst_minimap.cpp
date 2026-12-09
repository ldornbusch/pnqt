#include "testconfig.h"
#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "editor/EditorView.h"
#include "editor/Minimap.h"
#include "editor/SciUtil.h"
#include "editor/ScrollWidth.h"
#include "features/HighlightPatterns.h"
#include "features/Search.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <QElapsedTimer>
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <iterator>

class TstMinimap : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        Settings::ini().setValue("view/minimap", false);
    }

    // A see-through window (window menu slider, overlay): the minimap is as
    // see-through as the text next to it, not a dark block.
    void followsTransparency()
    {
        auto *w = new MainWindow;
        w->resize(900, 600);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        EditorChild *e = w->newDocument();
        QByteArray text;
        for (int i = 0; i < 300; ++i)
            text += "x\n";
        e->editor()->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        e->showNormal();
        e->setGeometry(50, 50, 600, 400);
        e->setMinimapVisible(true);
        e->setTransparency(60);
        QTest::qWait(100);
        Minimap *m = static_cast<EditorView *>(e->editor())->minimap();
        QVERIFY(m);
        const QImage shot = w->grab().toImage();
        const int y = m->height() - 20;   // below the shaded lines
        const QColor mini = shot.pixelColor(m->mapTo(w, QPoint(m->width() - 5, y)));
        const QColor beside = shot.pixelColor(e->editor()->viewport()->mapTo(w, QPoint(e->editor()->viewport()->width() - 10, y)));
        QVERIFY2(std::abs(mini.lightness() - beside.lightness()) < 20,
                 qPrintable(mini.name() + " vs " + beside.name()));
        e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }

    // The editor's horizontal scroll range is the width of the longest line
    // in the whole document: there from the start even when that line is off
    // screen, and gone again when it is deleted.
    void horizontalScrollBarFollowsLongestLine()
    {
        auto *e = new EditorChild;
        e->resize(500, 300);
        e->show();
        QVERIFY(QTest::qWaitForWindowExposed(e));
        auto *view = e->editor();
        auto *bar = view->horizontalScrollBar();
        QByteArray text;
        for (int i = 0; i < 300; ++i)
            text += "short line\n";
        text += QByteArray(400, 'x') + "\nshort\n";   // line 300, far off screen
        view->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        QTRY_VERIFY(bar->maximum() > 0);
        const sptr_t full = view->send(SCI_GETSCROLLWIDTH);
        QVERIFY(full > view->send(SCI_TEXTWIDTH, STYLE_DEFAULT, reinterpret_cast<sptr_t>("x")) * 390);

        // Shorten it (off screen): the range shrinks with it.
        view->send(SCI_SETTARGETRANGE, view->send(SCI_POSITIONFROMLINE, 300) + 200,
                   view->send(SCI_GETLINEENDPOSITION, 300));
        view->send(SCI_REPLACETARGET, 0, reinterpret_cast<sptr_t>(""));
        QTRY_VERIFY(view->send(SCI_GETSCROLLWIDTH) < full * 2 / 3);
        QVERIFY(bar->maximum() > 0);

        // Delete it: no scroll bar any more.
        view->send(SCI_GOTOLINE, 300);
        view->send(SCI_LINEDELETE);
        QTRY_COMPARE(bar->maximum(), 0);

        // Zoom in: the same text needs more room.
        view->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        QTRY_COMPARE(view->send(SCI_GETSCROLLWIDTH), full);
        view->send(SCI_SETZOOM, 5);
        QTRY_VERIFY(view->send(SCI_GETSCROLLWIDTH) > full);
        view->send(SCI_SETZOOM, 0);
        QTRY_COMPARE(view->send(SCI_GETSCROLLWIDTH), full);
        view->send(SCI_SETSAVEPOINT);
        delete e;
    }

    // The fast scan finds the same lines as the plain byte-by-byte count it
    // replaced, on texts of every kind of line end, tabs and UTF-8.
    void widestLinesAsByteByByte()
    {
        auto reference = [](const QByteArray &text, int tab, size_t count) {
            std::vector<std::pair<std::ptrdiff_t, std::ptrdiff_t>> best;
            std::ptrdiff_t line = 0, col = 0;
            auto endLine = [&] {
                if (best.size() < count || col > best.front().first) {
                    best.emplace_back(col, line);
                    std::sort(best.begin(), best.end());
                    if (best.size() > count)
                        best.erase(best.begin());
                }
                ++line;
                col = 0;
            };
            for (qsizetype i = 0; i < text.size(); ++i) {
                const unsigned char c = static_cast<unsigned char>(text[i]);
                if (c == '\n') {
                    endLine();
                } else if (c == '\r') {
                    if (i + 1 < text.size() && text[i + 1] == '\n')
                        ++i;
                    endLine();
                } else if (c == '\t') {
                    col = (col / tab + 1) * tab;
                } else if ((c & 0xC0) != 0x80) {
                    ++col;
                }
            }
            endLine();
            return best;
        };
        const QByteArray pieces[] = {"a", "xyz", "\t", "\n", "\r", "\r\n", "\xC3\xA4", "\xE2\x82\xAC",
                                     "\xF0\x9F\x98\x80", "\xFF", "\x80", "        ", QByteArray(1, '\0')};
        quint32 seed = 12345;
        auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
        for (int round = 0; round < 3000; ++round) {
            QByteArray text;
            const int n = int(next() % 60);
            for (int i = 0; i < n; ++i) {
                const QByteArray &piece = pieces[next() % std::size(pieces)];
                text += next() % 20 == 0 ? piece.repeated(int(next() % 300)) : piece;
            }
            const int tab = int(next() % 8) + 1;
            const size_t count = next() % 10 + 1;
            const auto fast = ScrollWidth::widestLines(text.constData(), text.size(), tab, count);
            if (fast != reference(text, tab, count))
                QFAIL(qPrintable(QStringLiteral("differs for tab %1, count %2: %3")
                                     .arg(tab).arg(count).arg(QString::fromLatin1(text.toHex()))));
        }
        // One very long line far down, in a CR LF file.
        QByteArray text = QByteArray("short\r\n").repeated(10000) + QByteArray(65537, 'x') + "\r\nend";
        const auto best = ScrollWidth::widestLines(text.constData(), text.size(), 4, 8);
        QCOMPARE(best.back(), (std::pair<std::ptrdiff_t, std::ptrdiff_t>(65537, 10000)));
        QCOMPARE(best, reference(text, 4, 8));
    }

    // The scan is fast enough to run after every pause in typing.
    void scrollWidthScanIsFast()
    {
        auto *e = new EditorChild;
        e->show();
        QVERIFY(QTest::qWaitForWindowExposed(e));
        auto *view = e->editor();
        QByteArray text;
        const QByteArray line = "\tsome code(with, arguments); // and a comment, \xc3\xa4\xc3\xb6\xc3\xbc\n";
        while (text.size() < 20 * 1024 * 1024)
            text += line;
        view->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        QElapsedTimer t;
        t.start();
        ScrollWidth::update(view);
        qInfo("scan of 20 MB: %lld ms", t.elapsed());
        QVERIFY(t.elapsed() < 500);
        view->send(SCI_SETSAVEPOINT);
        delete e;
    }

    // The lexer works through the rest of a large file while idle: the
    // minimap is made again only for style changes on its own lines.
    void idleLexingElsewhereDrawsNothing()
    {
        auto *e = new EditorChild;
        e->resize(700, 400);
        e->show();
        QVERIFY(QTest::qWaitForWindowExposed(e));
        auto *view = static_cast<EditorView *>(e->editor());
        e->setMinimapVisible(true);
        Minimap *m = view->minimap();
        const QByteArray block = "int f(int a) {\n    // a comment\n    return a * 2;\n}\n";
        SciUtil::setText(view, block.repeated(60000));   // 3.5 MB
        e->setScheme("cpp");
        QTRY_VERIFY(m->renders() > 0);
        QCoreApplication::processEvents();
        const int renders = m->renders();
        QVERIFY(view->send(SCI_GETENDSTYLED) < view->send(SCI_GETLENGTH) / 2);
        QTRY_COMPARE_WITH_TIMEOUT(view->send(SCI_GETENDSTYLED), view->send(SCI_GETLENGTH), 20000);
        QVERIFY2(m->renders() - renders <= 1, qPrintable(QString::number(m->renders() - renders)));
        view->send(SCI_SETSAVEPOINT);
        delete e;
    }

    void showAndFollow()
    {
        auto *e = new EditorChild;
        e->resize(700, 400);
        e->show();
        QVERIFY(QTest::qWaitForWindowExposed(e));
        auto *view = static_cast<EditorView *>(e->editor());
        QVERIFY(!view->minimap());
        QCOMPARE(view->rightMargin(), 0);

        QByteArray text;
        for (int i = 0; i < 2000; ++i)
            text += "line " + QByteArray::number(i) + " int x = " + QByteArray::number(i * 7) + ";\n";
        view->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        e->setScheme("cpp");

        e->setMinimapVisible(true);
        Minimap *m = view->minimap();
        QVERIFY(m);
        QCOMPARE(view->rightMargin(), Minimap::defaultWidth());
        // At the right edge of the text area, as tall as it.
        QCOMPARE(m->geometry().left(), view->viewport()->geometry().right() + 1);
        QCOMPARE(m->height(), view->viewport()->height());
        // A picture in the editor's colors (scheme + theme): its background,
        // and blocks where the text is, "int" in the color of its style
        // (softened), nothing right of the lines.
        auto colorOf = [view](int message, int style) { return SciUtil::fromBgr(view->send(message, style)); };
        const QColor back = colorOf(SCI_STYLEGETBACK, STYLE_DEFAULT);
        QImage picture = m->image();
        QCOMPARE(picture.size(), m->size());
        QCOMPARE(picture.pixelColor(picture.width() - 2, 1), back);
        QVERIFY(picture.pixelColor(0, 0) != back);                 // "l" of "line 0 ..."
        QCOMPARE(picture.pixelColor(4, 0), back);                  // the space after "line"
        QCOMPARE(picture.pixelColor(0, 2), back);                  // room between the lines
        const QColor keyword = colorOf(SCI_STYLEGETFORE, int(view->send(SCI_GETSTYLEAT, 7)));
        const QColor block = picture.pixelColor(7, 0);             // "line 0 int": the "i"
        QVERIFY2(std::abs(block.hue() - keyword.hue()) <= 3 && block != back, qPrintable(block.name() + " " + keyword.name()));
        // Showing it again costs nothing: the picture is only made when
        // the text, the styles or the position change. (First the lexer
        // finishes the file while idle: it starts again at the minimap's
        // last line, which may make the picture once more.)
        QTRY_COMPARE(view->send(SCI_GETENDSTYLED), view->send(SCI_GETLENGTH));
        QCoreApplication::processEvents();
        const int renders = m->renders();
        m->repaint();
        e->repaint();
        QCoreApplication::processEvents();
        QCOMPARE(m->renders(), renders);
        // Mark All hits show as a stretch in the indicator's color.
        view->send(SCI_SETINDICATORCURRENT, Search::kFindIndicator);
        view->send(SCI_INDICATORFILLRANGE, 0, 4);
        QTRY_VERIFY(m->renders() > renders);
        QVERIFY(m->image().pixelColor(1, 2) != back);              // the whole height of the line
        view->send(SCI_INDICATORCLEARRANGE, 0, 4);
        // Highlight patterns: each in its own color, as in the editor.
        HighlightPatterns::apply(view, {{"^line 0 ", QColor(255, 0, 0)}, {"^line 1 ", QColor(0, 0, 255)}});
        auto pixel = [m](int line) { return m->image().pixelColor(1, line * Minimap::kLineHeight + 2); };
        QTRY_VERIFY(pixel(1).blue() > pixel(1).red() + 50);
        QVERIFY2(pixel(0).red() > pixel(0).blue() + 50 && pixel(0).red() > pixel(0).green() + 50, qPrintable(pixel(0).name()));
        QCOMPARE(pixel(2), back);
        HighlightPatterns::apply(view, {});
        QTRY_COMPARE(m->image().pixelColor(1, 2), back);
        // Typing reaches it.
        view->send(SCI_INSERTTEXT, 0, reinterpret_cast<sptr_t>("    "));
        QTRY_COMPARE(m->image().pixelColor(0, 0), back);
        view->send(SCI_DELETERANGE, 0, 4);
        QTRY_VERIFY(m->image().pixelColor(0, 0) != back);

        // Follows the editor; the shaded lines are the editor's.
        QCOMPARE(m->firstLine(), 0);
        view->send(SCI_SETFIRSTVISIBLELINE, 1000);
        QCoreApplication::processEvents();
        m->sync();
        QCOMPARE(m->shadedLines().first, 1000);
        QVERIFY(m->firstLine() > 0);
        QVERIFY(m->firstLine() <= 1000);

        // No input reaches the shared document.
        QTest::keyClicks(m, "zz");
        QTest::mouseDClick(m, Qt::LeftButton, {}, QPoint(10, 10));
        QCOMPARE(EditorCommands::text(view), text);

        // Click near the top: the clicked line comes into view (centered).
        const int clicked = m->firstLine();
        QTest::mouseClick(m, Qt::LeftButton, {}, QPoint(20, 2));
        m->sync();
        QVERIFY(view->send(SCI_GETFIRSTVISIBLELINE) < 1000);
        const auto [top, bottom] = m->shadedLines();
        QVERIFY2(top <= clicked && clicked < bottom, qPrintable(QString("%1 in %2..%3").arg(clicked).arg(top).arg(bottom)));

        // Drag the shade to the bottom: the editor ends at the last lines.
        QTest::mousePress(m, Qt::LeftButton, {}, QPoint(20, 2));
        QMouseEvent move(QEvent::MouseMove, QPointF(20, m->height() + 50), QPointF(), Qt::NoButton,
                         Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(m, &move);
        QTest::mouseRelease(m, Qt::LeftButton, {}, QPoint(20, m->height()));
        m->sync();
        QVERIFY(m->shadedLines().second >= 1999);

        // The overlay's top padding moves it along (only the viewport resizes).
        view->setTopPadding(30);
        QCoreApplication::processEvents();
        QCOMPARE(m->geometry().left(), view->viewport()->geometry().right() + 1);
        QCOMPARE(m->geometry().bottom(), view->viewport()->geometry().bottom());
        view->setTopPadding(0);

        // Splits get their own minimap; off removes them all.
        e->split(Qt::Vertical);
        QCOMPARE(e->views().size(), 2);
        QVERIFY(static_cast<EditorView *>(e->views().at(1))->minimap());
        e->setMinimapVisible(false);
        for (ScintillaEditBase *v : e->views()) {
            QVERIFY(!static_cast<EditorView *>(v)->minimap());
            QCOMPARE(static_cast<EditorView *>(v)->rightMargin(), 0);
        }
        e->setMinimapVisible(true);
        e->closeView();

        // Theme change restyles it.
        ThemeManager::instance().setMode(ThemeManager::Mode::Night);
        QCOMPARE(view->minimap()->image().pixelColor(view->minimap()->width() - 2, 1), colorOf(SCI_STYLEGETBACK, STYLE_DEFAULT));
        QVERIFY(colorOf(SCI_STYLEGETBACK, STYLE_DEFAULT) != back);
        ThemeManager::instance().setMode(ThemeManager::Mode::Light);

        // Destroyed with the window, minimaps still on.
        view->send(SCI_SETSAVEPOINT);
        delete e;
    }

    void newWindowsFollowSetting()
    {
        Settings::ini().setValue("view/minimap", true);
        EditorChild e;
        QVERIFY(static_cast<EditorView *>(e.editor())->minimap());
        Settings::ini().setValue("view/minimap", false);
    }

    // Files that are not text and large files open without the minimap
    // (noise or gray blocks); View > Minimap switches it on again.
    void offForBinaryAndLargeFiles()
    {
        QTemporaryDir dir;
        auto write = [&dir](const QString &name, const QByteArray &bytes) {
            QFile f(dir.filePath(name));
            f.open(QIODevice::WriteOnly);
            f.write(bytes);
            return f.fileName();
        };
        QByteArray binary;
        for (int i = 0; i < 256; ++i)
            binary += char(i);
        const QByteArray text = QByteArray("line\n").repeated(200);
        struct Limits {
            ~Limits() { EditorChild::setFileSizeLimits(32ll * 1024 * 1024, 1024ll * 1024 * 1024); }
        } restore;
        EditorChild::setFileSizeLimits(text.size() - 1, 1024ll * 1024 * 1024);
        Settings::ini().setValue("view/minimap", true);
        auto minimapAfterLoading = [](const QString &path) {
            EditorChild e;
            QString error;
            if (!e.load(path, &error))
                return -1;
            const bool on = e.minimapVisible();
            if (!on) {   // View > Minimap still works
                e.setMinimapVisible(true);
                if (!static_cast<EditorView *>(e.editor())->minimap())
                    return -2;
            }
            return int(on);
        };
        QCOMPARE(minimapAfterLoading(write("data.bin", binary)), 0);
        QCOMPARE(minimapAfterLoading(write("large.txt", text)), 0);
        QCOMPARE(minimapAfterLoading(write("small.txt", "small\n")), 1);
        Settings::ini().setValue("view/minimap", false);
    }
};

QTEST_MAIN(TstMinimap)
#include "tst_minimap.moc"
