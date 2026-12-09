#include "testconfig.h"
#include "app/RecentFiles.h"
#include "editor/EditorCommands.h"
#include "schemes/Scheme.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace EditorCommands;

namespace {

// Sets text; '|' marks the caret, or two '|' mark a selection.
void setText(ScintillaEditBase &sci, QByteArray t)
{
    const int a = t.indexOf('|');
    t.remove(a, 1);
    const int b = t.indexOf('|');
    if (b >= 0)
        t.remove(b, 1);
    sci.send(SCI_SETEOLMODE, SC_EOL_LF);
    sci.sends(SCI_SETTEXT, 0, t.constData());
    sci.send(SCI_SETSEL, a, b >= 0 ? b : a);
}

Scheme cScheme()
{
    Scheme s;
    s.lineComment = QStringLiteral("//");
    s.blockCommentStart = QStringLiteral("/*");
    s.blockCommentEnd = QStringLiteral("*/");
    return s;
}

} // namespace

class TstEditorCommands : public QObject {
    Q_OBJECT
    ScintillaEditBase sci;

private slots:
    void init() { sci.send(SCI_SETCODEPAGE, SC_CP_UTF8); sci.send(SCI_EMPTYUNDOBUFFER); }

    void stripTrailingWholeDocument()
    {
        setText(sci, "a  \n\tb\t\nc|");
        stripTrailingBlanks(&sci);
        QCOMPARE(text(&sci), QByteArray("a\n\tb\nc"));
        sci.send(SCI_UNDO);   // one undo step
        QCOMPARE(text(&sci), QByteArray("a  \n\tb\t\nc"));
    }

    void stripTrailingSelectionOnly()
    {
        setText(sci, "a  \n|b  \n|c  ");
        stripTrailingBlanks(&sci);
        QCOMPARE(text(&sci), QByteArray("a  \nb\nc  "));
    }

    void keepsCrLf()
    {
        sci.sends(SCI_SETTEXT, 0, "a \r\nb \r\n");
        sci.send(SCI_SETEOLMODE, SC_EOL_CRLF);
        stripTrailingBlanks(&sci);
        QCOMPARE(text(&sci), QByteArray("a\r\nb\r\n"));
    }

    // Scripts and tools with "text filter": the selection out, the output
    // in its place, line endings of the document, no extra final newline.
    void filterRoundTrip()
    {
        setText(sci, "one\r\n|b a|\r\nend");
        sci.send(SCI_SETEOLMODE, SC_EOL_CRLF);
        const FilterInput in = filterInput(&sci, false);
        QCOMPARE(in.text, QByteArray("b a"));
        QVERIFY(applyFilterResult(&sci, in, "x\ny\n"));
        QCOMPARE(text(&sci), QByteArray("one\r\nx\r\ny\r\nend"));
        sci.send(SCI_UNDO);   // one undo step
        QCOMPARE(text(&sci), QByteArray("one\r\nb a\r\nend"));
        // Nothing selected: the whole document. Changed meanwhile: refused.
        sci.send(SCI_SETEMPTYSELECTION, 0);
        const FilterInput all = filterInput(&sci, false);
        QCOMPARE(all.text, text(&sci));
        sci.send(SCI_APPENDTEXT, 1, reinterpret_cast<sptr_t>("!"));
        QVERIFY(!applyFilterResult(&sci, all, "gone"));
        QCOMPARE(text(&sci), QByteArray("one\r\nb a\r\nend!"));
    }

    void compress()
    {
        setText(sci, "\t  x   =\t\t1;  |");
        compressWhitespace(&sci);
        QCOMPARE(text(&sci), QByteArray("\t  x = 1; "));
    }

    void removeBlank()
    {
        setText(sci, "a\n\n  \nb\n\t\nc|");
        removeBlankLines(&sci);
        QCOMPARE(text(&sci), QByteArray("a\nb\nc"));
    }

    void join()
    {
        setText(sci, "|one\ntwo\nthree|\nfour");
        joinLines(&sci);
        QCOMPARE(text(&sci), QByteArray("one two three\nfour"));
        setText(sci, "a|b\nc");
        joinLines(&sci);
        QCOMPARE(text(&sci), QByteArray("ab c"));
    }

    void lineComments()
    {
        const Scheme s = cScheme();
        setText(sci, "|int a;\n\n    int b;\n|x");
        QVERIFY(commentLine(&sci, s));
        QCOMPARE(text(&sci), QByteArray("// int a;\n\n    // int b;\nx"));
        QVERIFY(uncomment(&sci, s));
        QCOMPARE(text(&sci), QByteArray("int a;\n\n    int b;\nx"));
    }

