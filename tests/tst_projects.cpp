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

    // A project file that names paths on another computer: nothing there is
    // looked at before the user reaches for it (on Windows, looking would
    // send that computer the user's password hash).
    void networkPaths()
    {
        QCOMPARE(networkHost("\\\\Server\\share\\a.c"), QString("server"));
        QCOMPARE(networkHost("//server/share/a.c"), QString("server"));
        QCOMPARE(networkHost("\\\\?\\UNC\\server\\share"), QString("server"));
        QCOMPARE(networkHost("\\\\?\\C:\\a.c"), QString());
        QCOMPARE(networkHost("src/a.c"), QString());
        QCOMPARE(networkHost("C:\\src\\a.c"), QString());
        QCOMPARE(networkHost("/usr/src/a.c"), QString());

        QTemporaryDir dir;
        Project p;
        QVERIFY(p.fromXml("<Project name=\"P\">"
                          "<File path=\"\\\\nohost.invalid\\share\\far.c\"/>"
                          "<File path=\"near.c\"/>"
                          "<MagicFolder name=\"m\" path=\"//nohost.invalid/share/src\" filter=\"\"/>"
                          "</Project>",
                          dir.filePath("p.pnproj")));
        Node *far = p.children[1].get(), *near = p.children[2].get(), *magic = p.children[0].get();
        QCOMPARE(far->netHost, QString("nohost.invalid"));
        QVERIFY(far->waitsForUser());
        QVERIFY(magic->waitsForUser());
        QVERIFY(!near->waitsForUser());
        // Not read, not searched, and found only by its name.
        scan(magic);
        QVERIFY(!magic->scanned);
        QCOMPARE(allFiles(&p), QStringList{dir.filePath("near.c")});
        QCOMPARE(findFile(&p, far->path), far);

        // The pane: no "does not exist" for it (that is not known), the
        // reason instead; the missing file next to it is marked as before.
        Workspace ws;
        ProjectsPane pane(&ws);
        auto own = std::make_unique<Project>();
        QVERIFY(own->fromXml(p.toXml(), dir.filePath("p.pnproj")));
        Project *shown = ws.addProject(std::move(own));
        far = shown->children[1].get();
        near = shown->children[2].get();
        magic = shown->children[0].get();
        // The paths are written back as they were read.
        QVERIFY(p.toXml().contains("path=\"//nohost.invalid/share/far.c\""));
        QVERIFY(far->waitsForUser() && magic->waitsForUser());
        QVERIFY(pane.itemOf(far)->toolTip(0).contains("network computer"));
        QVERIFY(!pane.itemOf(far)->toolTip(0).contains("does not exist"));
        QVERIFY(pane.itemOf(near)->toolTip(0).contains("does not exist"));
        QVERIFY(pane.itemOf(magic)->toolTip(0).contains("nohost.invalid"));

        // A project group that lists a project there: listed, not read.
        write(dir.filePath("g.ppg"), "<Workspace name=\"G\"><Project path=\"\\\\nohost.invalid\\share\\q.pnproj\"/></Workspace>");
        Workspace group;
        QVERIFY(group.load(dir.filePath("g.ppg")));
        QCOMPARE(int(group.projects().size()), 1);
        QVERIFY(group.projects()[0]->missing);
        QVERIFY(group.projects()[0]->loadError.contains("nohost.invalid"));
        QCOMPARE(group.projects()[0]->name, QString("q"));

#ifdef Q_OS_UNIX
        // The proof that nothing is looked at: here "//<folder>" is simply
        // that folder, so the files are there to be found, and are not.
        write(dir.filePath("src/a.cpp"));
        write(dir.filePath("there.c"));
        Project q;
        QVERIFY(q.fromXml(QByteArray("<Project name=\"Q\"><File path=\"/") + dir.filePath("gone.c").toUtf8()
                              + "\"/><MagicFolder name=\"m\" path=\"/" + dir.filePath("src").toUtf8() + "\" filter=\"\"/></Project>",
                          dir.filePath("q.pnproj")));
        auto shownQ = std::make_unique<Project>();
        QVERIFY(shownQ->fromXml(q.toXml(), dir.filePath("q.pnproj")));
        Project *pq = ws.addProject(std::move(shownQ));
        Node *m = pq->children[0].get(), *gone = pq->children[1].get();
        QCOMPARE(m->path, QLatin1Char('/') + dir.filePath("src"));
        QVERIFY(m->waitsForUser());
        const QString host = m->netHost;
        // Everything that reads magic folders by itself leaves it alone.
        QVERIFY(allFiles(pq).isEmpty());
        QVERIFY(!findFile(pq, dir.filePath("src/a.cpp")));
        pane.rebuild();
        QVERIFY(m->children.empty() && !m->scanned);
        QVERIFY(!pane.itemOf(gone)->toolTip(0).contains("does not exist"));
        // The user expands it: read, and that computer is known from now on.
        pane.itemOf(m)->setExpanded(true);
        QVERIFY(m->scanned);
        QCOMPARE(int(m->children.size()), 1);
        QVERIFY(networkHostAllowed(host));
        QTRY_VERIFY(pane.itemOf(gone) && pane.itemOf(gone)->toolTip(0).contains("does not exist"));
        QCOMPARE(allFiles(pq), (QStringList{dir.filePath("src/a.cpp"), QLatin1Char('/') + dir.filePath("gone.c")}));
#endif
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
