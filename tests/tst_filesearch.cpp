#include "testconfig.h"
#include "features/FileSearch.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace FileSearch;

namespace {

void write(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

Request req(const QString &text)
{
    Request r;
    r.findText = text;
    return r;
}

} // namespace

class TstFileSearch : public QObject {
    Q_OBJECT
private slots:
    void plainCaseAndWholeWord()
    {
        const QByteArray text = "foo Foo\r\nfood\nbar\rFOO_x foo";
        QVector<Match> m = searchText(req("foo"), "a", text);
        QCOMPARE(m.size(), 3);
        QCOMPARE(m[0].line, 1);
        QCOMPARE(m[0].ranges.size(), 2);
        QCOMPARE(m[1].line, 2);
        QCOMPARE(m[2].line, 4);   // \r alone ends line 3
        QCOMPARE(m[2].text, QString("FOO_x foo"));

        Request r = req("foo");
        r.matchCase = true;
        r.wholeWord = true;
        m = searchText(r, "a", text);
        QCOMPARE(m.size(), 2);
        QCOMPARE(m[0].ranges, (QVector<QPair<int, int>>{{0, 3}}));
        QCOMPARE(m[1].ranges, (QVector<QPair<int, int>>{{6, 3}}));
    }

    void regexAndUnicodeColumns()
    {
        Request r = req("gr(ü|ue)n");
        r.regex = true;
        const QVector<Match> m = searchText(r, "a", QByteArray("Grün und gruen\n"));
        QCOMPARE(m.size(), 1);
        QCOMPARE(m[0].ranges, (QVector<QPair<int, int>>{{0, 4}, {9, 5}}));   // UTF-16 columns

        Request bad = req("(");
        bad.regex = true;
        QVERIFY(!validate(bad).isEmpty());
        QVERIFY(!validate(req("")).isEmpty());
        QVERIFY(validate(req("x")).isEmpty());
    }

    void multiLine()
    {
        // Only patterns with a line break search across lines.
        Request plain = req("a\\nb");
        QVERIFY(!isMultiLine(plain));            // backslash expressions off: literal "\n"
        plain.backslashes = true;
        QVERIFY(isMultiLine(plain));
        Request re = req("foo\\s+bar");
        re.regex = true;
        QVERIFY(!isMultiLine(re));               // \s stays within the line, like PN
        re.findText = "foo\\\\n";             // escaped backslash, then n: no line break
        QVERIFY(!isMultiLine(re));
        re.findText = "end;\\n\\s*\\}";
        QVERIFY(isMultiLine(re));

        // \n matches CRLF, LF and CR; ranges stop at the line end; the end is kept.
        const QByteArray text = "x\r\nint f() {\r\n  return 1; end;\r\n}\nend;\n  }\rend;\n";
        QVector<Match> m = searchText(re, "a", text);
        QCOMPARE(m.size(), 2);
        QCOMPARE(m[0].line, 3);
        QCOMPARE(m[0].ranges, (QVector<QPair<int, int>>{{12, 4}}));
        QCOMPARE(m[0].endLine, 4);
        QCOMPARE(m[0].endColumn, 1);
        QCOMPARE(m[1].line, 5);
        QCOMPARE(m[1].endLine, 6);
        QCOMPARE(m[1].endColumn, 3);

        // A pattern written with \r\n finds LF files too; a match ending in the
        // line break ends at column 0 of the next line.
        Request crlf = req("^end;\\r\\n");
        crlf.regex = true;
        m = searchText(crlf, "a", text);
        QCOMPARE(m.size(), 2);
        QCOMPARE(m[0].line, 5);
        QCOMPARE(m[0].endLine, 6);
        QCOMPARE(m[0].endColumn, 0);
        QCOMPARE(m[1].line, 7);

        // Plain text with backslash expressions; whole word applies too.
        Request p2 = req("1; end;\\r\\n}");
        p2.backslashes = true;
        m = searchText(p2, "a", text);
        QCOMPARE(m.size(), 1);
        QCOMPARE(m[0].line, 3);
        QCOMPARE(m[0].ranges, (QVector<QPair<int, int>>{{9, 7}}));

        // Two matches starting on one line share its row.
        Request two = req("a\\n");
        two.regex = true;
        m = searchText(two, "a", "a a\nb\n");
        QCOMPARE(m.size(), 1);
        QCOMPARE(m[0].ranges.size(), 1);   // only the "a" before the line break
        m = searchText(two, "a", "a\na\n");
        QCOMPARE(m.size(), 2);
    }

