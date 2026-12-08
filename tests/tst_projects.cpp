#include "testconfig.h"
#include "projects/Project.h"
#include "projects/ProjectTemplate.h"
#include "projects/ProjectsPane.h"
#include "tools/Tool.h"

#include <QDir>
#include <QTabWidget>
#include <QSpinBox>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QListWidget>
#include <QTreeWidget>
#include <QDialogButtonBox>
#include <QPushButton>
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
    // PN 2.4's sample template (pnwtl/bin/projects/test.pnpt), shortened.
    void templateParse()
    {
        const QByteArray pnpt = R"pnpt(<?xml version="1.0"?>
<projectConfig name="test" id="{087F8071-E230-4d0f-9B49-4C29BBE2D7A8}" ns="urn:test" icon="test.ico">
  <set type="project">
    <group name="test" description="Project Options">
      <category name="general" description="General Options">
        <folderPath name="outputdir" description="Output Directory" helpid="1023" />
        <option name="cheese" description="Consume Cheese?" default="true"/>
      </category>
    </group>
    <group name="test2" description="Defaults">
      <category name="defaults" description="Project Defaults">
        <optionlist name="configtype" description="Configuration Type">
          <value description="Makefile" value="1" />
          <value description="Application (.exe)" value="2" />
        </optionlist>
        <text name="testname" description="Project Name" default="some text here"/>
      </category>
    </group>
  </set>
  <set type="file">
    <group name="filetest" description="File Props">
      <category name="general" description="General Options">
        <int name="priority" description="Compile Priority" default="5"/>
      </category>
    </group>
  </set>
</projectConfig>)pnpt";
        Projects::ProjectTemplate t;
        QString error;
        QVERIFY2(Projects::parseTemplate(pnpt, &t, &error), qPrintable(error));
        QCOMPARE(t.ns, QStringLiteral("urn:test"));
        QCOMPARE(t.projectSet.size(), 2);
        QCOMPARE(t.fileSet.size(), 1);
        const auto *choice = t.find(false, "test2", "defaults", "configtype");
        QVERIFY(choice);
        QCOMPARE(choice->type, Projects::TemplateProperty::Type::Choice);
        QCOMPARE(choice->choices.size(), 2);
        QCOMPARE(choice->defaultValue, QStringLiteral("1"));
        QCOMPARE(t.find(false, "test", "general", "outputdir")->type, Projects::TemplateProperty::Type::Folder);
        QCOMPARE(t.find(true, "filetest", "general", "priority")->defaultValue, QStringLiteral("5"));
        QVERIFY(!Projects::parseTemplate("<projectConfig name='x'/>", &t, &error));   // no id / ns
        // The built-in template is there.
        QVERIFY(Projects::templateById("{6A0D6E43-8B0C-4C4E-9F1B-5C2D7E1A9B30}"));
    }

    // Values are stored like PN does (namespaced XML under the node) and
    // survive saving; PN's prefixed form is read too.
    void templateValues()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath("app.pnproj");
        const QByteArray pn = R"(<?xml version="1.0"?>
<Project name="App" typeId="{6A0D6E43-8B0C-4C4E-9F1B-5C2D7E1A9B30}">
  <g1:build xmlns:g1="urn:pnqt:build"><g1:general><g1:target>app.bin</g1:target></g1:general></g1:build>
  <File path="main.c"><g1:compile xmlns:g1="urn:pnqt:build"><g1:general><g1:flags>-O2</g1:flags></g1:general></g1:compile></File>
