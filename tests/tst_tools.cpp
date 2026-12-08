#include "testconfig.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "tools/Output.h"
#include "tools/Tool.h"
#include "tools/ToolRunner.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Tools;

class TstTools : public QObject {
    Q_OBJECT
private slots:
    // PN: Tools > Project Tools, per project template (<project projectid=...>).
    void projectTemplateTools()
    {
        Tools::Store st;
        QVERIFY(st.fromXml(R"(<schemetools>
 <allProjects><tool name="All" command="a"/></allProjects>
 <project projectid="{T1}"><tool name="T1 build" command="make"/></project>
</schemetools>)"));
        QCOMPARE(st.tools(Tools::projectGroup("{T1}")).size(), 1);
        QVERIFY(st.tools(Tools::projectGroup("{T1}")).first().flags & Tools::IsProjectTool);
        QCOMPARE(st.menuTools(QString(), false).size(), 0);
        QCOMPARE(st.menuTools(QString(), true).size(), 1);
        QCOMPARE(st.menuTools(QString(), true, "{T1}").size(), 2);
        QCOMPARE(st.menuTools(QString(), true, "{T2}").size(), 1);
        Tools::Store back;
        QVERIFY(back.fromXml(st.toXml()));
        QCOMPARE(back.tools(Tools::projectGroup("{T1}")).first().name, QStringLiteral("T1 build"));
    }
    void initTestCase()
    {
        qputenv("PNQT_CONFIG_DIR", QByteArray(QDir::tempPath().toUtf8() + "/pnqt-tst-tools"));
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
    }

    void xmlRoundTrip()
    {
        // A PN UserTools.xml: numeric hotkey (Ctrl+Shift+B = 0x0342), index order.
        const QByteArray pn = R"xml(<?xml version="1.0"?>
<schemetools>
  <global>
    <tool name="Second" command="b" folder="" params="" parsepattern="" shortcut="0" flags="9" index="1"/>
    <tool name="First" command="a" folder="%d" params="%f" parsepattern="" shortcut="834" flags="41" index="0"/>
  </global>
  <scheme name="cpp"><tool name="Make" command="make" folder="%d" params="" parsepattern="%f:%l:" shortcut="" flags="25" index="0"/></scheme>
  <project projectid="{1234}"><tool name="Build" command="ninja" folder="$(ProjectPath)" params="" parsepattern="" shortcut="" flags="9" index="0"/></project>
</schemetools>)xml";
        Store s;
        QVERIFY(s.fromXml(pn));
        QCOMPARE(s.tools(kGlobal).size(), 2);
        QCOMPARE(s.tools(kGlobal).at(0).name, QString("First"));
        QCOMPARE(s.tools(kGlobal).at(0).shortcut, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_B));
        QVERIFY(s.tools(kGlobal).at(0).has(ClearOutput));
        QCOMPARE(s.tools("cpp").at(0).parsePattern, QString("%f:%l:"));
        QVERIFY(s.tools(projectGroup("{1234}")).at(0).has(IsProjectTool));
        // Menu order: global, scheme, projects (only with a project of that template open).
        QCOMPARE(s.menuTools("cpp", false).size(), 3);
        QCOMPARE(s.menuTools("cpp", true).size(), 3);
        QCOMPARE(s.menuTools("cpp", true, "{1234}").last().name, QString("Build"));
        QCOMPARE(s.menuTools("python", false).size(), 2);

        Store back;
        QVERIFY(back.fromXml(s.toXml()));
        QCOMPARE(back.groups, s.groups);
        QVERIFY(back.toXml().contains("shortcut=\"Ctrl+Shift+B\""));

