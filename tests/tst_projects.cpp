#include "testconfig.h"
#include "projects/Project.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Projects;

class TstProjects : public QObject {
    Q_OBJECT
    static void write(const QString &path, const QByteArray &data = {})
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }

private slots:
    void pnProjectRoundTrip()
    {
        QTemporaryDir dir;
        // A PN project written on Windows: backslashes, user data, template id.
        const QByteArray pn = R"x(<?xml version="1.0" encoding="utf-8"?>
<Project name="App" typeId="{abc}">
 <UserData><Set name="build"><Value name="cmd" value="make"/></Set></UserData>
 <Folder name="Docs">
  <File path="docs\readme.txt"/>
 </Folder>
 <MagicFolder name="src" path="src" filter="*.cpp;*.h" excludeFiles="*_test.cpp" excludeFolders="CVS;.svn;.hg;.git"/>
 <File path="main.cpp"><Meta k="v"/></File>
</Project>)x";
        const QString file = dir.filePath("app/App.pnproj");
        write(file, pn);
        Project p;
        QString error;
        QVERIFY2(p.load(file, &error), qPrintable(error));
        QCOMPARE(p.name, QString("App"));
        QCOMPARE(p.typeId, QString("{abc}"));
        QCOMPARE(int(p.children.size()), 3);
        Node *docs = p.children[0].get();
        QCOMPARE(docs->kind, Node::FolderNode);
        QCOMPARE(docs->children[0]->path, dir.filePath("app/docs/readme.txt"));
        Node *magic = p.children[1].get();
        QCOMPARE(magic->kind, Node::MagicFolderNode);
        QCOMPARE(magic->path, dir.filePath("app/src"));
        QCOMPARE(p.children[2]->path, dir.filePath("app/main.cpp"));
        QCOMPARE(p.extraXml.size(), 1);
        QCOMPARE(p.children[2]->extraXml.size(), 1);

        // Written back: same structure, relative paths, user data kept.
        p.save(&error);
        Project back;
        QVERIFY(back.load(file));
        QCOMPARE(back.toXml(), p.toXml());
        const QString xml = QString::fromUtf8(p.toXml());
        QVERIFY(xml.contains("<File path=\"docs/readme.txt\""));
        QVERIFY(xml.contains("<Value name=\"cmd\" value=\"make\"/>"));
        QVERIFY(xml.contains("<Meta k=\"v\"/>"));
        QVERIFY(xml.contains("excludeFolders=\"CVS;.svn;.hg;.git\""));
    }

    void magicFolders()
    {
        QTemporaryDir dir;
        for (const char *f : {"src/a.cpp", "src/a.h", "src/a_test.cpp", "src/notes.txt", "src/sub/b.cpp",
                              "src/.git/config", "src/empty/x.o"})
            write(dir.filePath(f));
        Project p;
        p.fileName = dir.filePath("p.pnproj");
        auto m = std::make_unique<Node>();
        m->kind = Node::MagicFolderNode;
        m->name = "src";
        m->path = dir.filePath("src");
        m->filter = "*.cpp;*.h";
        m->excludeFiles = "*_test.cpp";
        m->excludeFolders = "CVS;.svn;.hg;.git";
        Node *magic = p.add(std::move(m));
        scan(magic);
        QStringList names;
        for (const auto &c : magic->children)
            names << c->displayName();
        QCOMPARE(names, (QStringList{"empty", "sub", "a.cpp", "a.h"}));
        QVERIFY(magic->children[1]->generated);
        QVERIFY(!magic->children[1]->scanned);   // sub folders: on first expand
        QStringList files = allFiles(magic);
        files.sort();
        QCOMPARE(files, (QStringList{dir.filePath("src/a.cpp"), dir.filePath("src/a.h"), dir.filePath("src/sub/b.cpp")}));
        QVERIFY(findFile(&p, dir.filePath("src/sub/b.cpp")));
        QVERIFY(!findFile(&p, dir.filePath("src/notes.txt")));
        // Generated children are not saved.
        QVERIFY(!p.toXml().contains("a.cpp"));

        QVERIFY(matches("", "x"));
        QVERIFY(matches("*.*", "Makefile"));
        QVERIFY(matches(" *.c ; *.h", "x.h"));
        QVERIFY(!matches("*.c", "x.cc"));
    }

    void workspace()
    {
        QTemporaryDir dir;
        write(dir.filePath("a/A.pnproj"), "<Project name=\"A\"/>");
        write(dir.filePath("b/B.pnproj"), "<Project name=\"B\"><File path=\"x.txt\"/></Project>");
        Workspace ws;
        QSignalSpy changed(&ws, &Workspace::changed);
        Project *a = ws.openProject(dir.filePath("a/A.pnproj"));
        QCOMPARE(ws.activeProject(), a);   // the first one becomes active
        Project *b = ws.openProject(dir.filePath("b/B.pnproj"));
        QCOMPARE(ws.openProject(dir.filePath("b/../b/B.pnproj")), b);   // already open
        QCOMPARE(int(ws.projects().size()), 2);
        ws.setActiveProject(b);
        ws.name = "Both";
        QString error;
        QVERIFY(ws.save(dir.filePath("all.ppg"), &error));
        QVERIFY(!ws.modified);
        QVERIFY(ws.toXml(dir.filePath("all.ppg")).contains("<Project path=\"b/B.pnproj\"/>"));
        QVERIFY(changed.size() >= 2);

        Workspace again;
        QVERIFY(again.load(dir.filePath("all.ppg"), &error));
        QCOMPARE(again.name, QString("Both"));
        QCOMPARE(int(again.projects().size()), 2);
        QCOMPARE(again.projects()[1]->children[0]->path, dir.filePath("b/x.txt"));
        QVERIFY(!again.modified);

        // A missing project stays in the list, marked.
        write(dir.filePath("broken.ppg"), "<Workspace name=\"W\"><Project path=\"gone/G.pnproj\"/></Workspace>");
        QVERIFY(again.load(dir.filePath("broken.ppg")));
        QVERIFY(again.projects()[0]->missing);
        QCOMPARE(again.projects()[0]->name, QString("G"));

        again.removeProject(again.projects()[0].get());
        QVERIFY(again.isEmpty());
        QVERIFY(!again.activeProject());
        QVERIFY(!again.load(dir.filePath("a/A.pnproj"), &error));   // not a workspace
    }
};

QTEST_MAIN(TstProjects)
#include "tst_projects.moc"