    void masks()
    {
        QVERIFY(matchesMasks("a.cpp", "*.cpp;*.h"));
        QVERIFY(matchesMasks("a.h", "*.cpp, *.h"));
        QVERIFY(!matchesMasks("a.txt", "*.cpp;*.h"));
        QVERIFY(matchesMasks("Makefile", "*.*"));
        QVERIFY(matchesMasks("Makefile", ""));
    }

    void folderSearch()
    {
        QTemporaryDir dir;
        const QString root = dir.path();
        write(root + "/a.cpp", "int needle = 1;\n");
        write(root + "/sub/b.h", "// needle\nneedle needle\n");
        write(root + "/sub/c.txt", "needle\n");
        write(root + "/.hidden/d.cpp", "needle\n");
        write(root + "/bin.cpp", QByteArray("needle\0\0\0", 9));
        write(root + "/open.cpp", "nothing on disk\n");
        write(root + "/utf16.cpp", QByteArray("\xFF\xFEn\0e\0e\0d\0l\0e\0\n\0", 16));

        Request r = req("needle");
        r.folders << root;
        r.masks = "*.cpp;*.h";
        r.openDocuments.insert(root + "/open.cpp", "unsaved needle\n");
        Searcher s;
        QSignalSpy found(&s, &Searcher::matchesFound);
        QSignalSpy done(&s, &Searcher::finished);
        s.start(r);
        QVERIFY(done.wait(5000));
        QStringList files;
        int lines = 0;
        for (const QList<QVariant> &args : found) {
            const auto batch = args.at(0).value<QVector<Match>>();
            files << QFileInfo(batch.first().file).fileName();
            lines += int(batch.size());
        }
        files.sort();
        QCOMPARE(files, (QStringList{"a.cpp", "b.h", "open.cpp", "utf16.cpp"}));
        QCOMPARE(lines, 5);
        const auto summary = done.first().at(0).value<Summary>();
        QCOMPARE(summary.lines, 5);
        QCOMPARE(summary.files, 4);
        QCOMPARE(summary.skipped.size(), 1);   // bin.cpp
        QVERIFY(!summary.cancelled);

        // Hidden folders on request; no subfolders.
        r.includeHidden = true;
        r.subfolders = false;
        found.clear();
        done.clear();
        s.start(r);
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().at(0).value<Summary>().files, 3);   // a, open, utf16 (top level only)
        r.subfolders = true;
        done.clear();
        s.start(r);
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().at(0).value<Summary>().files, 5);   // + .hidden/d.cpp
    }

    void restartDropsOldResults()
    {
        QTemporaryDir dir;
        for (int i = 0; i < 200; ++i)
            write(dir.path() + QString("/f%1.txt").arg(i), "alpha\nbeta\n");
        Searcher s;
        QSignalSpy found(&s, &Searcher::matchesFound);
        QSignalSpy done(&s, &Searcher::finished);
        Request a = req("alpha");
        a.folders << dir.path();
        s.start(a);
        Request b = req("beta");
        b.folders << dir.path();
        s.start(b);   // cancels the first one
        QVERIFY(done.wait(5000));
        QTest::qWait(50);
        QCOMPARE(done.size(), 1);
        for (const QList<QVariant> &args : found)
            QCOMPARE(args.at(0).value<QVector<Match>>().first().text, QString("beta"));
        QCOMPARE(done.first().at(0).value<Summary>().files, 200);
    }
};

QTEST_GUILESS_MAIN(TstFileSearch)
#include "tst_filesearch.moc"
