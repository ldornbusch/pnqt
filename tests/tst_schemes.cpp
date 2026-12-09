#include "testconfig.h"
#include "schemes/lexers/Lexers.h"
#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/Theme.h"

#include <ILexer.h>
#include <Lexilla.h>
#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QTest>

namespace {

bool themeHasRole(const Theme &t, QString role)
{
    while (!role.isEmpty()) {
        if (t.roles.contains(role))
            return true;
        const int dot = role.lastIndexOf(QLatin1Char('.'));
        role = dot < 0 ? QString() : role.left(dot);
    }
    return false;
}

QStringList splitNames(const char *s)
{
    return QString::fromUtf8(s ? s : "").split(QRegularExpression(QStringLiteral("[\\n\\r]")),
                                              Qt::SkipEmptyParts);
}

} // namespace

class TstSchemes : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
    }

    void builtinsLoadWithoutErrors()
    {
        const QStringList errors = SchemeRegistry::instance().errors();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QVERIFY(SchemeRegistry::instance().schemes().size() >= 20);
        QVERIFY(SchemeRegistry::instance().theme(QStringLiteral("light")));
        QVERIFY(SchemeRegistry::instance().theme(QStringLiteral("night")));
    }

    // Catches typos in lexer names, keyword set numbers, properties and roles.
    void schemesMatchLexilla()
    {
        const Theme *light = SchemeRegistry::instance().theme(QStringLiteral("light"));
        const Theme *night = SchemeRegistry::instance().theme(QStringLiteral("night"));
        for (const Scheme *s : SchemeRegistry::instance().schemes()) {
            const QString where = s->name;
            Scintilla::ILexer5 *lexer = PnLexers::create(s->lexer.toUtf8().constData());
            QVERIFY2(lexer, qPrintable(where + ": unknown lexer " + s->lexer));

            // (Some lexers, e.g. verilog, use keyword sets without describing them.)
            const int wordSets = int(splitNames(lexer->DescribeWordListSets()).size());
            QVERIFY2(s->keywords.size() <= std::max(wordSets, 0) || s->keywords.isEmpty() || wordSets == 0,
                     qPrintable(QStringLiteral("%1: %2 keyword sets, lexer has %3")
                                    .arg(where).arg(s->keywords.size()).arg(wordSets)));

            const QStringList props = splitNames(lexer->PropertyNames());
            if (!props.isEmpty()) {
                for (const auto &[key, value] : s->properties) {
                    Q_UNUSED(value);
                    if (key == QLatin1String("fold"))   // generic, read by every folder
                        continue;
                    QVERIFY2(props.contains(key),
                             qPrintable(QStringLiteral("%1: lexer has no property %2").arg(where, key)));
                }
            }

            const int named = lexer->NamedStyles();
            int last = named - 1;
            for (auto it = s->styles.constBegin(); it != s->styles.constEnd(); ++it)
                last = std::max(last, it.key());
            for (int style = 0; style <= last; ++style) {
                const QString tags = style < named ? QString::fromUtf8(lexer->TagsOfStyle(style)) : QString();
                const QString role = StyleApplier::roleForStyle(*s, style, tags);
                QVERIFY2(themeHasRole(*light, role) && themeHasRole(*night, role),
                         qPrintable(QStringLiteral("%1: style %2 uses role '%3' missing from a theme")
                                        .arg(where).arg(style).arg(role)));
            }
            lexer->Release();
        }
    }

    void fileMatching_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("scheme");
        QTest::newRow("cpp") << "src/main.cpp" << "cpp";
        QTest::newRow("header") << "/x/Foo.H" << "cpp";
        QTest::newRow("cmake") << "/p/CMakeLists.txt" << "cmake";
        QTest::newRow("makefile") << "Makefile" << "makefile";
        QTest::newRow("markdown") << "README.md" << "markdown";
        QTest::newRow("python") << "a/b/c.py" << "python";
        QTest::newRow("toml") << "light.toml" << "toml";
        QTest::newRow("go") << "cmd/main.go" << "go";
        QTest::newRow("go.mod") << "/src/go.mod" << "go";
        QTest::newRow("basic") << "GAME.BAS" << "basic";
        QTest::newRow("vb") << "Form1.vb" << "vb";
        QTest::newRow("vbscript") << "logon.vbs" << "vbscript";
        QTest::newRow("velocity") << "templates/page.vm" << "velocity";
        QTest::newRow("ruby") << "lib/a.rb" << "ruby";
        QTest::newRow("rakefile") << "Rakefile" << "ruby";
        QTest::newRow("php") << "index.php" << "php";
        QTest::newRow("pascal") << "unit1.pas" << "pascal";
        QTest::newRow("fortran") << "solver.f90" << "fortran";
        QTest::newRow("f77") << "old.f" << "fortran77";
        QTest::newRow("ada") << "main.adb" << "ada";
        QTest::newRow("d") << "app.d" << "d";
        QTest::newRow("asm") << "boot.asm" << "asm";
        QTest::newRow("latex") << "paper.tex" << "latex";
        QTest::newRow("latex cls") << "thesis.cls" << "latex";
        QTest::newRow("lisp") << "init.el" << "lisp";
        QTest::newRow("scheme") << "sicp.scm" << "scheme";
        QTest::newRow("modula") << "Hello.mod" << "modula2";
        QTest::newRow("nsis") << "setup.nsi" << "nsis";
        QTest::newRow("plsql") << "pkg.pkb" << "plsql";
        QTest::newRow("tcl") << "x.tcl" << "tcl";
        QTest::newRow("verilog") << "top.sv" << "verilog";
        QTest::newRow("vhdl") << "alu.vhd" << "vhdl";
        QTest::newRow("inno") << "setup.iss" << "inno";
        QTest::newRow("log") << "build.log" << "log";
        QTest::newRow("rotated log") << "/srv/app/app.log.1" << "log";
        QTest::newRow("syslog") << "/var/log/syslog" << "log";
        QTest::newRow("log folder") << "/var/log/apt/history" << "text";
        QTest::newRow("logs folder") << "/srv/app/logs/current" << "log";
        QTest::newRow("idl") << "api.idl" << "idl";
        QTest::newRow("docbook") << "book.dbk" << "docbook";
        QTest::newRow("specman") << "test.e" << "specman";
        QTest::newRow("unknown") << "file.unknownext" << "text";
        QTest::newRow("no ext") << "LICENSE" << "text";
    }

    void fileMatching()
    {
        QFETCH(QString, file);
        QFETCH(QString, scheme);
        QCOMPARE(SchemeRegistry::instance().schemeForFile(file)->name, scheme);
    }

    void tagsToRoles()
    {
        QCOMPARE(roleFromLexerTags(QStringLiteral("comment documentation line")), QStringLiteral("comment.doc"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("comment line")), QStringLiteral("comment"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("literal numeric")), QStringLiteral("number"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("error literal string")), QStringLiteral("error"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("literal string escapesequence")), QStringLiteral("string.escape"));
        QCOMPARE(roleFromLexerTags(QString()), QStringLiteral("default"));
    }

    void roleFallback()
    {
        Theme t;
        QString err;
        QVERIFY2(Theme::parse("[roles]\ndefault = { fg = \"#111111\", bg = \"#eeeeee\" }\n"
                              "comment = { fg = \"#00ff00\", italic = true }\n",
                              QStringLiteral("t"), &t, &err),
                 qPrintable(err));
        const RoleStyle doc = t.resolve(QStringLiteral("comment.doc.line"));
        QCOMPARE(*doc.fg, QColor(0x00, 0xff, 0x00));
        QCOMPARE(*doc.bg, QColor(0xee, 0xee, 0xee));
        QVERIFY(*doc.italic);
        QVERIFY(!*doc.bold);
    }

    void badFilesReportErrors()
    {
        Scheme s;
        QString err;
        QVERIFY(!Scheme::parse("[scheme\nname = 1", QStringLiteral("x"), &s, &err));
        // A word character range up to U+FFFF ends (it looped forever).
        QVERIFY(Scheme::parse("[scheme]\nname = \"w\"\nwordchars = \"a-c\\uFFFD-\\uFFFF\"\n", QStringLiteral("x"), &s, &err));
        QCOMPARE(s.wordChars, QString("abc") + QChar(0xFFFD) + QChar(0xFFFE) + QChar(0xFFFF));
        QVERIFY(err.contains(QLatin1String("line")));
        QVERIFY(!Scheme::parse("[styles]\nabc = \"keyword\"", QStringLiteral("x"), &s, &err));
        Theme t;
        QVERIFY(!Theme::parse("[roles]\ndefault = { fg = \"not a colour\" }", QStringLiteral("x"), &t, &err));
        QVERIFY(err.contains(QLatin1String("default.fg")));
        // A scheme's own colours are read the same way (a bad one was dropped silently).
        QVERIFY(!Scheme::parse("[colours.night]\n5 = { bg = \"#12\" }", QStringLiteral("x"), &s, &err));
        QVERIFY(err.contains(QLatin1String("[colours.night] 5.bg")));
        QVERIFY(Scheme::parse("[colours.light]\n5 = { fg = \"#102030\", bold = true, size = 9.5 }", QStringLiteral("x"), &s, &err));
        QCOMPARE(*s.colours[0].value(5).fg, QColor(0x10, 0x20, 0x30));
        QCOMPARE(*s.colours[0].value(5).size, 9.5);
    }

    void nightThemeHasPalette()
    {
        const Theme *night = SchemeRegistry::instance().theme(QStringLiteral("night"));
        QVERIFY(night->dark);
        QVERIFY(night->palette.has_value());
        QVERIFY(night->palette->color(QPalette::Window).lightness() < 100);
        QVERIFY(!SchemeRegistry::instance().theme(QStringLiteral("light"))->palette.has_value());
    }

    void applyToEditor()
    {
        ScintillaEditBase sci;
        const Theme *night = SchemeRegistry::instance().theme(QStringLiteral("night"));
        for (const Scheme *s : SchemeRegistry::instance().schemes())
            StyleApplier::apply(&sci, *s, *night);
        const Scheme *cpp = SchemeRegistry::instance().scheme(QStringLiteral("cpp"));
        StyleApplier::apply(&sci, *cpp, *night);
        sci.sends(SCI_SETTEXT, 0, "int main() { return 0; } // hi");
        sci.send(SCI_COLOURISE, 0, -1);
        QCOMPARE(int(sci.send(SCI_GETSTYLEAT, 0)), 16);   // "int" = SCE_C_WORD2 (types)
        const QColor commentFg = *night->resolve(QStringLiteral("comment")).fg;
        const int commentStyle = int(sci.send(SCI_GETSTYLEAT, 26));
        const sptr_t fg = sci.send(SCI_STYLEGETFORE, commentStyle);
        QCOMPARE(QColor(int(fg & 0xff), int((fg >> 8) & 0xff), int((fg >> 16) & 0xff)), commentFg);
    }

    // Our own Log lexer: timestamps, levels, addresses, paths, strings.
    void logLexer()
    {
        const Scheme *scheme = SchemeRegistry::instance().scheme(QStringLiteral("log"));
        const Theme *theme = SchemeRegistry::instance().theme(QStringLiteral("light"));
        QVERIFY(scheme && theme);
        ScintillaEditBase sci;
        StyleApplier::apply(&sci, *scheme, *theme);
        const QByteArray text =
            "2026-12-05T10:00:00.123Z INFO request from 192.168.0.12:8080 took 42 ms\n"
            "Dec  5 10:00:01 myhost sshd[1234]: error: failed for /home/user/.ssh/key\n"
            "10.0.0.1 - - [05/Dec/2026:10:00:02 +0100] \"GET /index.html HTTP/1.1\" 200 512\n"
            "{\"time\":\"10:00:03\",\"level\":\"warn\",\"msg\":\"see https://example.com/x.\"}\n"
            "[DEBUG] information about debugging, Warning: FATAL\n"
            "\xE2\x80\x94 file truncated 10:00:04 \xE2\x80\x94\n";
        sci.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        sci.send(SCI_COLOURISE, 0, -1);
        auto styleAt = [&](const char *needle, int offset = 0) {
            const int pos = text.indexOf(needle);
            Q_ASSERT(pos >= 0);
            return int(sci.send(SCI_GETSTYLEAT, pos + offset));
        };
        enum { Def, Time, Trace, Debug, Info, Warn, Error, Fatal, Ip, Url, Path, Str, Key, Num, Source, Sep };
        QCOMPARE(styleAt("2026-12-05T"), int(Time));
        QCOMPARE(styleAt(".123Z", 4), int(Time));
        QCOMPARE(styleAt("INFO"), int(Info));
        QCOMPARE(styleAt("request"), int(Def));
        QCOMPARE(styleAt("192.168"), int(Ip));
        QCOMPARE(styleAt(":8080", 1), int(Ip));
        QCOMPARE(styleAt("42 ms"), int(Num));
        QCOMPARE(styleAt("Dec  5"), int(Time));
        QCOMPARE(styleAt("myhost"), int(Source));
        QCOMPARE(styleAt("sshd[1234]:", 10), int(Source));
        QCOMPARE(styleAt("error:"), int(Error));
        QCOMPARE(styleAt("failed for"), int(Error));
        QCOMPARE(styleAt("/home/user"), int(Path));
        QCOMPARE(styleAt("[05/Dec"), int(Time));
        QCOMPARE(styleAt("\"GET"), int(Str));
        QCOMPARE(styleAt("200 512"), int(Num));
        QCOMPARE(styleAt("\"time\""), int(Key));
        QCOMPARE(styleAt("\"10:00:03\""), int(Str));
        QCOMPARE(styleAt("\"warn\""), int(Warn));
        QCOMPARE(styleAt("[DEBUG]", 1), int(Debug));
        QCOMPARE(styleAt("information"), int(Def));            // whole words only
        QCOMPARE(styleAt("debugging"), int(Def));
        QCOMPARE(styleAt("Warning:"), int(Warn));
        QCOMPARE(styleAt("FATAL"), int(Fatal));
        QCOMPARE(styleAt("file truncated"), int(Sep));
    }

    // Our own Velocity lexer: one sample with every kind of token.
    void velocityLexer()
    {
        const Scheme *scheme = SchemeRegistry::instance().scheme(QStringLiteral("velocity"));
        const Theme *theme = SchemeRegistry::instance().theme(QStringLiteral("light"));
        QVERIFY(scheme && theme);
        ScintillaEditBase sci;
        StyleApplier::apply(&sci, *scheme, *theme);
        const QByteArray text =
            "## line comment\n"                                   // 0
            "<p class=\"x\">Hi $user.name, $!{price} \\$no #ff0000</p>\n"
            "#if($a == 1 && \"s $b\" != 'c')\n"
            "  #foreach( $i in $list )#myMacro($i, true)#end\n"
            "#{else}\n"
            "#* block\ncomment *# #[[ #if raw ]]#\n"
            "#end\n";
        sci.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        sci.send(SCI_COLOURISE, 0, -1);
        auto styleAt = [&](const char *needle, int offset = 0) {
            const int pos = text.indexOf(needle);
            Q_ASSERT(pos >= 0);
            return int(sci.send(SCI_GETSTYLEAT, pos + offset));
        };
        enum { Def, Line, Block, Doc, Dir, Macro, Ref, Str, Num, Op, Kw, Id, Raw, Tag, Attr, HtmlComment };
        QCOMPARE(styleAt("line comment"), int(Line));
        QCOMPARE(styleAt("<p"), int(Tag));
        QCOMPARE(styleAt("class"), int(Attr));
        QCOMPARE(styleAt("\"x\""), int(Str));
        QCOMPARE(styleAt("Hi"), int(Def));
        QCOMPARE(styleAt("$user"), int(Ref));
        QCOMPARE(styleAt(".name"), int(Ref));
        QCOMPARE(styleAt(", $!{"), int(Def));
        QCOMPARE(styleAt("$!{price}", 8), int(Ref));            // closing brace
        QCOMPARE(styleAt("$no"), int(Def));                     // escaped
        QCOMPARE(styleAt("#ff0000"), int(Def));                 // not a directive
        QCOMPARE(styleAt("</p>"), int(Tag));
        QCOMPARE(styleAt("#if("), int(Dir));
        QCOMPARE(styleAt("#if(", 3), int(Op));
        QCOMPARE(styleAt("$a =="), int(Ref));
        QCOMPARE(styleAt("== 1"), int(Op));
        QCOMPARE(styleAt("1 &&"), int(Num));
        QCOMPARE(styleAt("\"s $b"), int(Str));
        QCOMPARE(styleAt("$b\""), int(Ref));                     // interpolated
        QCOMPARE(styleAt("$b\"", 2), int(Str));                  // the closing quote
        QCOMPARE(styleAt("'c'"), int(Str));
        QCOMPARE(styleAt("')\n", 1), int(Op));
        QCOMPARE(styleAt("#foreach"), int(Dir));
        QCOMPARE(styleAt("in $list", 0), int(Kw));
        QCOMPARE(styleAt("#myMacro"), int(Macro));
        QCOMPARE(styleAt("true)"), int(Kw));
        QCOMPARE(styleAt("#end\n"), int(Dir));
        QCOMPARE(styleAt("#{else}"), int(Dir));
        QCOMPARE(styleAt("#{else}", 6), int(Dir));
        QCOMPARE(styleAt("block"), int(Block));
        QCOMPARE(styleAt("comment *#"), int(Block));
        QCOMPARE(styleAt("#[["), int(Raw));
        QCOMPARE(styleAt("#if raw"), int(Raw));
        QCOMPARE(styleAt("#end\n", 0), int(Dir));
        // A code point whose low byte is an operator is not one (U+012B, '+').
        {
            sci.send(SCI_SETCODEPAGE, SC_CP_UTF8);
            const QByteArray u = "#if($a \xC4\xAB 1)\n";
            sci.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(u.constData()));
            sci.send(SCI_COLOURISE, 0, -1);
            QVERIFY(sci.send(SCI_GETSTYLEAT, u.indexOf('\xC4')) != Op);
            sci.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
            sci.send(SCI_COLOURISE, 0, -1);
        }

        // Folding: #if ... #end is one block, the block comment another.
        const auto level = [&](int line) { return int(sci.send(SCI_GETFOLDLEVEL, line)); };
        QVERIFY(level(2) & SC_FOLDLEVELHEADERFLAG);             // #if
        QVERIFY(!(level(3) & SC_FOLDLEVELHEADERFLAG));          // #foreach ... #end on one line
        QVERIFY(level(5) & SC_FOLDLEVELHEADERFLAG);             // #* block
        QCOMPARE(level(7) & SC_FOLDLEVELNUMBERMASK, SC_FOLDLEVELBASE + 1);   // #end: still inside
        QCOMPARE(level(8) & SC_FOLDLEVELNUMBERMASK, SC_FOLDLEVELBASE);       // after it
    }
};

QTEST_MAIN(TstSchemes)
#include "tst_schemes.moc"
