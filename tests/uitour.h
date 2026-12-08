#pragma once

// A tour of the interface for tests: an example file and every dialog of
// PN-Qt opened in turn (tst_help, tst_i18n).

#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "help/HelpContext.h"
#include "help/HelpIndex.h"
#include "help/HelpWindow.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "prefs/PreferencesDialog.h"
#include "app/SaveModifiedDialog.h"
#include "clips/ClipsPane.h"
#include "features/HighlightPatterns.h"
#include "features/Tags.h"
#include "projects/Project.h"
#include "projects/ProjectsPane.h"
#include "tools/ToolDialogs.h"
#include "prefs/Registry.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include <ScintillaEditBase.h>
#include <QDialog>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QAbstractSlider>
#include <QGroupBox>
#include <QScrollBar>
#include <QAbstractItemView>
#include <QComboBox>
#include <QFileSystemModel>
#include <QLabel>
#include <QLocale>
#include <QSysInfo>
#include <ctime>
#include <functional>
#include <QFileDialog>
#include <QTemporaryDir>
#include <QClipboard>
#include <QMdiArea>
#include <QTimer>
#include <QStandardPaths>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QDockWidget>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextBrowser>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>
#include <QtTest>
#include <functional>
#include <memory>

namespace UiTour {

// The time shown for the demo files in screenshots (no real dates).
inline QDateTime demoTime() { return QDateTime(QDate(2026, 1, 15), QTime(10, 30), Qt::UTC); }

// A small C++ file in `dir` (for Jump To, the Diff window, screenshots).
inline QString writeExample(const QString &dir)
{
    QDir().mkpath(dir);
    const QString file = dir + "/example.cpp";
    QFile f(file);
    if (f.open(QIODevice::WriteOnly))
        f.write("#include <cstdio>\n\nstruct Point {\n    int x, y;\n    int length() const;\n};\n\n"
                "int Point::length() const\n{\n    return x * x + y * y;\n}\n\nint main()\n{\n"
                "    Point p{3, 4};\n    std::printf(\"%d\\n\", p.length());\n}\n");
    return file;
}

// Opens every dialog in turn (modal or not) and calls `fn` while it shows,
// then closes it. `home` is used for the file dialogs' sidebar.
inline void forEachDialog(MainWindow *w, QObject *ctx, const QString &home,
                      const std::function<void(QWidget *, const QString &)> &fn)
{
    auto run = [&](const std::function<void()> &open, const QString &name, const QString &png) {
        bool done = false;
        QTimer poll;
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, ctx, [&] {
            for (QWidget *top : QApplication::topLevelWidgets())
                if (top->isVisible() && top->objectName() == name) {
                    poll.stop();
                    if (auto *fd = qobject_cast<QFileDialog *>(top))
                        fd->setSidebarUrls({QUrl::fromLocalFile(home), QUrl::fromLocalFile(home + "/projects")});
                    QApplication::processEvents();
                    fn(top, png);
                    if (auto *d = qobject_cast<QDialog *>(top))
                        d->reject();
                    else
                        top->hide();
                    done = true;
                    return;
                }
        });
        poll.start();
        open();
        QTRY_VERIFY2_WITH_TIMEOUT(done, qPrintable(name), 5000);
        poll.stop();
    };
    auto command = [w](const char *id) { return [w, id] { w->command(id)->trigger(); }; };
    run(command("tools.options"), "dialog.preferences", "options");
    run(command("file.printSetup"), "dialog.pageSetup", "page-setup");
    run(command("tools.compareFiles"), "dialog.compare", "compare");
    run(command("tools.customizeToolbar"), "dialog.customizeToolbar", "customize-toolbar");
    run(command("file.properties"), "dialog.fileProperties", "file-properties");
    run(command("file.new.project"), "dialog.newProject", "new-project");
    run(command("file.open"), "dialog.open", "open");
    run(command("file.saveAs"), "dialog.saveAs", "save-as");
    run(command("tools.addTools"), "dialog.tools", "tools");
    run(command("help.showMeHow"), "showMeHow", "show-me-how");
    run(command("help.about"), "dialog.about", "about");
    Tags::unavailableReason();
    Tags::waitForCheck();
    if (Tags::unavailableReason().isEmpty())   // needs universal-ctags
        run(command("edit.jumpTo"), "dialog.jumpTo", "jump-to");
    run([w] {
        SaveModifiedDialog d({{"example.cpp", "/home/user/projects/example.cpp", demoTime(), {}},
                              {"notes.txt", "New File: Plain Text", {}, {}}}, w);
        d.exec();
    }, "dialog.saveModified", "save-modified");
    run([w] {
        TextClips::Clip clip;
        clip.name = "for loop";
        clip.shortcut = "for";
        clip.text = "for (int ${1:i} = 0; $1 < ${2:count}; ++$1) {\n    $0\n}\n";
        ClipEditorDialog d(clip, "cpp", w);
        d.exec();
    }, "dialog.textClip", "text-clip");
    run([w, home] {
        Projects::Project p;
        p.name = "Example";
        p.fileName = home + "/projects/example.pnproj";
        NodePropertiesDialog d(&p, w);
        d.exec();
    }, "dialog.projectProperties", "project-properties");
    run([w, home] {
        Projects::Project p;
        p.name = "Example";
        p.fileName = home + "/projects/example.pnproj";
        auto magic = std::make_unique<Projects::Node>();
        magic->kind = Projects::Node::MagicFolderNode;
        magic->name = "src";
        magic->path = home + "/projects";
        magic->filter = "*.cpp;*.h";
        Projects::Node *node = p.add(std::move(magic));
        NodePropertiesDialog d(node, w);
        d.exec();
    }, "dialog.projectProperties", "magic-folder-properties");
    run([w] {
        Tools::Tool tool;
        tool.name = "Make";
        tool.command = "make";
        tool.params = "-C %d";
        ToolEditorDialog d(tool, false, [](const QKeySequence &) { return QString(); }, w);
        d.exec();
    }, "dialog.tool", "tool");
    run([w] {
        HighlightPatternsDialog d("server.log", {{"error|exception", QColor(0xff, 0x60, 0x60)},
                                                 {"user=alice", QColor(0xff, 0xd0, 0x40)}}, w);
        d.exec();
    }, "dialog.highlightPatterns", "highlight-patterns");
}

} // namespace UiTour