        QString error;
        QVERIFY(!back.fromXml("<schemetools><global>", &error) || back.groups.isEmpty());
    }

    void expandVariables()
    {
        Context c;
        c.filePath = "/home/u/src/main.cpp";
        c.line = 12;
        c.column = 5;
        c.word = "foo";
        c.projectFile = "/home/u/proj/app.pnproj";
        c.projectName = "app";
        QString out;
        QVERIFY(expand("%f|%d|%n|%l|%c|%w|%%|$$|$(ProjectName)|$(ProjectPath)|%p", c, true, &out));
        QCOMPARE(out, QString("main.cpp|%1/|main|12|5|foo|%|$|app|%2/|/home/u/proj/app.pnproj")
                          .arg(absPath("/home/u/src"), absPath("/home/u/proj")));
        qputenv("PNQT_TOOL_TEST", "xyz");
        QVERIFY(expand("[%(PNQT_TOOL_TEST)]", c, false, &out));
        QCOMPARE(out, QString("[xyz]"));
        QStringList unknown;
        QVERIFY(expand("a$(Nope)b", c, false, &out, &unknown));
        QCOMPARE(out, QString("ab"));
        QCOMPARE(unknown, QStringList{"Nope"});
        // %? asks; cancel means "do not run".
        c.askParameters = [](QString *s) { *s = "-v"; return true; };
        QVERIFY(expand("run %?", c, false, &out));
        QCOMPARE(out, QString("run -v"));
        c.askParameters = [](QString *) { return false; };
        QVERIFY(!expand("run %?", c, false, &out));
    }

    void splitArgs()
    {
        QCOMPARE(splitArguments("a  b"), (QStringList{"a", "b"}));
        QCOMPARE(splitArguments("-c 'echo $HOME; x' \"two words\" ''"), (QStringList{"-c", "echo $HOME; x", "two words", ""}));
#ifdef Q_OS_WIN
        // A backslash is part of a path there; it only escapes a quote.
        QCOMPARE(splitArguments("C:\\dir\\x \"a\\\"b\""), (QStringList{"C:\\dir\\x", "a\"b"}));
#else
        QCOMPARE(splitArguments("say\\ hi \"a\\\"b\""), (QStringList{"say hi", "a\"b"}));
#endif
        QCOMPARE(splitArguments("x=\"1 2\"y"), (QStringList{"x=1 2y"}));
        QVERIFY(splitArguments("   ").isEmpty());
    }

    void parseErrors_data()
    {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("pattern");
        QTest::addColumn<QString>("file");
        QTest::addColumn<int>("lineNo");
        QTest::addColumn<int>("column");
        QTest::newRow("gcc") << "src/main.cpp:12:5: error: x" << "" << "src/main.cpp" << 12 << 5;
        QTest::newRow("gcc no col") << "main.c:7: warning: y" << "" << "main.c" << 7 << 0;
        QTest::newRow("msvc") << "C:\\src\\a.cpp(42,3) : error C2065: x" << "" << "C:\\src\\a.cpp" << 42 << 3;
        QTest::newRow("windows gcc") << "C:\\src\\a.cpp:9:1: error" << "" << "C:\\src\\a.cpp" << 9 << 1;
        QTest::newRow("python") << "  File \"tool.py\", line 3, in <module>" << "" << "tool.py" << 3 << 0;
        QTest::newRow("perl") << "Died at script.pl line 8." << "" << "script.pl" << 8 << 0;
        QTest::newRow("rustc") << "  --> src/main.rs:3:5" << "" << "src/main.rs" << 3 << 5;
        QTest::newRow("borland") << "Error E2451 x.cpp 17: Undefined symbol" << "" << "x.cpp" << 17 << 0;
        QTest::newRow("custom") << "ERR [lib.js] at 10" << "ERR \\[%f\\] at %l" << "lib.js" << 10 << 0;
    }

    void parseErrors()
    {
        QFETCH(QString, line);
        QFETCH(QString, pattern);
        QFETCH(QString, file);
        QFETCH(int, lineNo);
        QFETCH(int, column);
        const auto ref = Output::parseLine(line, pattern);
        QVERIFY(ref);
        QCOMPARE(ref->file, file);
        QCOMPARE(ref->line, lineNo);
        QCOMPARE(ref->column, column);
    }

    void noFalseErrors()
    {
        for (const char *line : {"> Process Exit Code: 0", "> Time Taken: 00:01", "Compiling foo", "12:30 meeting",
                                 "http://example.com:8080/x"})
            QVERIFY2(!Output::parseLine(line), line);
    }

    void outputView()
    {
        OutputView v;
        v.append("building\nsrc/a.c:3:1: error: x\npart");
        QCOMPARE(v.text(), QString("building\nsrc/a.c:3:1: error: x\npart"));
        QVERIFY(!v.errorAt(0));
        QVERIFY(v.errorAt(1));
        QCOMPARE(v.errorAt(1)->line, 3);
        v.append("ial line done\n", QString(), "/base");   // completes the partial line
        QCOMPARE(int(v.send(SCI_GETLINECOUNT)), 4);
        v.appendInfo("> Process Exit Code: 0");
        QVERIFY(v.text().endsWith("\n> Process Exit Code: 0\n"));
        QSignalSpy spy(&v, &OutputView::errorActivated);
        emit v.hotSpotClick(v.send(SCI_POSITIONFROMLINE, 1) + 2, Scintilla::KeyMod::Norm);
        QCOMPARE(spy.size(), 1);
        v.clear();
        QVERIFY(v.text().isEmpty());
        QVERIFY(!v.errorAt(1));
    }

    // Variables go in after the parameters are split: whatever a file name
    // or the word at the caret contains, it stays one argument.
    void variablesStayOneArgument()
    {
        Tool t;
        t.command = "prog";
        t.params = "--open %f -w %w \"%n one\" %? %l";
        Context c;
        c.filePath = "/tmp/my file \" --delete.txt";
        c.word = "a b' -x";
        c.line = 7;
        c.askParameters = [](QString *answer) {
            *answer = "-v \"two words\"";
            return true;
        };
        ToolRun::Spec spec;
        QVERIFY(ToolRun::prepare(t, c, &spec, nullptr));
        QCOMPARE(spec.arguments, (QStringList{"--open", "my file \" --delete.txt", "-w", "a b' -x", "my file \" --delete one",
                                              "-v", "two words", "7"}));
        // A variable without a value is no argument.
        c.word.clear();
        QVERIFY(ToolRun::prepare(t, c, &spec, nullptr));
        QCOMPARE(spec.arguments.mid(2, 2), (QStringList{"-w", "my file \" --delete one"}));
    }

    void runProcess()
    {
        QTemporaryDir dir;
        Tool t;
        t.name = "Test";
        t.command = "sh";
        t.params = "-c 'echo hello from $0; echo \"x.c:3: boom\" 1>&2; exit 2' %n";
        t.folder = dir.path();
        Context c;
        c.filePath = "/tmp/thing.txt";
        ToolRun::Spec spec;
        QVERIFY(ToolRun::prepare(t, c, &spec, nullptr));
        QCOMPARE(spec.arguments.size(), 3);
        OutputView out;
        spec.output = &out;
        ToolRun run(spec);
        QSignalSpy done(&run, &ToolRun::finished);
        run.start();
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().at(0).toInt(), 2);
        const QString text = out.text();
        QVERIFY2(text.startsWith("> \"sh\" -c"), qPrintable(text));
        QVERIFY(text.contains("hello from thing"));
        QVERIFY(text.contains("> Process Exit Code: 2"));
        QVERIFY(text.contains("> Time Taken: 00:0"));
        // The error line is a link, resolved against the tool folder.
        bool found = false;
        for (int l = 0; l < out.send(SCI_GETLINECOUNT); ++l)
            if (auto ref = out.errorAt(l)) {
                found = true;
                QCOMPARE(ref->file, QString("x.c"));
                QCOMPARE(ref->baseDir, dir.path());
            }
        QVERIFY(found);
    }

    void textFilterAndStop()
    {
        Tool t;
        t.command = "tr";
        t.params = "a-z A-Z";
        t.flags = WantStdin | IsTextFilter | Capture;
        ToolRun::Spec spec;
        QVERIFY(ToolRun::prepare(t, {}, &spec, nullptr));
        spec.input = "hello\n";
        OutputView out;
        spec.output = &out;
        ToolRun run(spec);
        QSignalSpy done(&run, &ToolRun::finished);
        run.start();
        QVERIFY(done.wait(5000));
        QCOMPARE(run.standardOutput(), QByteArray("HELLO\n"));
        QVERIFY(out.text().isEmpty());   // no header/exit lines for text filters

        Tool sleeper;
        sleeper.command = "sleep";
        sleeper.params = "30";
        QVERIFY(ToolRun::prepare(sleeper, {}, &spec, nullptr));
        spec.output = &out;
        ToolRun slow(spec);
        QSignalSpy slowDone(&slow, &ToolRun::finished);
        slow.start();
        QTRY_VERIFY(slow.isRunning());
        slow.stop();
        QVERIFY(slowDone.wait(3000));
        QCOMPARE(slowDone.first().at(1).toBool(), false);
        QVERIFY(out.text().contains("Forcefully terminating process..."));

        Tool missing;
        missing.command = "/no/such/program";
        QVERIFY(ToolRun::prepare(missing, {}, &spec, nullptr));
        out.clear();
        spec.output = &out;
        ToolRun bad(spec);
        QSignalSpy badDone(&bad, &ToolRun::finished);
        bad.start();
        QVERIFY(!badDone.isEmpty() || badDone.wait(3000));   // Windows reports it at once
        QVERIFY(out.text().contains("Failed to create process"));
    }
};

QTEST_MAIN(TstTools)
#include "tst_tools.moc"
