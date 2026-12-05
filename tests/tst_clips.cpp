#include "testconfig.h"
#include "clips/ClipSession.h"
#include "clips/TextClips.h"
#include "editor/EditorCommands.h"

#include <QDir>
#include <QKeyEvent>
#include <QTest>

using namespace TextClips;

class TstClips : public QObject {
    Q_OBJECT
    static QByteArray text(ScintillaEditBase *s) { return EditorCommands::text(s); }
    static void key(ScintillaEditBase *s, Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier)
    {
        QKeyEvent e(QEvent::KeyPress, k, m);
        ClipSession *c = ClipSession::active(s);
        QVERIFY(c);
        QVERIFY(c->handleKey(&e));
    }
    static void type(ScintillaEditBase *s, const char *t) { s->send(SCI_REPLACESEL, 0, sptr_t(t)); }

private slots:
    void initTestCase() { QDir(Library::userDir()).removeRecursively(); }

    void xml()
    {
        Set s;
        QVERIFY(parse(R"x(<clips name="Set" scheme="cpp"><clip name="Tab" shortcut="t">a<char value="9"/>b<char value="1"/></clip><clip name="&lt;" shortcut="">&lt;x&gt;</clip></clips>)x", &s));
        QCOMPARE(s.name, QString("Set"));
        QCOMPARE(s.scheme, QString("cpp"));
        QCOMPARE(s.clips.size(), 2);
        QCOMPARE(s.clips[0].text, QString("a\tb") + QChar(1));
        QCOMPARE(s.clips[1].name, QString("<"));
        Set back;
        QVERIFY(parse(toXml(s), &back));
        QCOMPARE(back.clips, s.clips);
        QVERIFY(toXml(s).contains("<char value=\"1\"/>"));
        QVERIFY(!parse("<clips><clip>", &back));
    }

    void builtinLibrary()
    {
        Library &lib = Library::instance();
        lib.reload();
        QVERIFY(lib.schemes().contains("cpp"));
        QVERIFY(lib.schemes().contains("html"));
        const Clip *once = lib.findShortcut("cpp", "once");
        QVERIFY(once);
        QVERIFY(once->text.startsWith("#ifndef ${1:FILE_INCLUDED}"));
        QVERIFY(lib.clips("html").size() > 100);
        QVERIFY(lib.sets("cpp").first()->builtin);
        QString err;
        QVERIFY(!lib.removeSet(lib.sets("cpp").first(), &err));
        QVERIFY(!err.isEmpty());
    }

    void userSets()
    {
        Library &lib = Library::instance();
        QString err;
        Set *s = lib.addSet("rust", "Mine", &err);
        QVERIFY2(s, qPrintable(err));
        QCOMPARE(s->fileName, QString("rust.clips"));
        s->clips.append({"Print", "pr", "println!(\"{}\", $1);"});
        QVERIFY(lib.save(s, &err));
        lib.reload();
        QVERIFY(lib.findShortcut("rust", "pr"));
        Set *again = lib.addSet("rust", "Second", &err);
        QCOMPARE(again->fileName, QString("rust1.clips"));
        // Editing a built-in set writes a user copy that overrides it.
        Set *cpp = lib.sets("cpp").first();
        cpp->clips.append({"Mine", "mine", "x"});
        QVERIFY(lib.save(cpp, &err));
        QVERIFY(QFile::exists(Library::userDir() + "/cpp/" + cpp->fileName));
        lib.reload();
        QVERIFY(lib.findShortcut("cpp", "mine"));
        QVERIFY(lib.findShortcut("cpp", "once"));
        // Removing the copy brings back the built-in one.
        Set *copy = nullptr;
        for (Set *set : lib.sets("cpp"))
            if (!set->builtin)
                copy = set;
        QVERIFY(copy);
        QVERIFY(lib.removeSet(copy, &err));
        QVERIFY(!lib.findShortcut("cpp", "mine"));
        QVERIFY(lib.findShortcut("cpp", "once"));
    }

