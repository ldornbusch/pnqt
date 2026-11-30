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
};

QTEST_MAIN(TstSearch)
#include "tst_search.moc"
