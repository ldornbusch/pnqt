#include "testconfig.h"

#include "features/JumpToDialog.h"
#include "features/Tags.h"
#include "features/TagsPane.h"
#include "prefs/Registry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QLineEdit>
#include <QListWidget>
#include <QSignalSpy>
#include <QTest>
#include <QElapsedTimer>
#include <QTreeWidget>

class TstTags : public QObject {
    Q_OBJECT

private slots:
    void parseJson()
    {
        const QByteArray out =
            "{\"_type\": \"ptag\", \"name\": \"JSON_OUTPUT_VERSION\"}\n"
            "{\"_type\": \"tag\", \"name\": \"Shape\", \"path\": \"x.cpp\", \"language\": \"C++\", \"line\": 3, "
            "\"kind\": \"class\", \"end\": 9}\n"
            "{\"_type\": \"tag\", \"name\": \"area\", \"path\": \"x.cpp\", \"language\": \"C++\", \"line\": 5, "
            "\"kind\": \"function\", \"scope\": \"Shape\", \"scopeKind\": \"class\", \"signature\": \"() const\", "
            "\"typeref\": \"typename:double\"}\n"
            "garbage\n";
        const QVector<Tags::Tag> tags = Tags::parseJson(out, QStringLiteral("/tmp/x.cpp"));
        QCOMPARE(tags.size(), 2);
        QCOMPARE(tags[0].name, QStringLiteral("Shape"));
        QCOMPARE(tags[0].end, 9);
        QCOMPARE(tags[1].scope, QStringLiteral("Shape"));
        QCOMPARE(tags[1].file, QStringLiteral("/tmp/x.cpp"));
        QCOMPARE(Tags::qualifiedName(tags[1]), QStringLiteral("Shape::area"));
        QCOMPARE(Tags::displayText(tags[1]), QStringLiteral("area() const"));
        Tags::Tag py = tags[1];
        py.language = QStringLiteral("Python");
        QCOMPARE(Tags::qualifiedName(py), QStringLiteral("Shape.area"));
    }

    void fuzzy()
    {
        QCOMPARE(JumpToDialog::fuzzyScore("", "x"), 0);
        QVERIFY(JumpToDialog::fuzzyScore("gtd", "gotoDefinition") > 0);
        QCOMPARE(JumpToDialog::fuzzyScore("xyz", "gotoDefinition"), -1);
        // exact > prefix > substring > letters in order
        const int exact = JumpToDialog::fuzzyScore("goto", "goto");
        const int prefix = JumpToDialog::fuzzyScore("goto", "gotoLine");
        const int sub = JumpToDialog::fuzzyScore("goto", "myGotoLine");
        const int letters = JumpToDialog::fuzzyScore("gtl", "gotoLine");
        QVERIFY(exact > prefix && prefix > sub && sub > letters);
    }

    void paneTree()
    {
        TagsPane pane;
        QCOMPARE(TagsPane::groupTitle("function"), QStringLiteral("Functions"));
        QCOMPARE(TagsPane::groupTitle("class"), QStringLiteral("Classes"));
        QCOMPARE(TagsPane::groupTitle("heading2"), QStringLiteral("Heading2s"));
        auto tag = [](const char *name, const char *kind, int line, const char *scope = "") {
            Tags::Tag t;
            t.name = QString::fromLatin1(name);
            t.kind = QString::fromLatin1(kind);
            t.line = line;
            t.scope = QString::fromLatin1(scope);
            t.language = QStringLiteral("C++");
            return t;
        };
        pane.setTags({tag("Shape", "class", 1), tag("area", "function", 3, "Shape"), tag("main", "function", 10),
                      tag("helper", "function", 12)});
        QTreeWidget *tree = pane.tree();
        QCOMPARE(tree->topLevelItemCount(), 2);   // Classes, Functions
        QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("Classes"));
        QTreeWidgetItem *shape = tree->topLevelItem(0)->child(0);
        QCOMPARE(shape->text(0), QStringLiteral("Shape"));
        QCOMPARE(shape->childCount(), 1);          // area nested under its class
        QCOMPARE(tree->topLevelItem(1)->childCount(), 2);
        QCOMPARE(tree->topLevelItem(1)->child(0)->text(0), QStringLiteral("helper"));   // sorted

        pane.filter()->setText("are");
        QVERIFY(tree->topLevelItem(1)->isHidden());
        QVERIFY(!shape->isHidden());
        QVERIFY(!shape->child(0)->isHidden());
        QSignalSpy spy(&pane, &TagsPane::tagActivated);
        emit pane.filter()->returnPressed();   // first visible tag
        QCOMPARE(spy.size(), 1);
        QCOMPARE(spy.at(0).at(0).value<Tags::Tag>().name, QStringLiteral("area"));