</Project>)";
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(pn);
        f.close();
        Projects::Project p;
        QVERIFY(p.load(file));
        const Projects::ProjectTemplate *t = Projects::templateById(p.typeId);
        QVERIFY(t);
        QCOMPARE(Projects::propertyValue(p, *t, false, "build.general.target"), QStringLiteral("app.bin"));
        QCOMPARE(Projects::propertyValue(p, *t, false, "build.general.command"), QStringLiteral("make"));   // default
        bool known = true;
        Projects::propertyValue(p, *t, false, "build.general.nope", &known);
        QVERIFY(!known);
        Projects::Node *mainC = Projects::findFile(&p, dir.filePath("main.c"));
        QVERIFY(mainC);
        QCOMPARE(Projects::propertyValue(*mainC, *t, true, "compile.general.flags"), QStringLiteral("-O2"));

        Projects::setUserData(p, t->ns, "build", "run", "args", "--fast");
        Projects::setUserData(p, t->ns, "build", "general", "target", "other");
        QVERIFY(p.save());
        Projects::Project back;
        QVERIFY(back.load(file));
        QCOMPARE(Projects::propertyValue(back, *t, false, "build.general.target"), QStringLiteral("other"));
        QCOMPARE(Projects::propertyValue(back, *t, false, "build.run.args"), QStringLiteral("--fast"));
        Projects::Node *mainBack = Projects::findFile(&back, dir.filePath("main.c"));
        QCOMPARE(Projects::propertyValue(*mainBack, *t, true, "compile.general.flags"), QStringLiteral("-O2"));

        // Tools: $(ProjectProp:...) and $(FileProp:...)
        Tools::Context ctx;
        ctx.templateProperty = [&](bool fileProp, const QString &key, bool *k) {
            return Projects::propertyValue(fileProp ? *mainBack : static_cast<Projects::Node &>(back), *t, fileProp, key, k);
        };
        QString out;
        QStringList unknown;
        QVERIFY(Tools::expand("$(ProjectProp:build.general.target) $(FileProp:compile.general.flags) $(ProjectProp:x.y.z)",
                              ctx, false, &out, &unknown));
        QCOMPARE(out, QStringLiteral("other -O2 "));
        QCOMPARE(unknown, QStringList{"ProjectProp:x.y.z"});
    }

    // The Properties dialog: template choice and generated fields.
    void templateDialog()
    {
        QTemporaryDir dir;
        Projects::Project p;
        p.name = "P";
        p.fileName = dir.filePath("p.pnproj");
        NodePropertiesDialog none(&p);
        QCOMPARE(none.tabs()->count(), 1);   // General only
        auto *combo = none.findChild<QComboBox *>("props.template");
        QVERIFY(combo);
        combo->setCurrentIndex(combo->findData("{6A0D6E43-8B0C-4C4E-9F1B-5C2D7E1A9B30}"));
        QCOMPARE(none.tabs()->count(), 2);   // + Build
        // PN's layout: a page tree (General, Build with its categories), no tab bar.
        QCOMPARE(none.pageTree()->topLevelItemCount(), 2);
        QVERIFY(none.pageTree()->topLevelItem(1)->childCount() > 0);
        none.pageTree()->setCurrentItem(none.pageTree()->topLevelItem(1)->child(0));
        QCOMPARE(none.tabs()->currentIndex(), 1);
        QVERIFY(none.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Help));
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            none.show();
            QTest::qWait(50);
            none.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/project-properties.png"));
        }
        none.findChild<QLineEdit *>("prop.build.general.target")->setText("hello");
        none.findChild<QCheckBox *>("prop.build.run.console")->setChecked(true);
        auto *config = none.findChild<QComboBox *>("prop.build.general.config");
        config->setCurrentIndex(config->findData("release"));
        QVERIFY(none.apply(&p));
        QCOMPARE(p.typeId, QStringLiteral("{6A0D6E43-8B0C-4C4E-9F1B-5C2D7E1A9B30}"));
        const Projects::ProjectTemplate *t = Projects::templateById(p.typeId);
        QCOMPARE(Projects::propertyValue(p, *t, false, "build.general.target"), QStringLiteral("hello"));
        QCOMPARE(Projects::propertyValue(p, *t, false, "build.run.console"), QStringLiteral("true"));
        QCOMPARE(Projects::propertyValue(p, *t, false, "build.general.config"), QStringLiteral("release"));
        bool found = true;
        Projects::userData(p, t->ns, "build", "general", "command", &found);
        QVERIFY(!found);   // unchanged defaults are not stored

        // A file of the project: the file settings.
        auto file = std::make_unique<Projects::Node>();
        file->kind = Projects::Node::FileNode;
        file->path = dir.filePath("a.c");
        Projects::Node *fn = p.add(std::move(file));
        NodePropertiesDialog fileDlg(fn);
        QCOMPARE(fileDlg.tabs()->count(), 2);
        fileDlg.findChild<QSpinBox *>("prop.compile.general.priority")->setValue(1);
        QVERIFY(fileDlg.apply(fn));
        QCOMPARE(Projects::propertyValue(*fn, *t, true, "compile.general.priority"), QStringLiteral("1"));
    }

    // PN's New Project: templates as an icon list.
    void newProjectDialog()
    {
        NewProjectDialog dlg(QDir::tempPath());
        auto *list = dlg.findChild<QListWidget *>("newProject.template");
        QVERIFY(list);
        QCOMPARE(list->viewMode(), QListView::IconMode);
        QCOMPARE(list->item(0)->text(), QStringLiteral("Empty Project"));
        QVERIFY(dlg.templateId().isEmpty());
        QVERIFY(list->count() > 1);
        list->setCurrentRow(1);
        QVERIFY(!dlg.templateId().isEmpty());
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            dlg.show();
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/new-project.png"));
        }
    }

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
#ifdef Q_OS_UNIX
        // A link to a folder is not followed: one that points back up would
        // have no end.
        QVERIFY(QFile::link(dir.filePath("src"), dir.filePath("src/sub/again")));
        magic->scanned = false;
        scan(magic);
        const QStringList withLink = allFiles(magic);
        QCOMPARE(withLink.size(), 3);
        QFile::remove(dir.filePath("src/sub/again"));
#endif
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