    void expansion()
    {
        auto vars = [](const QString &n, QString *v) {
            if (n.compare("PN_FileName", Qt::CaseInsensitive) == 0) { *v = "a.cpp"; return true; }
            if (n == "EMPTY") { *v = QString(); return true; }
            return false;
        };
        Expansion e = expand("for ${1:i} in $2: ${1}\\$ ${PN_FILENAME} ${EMPTY:dflt} ${NOPE:z} $0", vars);
        QCOMPARE(e.text, QString("for i in : i$ a.cpp dflt z "));
        QCOMPARE(e.fields.size(), 3);
        QCOMPARE(e.fields[0].start, 4);
        QCOMPARE(e.fields[0].length, 1);
        QVERIFY(e.fields[2].mirror);
        QCOMPARE(e.caret, e.text.size());
        e = expand("{\n\t$0\n}", {}, "  ", "\r\n");
        QCOMPARE(e.text, QString("{\r\n  \t\r\n  }"));
        QCOMPARE(e.caret, 6);
        QVERIFY(usesSelection("<b>${PN_SelectedText}</b>"));
        QVERIFY(!usesSelection("<b>$1</b>"));
    }

    void session()
    {
        ScintillaEditBase sci;
        sci.send(SCI_SETEOLMODE, SC_EOL_LF);   // Scintilla's default depends on the platform
        type(&sci, "  once");
        Clip c{"Guard", "once", "#ifndef ${1:G}\n#define $1\n$0\n#endif // $1"};
        ClipSession *s = ClipSession::insert(&sci, c, {}, 2, 6);
        QVERIFY(s);
        QCOMPARE(text(&sci), QByteArray("  #ifndef G\n  #define G\n  \n  #endif // G"));
        QCOMPARE(sci.send(SCI_GETSELECTIONSTART), 10);
        QCOMPARE(sci.send(SCI_GETSELECTIONEND), 11);
        type(&sci, "MY_H");   // replaces the selected field text
        QTRY_COMPARE(text(&sci), QByteArray("  #ifndef MY_H\n  #define MY_H\n  \n  #endif // MY_H"));
        // Still in the field: typing at its end extends it.
        type(&sci, "X");
        QTRY_COMPARE(text(&sci), QByteArray("  #ifndef MY_HX\n  #define MY_HX\n  \n  #endif // MY_HX"));
        QPointer<ClipSession> guard = s;
        key(&sci, Qt::Key_Tab);   // past the last field: to $0, done
        QTRY_VERIFY(!guard);
        QCOMPARE(sci.send(SCI_GETCURRENTPOS), sptr_t(QByteArray("  #ifndef MY_HX\n  #define MY_HX\n  ").size()));
        QVERIFY(!ClipSession::active(&sci));

        // Two fields, Shift+Tab back, Esc ends; one undo removes the clip.
        sci.send(SCI_CLEARALL);
        sci.send(SCI_EMPTYUNDOBUFFER);
        s = ClipSession::insert(&sci, {"f", "f", "f(${1:a}, ${2:b})$0"}, {}, 0, 0);
        QVERIFY(s);
        key(&sci, Qt::Key_Tab);
        QCOMPARE(s->currentNumber(), 2);
        QCOMPARE(sci.send(SCI_GETSELECTIONSTART), 5);
        key(&sci, Qt::Key_Backtab);
        QCOMPARE(s->currentNumber(), 1);
        guard = s;
        key(&sci, Qt::Key_Escape);
        QTRY_VERIFY(!guard);
        sci.send(SCI_UNDO);
        QCOMPARE(text(&sci), QByteArray());

        // No fields: no session, caret at $0.
        QVERIFY(!ClipSession::insert(&sci, {"x", "x", "<$0>"}, {}, 0, 0));
        QCOMPARE(sci.send(SCI_GETCURRENTPOS), 1);

        // Leaving the fields ends the session.
        sci.send(SCI_CLEARALL);
        s = ClipSession::insert(&sci, {"f", "f", "abc ${1:x} def"}, {}, 0, 0);
        guard = s;
        sci.send(SCI_GOTOPOS, 0);
        QTRY_VERIFY(!guard);
    }

    void variables()
    {
        ClipContext ctx;
        ctx.filePath = "/home/u/x/main.cpp";
        ctx.line = 3;
        ctx.selectedText = "sel";
        auto v = clipVariables(ctx);
        QString out;
        QVERIFY(v("PN_FileName", &out));
        QCOMPARE(out, QString("main.cpp"));
        QVERIFY(v("TM_LINE_NUMBER", &out));
        QCOMPARE(out, QString("3"));
        QVERIFY(v("pn_filenamenoext", &out));
        QCOMPARE(out, QString("main"));
        QVERIFY(v("TM_SELECTED_TEXT", &out));
        QCOMPARE(out, QString("sel"));
        QVERIFY(!v("PN_Nope", &out));
    }
};

QTEST_MAIN(TstClips)
#include "tst_clips.moc"