        pane.setMessage("No document");
        QVERIFY(!tree->isVisible() || tree->isHidden());
    }

    // Only a full path is ever started: a bare name would also be looked
    // up in the current folder on Windows.
    void programIsAFullPathOrNothing()
    {
        auto &reg = Prefs::Registry::instance();
        reg.setValue(QStringLiteral("tags.ctags"), QStringLiteral("pnqt-no-such-ctags"));
        Tags::resetCheck();
        QVERIFY(Tags::program().isEmpty());
        QVERIFY(!Tags::unavailableReason().isEmpty());
        reg.reset(QStringLiteral("tags.ctags"));
        Tags::resetCheck();
        const QString found = Tags::program();
        QVERIFY(found.isEmpty() || QFileInfo(found).isAbsolute());
    }

    // The check runs in the background: the first answer is "usable" at
    // once, the real one comes with checked(). A program that is not ctags
    // at all is found out that way without the interface waiting for it.
    void checkInBackground()
    {
        auto &reg = Prefs::Registry::instance();
        QTemporaryDir dir;
#ifdef Q_OS_WIN
        const QString fake = dir.filePath("fake.cmd");
        QFile f(fake);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("@echo off\r\nping -n 2 127.0.0.1 >nul\r\necho no features\r\n");
#else
        const QString fake = dir.filePath("fake-ctags");
        QFile f(fake);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("#!/bin/sh\nsleep 1\necho no features\n");
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
#endif
        f.close();
        reg.setValue(QStringLiteral("tags.ctags"), fake);
        Tags::resetCheck();
        QSignalSpy spy(Tags::checkNotifier(), &Tags::CheckNotifier::checked);
        QElapsedTimer t;
        t.start();
        QVERIFY(Tags::unavailableReason().isEmpty());   // not known yet: no waiting
        QVERIFY(t.elapsed() < 500);
        QVERIFY(spy.wait(10000));
        QVERIFY(Tags::unavailableReason().contains("not universal-ctags"));
        reg.reset(QStringLiteral("tags.ctags"));
        Tags::resetCheck();
    }

    void runCtags()
    {
        Tags::unavailableReason();
        Tags::waitForCheck();
        if (!Tags::unavailableReason().isEmpty())
            QSKIP("universal-ctags is not installed");
        Tags::Manager m;
        QObject doc;
        QSignalSpy spy(&m, &Tags::Manager::updated);
        m.update(&doc, "int add(int a, int b) { return a + b; }\nstruct P { int x; };\n", {}, QStringLiteral("cpp"));
        QVERIFY(m.waitFor(&doc));
        QCOMPARE(spy.size(), 1);
        const QVector<Tags::Tag> tags = m.tags(&doc);
        QStringList names;
        for (const Tags::Tag &t : tags)
            names << t.name;
        QVERIFY2(names.contains("add") && names.contains("P") && names.contains("x"), qPrintable(names.join(',')));
        // Option files in the current folder are not read: this one would
        // hide every function.
        QTemporaryDir here;
        QVERIFY(QDir(here.path()).mkdir(".ctags.d"));
        QFile options(here.filePath(".ctags.d/hide.ctags"));
        QVERIFY(options.open(QIODevice::WriteOnly));
        options.write("--kinds-C++=-f\n--kinds-C=-f\n");
        options.close();
        const QString before = QDir::currentPath();
        QVERIFY(QDir::setCurrent(here.path()));
        m.update(&doc, "int add(int a, int b) { return a + b; }\n", {}, QStringLiteral("cpp"));
        const bool ran = m.waitFor(&doc);
        QDir::setCurrent(before);
        QVERIFY(ran);
        QCOMPARE(m.tags(&doc).value(0).name, QStringLiteral("add"));
        // A second request during a run is queued, the last text wins.
        m.update(&doc, "void one();\n", {}, QStringLiteral("cpp"));
        m.update(&doc, "void two() {}\n", {}, QStringLiteral("cpp"));
        QTRY_VERIFY(!m.isRunning(&doc) && spy.size() >= 4);
        QCOMPARE(m.tags(&doc).value(0).name, QStringLiteral("two"));
    }
};

Q_DECLARE_METATYPE(Tags::Tag)

QTEST_MAIN(TstTags)
#include "tst_tags.moc"
