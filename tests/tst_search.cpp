#include "testconfig.h"
#include "editor/EditorCommands.h"
#include "features/Search.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QTest>

using Search::Options;
using Search::Result;

class TstSearch : public QObject {
    Q_OBJECT
    ScintillaEditBase sci;

    void setText(const char *t, int caret = 0)
    {
        sci.send(SCI_SETCODEPAGE, SC_CP_UTF8);
        sci.sends(SCI_SETTEXT, 0, t);
        sci.send(SCI_SETSEL, caret, caret);
    }
    QByteArray selected()
    {
        const sptr_t s = sci.send(SCI_GETSELECTIONSTART), e = sci.send(SCI_GETSELECTIONEND);
        return EditorCommands::text(&sci).mid(int(s), int(e - s));
    }
    int selStart() { return int(sci.send(SCI_GETSELECTIONSTART)); }

private slots:
    void findWrapsAround()
    {
        setText("foo bar foo", 5);
        Options o;
        o.findText = QStringLiteral("foo");
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selStart(), 8);
        QCOMPARE(Search::findNext(&sci, o), Result::FoundAfterWrap);
        QCOMPARE(selStart(), 0);
        o.wrap = false;
        sci.send(SCI_SETSEL, 9, 9);
        QCOMPARE(Search::findNext(&sci, o), Result::NotFound);
    }

    void findUp()
    {
        setText("ab ab ab", 5);
        Options o;
        o.findText = QStringLiteral("ab");
        o.searchUp = true;
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selStart(), 3);
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selStart(), 0);
        QCOMPARE(Search::findNext(&sci, o), Result::FoundAfterWrap);
        QCOMPARE(selStart(), 6);
    }

    void caseAndWholeWord()
    {
        setText("Foo food foo");
        Options o;
        o.findText = QStringLiteral("foo");
        o.matchCase = true;
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selStart(), 4);   // "food"
        o.wholeWord = true;
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selStart(), 9);
    }

    void regexAndBadPattern()
    {
        setText("x1 y22 z333");
        Options o;
        o.regex = true;
        o.findText = QStringLiteral("[a-z](\\d+)");
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selected(), QByteArray("x1"));
        o.findText = QStringLiteral("(unclosed");
        QCOMPARE(Search::findNext(&sci, o), Result::BadPattern);
    }

    void regexReplaceAllWithGroups()
    {
        setText("a=1, b=22");
        Options o;
        o.regex = true;
        o.findText = QStringLiteral("(\\w)=(\\d+)");
        o.replaceText = QStringLiteral("$2:\\1");
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("1:a, 22:b"));
        sci.send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("a=1, b=22"));
    }

    // PCRE: look-behind, named groups, \< \>, case conversion, non-ASCII
    // text (UTF-8 byte positions vs. UTF-16 indexes), search up, Mark All.
    void pcreFeatures()
    {
        Options o;
        o.regex = true;
        o.matchCase = true;
        setText("price: $10, cost: 20, $30");
        o.findText = QStringLiteral("(?<=\\$)\\d+");
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selected(), QByteArray("10"));
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selected(), QByteArray("30"));
        QCOMPARE(Search::findNext(&sci, o), Result::FoundAfterWrap);
        QCOMPARE(selected(), QByteArray("10"));

        setText("key=value; other=thing");
        o.findText = QStringLiteral("(?<k>\\w+)=(?<v>\\w+)");
        o.replaceText = QStringLiteral("${v}=${k}");
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("value=key; thing=other"));

        setText("cat concat cat_x cat");
        o.findText = QStringLiteral("\\<cat\\>");
        o.replaceText = QStringLiteral("\\U$&\\E!");
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("CAT! concat cat_x CAT!"));

        setText("hello world");
        o.findText = QStringLiteral("(\\w+)");
        o.replaceText = QStringLiteral("\\u$1");
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("Hello World"));

        // \xHH and \x{HHHH} insert a character by its code.
        setText("a-b");
        o.findText = QStringLiteral("-");
        o.replaceText = QStringLiteral("\\x41\\x{e9}\\x{1F600}\\xZZ");
        QCOMPARE(Search::replaceAll(&sci, o), 1);
        QCOMPARE(EditorCommands::text(&sci), QString::fromUtf8("aAé😀xZZb").toUtf8());

        // Non-ASCII before the match: positions must still line up.
        setText("Grüße 😀 aus Köln");
        o.findText = QStringLiteral("K\\w+");
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selected(), QByteArray("Köln"));
        o.findText = QStringLiteral("\\p{L}+");
        o.searchUp = true;
        QCOMPARE(Search::findNext(&sci, o), Result::Found);
        QCOMPARE(selected(), QByteArray("aus"));
        o.searchUp = false;
        QCOMPARE(Search::markAll(&sci, o), 3);
        o.replaceText = QStringLiteral("[$0]");
        QCOMPARE(Search::replaceAll(&sci, o), 3);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("[Grüße] 😀 [aus] [Köln]"));

        // ^ and $ per line; Replace replaces the selected match first.
        setText("a\nb\nc");
        o.findText = QStringLiteral("^");
        o.replaceText = QStringLiteral("> ");
        QCOMPARE(Search::replaceAll(&sci, o), 3);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("> a\n> b\n> c"));
        setText("one two");
        o.findText = QStringLiteral("t(\\w)o");
        o.replaceText = QStringLiteral("T$1O");
        sci.send(SCI_SETSEL, 4, 7);
        QCOMPARE(Search::replace(&sci, o), Result::NotFound);   // replaced; no further match
        QCOMPARE(EditorCommands::text(&sci), QByteArray("one TwO"));

        o.findText = QStringLiteral("(?<=x");
        QCOMPARE(Search::findNext(&sci, o), Result::BadPattern);
        QVERIFY(!Search::patternError(o).isEmpty());
    }

    void replaceAllLongerAndInSelection()
    {
        setText("aaa");
        Options o;
        o.findText = QStringLiteral("a");
        o.replaceText = QStringLiteral("aa");
        QCOMPARE(Search::replaceAll(&sci, o), 3);   // no endless loop
        QCOMPARE(EditorCommands::text(&sci), QByteArray("aaaaaa"));

        setText("x x x x");
        sci.send(SCI_SETSEL, 2, 5);
        o.findText = QStringLiteral("x");
        o.replaceText = QStringLiteral("y");
        o.inSelection = true;
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("x y y x"));
    }

    void emptyRegexMatches()
    {
        setText("ab\ncd");
        Options o;
        o.regex = true;
        o.findText = QStringLiteral("^");
        o.replaceText = QStringLiteral("> ");
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("> ab\n> cd"));
    }

    void replaceOneThenNext()
    {
        setText("cat cat");
        Options o;
        o.findText = QStringLiteral("cat");
        o.replaceText = QStringLiteral("dog");
        QCOMPARE(Search::replace(&sci, o), Result::Found);   // selection wasn't a match: just finds
        QCOMPARE(selStart(), 0);
        QCOMPARE(Search::replace(&sci, o), Result::Found);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("dog cat"));
        QCOMPARE(selStart(), 4);
    }

    void backslashes()
    {
        QCOMPARE(Search::expandBackslashes(QStringLiteral("a\\tb\\n\\\\\\x41")), QByteArray("a\tb\n\\A"));
        setText("a\tb");
        Options o;
        o.findText = QStringLiteral("\\t");
        o.replaceText = QStringLiteral("\\n");
        o.backslashes = true;
        QCOMPARE(Search::replaceAll(&sci, o), 1);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("a\nb"));
    }

    void markAllCounts()
    {
        setText("one two one three one");
        Options o;
        o.findText = QStringLiteral("one");
        QCOMPARE(Search::markAll(&sci, o), 3);
        QCOMPARE(int(sci.send(SCI_INDICATORVALUEAT, Search::kFindIndicator, 9)), 1);
        Search::clearMarks(&sci);
        QCOMPARE(int(sci.send(SCI_INDICATORVALUEAT, Search::kFindIndicator, 9)), 0);
    }

    void wordAtCaret()
    {
        setText("int someVariable = 1;", 8);
        QCOMPARE(Search::wordAtCaret(&sci), QStringLiteral("someVariable"));
    }

    // Invalid UTF-8 bytes stay in the document as they are: positions
    // behind them must still be right (one byte each, not a U+FFFD's three).
    void regexBehindInvalidBytes()
    {
        setText("\xFF\xC3 a=1 \xC3\xA9 b=2");
        Options o;
        o.regex = true;
        o.findText = QStringLiteral("(\\w)=(\\d)");
        o.replaceText = QStringLiteral("$2$1");
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("\xFF\xC3 1a \xC3\xA9 2b"));

        // A U+FEFF inside the text counts as a character (Qt's fromUcs4
        // would drop it and shift every match behind it).
        setText("\xFF a=1 \xEF\xBB\xBF b=2");
        QCOMPARE(Search::replaceAll(&sci, o), 2);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("\xFF 1a \xEF\xBB\xBF 2b"));
        // \x{FEFF} in a pattern finds it.
        o.findText = QStringLiteral("\\x{FEFF}");
        o.replaceText = QStringLiteral("|");
        QCOMPARE(Search::replaceAll(&sci, o), 1);
        QCOMPARE(EditorCommands::text(&sci), QByteArray("\xFF 1a | 2b"));
    }
};

QTEST_MAIN(TstSearch)
#include "tst_search.moc"