    void streamComment()
    {
        const Scheme s = cScheme();
        setText(sci, "f(|a + b|);");
        QVERIFY(commentStream(&sci, s));
        QCOMPARE(text(&sci), QByteArray("f(/* a + b */);"));
        QVERIFY(uncomment(&sci, s));   // selection still covers the comment
        QCOMPARE(text(&sci), QByteArray("f(a + b);"));
    }

    void blockComment()
    {
        const Scheme s = cScheme();
        setText(sci, "  |a;\n  b;|\nc;");
        QVERIFY(commentBlock(&sci, s));
        QCOMPARE(text(&sci), QByteArray("  /*\n  a;\n  b;\n  */\nc;"));
        QVERIFY(uncomment(&sci, s));
        QCOMPARE(text(&sci), QByteArray("  a;\n  b;\nc;"));
    }

    void noCommentTokens()
    {
        Scheme plain;
        setText(sci, "a|");
        QVERIFY(!commentLine(&sci, plain));
        QVERIFY(!commentStream(&sci, plain));
        QCOMPARE(text(&sci), QByteArray("a"));
    }

    void tabsAndSpaces()
    {
        sci.send(SCI_SETTABWIDTH, 4);
        setText(sci, "\tx\ty\n  \tz|");
        tabsToSpaces(&sci);
        QCOMPARE(text(&sci), QByteArray("    x   y\n    z"));
        setText(sci, "        a\n      b  c|");
        spacesToTabs(&sci);
        QCOMPARE(text(&sci), QByteArray("\t\ta\n\t  b  c"));
    }

    void eolConversion()
    {
        sci.sends(SCI_SETTEXT, 0, "a\r\nb\nc\r");
        setEolMode(&sci, TextFile::Eol::Lf, true);
        QCOMPARE(text(&sci), QByteArray("a\nb\nc\n"));
        QCOMPARE(int(sci.send(SCI_GETEOLMODE)), SC_EOL_LF);
    }

    void bookmarks()
    {
        defineBookmarkMarkers(&sci);
        setText(sci, "0\n1\n2\n3\n4|");
        QVERIFY(!hasBookmarks(&sci));
        gotoLine(&sci, 2);
        toggleBookmark(&sci);
        gotoLine(&sci, 4);
        toggleBookmark(&sci);
        QVERIFY(hasBookmarks(&sci));
        gotoLine(&sci, 5);
        nextBookmark(&sci);   // wraps to line 2
        QCOMPARE(int(sci.send(SCI_LINEFROMPOSITION, sci.send(SCI_GETCURRENTPOS))), 1);
        previousBookmark(&sci);   // wraps to line 4
        QCOMPARE(int(sci.send(SCI_LINEFROMPOSITION, sci.send(SCI_GETCURRENTPOS))), 3);
        clearBookmarks(&sci);
        QVERIFY(!hasBookmarks(&sci));

        gotoLine(&sci, 3);
        setNumberedBookmark(&sci, 7);
        gotoLine(&sci, 1);
        QVERIFY(jumpToNumberedBookmark(&sci, 7));
        QCOMPARE(int(sci.send(SCI_LINEFROMPOSITION, sci.send(SCI_GETCURRENTPOS))), 2);
        QVERIFY(!jumpToNumberedBookmark(&sci, 1));
    }

    void recentFiles()
    {
        QTemporaryDir dir;
        RecentFiles mru(3);
        for (const char *f : {"/a/1.txt", "/a/2.txt", "/a/3.txt", "/a/4.txt"})
            mru.add(QString::fromLatin1(f));
        QCOMPARE(mru.files(), QStringList({absPath("/a/4.txt"), absPath("/a/3.txt"), absPath("/a/2.txt")}));
        mru.add(QStringLiteral("/a/2.txt"));   // moves to the top, no duplicate
        QCOMPARE(mru.files(), QStringList({absPath("/a/2.txt"), absPath("/a/4.txt"), absPath("/a/3.txt")}));
        mru.remove(QStringLiteral("/a/4.txt"));
        QCOMPARE(mru.files().size(), 2);

        QSettings ini(dir.filePath(QStringLiteral("t.ini")), QSettings::IniFormat);
        mru.save(ini, QStringLiteral("mru"));
        RecentFiles loaded(3);
        loaded.load(ini, QStringLiteral("mru"));
        QCOMPARE(loaded.files(), mru.files());
    }
};

QTEST_MAIN(TstEditorCommands)
#include "tst_editorcommands.moc"
