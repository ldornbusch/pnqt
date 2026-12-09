#include "testconfig.h"
#include <QDir>

#include "app/CommandLine.h"
#include "app/MainWindow.h"
#include "app/SingleInstance.h"
#include "editor/EditorChild.h"
#include "schemes/SchemeRegistry.h"

#include <Scintilla.h>
#include <ScintillaEditBase.h>

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include <atomic>
#include <thread>

class TstCommandLine : public QObject {
    Q_OBJECT

private slots:
    void checkAssoc()
    {
        QVERIFY(CommandLine::parse({QStringLiteral("--checkassoc")}, QDir::tempPath()).checkAssoc);
        QVERIFY(!CommandLine::parse({}, QDir::tempPath()).checkAssoc);
    }
    void initTestCase() { SchemeRegistry::instance().load(); }

    void parse()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("a.txt"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        using CommandLine::parse;
        CommandLine::Args a = parse({"--allowmulti", "-l", "12", "-c", "3", "-s", "python", "a.txt", "--readonly", "b.txt"},
                                    dir.path());
        QVERIFY(a.allowMulti);
        QVERIFY(a.errors.isEmpty());
        QCOMPARE(a.files.size(), 2);
        QCOMPARE(a.files[0].file, QDir(dir.path()).absoluteFilePath("a.txt"));
        QCOMPARE(a.files[0].line, 12);
        QCOMPARE(a.files[0].column, 3);
        QCOMPARE(a.files[0].scheme, QStringLiteral("python"));
        QVERIFY(!a.files[0].readOnly);
        QVERIFY(a.files[1].readOnly);                 // options apply to the next file only
        QCOMPARE(a.files[1].line, 0);

        a = parse({"--session", "work", "x.txt"}, dir.path());
        QCOMPARE(a.session, QStringLiteral("work"));
        QVERIFY(a.allowMulti);   // its own window
        QCOMPARE(a.files.size(), 1);
        a = parse({"--no-session", "--new-session"}, dir.path());
        QVERIFY(a.noSession && a.newSession && a.errors.isEmpty());

        a = parse({"--line=7", "a.txt:9", "-z", "notepad.exe", "a.txt:3:4", "--bogus"}, dir.path());
        QCOMPARE(a.files.size(), 2);
        QCOMPARE(a.files[0].line, 9);                 // file:line comes after --line=7
        QCOMPARE(a.files[1].line, 3);
        QCOMPARE(a.files[1].column, 4);
        QCOMPARE(a.errors.size(), 1);                 // --bogus; -z skipped notepad.exe
        a = parse({"--startup-time"}, dir.path());
        QVERIFY(a.startupTime && a.allowMulti);
        a = parse({"-l"}, dir.path());
        QCOMPARE(a.errors.size(), 1);
        QVERIFY(parse({"--help"}, {}).help);
        QVERIFY(CommandLine::usage().contains("--allowmulti"));

        // The switches without a window, in the same parser.
        a = parse({"--import-scheme", "x.scheme", "--import-scheme=y.scheme", "a.txt", "--output-dir", "out", "--force"},
                  dir.path());
        QVERIFY(a.importScheme && a.force && a.errors.isEmpty());
        QCOMPARE(a.importSchemes, QStringList({"x.scheme", "y.scheme"}));
        QCOMPARE(a.outputDir, QStringLiteral("out"));
        QCOMPARE(a.files.size(), 1);   // more .scheme files for the import
        a = parse({"--mcp", "--mcp-port", "8123"}, {});
        QVERIFY(a.mcp && a.errors.isEmpty());
        QCOMPARE(a.mcpPort, 8123);
        auto noWindow = [](QList<QByteArray> list) {
            list.prepend("pnqt");
            QVector<char *> argv;
            for (QByteArray &s : list)
                argv << s.data();
            return CommandLine::mayNeedNoWindow(int(argv.size()), argv.data());
        };
        QVERIFY(noWindow({"--version"}) && noWindow({"-h"}) && noWindow({"--mcp"}) && noWindow({"--import-scheme=x"}));
        QVERIFY(!noWindow({"a.txt", "--line", "3"}) && !noWindow({"--mcp-port", "1"}));
    }

    void singleInstance()
    {
        const QString key = QUuid::createUuid().toString();
        SingleInstance first(key);
        SingleInstance second(key);
        QVERIFY(!second.sendToRunning({"x"}, "/tmp", 300));   // nobody listens yet
        QVERIFY(first.listen());
        QSignalSpy spy(&first, &SingleInstance::received);
        // Another process in real life: send from a thread (blocking socket).
        std::atomic<bool> sent{false};
        std::thread sender([&] { sent = second.sendToRunning({"-l", "5", "file.txt"}, "/work", 3000); });
        QTRY_COMPARE(spy.size(), 1);
        sender.join();
        QVERIFY(sent);
        QCOMPARE(spy[0][0].toStringList(), (QStringList{"-l", "5", "file.txt"}));
        QCOMPARE(spy[0][1].toString(), QStringLiteral("/work"));
    }

    void openRequested()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("lines.txt"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("one\ntwo\nthree three\nfour\n");
        f.close();
        MainWindow w;
        w.handleOtherInstance({"-l", "3", "-c", "7", "-s", "python", "--readonly", "lines.txt"}, dir.path());
        EditorChild *e = w.activeEditor();
        QVERIFY(e);
        QCOMPARE(e->filePath(), QFileInfo(f).absoluteFilePath());
        QCOMPARE(e->schemeName(), QStringLiteral("python"));
        QVERIFY(e->isReadOnly());
        auto *sci = e->editor();
        const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
        QCOMPARE(int(sci->send(SCI_LINEFROMPOSITION, pos)), 2);
        QCOMPARE(int(sci->send(SCI_GETCOLUMN, pos)), 6);
    }
};

QTEST_MAIN(TstCommandLine)
#include "tst_commandline.moc"
