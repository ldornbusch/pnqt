#include "testconfig.h"

#include "tools/Scripts.h"

#include <Scintilla.h>

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class TstScripts : public QObject {
    Q_OBJECT

    static void write(const QString &path, const QByteArray &data, bool exec = false)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
        f.close();
        if (exec)
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
    }

private slots:
    void headersAndScan()
    {
        QTemporaryDir dir;
        write(dir.filePath("upper.sh"), "#!/bin/sh\n# pnqt-name: Upper Case\n# pnqt-output: new\ntr a-z A-Z\n", true);
        write(dir.filePath("Text/sort.py"), "// pnqt-input: document\nimport sys\n");
        Scripts::Macro m;
        m.name = QStringLiteral("Recorded thing");
        write(dir.filePath("Recorded/x.pnmacro"), Scripts::toJson(m));
        const QVector<Scripts::Script> list = Scripts::scan(dir.path());
        QCOMPARE(list.size(), 3);
        QCOMPARE(list[0].group, QString());
        QCOMPARE(list[0].name, QStringLiteral("Upper Case"));
        QCOMPARE(list[0].output, QStringLiteral("new"));
        QCOMPARE(list[0].input, QStringLiteral("selection"));
        QCOMPARE(list[1].group, QStringLiteral("Recorded"));
        QCOMPARE(list[1].kind, Scripts::Script::Kind::Macro);
        QCOMPARE(list[1].name, QStringLiteral("Recorded thing"));
        QCOMPARE(list[2].group, QStringLiteral("Text"));
        QCOMPARE(list[2].input, QStringLiteral("document"));

        QStringList args;
        QString why;
#ifdef Q_OS_WIN
        // No #! there: a .sh script always runs through sh.
        QVERIFY(Scripts::program(list[0].path, &args, &why).endsWith("sh.exe", Qt::CaseInsensitive));
        QCOMPARE(args, QStringList{QFileInfo(list[0].path).absoluteFilePath()});
#else
        QCOMPARE(Scripts::program(list[0].path, &args, &why), QFileInfo(list[0].path).absoluteFilePath());
        QVERIFY(args.isEmpty());
#endif
        write(dir.filePath("plain.txt"), "x");
        QVERIFY(Scripts::program(dir.filePath("plain.txt"), &args, &why).isEmpty());
        QVERIFY(why.contains("not executable"));
        // No extension, not executable: the program the first line names.
        write(dir.filePath("noext"), "#!/usr/bin/env sh -e\necho hi\n");
        QVERIFY(QFileInfo(Scripts::program(dir.filePath("noext"), &args, &why)).completeBaseName() == "sh");
        QCOMPARE(args, (QStringList{"-e", QFileInfo(dir.filePath("noext")).absoluteFilePath()}));
        write(dir.filePath("s.sh"), "echo hi\n");   // not executable: through sh
        QVERIFY(QFileInfo(Scripts::program(dir.filePath("s.sh"), &args, &why)).completeBaseName() == "sh");
        QCOMPARE(args, QStringList{QFileInfo(dir.filePath("s.sh")).absoluteFilePath()});
    }

    void macroJson()
    {
        Scripts::Macro m;
        m.name = QStringLiteral("demo");
        Scripts::appendMessage(m, SCI_REPLACESEL, 0, 0, "a");
        Scripts::appendMessage(m, SCI_REPLACESEL, 0, 0, "b");   // merged: typing
        Scripts::appendMessage(m, SCI_NEWLINE, 0, 0, nullptr);
        Scripts::Step cmd;
        cmd.command = QStringLiteral("edit.line.duplicate");
        m.steps << cmd;
        Scripts::appendMessage(m, SCI_REPLACESEL, 0, 0, "c");
        QCOMPARE(m.steps.size(), 4);
        QCOMPARE(m.steps[0].text, QByteArray("ab"));
        Scripts::Macro back;
        QVERIFY(Scripts::fromJson(Scripts::toJson(m), &back));
        QCOMPARE(back.name, QStringLiteral("demo"));
        QCOMPARE(back.steps.size(), 4);
        QCOMPARE(back.steps[0].message, SCI_REPLACESEL);
        QCOMPARE(back.steps[0].text, QByteArray("ab"));
        QCOMPARE(back.steps[1].message, SCI_NEWLINE);
        QCOMPARE(back.steps[2].command, QStringLiteral("edit.line.duplicate"));
        QString error;
        QVERIFY(!Scripts::fromJson("{\"x\": 1}", &back, &error));
        QVERIFY(!error.isEmpty());
    }

    void runner()
    {
        QTemporaryDir dir;
        write(dir.filePath("rev.sh"), "#!/bin/sh\ntr abc xyz\n", true);
        Scripts::Runner r;
        QSignalSpy spy(&r, &Scripts::Runner::finished);
        QString error;
        QVERIFY(r.start(Scripts::read(dir.filePath("rev.sh")), "abc\n", dir.path(), &error));
        QVERIFY(spy.wait(5000));
        QCOMPARE(spy[0][0].toInt(), 0);
        QCOMPARE(spy[0][1].toByteArray(), QByteArray("xyz\n"));
        write(dir.filePath("fail.sh"), "#!/bin/sh\necho oops >&2\nexit 3\n", true);
        QVERIFY(r.start(Scripts::read(dir.filePath("fail.sh")), "", dir.path(), &error));
        QVERIFY(spy.wait(5000));
        QCOMPARE(spy[1][0].toInt(), 3);
        QCOMPARE(spy[1][2].toByteArray(), QByteArray("oops\n"));
    }

    // A macro file is data: only what recording can produce is replayed.
    void macroMessagesAreLimited()
    {
        QVERIFY(Scripts::replayable(SCI_LINEDOWN));
        QVERIFY(Scripts::replayable(SCI_REPLACESEL));
        QVERIFY(Scripts::replayable(SCI_GOTOPOS));
        QVERIFY(!Scripts::replayable(SCI_SETDOCPOINTER));   // takes a pointer
        QVERIFY(!Scripts::replayable(SCI_GETTEXT));         // writes to a buffer
        QVERIFY(!Scripts::replayable(SCI_SETTEXT));
        QVERIFY(!Scripts::replayable(0));
        // "text" on a message without text is ignored.
        Scripts::Macro m;
        QString error;
        QVERIFY(Scripts::fromJson(R"({"pnqt-macro":1,"name":"x","steps":[{"sci":2025,"w":3,"text":"abc"}]})", &m, &error));
        QCOMPARE(m.steps.size(), 1);
        QVERIFY(!m.steps[0].hasText);
    }
};

QTEST_MAIN(TstScripts)
#include "tst_scripts.moc"
