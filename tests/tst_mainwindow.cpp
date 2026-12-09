#include "testconfig.h"
#include <QStyleOption>
#include "editor/CommandBar.h"
#include <QJsonObject>
#include <QSplitter>
#include "features/QuickFindBar.h"
#include <algorithm>
#include "app/FileAssociations.h"
#include "schemes/FileAssoc.h"
#include <functional>
#include "editor/TextFile.h"
#include <QAbstractButton>
#include <QSpinBox>
#include "app/DocumentTabBar.h"
#include "app/MainWindow.h"
#include "editor/EditorChild.h"
#include "editor/MiniToolBar.h"
#include "app/SaveModifiedDialog.h"
#include "app/ToolbarDialog.h"
#include <QListWidget>
#include <QDialogButtonBox>
#include "editor/EditorCommands.h"
#include "editor/SciUtil.h"
#include "features/OverlaySession.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>
#include <SciLexer.h>

#include <QAction>
#include <QMenuBar>
#include <QSet>
#include <QListWidget>
#include <QGraphicsOpacityEffect>
#include "editor/SnapshotOpacityEffect.h"
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QMimeData>
#include <QClipboard>
#include <QTest>
#include <QToolBar>
#include <QClipboard>
#include <QTabBar>
#include <QMenuBar>
#include "diff/DiffWindow.h"
#include "tools/Output.h"
#include "clips/ClipsPane.h"
#include "projects/Project.h"
#include "projects/ProjectsPane.h"
#include "features/FindDialog.h"
#include <QStandardItemModel>
#include <QMenu>
#include "clips/TextClips.h"
#include <QApplication>
#include <QHelpEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTreeWidget>
#include "tools/Tool.h"
#include "prefs/KeyboardPage.h"
#include "prefs/Keymap.h"
#include "prefs/PreferencesDialog.h"
#include "prefs/Registry.h"
#include <QStatusBar>
#include <QDockWidget>
#include "app/FocusMode.h"
#include "app/MdiBackground.h"
#include "tools/ScriptsPane.h"
#include "features/JumpToDialog.h"
#include "features/TagsPane.h"
#include <QFileSystemModel>
#include "app/FileBrowserPane.h"
#include "app/OpenFilesPane.h"
#include "editor/EditorView.h"
#include <QInputDialog>
#include <QMessageBox>
#include <QTimer>
#include <QToolButton>
#include "editor/EditorCommands.h"
#include <QPushButton>
#include <QComboBox>
#include <QTreeView>
#include <QTemporaryDir>
#include <QDialog>
#include "features/FindResultsPane.h"
#include <QIcon>
#include <QMdiArea>
#include <QScrollBar>
#include <QFileDialog>
#include <QCheckBox>
#include <QDateTime>
#include <QLabel>
#include <QWidgetAction>
#include <QScreen>
#include <QSlider>

namespace {

QStringList menuTitles(QMenuBar *bar)
{
    QStringList out;
    for (QAction *a : bar->actions())
        out << a->text().remove(QLatin1Char('&'));
    return out;
}

void setText(ScintillaEditBase *sci, const char *t)
{
    sci->sends(SCI_SETTEXT, 0, t);
    sci->send(SCI_GOTOPOS, 0);
}

} // namespace

class TstMainWindow : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    MainWindow *w = nullptr;

    QString writeFile(const QString &name, const QByteArray &content)
    {
        const QString path = m_dir.filePath(name);
        QFile f(path);
        f.open(QIODevice::WriteOnly);
        f.write(content);
        return path;
    }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        // The expected texts use "\n"; the default for new documents is the platform's.
        Prefs::Registry::instance().setValue(QStringLiteral("editor.lineEndings"), QStringLiteral("lf"));
        w = new MainWindow;
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        w->activateWindow();
    }
    void cleanupTestCase()
    {
        for (EditorChild *e : w->editors())
            e->editor()->send(SCI_SETSAVEPOINT);
        delete w;
    }

    void pnMenus()
    {
        QCOMPARE(menuTitles(w->menuBar()),
                 QStringList({"File", "Edit", "Search", "View", "Tools", "Window", "Help"}));
    }

    void commandIdsUnique()
    {
        QSet<QString> ids;
        for (QAction *a : w->commands()) {
            QVERIFY2(!a->objectName().isEmpty(), qPrintable(a->text()));
            QVERIFY2(!ids.contains(a->objectName()), qPrintable(a->objectName()));
            ids.insert(a->objectName());
        }
        QVERIFY(ids.size() > 120);
        QCOMPARE(w->command("edit.line.duplicate")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_D));
    }

    void shortcutsBeatScintillaKeymap()
    {
        EditorChild *e = w->newDocument();
        ScintillaEditBase *sci = e->editor();
        sci->setFocus();
        QTRY_VERIFY(sci->hasFocus());
        setText(sci, "abc\ndef");
        // Ctrl+D: PN duplicates the line (Scintilla's default would duplicate the selection).
        QTest::keyClick(sci, Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(EditorCommands::text(sci), QByteArray("abc\nabc\ndef"));
        // Ctrl+Shift+L deletes the line, Ctrl+U lowercases, Ctrl+Shift+U uppercases.
        QTest::keyClick(sci, Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(EditorCommands::text(sci), QByteArray("abc\ndef"));
        sci->send(SCI_SETSEL, 0, 3);
        QTest::keyClick(sci, Qt::Key_U, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(EditorCommands::text(sci), QByteArray("ABC\ndef"));
        // Ctrl+K 4 sets numbered bookmark 4, Ctrl+Q 4 jumps back to it.
        sci->send(SCI_GOTOLINE, 1);
        QTest::keySequence(sci, QKeySequence(QStringLiteral("Ctrl+K, 4")));
        sci->send(SCI_GOTOLINE, 0);
        QTest::keySequence(sci, QKeySequence(QStringLiteral("Ctrl+Q, 4")));
        QCOMPARE(e->caretLine(), 2);
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void copyAsRtf()
    {
        EditorChild *e = w->newDocument();
        setText(e->editor(), "int a = 1; // {x}\nsecond");
        e->setScheme(QStringLiteral("cpp"));
        e->editor()->send(SCI_SETSEL, 0, 10);
        QVERIFY(w->command("edit.copyRtf")->isEnabled());
        w->command("edit.copyRtf")->trigger();
        const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
        QVERIFY(mime);
        QVERIFY(mime->data("text/rtf").startsWith("{\\rtf1"));
        QVERIFY(mime->data("text/rtf").contains("int"));
        QVERIFY(!mime->data("text/rtf").contains("second"));
        QVERIFY(mime->html().contains(QStringLiteral("<span style=")));
        QCOMPARE(mime->text(), QStringLiteral("int a = 1;"));
        // Nothing selected: the whole document.
        e->editor()->send(SCI_SETEMPTYSELECTION, 0);
        w->command("edit.copyRtf")->trigger();
        QVERIFY(QGuiApplication::clipboard()->mimeData()->text().endsWith(QStringLiteral("second")));
        QVERIFY(w->statusBar()->currentMessage().contains(QStringLiteral("whole document")));
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // File Properties, encoding and line-ending questions on open and save,
    // the "not found" message.
    void fileAndFindDialogs()
    {
        // A modal dialog (by object name) gets `fn` once it is open.
        auto onModal = [](const QString &name, std::function<void(QWidget *)> fn) {
            QTimer::singleShot(0, [name, fn] {
                QWidget *d = QApplication::activeModalWidget();
                QVERIFY2(d && d->objectName() == name, qPrintable(d ? d->objectName() : QStringLiteral("none")));
                fn(d);
            });
        };
        // File Properties changes scheme, line endings and tab width.
        EditorChild *e = w->newDocument();
        setText(e->editor(), "a\r\nb\r\n");
        e->setEol(TextFile::Eol::CrLf, false);
        onModal(QStringLiteral("dialog.fileProperties"), [](QWidget *d) {
            auto *scheme = d->findChild<QComboBox *>("fileProperties.scheme");
            scheme->setCurrentIndex(scheme->findData(QStringLiteral("cpp")));
            auto *eol = d->findChild<QComboBox *>("fileProperties.lineEndings");
            eol->setCurrentIndex(eol->findData(int(TextFile::Eol::Lf)));
            d->findChild<QSpinBox *>("fileProperties.tabWidth")->setValue(7);
            qobject_cast<QDialog *>(d)->accept();
        });
        w->command("file.properties")->trigger();
        QCOMPARE(e->schemeName(), QStringLiteral("cpp"));
        QCOMPARE(e->eol(), TextFile::Eol::Lf);
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("a\nb\n"));
        QCOMPARE(e->tabWidth(), 7);

        // Converting text ANSI cannot hold asks first (Cancel keeps it).
        setText(e->editor(), "\xe6\x97\xa5\xe6\x9c\xac");   // 日本
        e->setEncoding(TextFile::Encoding::Utf8);
        onModal(QStringLiteral("dialog.encodingConversion"), [](QWidget *d) {
            qobject_cast<QMessageBox *>(d)->button(QMessageBox::Cancel)->click();
        });
        w->command("file.encoding.ansi")->trigger();
        QCOMPARE(e->encoding(), TextFile::Encoding::Utf8);
        QVERIFY(w->command("file.encoding.utf8NoMark")->isChecked());
        onModal(QStringLiteral("dialog.encodingConversion"), [](QWidget *d) {
            auto *box = qobject_cast<QMessageBox *>(d);
            for (QAbstractButton *b : box->buttons())
                if (b->text().contains(QStringLiteral("Convert")))
                    b->click();
        });
        w->command("file.encoding.ansi")->trigger();
        QCOMPARE(e->encoding(), TextFile::Encoding::Ansi);
        // A new encoding marks the document modified (Save All writes it).
        e->editor()->send(SCI_SETSAVEPOINT);
        QVERIFY(!e->isModified());
        w->command("file.encoding.utf8")->trigger();
        QVERIFY(e->isModified());
        QCOMPARE(w->command("file.encoding.utf8")->text(), QStringLiteral("UTF-8 with BOM"));
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();

        // Saving over a write-protected file: Overwrite removes the protection.
        const QString ro = writeFile(QStringLiteral("readonly.txt"), "old\n");
        w->openFiles({ro});
        EditorChild *r = w->activeEditor();
        QVERIFY(r && r->filePath().endsWith(QStringLiteral("readonly.txt")));
        QFile::setPermissions(ro, QFileDevice::ReadOwner | QFileDevice::ReadUser);
        r->setReadOnly(false);
        setText(r->editor(), "new\n");
        onModal(QStringLiteral("dialog.saveReadOnly"), [](QWidget *d) {
            for (QAbstractButton *b : qobject_cast<QMessageBox *>(d)->buttons())
                if (b->text().contains(QStringLiteral("Overwrite")))
                    b->click();
        });
        QVERIFY(r->save());
        QFile f(ro);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("new\n"));
        r->close();

        // Open with a chosen encoding: UTF-16 LE without a byte order mark.
        const QString utf16 = writeFile(QStringLiteral("nobom16.txt"), QByteArray("h\0i\0", 4));
        onModal(QStringLiteral("dialog.open"), [utf16](QWidget *d) {
            auto *fd = qobject_cast<QFileDialog *>(d);
            QVERIFY(fd->nameFilters().first().startsWith(QStringLiteral("All Files")));
            QVERIFY(fd->nameFilters().join(QLatin1Char('|')).contains(QStringLiteral("*.cpp")));
            auto *enc = fd->findChild<QComboBox *>("open.encoding");
            enc->setCurrentIndex(enc->findData(int(TextFile::Encoding::Utf16LE)));
            fd->selectFile(utf16);
            QMetaObject::invokeMethod(fd, "accept");
        });
        w->command("file.open")->trigger();
        EditorChild *o = w->activeEditor();
        QVERIFY(o->filePath().endsWith(QStringLiteral("nobom16.txt")));
        QCOMPARE(EditorCommands::text(o->editor()), QByteArray("hi"));
        QCOMPARE(o->encoding(), TextFile::Encoding::Utf16LE);
        o->close();

        // Save As with "Ensure Unix Format (LF)".
        EditorChild *n = w->newDocument();
        setText(n->editor(), "x\r\ny\r\n");
        n->setEol(TextFile::Eol::CrLf, false);
        const QString target = m_dir.filePath(QStringLiteral("saved-as.txt"));
        onModal(QStringLiteral("dialog.saveAs"), [target](QWidget *d) {
            auto *fd = qobject_cast<QFileDialog *>(d);
            auto *format = fd->findChild<QComboBox *>("saveAs.format");
            format->setCurrentIndex(format->findData(int(TextFile::Eol::Lf)));
            fd->selectFile(target);
            QMetaObject::invokeMethod(fd, "accept");
        });
        QVERIFY(n->saveAs());
        QFile saved(target);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(saved.readAll(), QByteArray("x\ny\n"));
        n->close();

        // Not found: status line; the classic option adds PN's message box.
        EditorChild *s = w->newDocument();
        setText(s->editor(), "abc");
        Search::Options opt;
        opt.findText = QStringLiteral("zzz");
        w->findNextWith(opt);
        QVERIFY(w->statusBar()->currentMessage().contains(QStringLiteral("zzz")));
        Prefs::Registry::instance().setValue(QStringLiteral("classic.findMessageBox"), true);
        bool boxShown = false;
        onModal(QStringLiteral("dialog.findNotFound"), [&boxShown](QWidget *d) {
            boxShown = qobject_cast<QMessageBox *>(d)->text().contains(QStringLiteral("was not found"));
            qobject_cast<QMessageBox *>(d)->accept();
        });
        w->findNextWith(opt);
        QVERIFY(boxShown);
        Prefs::Registry::instance().setValue(QStringLiteral("classic.findMessageBox"), false);
        s->editor()->send(SCI_SETSAVEPOINT);
        s->close();
    }

    // Base style colors over the theme, blended current line.
    void colorOverrides()
    {
        auto &reg = Prefs::Registry::instance();
        EditorChild *e = w->newDocument();
        ScintillaEditBase *sci = e->editor();
        const QString mode = ThemeManager::instance().currentTheme()->dark ? QStringLiteral("night") : QStringLiteral("light");
        const QString caret = QStringLiteral("colors.%1.caret").arg(mode);
        reg.setValue(caret, QStringLiteral("#123456"));
        QCOMPARE(sci->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET) & 0xffffff, sptr_t(0x563412));
        reg.reset(caret);
        QVERIFY((sci->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET) & 0xffffff) != sptr_t(0x563412));

        reg.setValue(QStringLiteral("editor.highlightLineBlend"), true);
        reg.setValue(QStringLiteral("editor.highlightLineAlpha"), 77);
        QCOMPARE((sci->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) >> 24) & 0xff, sptr_t(77));
        QCOMPARE(sci->send(SCI_GETCARETLINELAYER), sptr_t(SC_LAYER_UNDER_TEXT));
        reg.reset(QStringLiteral("editor.highlightLineBlend"));
        reg.reset(QStringLiteral("editor.highlightLineAlpha"));
        QCOMPARE(sci->send(SCI_GETCARETLINELAYER), sptr_t(SC_LAYER_BASE));
        e->close();
    }

    // File Types, SmartStart, Alternate Files.
    void fileAssociations()
    {
        // File Types beat the schemes' own extensions.
        FileAssoc::setFileTypes({{QStringLiteral(".txt"), QStringLiteral("python")},
                                 {QStringLiteral("SConstruct"), QStringLiteral("python")},
                                 {QStringLiteral("*.conf"), QStringLiteral("bash")}});
        auto &reg = SchemeRegistry::instance();
        QCOMPARE(reg.schemeForFile(QStringLiteral("/x/a.txt"))->name, QStringLiteral("python"));
        QCOMPARE(reg.schemeForFile(QStringLiteral("/x/SConstruct"))->name, QStringLiteral("python"));
        QCOMPARE(reg.schemeForFile(QStringLiteral("/x/nginx.conf"))->name, QStringLiteral("bash"));
        QCOMPARE(reg.schemeForFile(QStringLiteral("/x/a.cpp"))->name, QStringLiteral("cpp"));
        FileAssoc::setFileTypes({});
        QCOMPARE(reg.schemeForFile(QStringLiteral("/x/a.txt"))->name, QStringLiteral("text"));

        // SmartStart: typing a starting phrase into a new document.
        EditorChild *e = w->newDocument();
        e->setScheme(Prefs::text(QStringLiteral("files.defaultScheme")));
        QTest::keyClicks(e->editor(), QStringLiteral("<?php"));
        QCOMPARE(e->schemeName(), QStringLiteral("php"));
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
        // ... and an opened file without a known type, by its first line.
        const QString script = writeFile(QStringLiteral("runme"), "#!/bin/bash\necho hi\n");
        w->openFiles({script});
        QCOMPARE(w->activeEditor()->schemeName(), QStringLiteral("bash"));
        w->activeEditor()->close();
        const QString notes = writeFile(QStringLiteral("notes.txt"), "import this\n");
        w->openFiles({notes});
        QCOMPARE(w->activeEditor()->schemeName(), QStringLiteral("text"));   // .txt stays text
        w->activeEditor()->close();

        // Alternate Files drive Switch Header/Source, both ways.
        const QString pas = writeFile(QStringLiteral("unit1.pas"), "unit x;\n");
        const QString dfm = writeFile(QStringLiteral("unit1.dfm"), "object\n");
        w->openFiles({dfm});
        w->command("edit.headerSwitch")->trigger();
        QCOMPARE(w->activeEditor()->filePath(), pas);
        FileAssoc::setAlternates({{QStringLiteral(".pas"), QStringLiteral(".inc")}});
        const QString inc = writeFile(QStringLiteral("unit1.inc"), "x\n");
        w->command("edit.headerSwitch")->trigger();
        QCOMPARE(w->activeEditor()->filePath(), inc);
        FileAssoc::setAlternates(FileAssoc::defaultAlternates());
        for (EditorChild *c : w->editors())
            if (c->filePath() == inc || c->filePath() == pas || c->filePath() == dfm)
                c->close();
    }

    // File associations (Linux: desktop entry + xdg-mime).
    void fileAssociationsIntegration()
    {
#ifndef Q_OS_WIN
        QTemporaryDir data;
        const QByteArray oldData = qgetenv("XDG_DATA_HOME");
        qputenv("XDG_DATA_HOME", data.path().toLocal8Bit());
        QStringList calls;
        QHash<QString, QString> defaults;   // mime -> desktop file
        FileAssociations::setRunner([&](const QString &program, const QStringList &args) {
            calls << program + QLatin1Char(' ') + args.join(QLatin1Char(' '));
            if (program == QLatin1String("xdg-mime") && args.value(0) == QLatin1String("default"))
                defaults.insert(args.value(2), args.value(1));
            if (program == QLatin1String("xdg-mime") && args.value(0) == QLatin1String("query"))
                return defaults.value(args.value(2), QStringLiteral("other.desktop")) + QLatin1Char('\n');
            return QStringLiteral("");
        });
        const QList<FileAssociations::Entry> list{{QStringLiteral("py"), FileAssociations::Method::Open},
                                                  {QStringLiteral("md"), FileAssociations::Method::EditWith}};
        FileAssociations::save(list);
        QCOMPARE(FileAssociations::load(), list);
        QCOMPARE(FileAssociations::conflicts(list).size(), 2);
        QVERIFY(FileAssociations::apply(list));
        QVERIFY(FileAssociations::desktopFilePath().startsWith(data.path()));
        QFile desktop(FileAssociations::desktopFilePath());
        QVERIFY(desktop.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(desktop.readAll());
        QVERIFY(text.contains(FileAssociations::mimeType(QStringLiteral("py")) + QLatin1Char(';')));
        // The program path is one argument whatever is in it.
        QVERIFY(text.contains(QStringLiteral("\nExec=") + FileAssociations::desktopExecArgument(FileAssociations::launcher())
                              + QStringLiteral(" %F\n")));
        QCOMPARE(FileAssociations::desktopExecArgument(QStringLiteral("/opt/my apps/pnqt")), QStringLiteral("\"/opt/my apps/pnqt\""));
        QCOMPARE(FileAssociations::desktopExecArgument(QStringLiteral("/o\"p`t$/100%/a\\b\nc")),
                 QStringLiteral("\"/o\\\\\"p\\\\`t\\\\$/100%%/a\\\\\\\\bc\""));
        QVERIFY(text.contains(FileAssociations::mimeType(QStringLiteral("md")) + QLatin1Char(';')));
        QVERIFY(calls.contains(QStringLiteral("xdg-mime default pn-qt.desktop ") + FileAssociations::mimeType(QStringLiteral("py"))));
        QVERIFY(FileAssociations::conflicts(list).isEmpty());

        // The startup question when another program took one over.
        defaults.insert(FileAssociations::mimeType(QStringLiteral("py")), QStringLiteral("other.desktop"));
        bool asked = false;
        QTimer::singleShot(0, [&asked] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box && box->objectName() == QStringLiteral("dialog.fileAssociations"));
            asked = box->text().contains(QStringLiteral(".py"));
            box->button(QMessageBox::Yes)->click();
        });
        w->checkAssociations(true);
        QVERIFY(asked);
        QCOMPARE(defaults.value(FileAssociations::mimeType(QStringLiteral("py"))), FileAssociations::desktopName());

        // The task bar icon: our icons and an entry the window class "pnqt"
        // maps to (StartupWMClass), so a desktop doesn't take another
        // program's pnqt.desktop (distrobox) for us.
        QVERIFY(text.contains(QStringLiteral("StartupWMClass=pnqt\n")));
        QFile::remove(FileAssociations::desktopFilePath());
        QVERIFY(FileAssociations::installDesktopEntry());
        QVERIFY(QFile::exists(data.path() + QStringLiteral("/icons/hicolor/48x48/apps/pnqt.png")));
        QVERIFY(QFile::exists(FileAssociations::desktopFilePath()));
        QVERIFY(!FileAssociations::installDesktopEntry());   // nothing missing: nothing written
        {
            // Someone else's entry under our name stays as it is.
            QFile other(FileAssociations::desktopFilePath());
            QVERIFY(other.open(QIODevice::WriteOnly));
            other.write("[Desktop Entry]\nName=Other\n");
        }
        QVERIFY(!FileAssociations::installDesktopEntry());
        QFile kept(FileAssociations::desktopFilePath());
        QVERIFY(kept.open(QIODevice::ReadOnly));
        QVERIFY(kept.readAll().contains("Name=Other"));

        FileAssociations::save({});
        FileAssociations::setRunner(nullptr);
        if (oldData.isNull())
            qunsetenv("XDG_DATA_HOME");
        else
            qputenv("XDG_DATA_HOME", oldData);
#endif
    }

    // The tools are edited on the Tools page (PN).
    void toolsOnOptionsPage()
    {
        bool embedded = false;
        QTimer::singleShot(0, [&embedded] {
            auto *dlg = qobject_cast<Prefs::PreferencesDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            QWidget *page = dlg->pageWidget(QStringLiteral("tools"));
            auto *tools = page->findChild<QWidget *>(QStringLiteral("prefs.tools"));
            embedded = tools && !tools->isWindow() && page->findChild<QTreeWidget *>(QStringLiteral("tools.list"))
                       && !tools->findChild<QDialogButtonBox *>(QStringLiteral("tools.buttons"))->isVisible();
            dlg->reject();
        });
        w->optionsDialog(QStringLiteral("tools"));
        QVERIFY(embedded);
    }

    // Editor context menu, Classic or Modern menu switches.
    void contextMenuAndClassicMenus()
    {
        auto &reg = Prefs::Registry::instance();
        // The context menu offers "Add to Project"; Open URL grayed without a URL.
        const QString projFile = writeFile(QStringLiteral("ctx.pnproj"),
                                           "<?xml version=\"1.0\"?>\n<Project name=\"Ctx\"></Project>\n");
        QVERIFY(w->openProjectFile(projFile));
        const QString file = writeFile(QStringLiteral("ctx.txt"), "no url here\n");
        w->openFiles({file});
        EditorChild *e = w->activeEditor();
        QStringList entries;
        bool urlEnabled = true, urlVisible = false;
        QTimer::singleShot(0, [&] {
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            QVERIFY(menu);
            for (QAction *a : menu->actions())
                entries << a->text();
            urlEnabled = w->command("edit.openUrl")->isEnabled();
            urlVisible = w->command("edit.openUrl")->isVisible();
            for (QAction *a : menu->actions())
                if (QMenu *sub = a->menu(); sub && sub->objectName() == QStringLiteral("menu.addToProject")) {
                    QCOMPARE(sub->actions().size(), 1);
                    sub->actions().first()->trigger();
                }
            menu->close();
        });
        emit e->contextMenuRequested(QPoint(10, 10));
        QVERIFY(entries.contains(QStringLiteral("Add to Pro&ject")));
        QVERIFY2(!urlEnabled && urlVisible, qPrintable(QStringLiteral("%1 %2").arg(urlEnabled).arg(urlVisible)));
        const Projects::Project *p = w->workspace()->projects().front().get();
        QVERIFY(std::any_of(p->children.begin(), p->children.end(), [&](const auto &c) { return c->path == file; }));
        reg.setValue(QStringLiteral("classic.hideOpenUrl"), true);
        QTimer::singleShot(0, [&] {
            urlVisible = w->command("edit.openUrl")->isVisible();
            QApplication::activePopupWidget()->close();
        });
        emit e->contextMenuRequested(QPoint(10, 10));
        QVERIFY(!urlVisible);
        reg.reset(QStringLiteral("classic.hideOpenUrl"));

        // Schemes by letter, or flat (classic).
        auto *schemes = w->findChild<QMenu *>(QStringLiteral("menu.schemes"));
        QCOMPARE(schemes->title(), QStringLiteral("Chan&ge Scheme"));
        emit schemes->aboutToShow();
        const int grouped = int(schemes->actions().size());
        reg.setValue(QStringLiteral("classic.flatSchemeMenus"), true);
        emit schemes->aboutToShow();
        QCOMPARE(schemes->actions().size(), qsizetype(SchemeRegistry::instance().schemes().size()));
        QVERIFY(schemes->actions().size() > grouped);
        reg.reset(QStringLiteral("classic.flatSchemeMenus"));

        // PN's keypad zoom keys as well.
        QVERIFY(w->command("view.zoomIn")->shortcuts().size() >= 2);

        // The find button's drop-down.
        QVERIFY(w->command("toolbar.findGo")->menu());
        QVERIFY(w->command("toolbar.findGo")->menu()->actions().contains(w->command("search.web")));
        e->close();
        Projects::Project *proj = w->workspace()->projects().front().get();
        proj->modified = false;
        w->workspace()->removeProject(proj);
        for (QDockWidget *dock : w->findChildren<QDockWidget *>())
            dock->hide();
        QApplication::processEvents();
    }

    // A minimized window opened while another one is maximized comes up
    // maximized; Restore (showNormal) must give it a normal size, not
    // the icon again.
    void restoreAfterMinimized()
    {
        EditorChild *other = w->newDocument();
        EditorChild *e = w->newDocument();
        e->showNormal();
        e->resize(400, 300);
        e->showMinimized();
        QTRY_VERIFY(e->isMinimized());
        other->showMaximized();
        QTRY_VERIFY(other->isMaximized());
        w->findChild<QMdiArea *>()->setActiveSubWindow(e);   // tab strip, Window menu, Ctrl+Tab
        QTest::qWait(60);
        QVERIFY(!e->isMinimized());
        e->showNormal();   // the Restore button
        QTest::qWait(60);
        QVERIFY(!e->isMinimized());
        QVERIFY(e->height() > 100);
        // The normal size is known while minimized (the session saves it).
        e->showMinimized();
        QTRY_VERIFY(e->isMinimized());
        QCOMPARE(w->normalGeometryOf(e).size(), QSize(400, 300));
        // A window that only ever was an icon (old session): Restore gives it
        // a real size, not the icon's.
        e->showNormal();
        e->setProperty("pnqtNormalGeometry", QVariant());
        e->setGeometry(0, 500, 196, 24);
        e->showMinimized();
        e->showMaximized();
        e->showNormal();
        QTRY_VERIFY(e->height() > 100);
        QVERIFY(!MainWindow::looksIconic(e, e->geometry()));
        for (EditorChild *d : {e, other}) {
            d->showNormal();
            d->editor()->send(SCI_SETSAVEPOINT);
            d->close();
        }
    }

    // The command bar (Alt+X).
    void commandBar()
    {
        EditorChild *e = w->newDocument();
        setText(e->editor(), "alpha\nbeta\ngamma a\n");
        auto *sci = e->editor();
        QVERIFY(!e->findChild<CommandBar *>() || !e->findChild<CommandBar *>()->isVisible());
        QVERIFY(w->command("tools.commandMode")->isEnabled());
        w->command("tools.commandMode")->trigger();
        CommandBar *bar = e->commandBar();
        QVERIFY(bar->isVisible());
        // Through the box: Enter runs, the bar goes away again (option off).
        QTest::keyClicks(bar->edit(), ":2");
        QTest::keyClick(bar->edit(), Qt::Key_Return);
        QCOMPARE(int(sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS))), 1);
        QVERIFY(!bar->isVisible());
        QCOMPARE(CommandBar::history().value(0), QStringLiteral(":2"));
        bool ok = false;
        QCOMPARE(w->runCommandLine(e, ":$", &ok), QStringLiteral("Line 4"));
        QVERIFY(ok);
        w->runCommandLine(e, ":1", &ok);
        w->runCommandLine(e, "/gam+a", &ok);
        QVERIFY(ok);
        QCOMPARE(Search::wordAtCaret(sci), QStringLiteral("gamma"));
        w->runCommandLine(e, "/nothere", &ok);
        QVERIFY(!ok);
        sci->send(SCI_SETSEL, 0, 0);
        QCOMPARE(w->runCommandLine(e, "s/a/A/g", &ok), QStringLiteral("6 replacement(s)"));
        QCOMPARE(EditorCommands::text(sci), QByteArray("AlphA\nbetA\ngAmmA A\n"));
        sci->send(SCI_GOTOPOS, 0);
        w->runCommandLine(e, "s#A#a#", &ok);   // no g: the next match only, any delimiter
        QCOMPARE(EditorCommands::text(sci), QByteArray("alphA\nbetA\ngAmmA A\n"));
        w->runCommandLine(e, "s/(/x/g", &ok);
        QVERIFY(!ok);
        // Commands: by id, by menu text, unknown.
        sci->send(SCI_GOTOPOS, 0);
        w->runCommandLine(e, "Duplicate Line (edit.line.duplicate)", &ok);
        QVERIFY(ok);
        QVERIFY(EditorCommands::text(sci).startsWith("alphA\nalphA\n"));
        w->runCommandLine(e, "duplicate line", &ok);
        QVERIFY(ok);
        QVERIFY(EditorCommands::text(sci).startsWith("alphA\nalphA\nalphA\n"));
        QVERIFY(w->runCommandLine(e, "no such thing", &ok).startsWith("Unknown command"));
        QVERIFY(!ok);
        QVERIFY(w->commandLineCompletions().contains(QStringLiteral("Duplicate Line (edit.line.duplicate)")));
        // Esc goes back to the text.
        w->command("tools.commandMode")->trigger();
        QVERIFY(bar->isVisible());
        QTest::keyClick(bar->edit(), Qt::Key_Escape);
        QVERIFY(!bar->isVisible());
        // The option shows it in every window.
        Prefs::Registry::instance().setValue(QStringLiteral("interface.commandBar"), true);
        QVERIFY(bar->isVisible());
        EditorChild *e2 = w->newDocument();
        QVERIFY(e2->commandBar()->isVisible());
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            e2->commandBar()->setMessage(QStringLiteral("6 replacement(s)"), false);
            e2->commandBar()->edit()->setText(QStringLiteral("s/a/A/g"));
            QTest::qWait(50);
            e2->grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/command-bar.png"));
        }
        Prefs::Registry::instance().reset(QStringLiteral("interface.commandBar"));
        QVERIFY(!bar->isVisible());
        e2->editor()->send(SCI_SETSAVEPOINT);
        w->runCommandLine(e2, "q", &ok);   // closes the window
        QTRY_VERIFY(!w->editors().contains(e2));
        sci->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // Quick Find note in the bar; clip buttons below the list (classic).
    void quickFindNoteAndClipsToolbar()
    {
        EditorChild *e = w->newDocument();
        setText(e->editor(), "abc");
        e->editor()->send(SCI_GOTOPOS, 0);
        w->command("search.quickFind")->trigger();
        auto *bar = w->findChild<QuickFindBar *>();
        auto *edit = bar->findChild<QLineEdit *>();
        QTest::keyClicks(edit, "abc");
        QTest::keyClick(edit, Qt::Key_Return);
        QCOMPARE(bar->message(), QStringLiteral("Passed the end of the document"));
        QTest::keyClicks(edit, "zz");
        QCOMPARE(bar->message(), QStringLiteral("Not found"));
        QTest::keyClick(edit, Qt::Key_Escape);
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();

        ClipsPane *clips = w->clipsPane();
        auto *toolbar = clips->findChild<QToolBar *>(QStringLiteral("clips.toolbar"));
        auto *tree = clips->findChild<QTreeWidget *>(QStringLiteral("clips.tree"));
        clips->show();
        QApplication::processEvents();
        QVERIFY(toolbar->geometry().bottom() < tree->geometry().top() + 2);   // beside the combo, above the list
        Prefs::Registry::instance().setValue(QStringLiteral("classic.clipsToolbarBottom"), true);
        QApplication::processEvents();
        QVERIFY(toolbar->geometry().top() >= tree->geometry().bottom() - 2);   // PN: below the list
        Prefs::Registry::instance().reset(QStringLiteral("classic.clipsToolbarBottom"));
        clips->hide();
    }

    void splitSharesDocument()
    {
        EditorChild *e = w->newDocument();
        setText(e->editor(), "shared");
        w->command("window.splitVertical")->trigger();
        QCOMPARE(e->views().size(), 2);
        QCOMPARE(EditorCommands::text(e->views().at(1)), QByteArray("shared"));
        e->views().at(1)->sends(SCI_APPENDTEXT, 1, "!");
        QCOMPARE(EditorCommands::text(e->views().at(0)), QByteArray("shared!"));
        w->command("window.closeView")->trigger();
        QTRY_COMPARE(e->views().size(), 1);

        // PN: splits nest - the active view splits again, the other keeps its place.
        w->command("window.splitVertical")->trigger();     // [a | b]
        ScintillaEditBase *b = e->views().at(1);
        QCOMPARE(e->editor(), b);
        w->command("window.splitHorizontal")->trigger();   // [a | (b / c)]
        QCOMPARE(e->views().size(), 3);
        ScintillaEditBase *c = e->views().at(2);
        auto *nested = qobject_cast<QSplitter *>(c->parentWidget());
        QVERIFY(nested);
        QCOMPARE(nested->orientation(), Qt::Vertical);
        QCOMPARE(nested->indexOf(b), 0);
        auto *outer = qobject_cast<QSplitter *>(nested->parentWidget());
        QCOMPARE(outer->orientation(), Qt::Horizontal);
        QCOMPARE(outer->indexOf(e->views().at(0)), 0);
        // The session keeps the tree.
        const QJsonObject state = e->sessionState();
        QVERIFY(state.contains(QStringLiteral("splitLayout")));
        // Closing c gives b back to the outer splitter.
        QCOMPARE(e->editor(), c);
        w->command("window.closeView")->trigger();
        QTRY_COMPARE(e->views().size(), 2);
        QCOMPARE(qobject_cast<QSplitter *>(b->parentWidget()), outer);
        w->command("window.closeView")->trigger();
        QTRY_COMPARE(e->views().size(), 1);
        // Restore the nested layout from the saved state.
        e->applySessionState(state);
        QCOMPARE(e->views().size(), 3);
        QVERIFY(qobject_cast<QSplitter *>(e->views().at(2)->parentWidget()) != nullptr);
        QCOMPARE(qobject_cast<QSplitter *>(e->views().at(2)->parentWidget())->orientation(), Qt::Vertical);
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void recentFilesAndViewToggles()
    {
        const QString path = writeFile("a.cpp", "int a;\n");
        w->openFiles({path});
        EditorChild *e = w->activeEditor();
        QVERIFY(e);
        QCOMPARE(e->schemeName(), QStringLiteral("cpp"));
        const QStringList recent = Settings::ini().value("files/recent").toStringList();
        QVERIFY(!recent.isEmpty());
        QCOMPARE(recent.first(), QFileInfo(path).absoluteFilePath());

        w->command("view.wordWrap")->trigger();
        QVERIFY(e->viewOptions().wordWrap);
        QCOMPARE(int(e->editor()->send(SCI_GETWRAPMODE)), SC_WRAP_WORD);
        w->command("view.lineNumbers")->trigger();
        QCOMPARE(int(e->editor()->send(SCI_GETMARGINWIDTHN, 0)), 0);
        w->command("file.writeProtect")->trigger();
        QVERIFY(e->isReadOnly());
        QVERIFY(e->windowTitle().contains("read-only"));
        w->command("file.writeProtect")->trigger();
        w->command("edit.comments.line")->trigger();
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("// int a;\n"));
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // PN's mini editor toolbar: six buttons at the bottom of each window,
    // acting on that window and in step with the View/File menus.
    void miniToolBar()
    {
        EditorChild *a = w->newDocument();
        EditorChild *b = w->newDocument();
        QCOMPARE(w->activeEditor(), b);
        MiniToolBar *bar = a->miniToolBar();
        QVERIFY(bar);
        QVERIFY(Prefs::flag("interface.miniToolbar"));
        QCOMPARE(MiniToolBar::commandIds().size(), 7);
        auto act = [bar](const char *id) { return bar->findChild<QAction *>(QStringLiteral("editor.mini.") + id); };
        for (const QString &id : MiniToolBar::commandIds())
            QVERIFY2(act(qPrintable(id)) && !act(qPrintable(id))->toolTip().isEmpty(), qPrintable(id));
        // A click in the inactive window toggles that window and activates it.
        const bool wrap = a->viewOptions().wordWrap;
        act("view.wordWrap")->trigger();
        QCOMPARE(w->activeEditor(), a);
        QCOMPARE(a->viewOptions().wordWrap, !wrap);
        QCOMPARE(act("view.wordWrap")->isChecked(), !wrap);
        QCOMPARE(w->command("view.wordWrap")->isChecked(), !wrap);
        QCOMPARE(b->viewOptions().wordWrap, wrap);
        // The menu changes the buttons too.
        w->command("view.lineNumbers")->trigger();
        QCOMPARE(act("view.lineNumbers")->isChecked(), a->viewOptions().lineNumbers);
        act("view.minimap")->trigger();
        QVERIFY(a->minimapVisible());
        QVERIFY(act("view.minimap")->isChecked());
        QVERIFY(w->command("view.minimap")->isChecked());
        w->command("view.minimap")->trigger();
        QVERIFY(!act("view.minimap")->isChecked());
        act("file.writeProtect")->trigger();
        QVERIFY(a->isReadOnly());
        QVERIFY(act("file.writeProtect")->isChecked());
        act("file.writeProtect")->trigger();
        QVERIFY(!a->isReadOnly());
        // Shortcut in the tooltip once the command has one.
        w->keymap()->setShortcuts("view.wordWrap", {QKeySequence("Ctrl+Alt+W")});
        QVERIFY(act("view.wordWrap")->toolTip().contains("Ctrl+Alt+W"));
        w->keymap()->reset("view.wordWrap");
        // Tooltips that name a key take it from the command when they show.
        auto *newButton = w->findChild<QToolButton *>("toolbar.new");
        QVERIFY(newButton->toolTip().contains(QKeySequence("Ctrl+N").toString(QKeySequence::NativeText)));
        w->keymap()->setShortcuts("file.new", {QKeySequence("Ctrl+Alt+J")});
        QHelpEvent tip(QEvent::ToolTip, QPoint(2, 2), newButton->mapToGlobal(QPoint(2, 2)));
        QApplication::sendEvent(newButton, &tip);
        QVERIFY(newButton->toolTip().contains(QKeySequence("Ctrl+Alt+J").toString(QKeySequence::NativeText)));
        w->keymap()->reset("file.new");
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            a->showMaximized();
            setText(a->editor(), "int main()\n{\n    return 0;\n}\n");
            w->resize(700, 300);
            QApplication::processEvents();
            w->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/mini-toolbar.png");
            ThemeManager::instance().setMode(ThemeManager::Mode::Night);
            QApplication::processEvents();
            w->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/mini-toolbar-night.png");
            ThemeManager::instance().setMode(ThemeManager::Mode::Light);
            a->editor()->send(SCI_SETSAVEPOINT);
        }
        // Options > Interface hides it everywhere.
        Prefs::Registry::instance().setValue("interface.miniToolbar", false);
        QVERIFY(bar->isHidden() && b->miniToolBar()->isHidden());
        Prefs::Registry::instance().reset("interface.miniToolbar");
        QVERIFY(!bar->isHidden());
        a->close();
        b->close();
    }

    // PN's tab strip: fixed scroll left/right and close buttons at the end,
    // double-click closes a tab or makes a new document, bold selected tab,
    // a lock on write-protected documents.
    void tabStrip()
    {
        auto *strip = w->findChild<DocumentTabStrip *>();
        QVERIFY(strip);
        DocumentTabBar *tabs = strip->tabBar();
        QVERIFY(!tabs->tabsClosable());
        auto *close = strip->findChild<QToolButton *>("documentTabs.close");
        QVERIFY(close && close->defaultAction() == w->command("file.close"));
        QVERIFY(!strip->scrollLeftButton()->toolTip().isEmpty());
        w->resize(500, 400);
        QList<EditorChild *> docs;
        for (int i = 0; i < 3; ++i)
            docs << w->newDocument();
        QApplication::processEvents();
        QVERIFY(strip->isVisible());
        QVERIFY(!strip->scrollLeftButton()->isEnabled());   // everything fits
        QVERIFY(!strip->scrollRightButton()->isEnabled());
        QVERIFY(strip->scrollRightButton()->toolTip().contains('\n'));   // says why
        for (int i = 0; i < 25; ++i)
            docs << w->newDocument();
        QApplication::processEvents();
        QTRY_VERIFY(strip->scrollLeftButton()->isEnabled() || strip->scrollRightButton()->isEnabled());
        // The current (last) tab is shown: scroll back to the start.
        QTRY_VERIFY(strip->scrollLeftButton()->isEnabled());
        const int x0 = tabs->tabRect(0).x();
        strip->scrollLeftButton()->click();
        QApplication::processEvents();
        QVERIFY(tabs->tabRect(0).x() > x0);
        // Close: the active document.
        EditorChild *active = w->activeEditor();
        QSignalSpy destroyed(active, &QObject::destroyed);
        close->click();
        QTRY_COMPARE(destroyed.count(), 1);
        docs.removeAll(active);
        // Lock icon instead of "[read-only]".
        EditorChild *e = w->activeEditor();
        e->setReadOnly(true);
        const int i = tabs->indexOf(e);
        QVERIFY(!tabs->tabIcon(i).isNull());
        QVERIFY(!tabs->tabText(i).contains("read-only"));
        QVERIFY(e->windowTitle().contains("read-only"));
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            w->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/tab-strip.png");
            strip->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/tab-strip-only.png");
        }
        e->setReadOnly(false);
        QVERIFY(tabs->tabIcon(i).isNull());
        // Double-click: on a tab closes it, on the empty strip makes a new document.
        for (EditorChild *d : docs.mid(2))
            d->close();
        docs = docs.mid(0, 2);
        QTRY_COMPARE(tabs->count(), 2);   // closed windows are deleted later
        const int before = int(w->editors().size());
        QTest::mouseDClick(tabs, Qt::LeftButton, {}, QPoint(tabs->width() - 5, tabs->height() / 2));
        QCOMPARE(int(w->editors().size()), before + 1);
        EditorChild *fresh = w->activeEditor();
        QSignalSpy gone(fresh, &QObject::destroyed);
        QTest::mouseDClick(tabs, Qt::LeftButton, {}, tabs->tabRect(tabs->indexOf(fresh)).center());
        QTRY_COMPARE(gone.count(), 1);
        for (EditorChild *d : docs)
            d->close();
    }

    // PN's CheckAge: files changed outside while the app runs.
    // New windows that are not maximized: not Qt's tiny default size, but the
    // active window's size cascaded from it, else 3/4 of the area.
    void newWindowSize()
    {
        MainWindow &m = *w;
        for (EditorChild *c : m.editors()) {
            c->editor()->send(SCI_SETSAVEPOINT);
            c->close();
        }
        for (QMdiSubWindow *s : m.findChild<QMdiArea *>()->subWindowList())
            s->close();
        QApplication::processEvents();
        Prefs::Registry::instance().setValue("general.maximizeNew", false);
        auto *mdi = m.findChild<QMdiArea *>();
        m.openFiles({writeFile("size1.txt", "one\n")});
        EditorChild *first = m.activeEditor();
        const QSize area = mdi->viewport()->size();   // after the tab bar appeared
        QVERIFY(!first->isMaximized());
        QVERIFY(qAbs(first->width() - area.width() * 3 / 4) <= 2);
        QVERIFY(qAbs(first->height() - area.height() * 3 / 4) <= 30);   // measured before the tab bar
        const QSize half = area / 2;
        first->setGeometry(10, 10, half.width(), half.height());
        m.openFiles({writeFile("size2.txt", "two\n")});
        EditorChild *second = m.activeEditor();
        QVERIFY(second != first);
        QCOMPARE(second->size(), half);
        QVERIFY(second->x() > first->x() && second->y() > first->y());
        // Near the bottom right: back inside the area.
        second->setGeometry(area.width() - half.width() / 2, area.height() - half.height() / 2, half.width(), half.height());
        m.openFiles({writeFile("size3.txt", "three\n")});
        EditorChild *third = m.activeEditor();
        QVERIFY(QRect(QPoint(0, 0), area).contains(third->geometry()));
        // The diff window too.
        m.command("tools.compareClipboard")->trigger();
        auto *diff = qobject_cast<QMdiSubWindow *>(mdi->activeSubWindow());
        QVERIFY(diff && !diff->isMaximized());
        QCOMPARE(diff->width(), half.width());
        QVERIFY(diff->height() >= half.height());   // not below its toolbar's minimum
        diff->close();
        for (EditorChild *c : m.editors()) {
            c->editor()->send(SCI_SETSAVEPOINT);
            c->close();
        }
        QApplication::processEvents();
        Prefs::Registry::instance().setValue("general.maximizeNew", true);
    }

    void fileChangedOnDisk()
    {
        const QString path = writeFile("disk.txt", "one\ntwo\nthree\n");
        w->openFiles({path});
        EditorChild *e = w->activeEditor();
        QVERIFY(e && e->filePath() == QFileInfo(path).absoluteFilePath());
        e->editor()->send(SCI_GOTOPOS, 5);
        auto change = [&path](const QByteArray &text, int secs) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
            // Flush first: writing the buffer at close would set the time to
            // "now" again, and a same-size change within one millisecond
            // would then look untouched (seen on CI).
            f.flush();
            f.setFileTime(QDateTime::currentDateTime().addSecs(secs), QFileDevice::FileModificationTime);
        };
        QString question;
        auto answer = [&question](QMessageBox::StandardButton button, bool dontCheck = false) {
            QTimer::singleShot(0, [&question, button, dontCheck] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                QVERIFY(box);
                QCOMPARE(box->windowTitle(), QString("File Changed"));
                question = box->text();
                box->checkBox()->setChecked(dontCheck);
                box->button(button)->click();
            });
        };
        // Unchanged or only touched: no question.
        w->checkDiskChanges();
        change("one\ntwo\nthree\n", 10);
        w->checkDiskChanges();
        QVERIFY(question.isEmpty());
        // Changed, Yes: reloaded as one undo step, caret kept, unmodified.
        change("one\nTWO\nthree\n", 20);
        answer(QMessageBox::Yes);
        w->checkDiskChanges();
        QVERIFY(question.contains("changed by another program"));
        QVERIFY(!question.contains("lose"));   // nothing unsaved, no warning
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("one\nTWO\nthree\n"));
        QCOMPARE(int(e->editor()->send(SCI_GETCURRENTPOS)), 5);
        QVERIFY(!e->isModified());
        e->editor()->send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("one\ntwo\nthree\n"));
        e->editor()->send(SCI_REDO);
        // Asked once per change.
        question.clear();
        w->checkDiskChanges();
        QVERIFY(question.isEmpty());
        // Changed, No: the text stays and counts as modified.
        change("one\n2\nthree\n", 30);
        answer(QMessageBox::No);
        w->checkDiskChanges();
        QVERIFY(!question.isEmpty());
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("one\nTWO\nthree\n"));
        QVERIFY(e->isModified());
        // Compare: the diff of disk and text opens, nothing is reloaded, and
        // the question comes back at the next check.
        QVERIFY(e->save());
        change("one\nzwei\nthree\n", 35);
        question.clear();
        QTimer::singleShot(0, [] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box);
            box->findChild<QPushButton *>("fileChanged.compare")->click();
        });
        const int diffsBefore = int(w->findChildren<DiffWindow *>().size());
        w->checkDiskChanges(e);
        QCOMPARE(int(w->findChildren<DiffWindow *>().size()), diffsBefore + 1);
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("one\nTWO\nthree\n"));
        QVERIFY(!e->isModified());
        answer(QMessageBox::Yes);
        w->checkDiskChanges(e);
        QVERIFY(question.contains("changed by another program"));
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("one\nzwei\nthree\n"));
        for (DiffWindow *d : w->findChildren<DiffWindow *>())
            d->close();
        // "Do not check for updates to this file".
        QVERIFY(e->save());
        change("x\n", 40);
        answer(QMessageBox::No, true);
        w->checkDiskChanges();
        question.clear();
        change("y\n", 50);
        w->checkDiskChanges();
        QVERIFY(question.isEmpty());
        e->editor()->send(SCI_SETSAVEPOINT);   // "No" left it modified
        e->close();
        // Gone: a status message, the text counts as modified.
        const QString path2 = writeFile("gone.txt", "text\n");
        w->openFiles({path2});
        EditorChild *g = w->activeEditor();
        QVERIFY(QFile::remove(path2));
        w->checkDiskChanges();
        QVERIFY(w->statusBar()->currentMessage().contains("does not exist any more"));
        QVERIFY(g->isModified());
        g->editor()->send(SCI_SETSAVEPOINT);
        g->close();
        // The read-only attribute changes: write protection follows.
        const QString path3 = writeFile("ro.txt", "text\n");
        w->openFiles({path3});
        EditorChild *r = w->activeEditor();
        w->checkDiskChanges();
        QVERIFY(!r->isReadOnly());
        QFile::setPermissions(path3, QFileDevice::ReadOwner);
        w->checkDiskChanges();
        QVERIFY(r->isReadOnly());
        QFile::setPermissions(path3, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        w->checkDiskChanges();
        QVERIFY(!r->isReadOnly());
        r->close();
    }

    // Changed outside while PN-Qt was in the background: only the active
    // window asks; another one asks when it is activated (PN). A reload
    // without asking (option) happens in every window.
    void onlyTheActiveWindowAsks()
    {
        const QString pa = writeFile("bg-a.txt", "a\n");
        const QString pb = writeFile("bg-b.txt", "b\n");
        w->openFiles({pa, pb});
        EditorChild *a = w->findEditor(pa);
        EditorChild *b = w->findEditor(pb);
        QVERIFY(a && b && w->activeEditor() == b);
        auto change = [](const QString &path, const QByteArray &text, int secs) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
            f.flush();
            f.setFileTime(QDateTime::currentDateTime().addSecs(secs), QFileDevice::FileModificationTime);
        };
        QStringList asked;
        // Answers the next question as soon as it is shown.
        auto answerYes = [this, &asked] {
            auto *poll = new QTimer(w);
            poll->setInterval(10);
            connect(poll, &QTimer::timeout, poll, [poll, &asked] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!box)
                    return;
                poll->deleteLater();
                poll->stop();
                asked << box->text();
                box->button(QMessageBox::Yes)->click();
            });
            poll->start();
        };
        change(pa, "a changed\n", 10);
        change(pb, "b changed\n", 10);
        answerYes();
        w->checkDiskChanges();
        QCOMPARE(asked.size(), 1);
        QVERIFY(asked.first().contains("bg-b.txt"));
        QCOMPARE(EditorCommands::text(b->editor()), QByteArray("b changed\n"));
        QCOMPARE(EditorCommands::text(a->editor()), QByteArray("a\n"));   // not yet
        // Still waiting for a: asked when it is activated.
        answerYes();
        w->findChild<QMdiArea *>()->setActiveSubWindow(a);
        QTRY_COMPARE(asked.size(), 2);
        QVERIFY(asked.last().contains("bg-a.txt"));
        QTRY_COMPARE(EditorCommands::text(a->editor()), QByteArray("a changed\n"));

        // Reload without asking: the background window too.
        Prefs::Registry::instance().setValue("general.autoReload", true);
        change(pb, "b again\n", 20);
        w->checkDiskChanges();
        QCOMPARE(EditorCommands::text(b->editor()), QByteArray("b again\n"));
        QCOMPARE(asked.size(), 2);
        Prefs::Registry::instance().setValue("general.autoReload", false);
        a->close();
        b->close();
    }

    // PN's status bar: [line:col] : lines, Modified, INS/OVR, selection length;
    // double-click the position for Go To, INS/OVR to switch.
    void statusBarPanes()
    {
        EditorChild *e = w->newDocument();
        setText(e->editor(), "abc\ndef\nghi");
        e->editor()->send(SCI_GOTOPOS, 5);
        QApplication::processEvents();
        auto label = [this](const char *name) { return w->statusBar()->findChild<QLabel *>(name); };
        QCOMPARE(label("status.position")->text(), QString("[2:2] : 3"));
        QCOMPARE(label("status.modified")->text(), QString("Modified"));
        QCOMPARE(label("status.overtype")->text(), QString("INS"));
        QVERIFY(label("status.selection")->text().isEmpty());
        e->editor()->send(SCI_SETSEL, 0, 3);
        QApplication::processEvents();
        QCOMPARE(label("status.selection")->text(), QString("3 character(s) selected."));
        e->editor()->send(SCI_SETSELECTIONMODE, SC_SEL_RECTANGLE);
        e->editor()->send(SCI_SETRECTANGULARSELECTIONANCHOR, 0);
        e->editor()->send(SCI_SETRECTANGULARSELECTIONCARET, 6);
        QApplication::processEvents();
        QCOMPARE(label("status.selection")->text(), QString("Rectangular Selection."));
        e->editor()->send(SCI_SETEMPTYSELECTION, 0);
        // Insert key and double-click switch overtype.
        e->editor()->setFocus();
        QTest::keyClick(e->editor(), Qt::Key_Insert);
        QApplication::processEvents();
        QCOMPARE(label("status.overtype")->text(), QString("OVR"));
        QTest::mouseDClick(label("status.overtype"), Qt::LeftButton);
        QCOMPARE(label("status.overtype")->text(), QString("INS"));
        QVERIFY(!e->editor()->send(SCI_GETOVERTYPE));
        // Double-click on the position: Go to Line.
        bool asked = false;
        QTimer::singleShot(0, [&asked] {
            if (QWidget *d = QApplication::activeModalWidget()) {
                asked = d->windowTitle().startsWith("Go to");
                d->close();
            }
        });
        QTest::mouseDClick(label("status.position"), Qt::LeftButton);
        QVERIFY(asked);
        e->editor()->send(SCI_SETSAVEPOINT);
        QApplication::processEvents();
        QVERIFY(label("status.modified")->text().isEmpty());
        e->close();
    }

    // PN: Esc hides the output windows, F6 / Shift+F6 move between panes,
    // double-click on the empty MDI area opens a file.
    void escapeF6AndMdiDoubleClick()
    {
        EditorChild *e = w->newDocument();
        w->showNormal();
        e->showNormal();
        e->resize(200, 150);
        e->editor()->setFocus();
        w->command("view.individualOutput")->trigger();
        w->command("view.output")->trigger();
        QApplication::processEvents();
        auto *out = w->findChild<QDockWidget *>("dock.output");
        QVERIFY(e->individualOutputVisible());
        QVERIFY(out && out->isVisible());
        // F6 goes from the text to the window's output, Shift+F6 back.
        e->editor()->setFocus();
        w->command("window.nextPane")->trigger();
        QVERIFY(e->individualOutput(false)->isAncestorOf(QApplication::focusWidget())
                || QApplication::focusWidget() == e->individualOutput(false));
        w->command("window.previousPane")->trigger();
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(e->editor()));
        QCOMPARE(w->command("window.nextPane")->shortcut(), QKeySequence(Qt::Key_F6));
        // Esc: the window's output first, then the Output pane, then nothing.
        QTest::keyClick(e->editor(), Qt::Key_Escape);
        QVERIFY(!e->individualOutputVisible());
        QVERIFY(out->isVisible());
        QTest::keyClick(e->editor(), Qt::Key_Escape);
        QVERIFY(!out->isVisible());
        QVERIFY(!w->command("view.output")->isChecked());
        QTest::keyClick(e->editor(), Qt::Key_Escape);   // nothing left: Scintilla gets it
        // Not while autocomplete is open.
        w->command("view.output")->trigger();
        e->editor()->send(SCI_AUTOCSHOW, 0, reinterpret_cast<sptr_t>("alpha beta"));
        QVERIFY(e->editor()->send(SCI_AUTOCACTIVE));
        QTest::keyClick(e->editor(), Qt::Key_Escape);
        QVERIFY(out->isVisible());
        w->command("view.output")->trigger();
        // Double-click on the empty MDI area: File > Open.
        bool opened = false;
        QTimer::singleShot(0, [&opened] {
            if (QWidget *d = QApplication::activeModalWidget()) {
                opened = qobject_cast<QFileDialog *>(d) != nullptr;
                d->close();
            }
        });
        auto *mdi = w->findChild<QMdiArea *>();
        QTest::mouseDClick(mdi->viewport(), Qt::LeftButton, {}, QPoint(mdi->viewport()->width() - 10, mdi->viewport()->height() - 10));
        QVERIFY(opened);
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // PN's "Save Modified Items": one checklist when several windows close.
    void saveModifiedItems()
    {
        const QString pa = writeFile("sm-a.txt", "a\n");
        const QString pb = writeFile("sm-b.txt", "b\n");
        w->openFiles({pa, pb});
        EditorChild *a = w->findEditor(pa);
        EditorChild *b = w->findEditor(pb);
        EditorChild *keep = w->newDocument();   // unmodified, stays
        a->editor()->send(SCI_APPENDTEXT, 2, reinterpret_cast<sptr_t>("A\n"));
        b->editor()->send(SCI_APPENDTEXT, 2, reinterpret_cast<sptr_t>("B\n"));
        QStringList names;
        auto answer = [&names](SaveModifiedDialog::Answer ans, QList<int> untick = {}) {
            QTimer::singleShot(0, [&names, ans, untick] {
                auto *dlg = qobject_cast<SaveModifiedDialog *>(QApplication::activeModalWidget());
                QVERIFY(dlg);
                names.clear();
                for (int i = 0; i < dlg->list()->topLevelItemCount(); ++i) {
                    names << dlg->list()->topLevelItem(i)->text(0);
                    QCOMPARE(dlg->list()->topLevelItem(i)->checkState(0), Qt::Checked);
                }
                for (int i : untick)
                    dlg->list()->topLevelItem(i)->setCheckState(0, Qt::Unchecked);
                auto *box = dlg->findChild<QDialogButtonBox *>();
                box->button(ans == SaveModifiedDialog::Yes  ? QDialogButtonBox::Yes
                            : ans == SaveModifiedDialog::No ? QDialogButtonBox::No
                                                            : QDialogButtonBox::Cancel)->click();
            });
        };
        // Cancel: nothing closes, nothing is saved.
        answer(SaveModifiedDialog::Cancel);
        w->command("file.closeAll")->trigger();
        QCOMPARE(names, QStringList({"sm-a.txt", "sm-b.txt"}));
        QApplication::processEvents();
        QVERIFY(w->findEditor(pa) && w->findEditor(pb));
        // Close All Other from `keep`: Yes with b unticked saves only a,
        // and nobody asks again per file.
        w->findChild<QMdiArea *>()->setActiveSubWindow(keep);
        answer(SaveModifiedDialog::Yes, {1});
        w->command("window.closeAllOther")->trigger();
        QTRY_VERIFY(!w->findEditor(pa) && !w->findEditor(pb));
        auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        QCOMPARE(read(pa), QByteArray("a\nA\n"));
        QCOMPARE(read(pb), QByteArray("b\n"));
        QCOMPARE(w->activeEditor(), keep);
        keep->close();
    }

    // Tools > Customize Toolbar: add, remove, move, reset; saved; live.
    void customizeToolbar()
    {
        auto *tb = w->findChild<QToolBar *>("toolbar.standard");
        QVERIFY(tb);
        const QStringList defaults = MainWindow::defaultToolbarItems();
        QCOMPARE(w->toolbarItems(), defaults);
        QVERIFY(w->command("tools.customizeToolbar")->isEnabled());
        bool checked = false;
        QTimer::singleShot(0, [&] {
            auto *dlg = qobject_cast<ToolbarDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            auto *available = dlg->findChild<QListWidget *>("customizeToolbar.available");
            auto *current = dlg->findChild<QListWidget *>("customizeToolbar.current");
            auto *filter = dlg->findChild<QLineEdit *>("customizeToolbar.filter");
            // PN's extra buttons are offered; Zoom In goes after Open.
            filter->setText("zoom in");
            QCOMPARE(available->count(), 2);   // Separator + Zoom In
            available->setCurrentRow(1);
            current->setCurrentRow(1);
            dlg->findChild<QPushButton *>("customizeToolbar.add")->click();
            QCOMPARE(w->toolbarItems().at(2), QString("view.zoomIn"));   // applied at once
            QVERIFY(tb->actions().contains(w->command("view.zoomIn")));
            // Move it up before Open, remove the find box.
            dlg->findChild<QPushButton *>("customizeToolbar.up")->click();
            QCOMPARE(w->toolbarItems().at(1), QString("view.zoomIn"));
            current->setCurrentRow(int(w->toolbarItems().indexOf("toolbar.find")));
            dlg->findChild<QPushButton *>("customizeToolbar.remove")->click();
            QVERIFY(!w->toolbarItems().contains("toolbar.find"));
            QVERIFY(Settings::ini().value("toolbar/standard").toStringList() == w->toolbarItems());
            // The removed widget is offered again.
            filter->setText("find box");
            QCOMPARE(available->count(), 2);
            // Reset: PN's toolbar, nothing saved.
            dlg->findChild<QPushButton *>("customizeToolbar.reset")->click();
            QCOMPARE(w->toolbarItems(), defaults);
            QVERIFY(!Settings::ini().contains("toolbar/standard"));
            if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
                filter->clear();
                dlg->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/customize-toolbar.png");
            }
            checked = true;
            dlg->accept();
        });
        w->command("tools.customizeToolbar")->trigger();
        QVERIFY(checked);
        // The find box survives being taken off and put back.
        w->setToolbarItems({"toolbar.find"});
        w->setToolbarItems(defaults);
        QVERIFY(tb->widgetForAction(tb->actions().at(int(defaults.indexOf("toolbar.find")))));
        // Right-click menu offers it too.
        std::unique_ptr<QMenu> menu(w->createPopupMenu());
        QVERIFY(menu->actions().contains(w->command("tools.customizeToolbar")));
    }

    // Focus mode: full screen, panes/toolbars as panels, menu on demand, exact restore.
    void focusMode()
    {
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        w->command("view.windows.openFiles")->trigger();
        auto *dock = w->findChild<QDockWidget *>("openFilesDock");
        if (!dock)
            for (QDockWidget *d : w->findChildren<QDockWidget *>())
                if (d->isVisible())
                    dock = d;
        QVERIFY(dock && dock->isVisible());
        QWidget *content = dock->widget();
        QTest::qWait(50);   // the new pane takes its place (it may need more than the width asked for)
        const QByteArray state = w->saveState();
        auto *focus = w->findChild<FocusMode *>();
        QVERIFY(focus);
        w->command("view.focusMode")->trigger();
        QVERIFY(focus->isActive());
        QVERIFY(w->command("view.focusMode")->isChecked());
        QVERIFY(!w->menuBar()->isVisible());
        QVERIFY(!w->statusBar()->isVisible());
        QVERIFY(!dock->isVisible());
        bool hasPane = false, hasToolbar = false;
        for (FocusPanel *p : focus->panels()) {
            QVERIFY(p->isVisible());
            QVERIFY(w->centralWidget()->rect().contains(p->geometry()));
            hasPane = hasPane || p->content() == content;
            hasToolbar = hasToolbar || qobject_cast<QToolBar *>(p->content());
        }
        QVERIFY(hasPane);
        QVERIFY(hasToolbar);
        // Top edge shows the menu bar, moving away hides it.
        focus->track(QPoint(50, 0));
        QVERIFY(w->menuBar()->isVisible());
        focus->track(QPoint(50, 400));
        QVERIFY(!w->menuBar()->isVisible());
        // Esc in the editor leaves; the layout comes back.
        EditorChild *e = w->newDocument();
        e->editor()->setFocus();
        QTest::keyClick(e->editor(), Qt::Key_Escape);
        QVERIFY(!focus->isActive());
        QVERIFY(!w->command("view.focusMode")->isChecked());
        QVERIFY(w->menuBar()->isVisible());
        QVERIFY(focus->panels().isEmpty());
        QCOMPARE(dock->widget(), content);
        QVERIFY(dock->isVisible());
        for (QToolBar *t : w->findChildren<QToolBar *>())
            if (!qobject_cast<MiniToolBar *>(t) && !qobject_cast<QDockWidget *>(t->window()) && !t->parentWidget()->inherits("QDockWidget")
                && t->objectName() != QLatin1String("clips.toolbar"))   // documents' and panes' own bars stay inside them
                QCOMPARE(t->parentWidget(), w);
        if (w->saveState() != state) {
            QTest::qWait(300);   // the window state may come back a moment later
            if (w->saveState() != state)
                qInfo("layout before: %s\nlayout after: %s", state.toHex().constData(), w->saveState().toHex().constData());
        }
        const QByteArray after = w->saveState();
        e->close();
        QCOMPARE(after, state);
        QVERIFY(w->command("view.windows.openFiles")->isChecked());
        dock->hide();
    }

    // Window > Arrange Naturally: small files complete and small, no overlaps.
    void arrangeNaturally()
    {
        w->show();
        w->resize(1400, 900);
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto text = [](int lines, int width) {
            QByteArray t;
            for (int i = 0; i < lines; ++i)
                t += QByteArray(width, 'x') + '\n';
            return t;
        };
        EditorChild *small = w->newDocument();
        small->editor()->sends(SCI_SETTEXT, 0, "hello world!\n");
        EditorChild *medium = w->newDocument();
        medium->editor()->sends(SCI_SETTEXT, 0, text(20, 50).constData());
        EditorChild *big = w->newDocument();
        big->editor()->sends(SCI_SETTEXT, 0, text(600, 70).constData());
        big->showMaximized();
        w->command("window.arrangeNaturally")->trigger();
        QCoreApplication::processEvents();
        QVERIFY(!big->isMaximized());
        auto *mdi = w->findChild<QMdiArea *>();
        const QList<QMdiSubWindow *> subs = mdi->subWindowList();
        for (int i = 0; i < subs.size(); ++i) {
            QVERIFY(mdi->viewport()->rect().contains(subs[i]->geometry()));
            for (int j = i + 1; j < subs.size(); ++j)
                QVERIFY(!subs[i]->geometry().intersects(subs[j]->geometry()));
        }
        for (EditorChild *e : {small, medium}) {
            const sptr_t lines = e->editor()->send(SCI_GETLINECOUNT);
            QVERIFY2(e->editor()->send(SCI_LINESONSCREEN) >= lines, qPrintable(e->displayName()));
        }
        QVERIFY(small->height() < medium->height());
        QVERIFY(big->editor()->send(SCI_LINESONSCREEN) > medium->editor()->send(SCI_LINESONSCREEN));
        // Again within a minute: the next variant, named in the status bar;
        // after the last one the first comes back.
        QVERIFY(w->statusBar()->currentMessage().contains("Columns"));
        // A wide window too: now there are compromises to choose from.
        EditorChild *wide = w->newDocument();
        wide->editor()->sends(SCI_SETTEXT, 0, text(40, 160).constData());
        QCoreApplication::processEvents();
        w->command("window.arrangeNaturally")->trigger();
        QVERIFY(w->statusBar()->currentMessage().contains("Columns"));
        const QList<QMdiSubWindow *> subs4 = mdi->subWindowList();
        auto layout4 = [&subs4] {
            QList<QRect> r;
            for (QMdiSubWindow *s : subs4)
                r << s->geometry();
            return r;
        };
        const QList<QRect> first = layout4();
        QVERIFY2(w->statusBar()->currentMessage().contains("1 of"), qPrintable(w->statusBar()->currentMessage()));
        if (qEnvironmentVariableIsSet("PNQT_SHOTS"))
            w->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/arrange-1.png");
        {
            auto layout = layout4;
            auto &subs = subs4;
            w->command("window.arrangeNaturally")->trigger();
            QVERIFY(w->statusBar()->currentMessage().contains("2 of"));
            QVERIFY(layout() != first);
            for (int i = 0; i < 6 && layout() != first; ++i) {
                if (qEnvironmentVariableIsSet("PNQT_SHOTS"))
                    w->grab().save(qEnvironmentVariable("PNQT_SHOTS") + QString("/arrange-%1.png").arg(i + 2));
                w->command("window.arrangeNaturally")->trigger();
            }
            QCOMPARE(layout(), first);
            QVERIFY(w->statusBar()->currentMessage().contains("1 of"));
            // A window moved by hand: start again with the balanced layout.
            w->command("window.arrangeNaturally")->trigger();
            subs.first()->move(subs.first()->pos() + QPoint(5, 5));
            w->command("window.arrangeNaturally")->trigger();
            QVERIFY(w->statusBar()->currentMessage().contains("Columns"));
        }
        for (EditorChild *e : {small, medium, big, wide}) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
    }

    // MDI background: theme gradient, plain, own gradient, image modes, cache.
    void mdiBackground()
    {
        using namespace MdiBackground;
        MdiBackground::Settings s;
        s.base = QColor("#808080");
        s.accent = QColor("#0000ff");
        const QSize size(200, 100);
        const QImage theme = render(s, size).toImage();
        QVERIFY(theme.pixelColor(0, 0) != theme.pixelColor(199, 99));          // a gradient
        QVERIFY(theme.pixelColor(199, 99).blue() > theme.pixelColor(199, 99).red());   // tinted toward the accent
        s.mode = "plain";
        QCOMPARE(render(s, size).toImage().pixelColor(150, 70), s.base);
        s.mode = "gradient";
        s.color1 = QColor("#ff0000");
        s.color2 = QColor("#00ff00");
        s.direction = "horizontal";
        const QImage own = render(s, size).toImage();
        QVERIFY(own.pixelColor(0, 50).red() > 240 && own.pixelColor(199, 50).green() > 240);

        // Image: left half red, right half blue.
        QTemporaryDir dir;
        QImage src(20, 10, QImage::Format_RGB32);
        src.fill(Qt::red);
        for (int y = 0; y < 10; ++y)
            for (int x = 10; x < 20; ++x)
                src.setPixelColor(x, y, Qt::blue);
        QVERIFY(src.save(dir.filePath("bg.png")));
        s.mode = "image";
        s.image = dir.filePath("bg.png");
        s.imageMode = "stretch";
        s.dim = 0;
        QImage img = render(s, size).toImage();
        QCOMPARE(img.pixelColor(10, 50), QColor(Qt::red));
        QCOMPARE(img.pixelColor(190, 50), QColor(Qt::blue));
        s.dim = 50;
        img = render(s, size).toImage();
        QVERIFY(qAbs(img.pixelColor(10, 50).red() - (255 + 128) / 2) <= 2);   // half way to the base gray
        s.dim = 0;
        s.imageMode = "center";
        img = render(s, size).toImage();
        QCOMPARE(img.pixelColor(0, 0), s.base);                               // outside the image
        QCOMPARE(img.pixelColor(95, 50), QColor(Qt::red));
        s.imageMode = "fill";
        img = render(s, QSize(100, 100)).toImage();                            // square: crops left/right
        QCOMPARE(img.pixelColor(30, 50), QColor(Qt::red));
        s.imageMode = "tile";
        bool tiled = false;
        QCOMPARE(render(s, size, &tiled).size(), QSize(20, 10));
        QVERIFY(tiled);
        s.image = dir.filePath("missing.png");
        QString error;
        render(s, size, nullptr, &error);
        QVERIFY(error.contains("missing.png"));

        // Cache: one render per settings + size.
        Cache cache;
        s.mode = "theme";
        cache.get(s, size, &tiled);
        cache.get(s, size, &tiled);
        QCOMPARE(cache.renders(), 1);
        cache.get(s, QSize(300, 100), &tiled);
        QCOMPARE(cache.renders(), 2);

        // The window follows the options.
        auto &reg = Prefs::Registry::instance();
        const QString night = ThemeManager::instance().isNight() ? "night" : "light";
        reg.setValue("background." + night + ".mode", "plain");
        const QColor dark = QApplication::palette().color(QPalette::Dark);
        auto *mdi = w->findChild<QMdiArea *>();
        QCOMPARE(mdi->background().textureImage().pixelColor(5, 5).rgb(), dark.rgb());
        reg.setValue("background." + night + ".mode", "gradient");
        reg.setValue("background." + night + ".color1", "#ff0000");
        reg.setValue("background." + night + ".color2", "#ff0000");
        QCOMPARE(mdi->background().textureImage().pixelColor(5, 5).rgb(), QColor("#ff0000").rgb());
        // The picture stays where it is when a window sticks out and the
        // area scrolls (QMdiArea used to move the painted pixels along).
        reg.setValue("background." + night + ".color2", "#0000ff");
        reg.setValue("background." + night + ".direction", "vertical");
        QApplication::processEvents();
        EditorChild *e = w->newDocument();
        e->showNormal();
        e->setGeometry(0, 0, 200, 150);
        QTest::qWait(150);   // the tab strip came with the window: the picture for the new size
        const QPoint probe(10, mdi->viewport()->height() / 2);
        const QColor before = mdi->viewport()->grab().toImage().pixelColor(probe);
        const QSize visible = mdi->viewport()->size();
        const qint64 picture = mdi->background().texture().cacheKey();
        QCOMPARE(mdi->background().texture().size(), visible);
        e->setGeometry(mdi->viewport()->width() - 100, mdi->viewport()->height() - 60, 400, 400);
        QApplication::processEvents();
        QVERIFY(mdi->verticalScrollBar()->isVisible());
        QVERIFY(mdi->viewport()->size() != visible);
        // The scroll bars only crop the picture: it is not made again for
        // the smaller area and not scaled, so dragging a window over the
        // edge stays smooth.
        QTest::qWait(150);   // past the debounce of a re-render
        QCOMPARE(mdi->background().texture().cacheKey(), picture);
        QCOMPARE(mdi->viewport()->grab().toImage().pixelColor(probe).name(), before.name());
        mdi->verticalScrollBar()->setValue(mdi->verticalScrollBar()->maximum());
        QApplication::processEvents();
        QCOMPARE(mdi->viewport()->grab().toImage().pixelColor(probe).name(), before.name());
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
        for (const char *k : {"mode", "color1", "color2", "direction"})
            reg.reset("background." + night + "." + k);
    }

    // A see-through window stays see-through while the mouse drags it, but
    // it and the see-through windows it passes over are not rendered again
    // for every step: they draw a picture of themselves until the drop.
    void transparentWindowsFrozenWhileDragged()
    {
        EditorChild *under = w->newDocument();
        under->showNormal();
        under->setGeometry(20, 20, 400, 300);
        under->setTransparency(30);
        EditorChild *e = w->newDocument();
        e->showNormal();
        e->setGeometry(40, 40, 400, 300);
        e->setTransparency(40);
        auto *effect = qobject_cast<SnapshotOpacityEffect *>(e->graphicsEffect());
        auto *below = qobject_cast<SnapshotOpacityEffect *>(under->graphicsEffect());
        QVERIFY(effect && below);
        QApplication::processEvents();
        const QPoint title(e->width() / 2, 10);
        QTest::mouseRelease(e, Qt::LeftButton, Qt::NoModifier, title);   // earlier tests may leave it down
        QTest::mouseMove(e, title);           // over the title bar: a move, not a resize
        QTest::mousePress(e, Qt::LeftButton, Qt::NoModifier, title);
        QTest::mouseMove(e, title + QPoint(10, 5));
        QVERIFY(effect->isFrozen() && below->isFrozen());
        QApplication::processEvents();        // the picture is taken
        const int renders = effect->renders(), rendersBelow = below->renders();
        const QPoint start = e->pos();
        for (int i = 2; i < 12; ++i) {
            QTest::mouseMove(e, title + QPoint(i * 10, i * 5));
            QApplication::processEvents();
        }
        QVERIFY(e->pos() != start);           // it is being dragged
        QCOMPARE(effect->renders(), renders);
        QCOMPARE(below->renders(), rendersBelow);
        QCOMPARE(effect->opacity(), 0.6);     // still see-through
        QTest::mouseRelease(e, Qt::LeftButton, Qt::NoModifier, title + QPoint(110, 55));
        QVERIFY(!effect->isFrozen() && !below->isFrozen());
        QApplication::processEvents();
        QVERIFY(effect->renders() > renders); // live again
        for (EditorChild *c : {e, under}) {
            c->editor()->send(SCI_SETSAVEPOINT);
            c->close();
        }
    }

    // While the mouse drags a window over the edge, the scroll bars wait:
    // they would be adjusted and painted, with the frame behind them, for
    // every step. They come once, at the drop.
    void scrollBarsAfterTheDrop()
    {
        auto *mdi = w->findChild<QMdiArea *>();
        EditorChild *e = w->newDocument();
        e->showNormal();
        e->setGeometry(mdi->viewport()->width() - 420, 40, 400, 300);
        QTest::qWait(150);
        QVERIFY(!mdi->horizontalScrollBar()->isVisible());
        const QSize visible = mdi->viewport()->size();
        const QPoint title(e->width() / 2, 10);
        QTest::mouseRelease(e, Qt::LeftButton, Qt::NoModifier, title);   // earlier tests may leave it down
        QTest::mouseMove(e, title);
        QTest::mousePress(e, Qt::LeftButton, Qt::NoModifier, title);
        QTest::mouseMove(e, title + QPoint(100, 0));
        QTest::mouseMove(e, title + QPoint(200, 0));
        QApplication::processEvents();
        QVERIFY(e->geometry().right() > mdi->viewport()->width());   // it sticks out
        QVERIFY(!mdi->horizontalScrollBar()->isVisible());
        QCOMPARE(mdi->viewport()->size(), visible);
        QTest::mouseRelease(e, Qt::LeftButton, Qt::NoModifier, title + QPoint(200, 0));
        QTRY_VERIFY(mdi->horizontalScrollBar()->isVisible());
        e->move(40, 40);                                             // without the mouse: at once
        QTRY_VERIFY(!mdi->horizontalScrollBar()->isVisible());
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // Filter scripts, Record Script / replay, Use As Script.
    void scriptsAndMacros()
    {
        const QString dir = Scripts::directory();
        QDir(dir).removeRecursively();   // the test config dir survives between ctest runs
        QDir().mkpath(dir);
        QFile f(dir + "/upper.sh");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("#!/bin/sh\n# pnqt-name: Upper\ntr a-z A-Z\n");
        f.close();
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        QFile bad(dir + "/bad.sh");
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("#!/bin/sh\necho broken >&2\nexit 1\n");
        bad.close();
        bad.setPermissions(bad.permissions() | QFileDevice::ExeOwner);

        w->command("view.windows.scripts")->trigger();
        ScriptsPane *pane = w->scriptsPane();
        QVERIFY(pane->isVisible());
        QVERIFY(!pane->tree()->findItems("Upper", Qt::MatchExactly | Qt::MatchRecursive).isEmpty());

        EditorChild *e = w->newDocument();
        auto *sci = e->editor();
        sci->sends(SCI_SETTEXT, 0, "hello world");
        sci->send(SCI_SETSEL, 0, 5);
        w->runScript(Scripts::read(dir + "/upper.sh"));
        QTRY_VERIFY(!w->isScriptRunning());
        QCOMPARE(EditorCommands::text(sci), QByteArray("HELLO world"));   // only the selection, no extra newline
        sci->send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(sci), QByteArray("hello world"));
        w->runScript(Scripts::read(dir + "/bad.sh"));
        QTRY_VERIFY(!w->isScriptRunning());
        QCOMPARE(EditorCommands::text(sci), QByteArray("hello world"));   // unchanged on failure
        QVERIFY(w->outputPane()->view()->text().contains("broken"));

        // Record: typing + a command; replay on an empty document.
        QVERIFY(!w->command("tools.stopRecording")->isEnabled());
        sci->send(SCI_CLEARALL);
        sci->setFocus();
        w->command("tools.recordScript")->trigger();
        QVERIFY(w->isRecording());
        QVERIFY(!w->command("tools.recordScript")->isEnabled());
        QVERIFY(w->command("tools.stopRecording")->isEnabled());
        QTest::keyClicks(sci, "abc");
        w->command("edit.line.duplicate")->trigger();
        QTest::keyClick(sci, Qt::Key_Return);
        QTest::keyClicks(sci, "x");
        const QByteArray recorded = EditorCommands::text(sci);
        QCOMPARE(recorded, QByteArray("abc\nx\nabc"));   // duplicate keeps the caret on the first line
        const QString path = w->finishRecording("Test macro");
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!w->isRecording());
        QTRY_VERIFY(!pane->tree()->findItems("Test macro", Qt::MatchExactly | Qt::MatchRecursive).isEmpty());
        sci->send(SCI_CLEARALL);
        w->runScript(Scripts::read(path));
        QCOMPARE(EditorCommands::text(sci), recorded);
        sci->send(SCI_UNDO);   // one undo step for the whole macro
        QCOMPARE(EditorCommands::text(sci), QByteArray());

        // Use As Script
        sci->sends(SCI_SETTEXT, 0, "#!/bin/sh\ntr abc cba\n");
        const QString saved = w->useAsScript(e, "reverse");
        QVERIFY(saved.endsWith("reverse"));
#ifndef Q_OS_WIN
        QVERIFY(QFileInfo(saved).isExecutable());
#endif
        sci->sends(SCI_SETTEXT, 0, "abc");
        w->runScript(Scripts::read(saved));
        QTRY_VERIFY(!w->isScriptRunning());
        QCOMPARE(EditorCommands::text(sci), QByteArray("cba"));
        sci->send(SCI_SETSAVEPOINT);
        e->close();
        w->command("view.windows.scripts")->trigger();
    }

    // Tags pane, Go to Definition (other documents too), Jump To, autocomplete.
    void tagsAndDefinitions()
    {
        Tags::unavailableReason();
        Tags::waitForCheck();
        if (!Tags::unavailableReason().isEmpty())
            QSKIP("universal-ctags is not installed");
        EditorChild *lib = w->newDocument(QStringLiteral("cpp"));
        lib->editor()->sends(SCI_SETTEXT, 0, "struct Shape {\n    double area() const;\n};\n\nint helperFunction(int x)\n{\n    return x * 2;\n}\n");
        EditorChild *e = w->newDocument(QStringLiteral("cpp"));
        e->editor()->sends(SCI_SETTEXT, 0, "int main()\n{\n    return helperFunction(1);\n}\n");
        QTRY_COMPARE(w->activeEditor(), e);

        w->command("view.windows.tags")->trigger();
        TagsPane *pane = w->tagsPane();
        QVERIFY(pane->isVisible());
        QTRY_VERIFY(pane->tree()->topLevelItemCount() > 0);
        QCOMPARE(pane->tree()->topLevelItem(0)->text(0), QStringLiteral("Functions"));
        QCOMPARE(pane->tree()->topLevelItem(0)->child(0)->text(0), QStringLiteral("main()"));

        // Caret on "helperFunction" in main.cpp: jumps to the other document.
        auto *sci = e->editor();
        sci->send(SCI_GOTOPOS, sci->send(SCI_POSITIONFROMLINE, 2) + 12);
        QVERIFY(w->command("edit.gotoDefinition")->isEnabled());
        w->command("edit.gotoDefinition")->trigger();
        QTRY_COMPARE(w->activeEditor(), lib);
        QCOMPARE(int(lib->editor()->send(SCI_LINEFROMPOSITION, lib->editor()->send(SCI_GETCURRENTPOS))), 4);
        QCOMPARE(Search::wordAtCaret(lib->editor()), QStringLiteral("helperFunction"));
        // The pane follows the active document.
        QTRY_VERIFY(pane->tree()->findItems("Shape", Qt::MatchExactly | Qt::MatchRecursive).size() == 1);

        // Jump To: filter, Enter.
        w->command("edit.jumpTo")->trigger();
        auto *dlg = w->findChild<JumpToDialog *>("dialog.jumpTo");
        QVERIFY(dlg);
        QCOMPARE(dlg->list()->headerItem()->text(0), QStringLiteral("Parent"));   // PN's columns
        QCOMPARE(dlg->list()->headerItem()->text(2), QStringLiteral("Line"));
        QTest::keyClicks(dlg->filter(), "hlpf");
        QCOMPARE(dlg->list()->topLevelItemCount(), 1);
        QCOMPARE(dlg->list()->topLevelItem(0)->text(1), QStringLiteral("helperFunction"));
        QVERIFY(!dlg->list()->topLevelItem(0)->icon(1).isNull());
        QTest::keyClick(dlg->filter(), Qt::Key_Return);
        QTRY_VERIFY(!w->findChild<JumpToDialog *>("dialog.jumpTo"));
        QCOMPARE(Search::wordAtCaret(lib->editor()), QStringLiteral("helperFunction"));

        // Autocomplete offers tag names.
        auto *libSci = lib->editor();
        libSci->send(SCI_DOCUMENTEND);
        libSci->sends(SCI_ADDTEXT, 3, "Sha");
        QVERIFY(lib->showAutocomplete(libSci));
        QVERIFY(libSci->send(SCI_AUTOCACTIVE));
        libSci->send(SCI_AUTOCCANCEL);

        for (EditorChild *d : {lib, e}) {
            d->editor()->send(SCI_SETSAVEPOINT);
            d->close();
        }
        QTRY_COMPARE(pane->findChild<QLabel *>("tags.message")->text(), QStringLiteral("No document"));

        // Classic (PN): one root per open saved file; a click jumps into that file.
        const QString fa = writeFile(QStringLiteral("tagsA.cpp"), "int alphaFn() { return 1; }\n");
        const QString fb = writeFile(QStringLiteral("tagsB.cpp"), "int betaFn() { return 2; }\n");
        w->openFiles({fa, fb});
        Prefs::Registry::instance().setValue(QStringLiteral("classic.tagsAllFiles"), true);
        QTRY_VERIFY(pane->tree()->findItems("tagsA.cpp", Qt::MatchExactly).size() == 1
                    && pane->tree()->findItems("tagsB.cpp", Qt::MatchExactly).size() == 1
                    && pane->tree()->findItems("alphaFn()", Qt::MatchExactly | Qt::MatchRecursive).size() == 1
                    && pane->tree()->findItems("betaFn()", Qt::MatchExactly | Qt::MatchRecursive).size() == 1);
        QCOMPARE(w->activeEditor()->filePath(), fb);
        QTreeWidgetItem *alpha = pane->tree()->findItems("alphaFn()", Qt::MatchExactly | Qt::MatchRecursive).first();
        emit pane->tree()->itemActivated(alpha, 0);
        QTRY_COMPARE(w->activeEditor()->filePath(), fa);
        Prefs::Registry::instance().reset(QStringLiteral("classic.tagsAllFiles"));
        for (EditorChild *d : w->editors())
            if (d->filePath() == fa || d->filePath() == fb)
                d->close();
        w->command("view.windows.tags")->trigger();
    }

    // Open Files: newest first, modified marker, click switches, close removes.
    void openFilesPane()
    {
        EditorChild *a = w->newDocument();
        EditorChild *b = w->newDocument();
        if (w->command("view.windows.openFiles")->isChecked())   // left open by an earlier test
            w->command("view.windows.openFiles")->trigger();
        w->command("view.windows.openFiles")->trigger();
        OpenFilesPane *pane = w->openFilesPane();
        QVERIFY2(pane->isVisible(), qPrintable(QStringLiteral("checked %1, hidden %2, floating %3")
                                                   .arg(w->command("view.windows.openFiles")->isChecked())
                                                   .arg(pane->isHidden())
                                                   .arg(pane->isFloating())));
        QVERIFY(w->command("view.windows.openFiles")->isChecked());
        QListWidget *list = pane->list();
        const int base = list->count();
        QVERIFY(base >= 2);
        QCOMPARE(pane->windowAt(0), b);                  // newest first
        QCOMPARE(list->currentRow(), 0);                 // follows the active window
        EditorChild *c = w->newDocument();               // added while the pane exists
        QCOMPARE(pane->windowAt(0), c);
        c->editor()->sends(SCI_SETTEXT, 0, "x");
        QVERIFY(list->item(0)->text().endsWith('*'));
        QVERIFY(list->item(0)->toolTip().contains("Modified"));
        emit list->itemClicked(list->item(2));           // a
        QCOMPARE(w->activeEditor(), a);
        QCOMPARE(list->currentRow(), 2);
        c->editor()->send(SCI_SETSAVEPOINT);
        c->close();
        QTRY_COMPARE(list->count(), base);
        a->close();
        b->close();
        QTRY_COMPARE(list->count(), base - 2);
        w->command("view.windows.openFiles")->trigger();
        QVERIFY(!pane->isVisible());
    }

    // File Browser: a folder, double-click opens, reveal, hidden files.
    void fileBrowserPane()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("browse.txt"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("hello");
        f.close();
        QDir(dir.path()).mkdir("sub");
        QFile hidden(dir.filePath(".secret"));
        QVERIFY(hidden.open(QIODevice::WriteOnly));
        hidden.close();
        w->command("view.windows.fileBrowser")->trigger();
        FileBrowserPane *pane = w->fileBrowserPane();
        QVERIFY(pane->isVisible());
        pane->setShowHidden(false);
        pane->setRootPath(dir.path());
        QCOMPARE(pane->rootPath(), QDir(dir.path()).absolutePath());
        QFileSystemModel *model = pane->model();
        const QModelIndex root = pane->tree()->rootIndex();
#ifdef Q_OS_WIN
        QTRY_COMPARE(model->rowCount(root), 3);           // a leading dot does not hide a file there
#else
        QTRY_COMPARE(model->rowCount(root), 2);           // sub, browse.txt (not .secret)
#endif
        pane->setShowHidden(true);
        QTRY_COMPARE(model->rowCount(root), 3);
        pane->setShowHidden(false);
        const QModelIndex file = model->index(dir.filePath("browse.txt"));
        emit pane->tree()->activated(file);
        QTRY_VERIFY(w->activeEditor() && w->activeEditor()->filePath() == QFileInfo(f).absoluteFilePath());
        EditorChild *opened = w->activeEditor();
        // "Go to current file" shows the active document's folder.
        pane->setRootPath(QDir::homePath());
        pane->findChild<QToolButton *>("fileBrowser.current")->click();
        QCOMPARE(pane->rootPath(), QDir(dir.path()).absolutePath());
        QCOMPARE(model->filePath(pane->tree()->currentIndex()), QFileInfo(f).absoluteFilePath());
        opened->close();
        w->command("view.windows.fileBrowser")->trigger();
    }

    // Enter keeps the indentation (keep) or also indents after "{" and lines
    // up "}" (smart); "{|}" + Enter puts the "}" on its own line.
    void autoIndent()
    {
        auto &reg = Prefs::Registry::instance();
        EditorChild *e = w->newDocument(QStringLiteral("cpp"));
        auto *sci = e->editor();
        sci->send(SCI_SETEOLMODE, SC_EOL_LF);
        sci->send(SCI_SETUSETABS, 0);
        sci->send(SCI_SETINDENT, 4);
        auto line = [sci](int l) {
            QByteArray b(int(sci->send(SCI_LINELENGTH, l)), '\0');
            sci->send(SCI_GETLINE, l, reinterpret_cast<sptr_t>(b.data()));
            return QString::fromUtf8(b);
        };
        auto type = [sci](const char *text) {
            for (const char *c = text; *c; ++c) {
                if (*c == '\n')
                    QTest::keyClick(sci, Qt::Key_Return);
                else
                    QTest::keyClicks(sci, QString(QLatin1Char(*c)));
            }
        };
        reg.setValue(QStringLiteral("editor.autoIndent"), QStringLiteral("smart"));
        type("int f() {\nx;\n}");
        QCOMPARE(line(1), QStringLiteral("    x;\n"));
        QCOMPARE(line(2), QStringLiteral("}"));                       // lined up with the "{" line
        // "{|}" + Enter
        sci->send(SCI_CLEARALL);
        type("if (a) {}");
        sci->send(SCI_CHARLEFT);
        QTest::keyClick(sci, Qt::Key_Return);
        QCOMPARE(line(0), QStringLiteral("if (a) {\n"));
        QCOMPARE(line(1), QStringLiteral("    \n"));
        QCOMPARE(line(2), QStringLiteral("}"));
        QCOMPARE(int(sci->send(SCI_GETCURRENTPOS)), int(sci->send(SCI_GETLINEENDPOSITION, 1)));
        // A "{" inside a comment does not indent.
        sci->send(SCI_CLEARALL);
        type("// {\nx");
        QCOMPARE(line(1), QStringLiteral("x"));
        // keep: same indentation, no extra level
        reg.setValue(QStringLiteral("editor.autoIndent"), QStringLiteral("keep"));
        sci->send(SCI_CLEARALL);
        type("  a {\nb");
        QCOMPARE(line(1), QStringLiteral("  b"));
        // none
        reg.setValue(QStringLiteral("editor.autoIndent"), QStringLiteral("none"));
        sci->send(SCI_CLEARALL);
        type("  a\nb");
        QCOMPARE(line(1), QStringLiteral("b"));
        reg.reset(QStringLiteral("editor.autoIndent"));
        // Python: ":" opens a block
        e->setScheme(QStringLiteral("python"));
        sci->send(SCI_CLEARALL);
        type("def f():\nreturn 1");
        QCOMPARE(line(1), QStringLiteral("    return 1"));
        sci->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // Ctrl+F6 / Ctrl+Shift+F6 and the order option; per-scheme word characters.
    void windowCyclingAndWordChars()
    {
        EditorChild *a = w->newDocument();
        EditorChild *b = w->newDocument();
        EditorChild *c = w->newDocument();
        QTRY_COMPARE(w->activeEditor(), c);
        w->findChild<QAction *>(QStringLiteral("window.next"))->trigger();
        QVERIFY(w->activeEditor() != c);
        w->findChild<QAction *>(QStringLiteral("window.previous"))->trigger();
        QCOMPARE(w->activeEditor(), c);
        QVERIFY(!w->findChild<QAction *>(QStringLiteral("window.next"))->shortcuts().isEmpty());

        a->setScheme(QStringLiteral("css"));
        auto *sci = a->editor();
        sci->sends(SCI_SETTEXT, 0, "background-color: red;");
        QCOMPARE(int(sci->send(SCI_WORDENDPOSITION, 2, 1)), 16);    // the hyphen is part of the word
        a->setScheme(QStringLiteral("cpp"));
        QCOMPARE(int(sci->send(SCI_WORDENDPOSITION, 2, 1)), 10);    // default word characters again
        for (EditorChild *e : {a, b, c}) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
    }

    // Scheme menus: letters with several schemes are submenus, single ones
    // stay direct entries; the current scheme's letter is checked.
    void schemeMenusByLetter()
    {
        EditorChild *e = w->newDocument();
        e->setScheme(QStringLiteral("python"));
        auto *menu = w->findChild<QMenu *>(QStringLiteral("menu.schemes"));
        QVERIFY(menu);
        QMetaObject::invokeMethod(menu, "aboutToShow");
        auto *p = menu->findChild<QMenu *>(QStringLiteral("schemes.P"));
        QVERIFY(p);
        QVERIFY(p->menuAction()->isChecked());
        QStringList titles;
        QAction *python = nullptr;
        for (QAction *a : p->actions()) {
            titles << a->text();
            if (a->text() == QLatin1String("Python"))
                python = a;
        }
        QVERIFY(titles.contains("Perl") && titles.contains("PHP") && titles.contains("Python"));
        QVERIFY(python && python->isChecked());
        auto *c = menu->findChild<QMenu *>(QStringLiteral("schemes.C"));
        QVERIFY(c && !c->menuAction()->isChecked());
        QVERIFY(!c->menuAction()->toolTip().isEmpty());   // lists what is inside
        // Go is the only G: a direct entry, no submenu.
        QVERIFY(!menu->findChild<QMenu *>(QStringLiteral("schemes.G")));
        bool goDirect = false;
        for (QAction *a : menu->actions())
            goDirect = goDirect || a->text() == QLatin1String("Go");
        QVERIFY(goDirect);
        // Choosing from a submenu changes the scheme.
        for (QAction *a : c->actions())
            if (a->text() == QLatin1String("CSS"))
                a->trigger();
        QCOMPARE(e->schemeName(), QStringLiteral("css"));

        // File > New: plain text first, then the same grouping.
        auto *newMenu = w->findChild<QMenu *>(QStringLiteral("menu.new"));
        QVERIFY(newMenu);
        QMetaObject::invokeMethod(newMenu, "aboutToShow");
        QVERIFY(newMenu->findChild<QMenu *>(QStringLiteral("schemes.P")));
        int sep = 0;
        while (sep < newMenu->actions().size() && !newMenu->actions().at(sep)->isSeparator())
            ++sep;
        QCOMPARE(newMenu->actions().at(sep + 1)->text(), SchemeRegistry::instance().plainText()->title);
        e->close();
    }

    // Window icon menu: a transparency slider for any window.
    void transparencySlider()
    {
        EditorChild *e = w->newDocument();
        e->showNormal();
        QMenu *menu = e->systemMenu();
        QVERIFY(menu);
        auto *slider = menu->findChild<QSlider *>(QStringLiteral("window.transparency.slider"));
        QVERIFY(slider);
        QVERIFY(!slider->toolTip().isEmpty());
        QMetaObject::invokeMethod(menu, "aboutToShow");
        QCOMPARE(slider->value(), 0);
        slider->setValue(20);
        QCOMPARE(e->transparency(), 20);
        auto *effect = qobject_cast<QGraphicsOpacityEffect *>(e->graphicsEffect());
        QVERIFY(effect);
        QCOMPARE(effect->opacity(), 0.8);
        slider->setValue(0);
        QVERIFY(!e->graphicsEffect());
        e->close();
    }

    void overlayLinksWindows()
    {
        EditorChild *other = w->newDocument();
        QByteArray many;
        for (int i = 0; i < 300; ++i)
            many += "line " + QByteArray::number(i) + "\n";
        other->editor()->sends(SCI_SETTEXT, 0, many.constData());
        EditorChild *mine = w->newDocument();
        // Mine: two lines added at the top, line 10 changed, line 20 removed.
        QByteArray edited = "new A\nnew B\n" + many;
        edited.replace("line 10\n", "line ten\n");
        edited.replace("line 20\n", "");
        mine->editor()->sends(SCI_SETTEXT, 0, edited.constData());
        other->showNormal();
        mine->showNormal();
        other->setGeometry(0, 0, 400, 300);
        mine->setGeometry(50, 60, 300, 200);

        // A selection in the window underneath (e.g. after Ctrl+A).
        other->editor()->send(SCI_SETSELECTION, 40, 7);
        OverlaySession *s = OverlaySession::start(mine, other);
        QVERIFY(s);
        // Hidden during the overlay: collapsed, transparent, on the layer where
        // Scintilla honors transparency (on the base layer it draws black).
        QVERIFY(other->editor()->send(SCI_GETSELECTIONEMPTY));
        QCOMPARE(int(other->editor()->send(SCI_GETSELECTIONLAYER)), SC_LAYER_UNDER_TEXT);
        QCOMPARE(int(other->editor()->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK)), 0);
        // A third window activated in between must not end up between the
        // two (it would shine through): the partner is put back under the top.
        EditorChild *third = w->newDocument();
        third->showNormal();
        third->setGeometry(mine->geometry());
        QApplication::processEvents();
        w->findChild<QMdiArea *>()->setActiveSubWindow(mine);
        QApplication::processEvents();
        {
            const QList<QMdiSubWindow *> stack = w->findChild<QMdiArea *>()->subWindowList(QMdiArea::StackingOrder);
            const QObjectList kids = mine->parentWidget()->children();   // z-order, bottom to top
            QVERIFY(kids.indexOf(other) == kids.indexOf(mine) - 1);
            Q_UNUSED(stack);
        }
        third->close();
        QCOMPARE(mine->overlayPartner(), other);
        QCOMPARE(mine->geometry(), other->geometry());
        QCOMPARE(mine->transparency(), 50);
        QCOMPARE(other->transparency(), 0);
        QCOMPARE(s->differenceCount(), 3);
        auto *bar = w->findChild<QToolBar *>("toolbar.overlay");
        QVERIFY(bar && bar->isVisibleTo(w));
        // The slider really repaints: the screen color of a changed row
        // follows the transparency (regression: it used to stay at 50 %).
        auto *slider = w->findChild<QSlider *>("overlay.transparency");
        QVERIFY(slider);
        auto screenPixel = [&] {
            QTest::qWait(50);
            const QImage img = w->screen()->grabWindow(w->winId()).toImage();
            const int y = int(mine->editor()->send(SCI_POINTYFROMPOSITION, 0,
                                                   mine->editor()->send(SCI_POSITIONFROMLINE, 12))) + 3;
            return img.pixelColor(mine->editor()->viewport()->mapTo(w, QPoint(250, y)));
        };
        slider->setValue(20);
        const QColor at20 = screenPixel();
        slider->setValue(80);
        const QColor at80 = screenPixel();
        QVERIFY2(at20.green() > at80.green() && at80.red() > at20.red(),
                 qPrintable(at20.name() + " vs " + at80.name()));
        slider->setValue(50);
        // Same margin widths, so the columns line up.
        QCOMPARE(mine->editor()->send(SCI_GETMARGINWIDTHN, 0), other->editor()->send(SCI_GETMARGINWIDTHN, 0));
        // Colors: green in mine (added + changed), red in the other (changed + removed).
        const int added = 1 << 20, removed = 1 << 21;
        QVERIFY(mine->editor()->send(SCI_MARKERGET, 0) & added);    // "new A"
        QVERIFY(mine->editor()->send(SCI_MARKERGET, 12) & added);   // "line ten"
        QVERIFY(other->editor()->send(SCI_MARKERGET, 10) & removed);
        QVERIFY(other->editor()->send(SCI_MARKERGET, 20) & removed);
        QVERIFY(!(other->editor()->send(SCI_MARKERGET, 5) & removed));
        // The other window gets two spacer rows above line 1; the rows line up:
        // scrolling mine to its line 50 shows the other's line 48 at the top.
        mine->editor()->send(SCI_SETFIRSTVISIBLELINE, 50);
        QCOMPARE(int(other->editor()->send(SCI_GETFIRSTVISIBLELINE)), 48);
        // Moving one moves the other.
        other->move(10, 20);
        QCOMPARE(mine->geometry(), other->geometry());
        // Swap: the other window goes on top, and the toolbar names swap too.
        auto *title = bar->findChild<QLabel *>("overlay.title");
        QVERIFY(title);
        const QString mineName = mine->displayName().toHtmlEscaped(), otherName = other->displayName().toHtmlEscaped();
        QVERIFY(title->text().indexOf(mineName) >= 0);
        QVERIFY(title->text().indexOf(mineName) < title->text().indexOf(otherName));
        w->command("window.overlay.swap")->trigger();
        QCOMPARE(s->top(), other);
        QCOMPARE(other->transparency(), 50);
        QCOMPARE(mine->transparency(), 0);
        QVERIFY(title->text().indexOf(otherName) < title->text().indexOf(mineName));
        w->command("window.overlay.swap")->trigger();
        QCOMPARE(s->top(), mine);
        // Diff colors off: no green/red, alignment kept.
        auto *colors = bar->findChild<QCheckBox *>("overlay.diffColors");
        QVERIFY(colors && colors->isChecked());
        colors->setChecked(false);
        QVERIFY(!(mine->editor()->send(SCI_MARKERGET, 0) & added));
        QVERIFY(!(other->editor()->send(SCI_MARKERGET, 10) & removed));
        QCOMPARE(int(other->editor()->send(SCI_GETFIRSTVISIBLELINE)), 48);
        colors->setChecked(true);
        QVERIFY(mine->editor()->send(SCI_MARKERGET, 0) & added);
        // Edits are re-diffed.
        mine->editor()->send(SCI_DOCUMENTEND);
        mine->editor()->sends(SCI_REPLACESEL, 0, "tail\n");
        QTRY_COMPARE(s->differenceCount(), 4);
        // Stop: unlinked, opaque, primary moved so both are visible.
        s->stop();
        QVERIFY(!mine->overlayPartner());
        QCOMPARE(mine->transparency(), 0);
        QVERIFY(!mine->graphicsEffect());
        QVERIFY(mine->geometry() != other->geometry());
        QVERIFY(!(other->editor()->send(SCI_MARKERGET, 10) & removed));
        QTRY_VERIFY(!bar->isVisibleTo(w));
        // ...and back afterwards, with its colors.
        QCOMPARE(int(other->editor()->send(SCI_GETSELECTIONSTART)), 7);
        QCOMPARE(int(other->editor()->send(SCI_GETSELECTIONEND)), 40);
        QCOMPARE(int(other->editor()->send(SCI_GETCURRENTPOS)), 40);
        // All selection colors exactly as in a window that was never overlaid
        // (regression: the inactive ones stayed black).
        EditorChild *fresh = w->newDocument();
        for (int element : {SC_ELEMENT_SELECTION_BACK, SC_ELEMENT_SELECTION_ADDITIONAL_BACK,
                            SC_ELEMENT_SELECTION_SECONDARY_BACK, SC_ELEMENT_SELECTION_INACTIVE_BACK,
                            SC_ELEMENT_SELECTION_INACTIVE_ADDITIONAL_BACK}) {
            QCOMPARE(other->editor()->send(SCI_GETELEMENTCOLOUR, element), fresh->editor()->send(SCI_GETELEMENTCOLOUR, element));
            QCOMPARE(mine->editor()->send(SCI_GETELEMENTCOLOUR, element), fresh->editor()->send(SCI_GETELEMENTCOLOUR, element));
        }
        QCOMPARE(other->editor()->send(SCI_GETSELECTIONLAYER), fresh->editor()->send(SCI_GETSELECTIONLAYER));
        fresh->close();
        for (EditorChild *e : {mine, other}) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
    }

    void everyToolbarItemHasATooltip()
    {
        // Every toolbar item names its function in a tooltip; disabled ones
        // also say why (second line).
        EditorChild *a = w->newDocument();
        EditorChild *b = w->newDocument();
        OverlaySession::start(a, b);   // shows the Overlay toolbar too
        QApplication::processEvents();
        for (QToolBar *tb : w->findChildren<QToolBar *>()) {
            for (QAction *act : tb->actions()) {
                if (act->isSeparator())
                    continue;
                if (qobject_cast<QWidgetAction *>(act)) {
                    QWidget *widget = tb->widgetForAction(act);
                    QVERIFY2(widget && !widget->toolTip().isEmpty(),
                             qPrintable(tb->objectName() + ": widget " + (widget ? widget->metaObject()->className() : "?")));
                    continue;
                }
                QVERIFY2(!act->toolTip().isEmpty(), qPrintable(act->objectName()));
                if (!act->isEnabled())
                    QVERIFY2(act->toolTip().contains('\n'), qPrintable(act->objectName() + ": no reason: " + act->toolTip()));
            }
        }
        // Commands: shortcut in the tooltip.
        QVERIFY(w->command("edit.line.duplicate")->toolTip().contains("Ctrl+D"));
        QVERIFY(w->command("help.contents")->toolTip().contains("F1"));
        a->editor()->send(SCI_EMPTYUNDOBUFFER);
        w->command("search.find");   // no-op, just make sure states refresh
        a->editor()->send(SCI_SETSEL, 0, 0);
        QApplication::processEvents();
        for (EditorChild *e : {a, b}) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
    }

    void findInFiles()
    {
        QTemporaryDir dir;
        auto write = [&](const QString &name, const QByteArray &bytes) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bytes);
        };
        write("one.cpp", "int x;\n  // grüne needle here\n");
        write("two.h", "needle\n");
        write("skip.txt", "needle\n");

        w->command("search.findInFiles")->trigger();
        auto *dlg = w->findChild<QDialog *>("dialog.find");
        QVERIFY(dlg && dlg->isVisible());
        dlg->findChild<QComboBox *>("find.what")->setEditText("needle");
        dlg->findChild<QComboBox *>("find.where")->setEditText(QDir::toNativeSeparators(dir.path()));
        dlg->findChild<QComboBox *>("find.fileTypes")->setEditText("*.cpp;*.h");
        dlg->findChild<QPushButton *>("find.findNext")->click();
        QVERIFY(!dlg->isVisible());   // PN hides the dialog; results go to the pane

        FindResultsPane *pane = w->findResultsPane();
        QVERIFY(pane->isVisible());
        QVERIFY(w->command("view.windows.findResults")->isChecked());
        QTRY_VERIFY(!pane->searcher()->isRunning() && pane->statusText().startsWith("Search complete"));
        QCOMPARE(pane->model()->rowCount(), 2);
        QCOMPARE(pane->model()->match(0).line, 2);
        // Leading whitespace is trimmed in the Text column, ranges follow.
        const QModelIndex text0 = pane->model()->index(0, FindResultsModel::TextColumn);
        QCOMPARE(text0.data().toString(), QString("// grüne needle here"));
        QCOMPARE(text0.data(FindResultsModel::RangesRole).toList().first().toPoint(), QPoint(9, 6));

        // Enter/double-click opens the file and selects the match.
        emit pane->view()->activated(pane->model()->index(0, 0));
        EditorChild *e = w->activeEditor();
        QVERIFY(e && e->filePath().endsWith("one.cpp"));
        ScintillaEditBase *sci = e->editor();
        const sptr_t a = sci->send(SCI_GETSELECTIONSTART), b = sci->send(SCI_GETSELECTIONEND);
        QCOMPARE(QByteArray(sci->send(SCI_GETCHARAT, a) == 'n' ? "n" : "?"), QByteArray("n"));
        QCOMPARE(int(b - a), 6);
        QCOMPARE(int(sci->send(SCI_LINEFROMPOSITION, a)), 1);

        // Multi-line regex: listed under its first line with the line range,
        // opening selects the whole match.
        w->command("search.findInFiles")->trigger();
        dlg->findChild<QComboBox *>("find.what")->setEditText("x;\\n\\s*//");
        dlg->findChild<QCheckBox *>("find.regex")->setChecked(true);
        dlg->findChild<QComboBox *>("find.where")->setEditText(QDir::toNativeSeparators(dir.path()));
        dlg->findChild<QPushButton *>("find.findNext")->click();
        QTRY_VERIFY(!pane->searcher()->isRunning() && pane->statusText().startsWith("Search complete"));
        QCOMPARE(pane->model()->rowCount(), 1);
        QCOMPARE(pane->model()->index(0, FindResultsModel::LineColumn).data().toString(), QString("1\u20132"));
        emit pane->view()->activated(pane->model()->index(0, 0));
        QCOMPARE(int(sci->send(SCI_GETSELECTIONSTART)), 4);
        QCOMPARE(int(sci->send(SCI_GETSELECTIONEND)), 11);   // "x;\n  //"
        dlg->findChild<QCheckBox *>("find.regex")->setChecked(false);

        // Unsaved edits are searched; "All Open Files" scope.
        sci->send(SCI_APPENDTEXT, 7, reinterpret_cast<sptr_t>("needle\n"));
        w->command("search.findInFiles")->trigger();
        dlg->findChild<QComboBox *>("find.what")->setEditText("needle");
        dlg->findChild<QComboBox *>("find.where")->setEditText("All Open Files");
        dlg->findChild<QPushButton *>("find.findNext")->click();
        QTRY_VERIFY(!pane->searcher()->isRunning() && pane->statusText().startsWith("Search complete"));
        QCOMPARE(pane->model()->rowCount(), 2);
        QCOMPARE(pane->model()->match(1).line, 3);

        // Hiding the pane unchecks View > Find Results.
        w->command("view.windows.findResults")->trigger();
        QVERIFY(!pane->isVisible());
        QVERIFY(!w->command("view.windows.findResults")->isChecked());
        sci->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void replaceInFiles()
    {
        QTemporaryDir dir;
        auto write = [&](const QString &name, const QByteArray &bytes) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bytes);
        };
        auto read = [&](const QString &name) {
            QFile f(dir.filePath(name));
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        write("a.txt", "foo 1\r\nfoo 2\r\n");
        write("b.txt", "foo\n");
        w->openFiles({dir.filePath("b.txt")});
        EditorChild *b = w->activeEditor();
        QVERIFY(b && b->filePath().endsWith("b.txt"));
        QVERIFY(!w->command("search.undoReplaceInFiles")->isEnabled());
        QVERIFY(w->command("search.undoReplaceInFiles")->toolTip().contains("no Replace in Files to undo"));

        w->command("search.replaceInFiles")->trigger();
        auto *dlg = w->findChild<QDialog *>("dialog.find");
        QCOMPARE(dlg->windowTitle(), QString("Replace in Files"));
        dlg->findChild<QComboBox *>("find.what")->setEditText("foo");
        dlg->findChild<QComboBox *>("find.replaceWith")->setEditText("bar");
        dlg->findChild<QCheckBox *>("find.regex")->setChecked(false);
        dlg->findChild<QComboBox *>("find.where")->setEditText(QDir::toNativeSeparators(dir.path()));
        dlg->findChild<QComboBox *>("find.fileTypes")->setEditText("*.txt");
        dlg->findChild<QPushButton *>("find.findNext")->click();   // "Find All": preview

        FindResultsPane *pane = w->findResultsPane();
        QTRY_VERIFY(!pane->searcher()->isRunning() && pane->statusText().contains("changes in 2 files"));
        ReplacePreviewModel *m = pane->previewModel();
        QCOMPARE(m->rowCount(), 2);
        QCOMPARE(m->total(), 3);
        const QModelIndex a = m->index(0, 0);
        QCOMPARE(m->index(1, ReplacePreviewModel::AfterColumn, a).data().toString(), QString("bar 2"));
        QCOMPARE(m->headerData(ReplacePreviewModel::AfterColumn, Qt::Horizontal, Qt::DisplayRole).toString(),
                 QString("After (preview)"));
        QCOMPARE(read("a.txt"), QByteArray("foo 1\r\nfoo 2\r\n"));   // the preview writes nothing
        // Untick "foo 2": the file row becomes partially ticked.
        QVERIFY(m->setData(m->index(1, 0, a), Qt::Unchecked, Qt::CheckStateRole));
        QCOMPARE(a.data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
        auto *replaceButton = pane->findChild<QToolButton *>("findResults.replaceSelected");
        QVERIFY(replaceButton->isVisible() && replaceButton->isEnabled());
        QVERIFY(replaceButton->toolTip().contains("2 of 3"));

        // Header tick box: partly ticked now; a click ticks all, the next unticks all.
        auto *header = pane->findChild<TickAllHeader *>("findResults.header");
        QVERIFY(header);
        QCOMPARE(m->allState(), Qt::PartiallyChecked);
        QTest::mouseClick(header->viewport(), Qt::LeftButton, {}, header->checkBoxRect().center());
        QCOMPARE(m->ticked(), 3);
        QTest::mouseClick(header->viewport(), Qt::LeftButton, {}, header->checkBoxRect().center());
        QCOMPARE(m->ticked(), 0);
        QVERIFY(!replaceButton->isEnabled());
        QVERIFY(replaceButton->toolTip().contains("Tick at least one change"));
        QTest::mouseClick(header->viewport(), Qt::LeftButton, {}, header->checkBoxRect().center());
        QVERIFY(m->setData(m->index(1, 0, a), Qt::Unchecked, Qt::CheckStateRole));
        QCOMPARE(m->ticked(), 2);

        // Replace Selected asks first: No changes nothing, Yes replaces.
        QString question;
        auto answer = [&question](QMessageBox::StandardButton button) {
            QTimer::singleShot(0, [&question, button] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                QVERIFY(box);
                question = box->text();
                box->button(button)->click();
            });
        };
        answer(QMessageBox::No);
        replaceButton->click();
        QVERIFY(question.contains("Replace 2 change(s) in 2 file(s)?"));
        QVERIFY(question.contains("1 file(s) will be written to disk"));
        QVERIFY(question.contains("1 open document(s) will be changed in the editor"));
        QCOMPARE(read("a.txt"), QByteArray("foo 1\r\nfoo 2\r\n"));
        answer(QMessageBox::Yes);
        replaceButton->click();

        QCOMPARE(read("a.txt"), QByteArray("bar 1\r\nfoo 2\r\n"));   // disk, CRLF kept
        QCOMPARE(EditorCommands::text(b->editor()), QByteArray("bar\n"));   // open: in the editor
        QCOMPARE(read("b.txt"), QByteArray("foo\n"));                      // ...not saved
        QVERIFY(pane->statusText().contains("Replaced 2 match(es)"));

        // Undo Replace in Files restores both.
        QVERIFY(w->command("search.undoReplaceInFiles")->isEnabled());
        w->command("search.undoReplaceInFiles")->trigger();
        QCOMPARE(read("a.txt"), QByteArray("foo 1\r\nfoo 2\r\n"));
        QCOMPARE(EditorCommands::text(b->editor()), QByteArray("foo\n"));
        QVERIFY(!w->command("search.undoReplaceInFiles")->isEnabled());

        // Replace All without preview, after a confirmation.
        w->command("search.replaceInFiles")->trigger();
        QTimer::singleShot(0, [] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box);
            box->button(QMessageBox::Yes)->click();
        });
        dlg->findChild<QPushButton *>("find.replaceAll")->click();
        QTRY_VERIFY(pane->statusText().contains("Replaced 3 match(es)"));
        QCOMPARE(read("a.txt"), QByteArray("bar 1\r\nbar 2\r\n"));
        b->editor()->send(SCI_SETSAVEPOINT);
        b->close();
    }

    void diffWindow()
    {
        QTemporaryDir dir;
        auto write = [&](const QString &name, const QByteArray &bytes) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bytes);
        };
        auto read = [&](const QString &name) {
            QFile f(dir.filePath(name));
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        write("old.txt", "one\ntwo\nthree\n");
        write("new.txt", "one\n2\nthree\nfour\n");

        // No Diff window yet: the commands say why they are disabled.
        QVERIFY(!w->command("diff.copyToLeft")->isEnabled());
        QVERIFY(w->command("diff.copyToLeft")->toolTip().contains("not a Diff window"));

        // With documents open the dialog preselects them (this crashed once).
        w->openFiles({dir.filePath("old.txt"), dir.filePath("new.txt")});
        QStringList preselected;
        QTimer::singleShot(0, [&] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            preselected = QStringList{dlg->findChild<QComboBox *>("compare.left")->currentText(),
                                      dlg->findChild<QComboBox *>("compare.right")->currentText()};
            dlg->reject();
        });
        w->command("tools.compareFiles")->trigger();
        QCOMPARE(preselected, (QStringList{"old.txt", "new.txt"}));
        for (EditorChild *e : w->editors())
            e->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

        // Tools > Compare Files: two files on disk.
        QTimer::singleShot(0, [&] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg && dlg->objectName() == "dialog.compare");
            dlg->findChild<QComboBox *>("compare.left")->setEditText(dir.filePath("old.txt"));
            dlg->findChild<QComboBox *>("compare.right")->setEditText(dir.filePath("new.txt"));
            dlg->accept();
        });
        w->command("tools.compareFiles")->trigger();
        auto *d = qobject_cast<DiffWindow *>(w->findChild<QMdiArea *>()->currentSubWindow());
        QVERIFY(d);
        QCOMPARE(d->windowTitle(), QString("Diff: old.txt \u21C4 new.txt"));
        QCOMPARE(d->summary(), QString("2 change(s): +2 \u22121"));
        QVERIFY(w->findChild<QTabBar *>("documentTabs")->tabText(0).startsWith("Diff:"));
        // The window's own toolbar carries the commands.
        QVERIFY(d->toolBar()->actions().contains(w->command("diff.copyToLeft")));

        // F7 goes to the first change; then Alt+Left copies it to the left.
        QVERIFY(!w->command("diff.copyToLeft")->isEnabled());
        QVERIFY(w->command("diff.copyToLeft")->toolTip().contains("caret"));
        QVERIFY(w->command("diff.next")->isEnabled());
        w->command("diff.next")->trigger();
        QVERIFY(w->command("diff.copyToLeft")->isEnabled());
        w->command("diff.copyToLeft")->trigger();
        QCOMPARE(EditorCommands::text(d->view(DiffWindow::Left)), QByteArray("one\n2\nthree\n"));
        QCOMPARE(d->changeCount(), 1);

        // Ctrl+S (file.save) in the Diff window saves the changed side.
        QVERIFY(w->command("diff.save")->isEnabled());
        QVERIFY(w->command("file.save")->isEnabled());
        QCOMPARE(d->saveTarget(), int(DiffWindow::Left));
        w->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(w));
        d->view(DiffWindow::Left)->setFocus();
        QTest::keyClick(d->view(DiffWindow::Left), Qt::Key_S, Qt::ControlModifier);
        QCOMPARE(read("old.txt"), QByteArray("one\n2\nthree\n"));
        QVERIFY(!w->command("diff.save")->isEnabled());
        QVERIFY(w->command("diff.save")->toolTip().contains("No changes to save"));
        QVERIFY(!w->command("file.save")->isEnabled());

        // Overlay view: toggle, transparency shortcut commands, flip.
        QVERIFY(!w->command("diff.overlayFlip")->isEnabled());
        QVERIFY(w->command("diff.overlayFlip")->toolTip().contains("overlay view"));
        QVERIFY(!w->command("window.overlay.moreTransparent")->isEnabled());
        w->command("diff.viewOverlay")->trigger();
        QCOMPARE(d->viewMode(), DiffWindow::ViewMode::Overlay);
        QVERIFY(w->command("diff.viewOverlay")->isChecked());
        QVERIFY(w->command("diff.overlayFlip")->isEnabled());
        const int before = d->transparency();
        w->command("window.overlay.moreTransparent")->trigger();
        QCOMPARE(d->transparency(), std::min(90, before + 10));
        const int top = d->topSide();
        w->command("diff.overlayFlip")->trigger();
        QCOMPARE(d->topSide(), 1 - top);
        w->command("diff.viewOverlay")->trigger();
        QCOMPARE(d->viewMode(), DiffWindow::ViewMode::SideBySide);
        d->setTransparency(before);

        // Export as unified diff (to the clipboard here).
        w->command("diff.copyPatch")->trigger();
        QVERIFY(QApplication::clipboard()->text().contains("+four"));

        // The Window menu lists it.
        w->menuBar()->findChildren<QMenu *>();   // menus exist
        d->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!w->findChild<DiffWindow *>());

        // Compare with Saved Version: the saved side is read-only.
        w->openFiles({dir.filePath("new.txt")});
        EditorChild *e = w->activeEditor();
        e->editor()->send(SCI_APPENDTEXT, 5, reinterpret_cast<sptr_t>("five\n"));
        w->command("tools.compareSaved")->trigger();
        d = qobject_cast<DiffWindow *>(w->findChild<QMdiArea *>()->currentSubWindow());
        QVERIFY(d);
        QCOMPARE(d->changeCount(), 1);
        w->command("diff.next")->trigger();
        QVERIFY(!w->command("diff.copyToLeft")->isEnabled());
        QVERIFY(w->command("diff.copyToLeft")->toolTip().contains("saved file"));
        QVERIFY(w->command("diff.copyToRight")->isEnabled());
        d->close();
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(w->findChild<QTabBar *>("documentTabs")->count(), w->findChild<QMdiArea *>()->subWindowList().size());
    }

    void userTools()
    {
        QTemporaryDir dir;
        const QString src = dir.filePath("prog.c");
        {
            QFile f(src);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("int main() {\n    return 0;\n}\n");
        }
        QVERIFY(!w->command("tools.stopTools")->isEnabled());
        QVERIFY(w->command("tools.stopTools")->toolTip().contains("No tool is running"));

        Tools::Store store;
        Tools::Tool upper;
        upper.name = "Upper Case";
        upper.command = "tr";
        upper.params = "a-z A-Z";
        upper.flags = Tools::WantStdin | Tools::IsTextFilter | Tools::Capture;
        upper.shortcut = QKeySequence("Ctrl+Alt+Shift+U");
        Tools::Tool compile;
        compile.name = "Fake Compiler";
        compile.command = "sh";
        compile.params = "-c 'echo \"%f:2:5: error: bad\"'";
        compile.folder = "%d";
        Tools::Tool slow;
        slow.name = "Slow";
        slow.command = "sleep";
        slow.params = "30";
        store.groups[Tools::kGlobal] = {upper, slow};
        store.groups["cpp"] = {compile};
        w->setToolStore(store);

        w->openFiles({src});
        EditorChild *e = w->activeEditor();
        QVERIFY(e);
        QCOMPARE(e->schemeName(), QString("cpp"));
        // Tools menu: global then scheme tools, before Add Tools.
        QStringList names;
        for (QAction *a : w->toolActions())
            if (!a->isSeparator())
                names << a->text();
        QCOMPARE(names, (QStringList{"Upper Case", "Slow", "Fake Compiler"}));
        QVERIFY(w->toolActions().first()->toolTip().contains("tr a-z A-Z"));

        // Text filter: the selection is replaced, one undo step.
        ScintillaEditBase *sci = e->editor();
        sci->send(SCI_SETSEL, 4, 8);   // "main"
        w->toolActions().first()->trigger();
        QTRY_COMPARE(EditorCommands::text(sci), QByteArray("int MAIN() {\n    return 0;\n}\n"));
        sci->send(SCI_UNDO);
        QCOMPARE(EditorCommands::text(sci), QByteArray("int main() {\n    return 0;\n}\n"));

        // A compiler: output in the Output pane, the error line opens the file.
        OutputPane *pane = w->outputPane();
        w->runTool(compile);
        QTRY_VERIFY(pane->view()->text().contains("Process Exit Code: 0"));
        QVERIFY(pane->isVisible());
        QVERIFY(w->command("view.output")->isChecked());
        int errorLine = -1;
        for (int l = 0; l < pane->view()->send(SCI_GETLINECOUNT); ++l)
            if (pane->view()->errorAt(l))
                errorLine = l;
        QVERIFY(errorLine >= 0);
        sci->send(SCI_GOTOPOS, 0);
        emit pane->view()->errorActivated(*pane->view()->errorAt(errorLine));
        QCOMPARE(w->activeEditor(), e);
        QCOMPARE(e->caretLine(), 2);
        QCOMPARE(e->caretColumn(), 5);

        // Individual output (Shift+F8 target), Stop Tools.
        Tools::Tool individual = slow;
        individual.flags = Tools::Capture | Tools::ClearOutput;   // not GlobalOutput
        w->runTool(individual);
        QVERIFY(e->individualOutputVisible());
        QVERIFY(w->command("view.individualOutput")->isChecked());
        QTRY_VERIFY(w->runningTools() == 1);
        QVERIFY(w->command("tools.stopTools")->isEnabled());
        w->command("tools.stopTools")->trigger();
        QTRY_COMPARE(w->runningTools(), 0);
        QTRY_VERIFY(e->individualOutput(false)->text().contains("Forcefully terminating"));
        QVERIFY(!w->command("tools.stopTools")->isEnabled());
        w->command("view.individualOutput")->trigger();
        QVERIFY(!e->individualOutputVisible());

        // Saved to UserTools.xml and loaded again.
        Tools::Store loaded;
        QVERIFY(loaded.load(Tools::Store::defaultPath()));
        QCOMPARE(loaded.groups, store.groups);
        w->setToolStore({});
        QVERIFY(w->toolActions().isEmpty());
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    void textClips()
    {
        QDir(TextClips::Library::userDir()).removeRecursively();
        TextClips::Library::instance().reload();
        QTemporaryDir dir;
        const QString src = dir.filePath("guard.h");
        {
            QFile f(src);
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        w->openFiles({src});
        EditorChild *e = w->activeEditor();
        QVERIFY(e);
        ScintillaEditBase *sci = e->editor();
        w->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(w));
        sci->setFocus();

        // Shortcut + Tab expands; typing fills the field and its mirrors.
        QTest::keyClicks(sci, "    once");
        QTest::keyClick(sci, Qt::Key_Tab);
        QCOMPARE(EditorCommands::text(sci), QByteArray("    #ifndef FILE_INCLUDED\n    #define FILE_INCLUDED\n    \n    \n    \n"
                                                       "    #endif // #ifndef FILE_INCLUDED"));
        QTest::keyClicks(sci, "G_H");
        QTRY_COMPARE(EditorCommands::text(sci), QByteArray("    #ifndef G_H\n    #define G_H\n    \n    \n    \n    #endif // #ifndef G_H"));
        QTest::keyClick(sci, Qt::Key_Tab);   // to $0
        QTest::keyClicks(sci, "x");
        QCOMPARE(EditorCommands::text(sci), QByteArray("    #ifndef G_H\n    #define G_H\n    \n    x\n    \n    #endif // #ifndef G_H"));
        // Tab without a shortcut is a normal Tab.
        QTest::keyClick(sci, Qt::Key_Tab);
        QVERIFY(EditorCommands::text(sci).contains("    x\t\n"));

        // Edit > Insert Text Clip: the list of clips; picking one inserts it.
        sci->send(SCI_CLEARALL);
        QTest::keyClicks(sci, "vec");
        w->command("edit.insertClip")->trigger();
        QVERIFY(sci->send(SCI_AUTOCACTIVE));
        QTest::keyClick(sci, Qt::Key_Return);
        QTRY_COMPARE(EditorCommands::text(sci), QByteArray("std::vector<type> "));
        QCOMPARE(sci->send(SCI_GETSELECTIONSTART), 12);
        QCOMPARE(sci->send(SCI_GETSELECTIONEND), 16);

        // The pane follows the scheme; activating a clip inserts it.
        w->command("view.windows.textClips")->trigger();
        ClipsPane *pane = w->clipsPane();
        QVERIFY(pane->isVisible());
        QCOMPARE(pane->scheme(), QString("cpp"));
        QTreeWidgetItem *list = nullptr;
        for (QTreeWidgetItemIterator it(pane->tree()); *it; ++it)
            if ((*it)->text(1) == "list")
                list = *it;
        QVERIFY(list);
        QVERIFY(list->toolTip(0).contains("std::list"));
        sci->send(SCI_CLEARALL);
        pane->tree()->setCurrentItem(list);
        emit pane->tree()->itemActivated(list, 0);
        QCOMPARE(EditorCommands::text(sci), QByteArray("std::list<type> "));
        auto *edit = pane->findChild<QAction *>("clips.edit");
        auto *removeSet = pane->findChild<QAction *>("clips.removeSet");
        QVERIFY(edit->isEnabled());
        QVERIFY(!removeSet->isEnabled());
        QVERIFY(removeSet->toolTip().contains("Built-in"));

        // Add Clip (dialog) saves a user copy; the new clip works at once.
        QTimer::singleShot(0, this, [] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            dlg->findChild<QLineEdit *>("clip.shortcut")->setText("hw");
            dlg->findChild<QLineEdit *>("clip.hint")->setText("Hello");
            qobject_cast<ClipEditorDialog *>(dlg)->textEditor()->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>("hello ${1:world}$0"));
            dlg->accept();
        });
        pane->findChild<QAction *>("clips.add")->trigger();
        QVERIFY(QFile::exists(TextClips::Library::userDir() + "/cpp/cpp.clips"));
        QVERIFY(TextClips::Library::instance().findShortcut("cpp", "hw"));
        sci->send(SCI_CLEARALL);
        sci->setFocus();
        QTest::keyClicks(sci, "hw");
        QTest::keyClick(sci, Qt::Key_Tab);
        QCOMPARE(EditorCommands::text(sci), QByteArray("hello world"));

        w->command("view.windows.textClips")->trigger();
        QVERIFY(!pane->isVisible());
        sci->send(SCI_SETSAVEPOINT);
        e->close();
        QDir(TextClips::Library::userDir()).removeRecursively();
        TextClips::Library::instance().reload();
    }

    void projects()
    {
        QTemporaryDir dir;
        auto write = [&](const QString &rel, const QByteArray &data) {
            QDir().mkpath(QFileInfo(dir.filePath(rel)).absolutePath());
            QFile f(dir.filePath(rel));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(data);
        };
        write("app/main.cpp", "int main() { return 0; }\n");
        write("app/util.cpp", "int util() { return 1; }\n");
        write("app/sub/deep.h", "#pragma once\n");
        write("app/.git/HEAD", "ref\n");
        write("other.txt", "hello\n");
        Projects::Workspace *ws = w->workspace();
        QVERIFY(ws->isEmpty());
        QVERIFY(!w->command("file.closeProject")->isEnabled());
        QVERIFY(w->command("file.closeProject")->toolTip().contains("No project is open"));

        // New project with a magic folder of its folder.
        Projects::Project *p = w->createProject("App", dir.filePath("app"), true);
        QVERIFY(p);
        QVERIFY(QFile::exists(dir.filePath("app/App.pnproj")));
        QCOMPARE(ws->activeProject(), p);
        QVERIFY(w->command("file.closeProject")->isEnabled());
        ProjectsPane *pane = w->projectsPane();
        pane->show();
        QTreeWidgetItem *projectItem = pane->itemOf(p);
        QVERIFY(projectItem);
        QVERIFY(projectItem->font(0).bold());   // active
        QVERIFY(projectItem->isExpanded());
        Projects::Node *magic = p->children[0].get();
        QTreeWidgetItem *magicItem = pane->itemOf(magic);
        QVERIFY(magicItem);
        magicItem->setExpanded(true);
        QStringList names;
        for (int i = 0; i < magicItem->childCount(); ++i)
            names << magicItem->child(i)->text(0);
        QCOMPARE(names, (QStringList{"sub", "App.pnproj", "main.cpp", "util.cpp"}));   // .git excluded
        QTreeWidgetItem *sub = magicItem->child(0);
        QCOMPARE(sub->childCount(), 0);            // read on first expand
        sub->setExpanded(true);
        QCOMPARE(sub->childCount(), 1);
        QCOMPARE(sub->child(0)->text(0), QString("deep.h"));

        // Double-click opens; tools see the project.
        emit pane->tree()->itemActivated(magicItem->child(2), 0);
        EditorChild *e = w->activeEditor();
        QVERIFY(e);
        QCOMPARE(e->filePath(), dir.filePath("app/main.cpp"));
        Tools::Store store;
        Tools::Tool build;
        build.name = "Build Project";
        build.command = "sh";
        build.params = "-c 'echo built $(ProjectName) in $(ProjectPath)'";
        build.set(Tools::ReverseSlashes, true);   // sh would eat Windows' backslashes
        store.groups[Tools::kAllProjects] = {build};
        w->setToolStore(store);
        QCOMPARE(w->toolActions().first()->text(), QString("Build Project"));   // project tools: project open
        w->runTool(build);
        QTRY_VERIFY(w->outputPane()->view()->text().contains("built App in " + dir.filePath("app") + "/"));
        w->setToolStore({});

        // Plain folders, added files, moving, saving.
        Projects::Node *docs = pane->addFolder(p, "Docs");
        QVERIFY(docs);
        QVERIFY(p->modified);
        QVERIFY(pane->itemOf(p)->text(0).endsWith(" *"));
        pane->addFiles(p, {dir.filePath("other.txt")});
        Projects::Node *other = Projects::findFile(p, dir.filePath("other.txt"));
        QVERIFY(other);
        QVERIFY(pane->moveNode(other, docs));
        QCOMPARE(other->parent, docs);
        QVERIFY(!pane->moveNode(docs, docs));
        QString error;
        QVERIFY(p->save(&error));
        {
            QFile f(dir.filePath("app/App.pnproj"));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray xml = f.readAll();
            QVERIFY(xml.contains("<Folder name=\"Docs\">"));
            QVERIFY(xml.contains("<File path=\"../other.txt\"/>"));
            QVERIFY(xml.contains("<MagicFolder name=\"app\" path=\".\""));
        }

        // Context menus (PN's), Compare of two selected files.
        QMenu *menu = pane->contextMenu(pane->itemOf(p), w);
        QStringList items;
        for (QAction *a : menu->actions())
            if (!a->isSeparator())
                items << a->text();
        QCOMPARE(items, (QStringList{"&Add Files...", "Add New &Folder", "Add &Magic Folder...", "&Open All Files",
                                     "&Set Active Project", "Sa&ve Project", "&Remove Project",
                                     "Re&name", "&Properties"}));
        for (QAction *a : menu->actions())
            if (!a->isSeparator() && !a->isEnabled())
                QVERIFY2(!a->toolTip().isEmpty() && a->toolTip() != a->text().remove('&'), qPrintable(a->text()));
        delete menu;
        pane->tree()->clearSelection();
        pane->itemOf(other)->setSelected(true);
        magicItem = pane->itemOf(magic);
        magicItem->setExpanded(true);
        QTreeWidgetItem *mainItem = nullptr;
        for (int i = 0; i < magicItem->childCount(); ++i)
            if (magicItem->child(i)->text(0) == "main.cpp")
                mainItem = magicItem->child(i);
        mainItem->setSelected(true);
        menu = pane->contextMenu(mainItem, w);
        QAction *compare = menu->findChild<QAction *>("projects.compare");
        QVERIFY(compare && compare->isEnabled());
        compare->trigger();
        delete menu;
        QVERIFY(w->activeDiff());
        w->activeDiff()->close();

        // Rename on disk: the open document follows.
        QVERIFY(pane->renameNode(pane->nodeOf(mainItem), "app.cpp", &error));
        QVERIFY(QFile::exists(dir.filePath("app/app.cpp")));
        QCOMPARE(e->filePath(), dir.filePath("app/app.cpp"));

        // Find dialog: project options only with an active project.
        w->command("search.findInFiles")->trigger();
        auto *where = w->findChild<QComboBox *>("find.where");
        QVERIFY(where);
        auto *model = qobject_cast<QStandardItemModel *>(where->model());
        QVERIFY(model->item(2)->isEnabled());

        // Session: projects come back at the next start.
        QVERIFY(w->closeProjects());   // nothing modified: no prompt
        QVERIFY(ws->isEmpty());
        QVERIFY(!pane->tree()->topLevelItemCount());
        QVERIFY(w->openProjectFile(dir.filePath("app/App.pnproj")));
        QCOMPARE(int(ws->projects().size()), 1);
        QVERIFY(w->saveWorkspaceAs(dir.filePath("group.ppg")));
        QCOMPARE(ws->name, QString("group"));
        QVERIFY(QFile::exists(dir.filePath("group.ppg")));
        w->closeProjects();
        w->openFiles({dir.filePath("group.ppg")});   // project files open as projects
        QCOMPARE(ws->fileName, dir.filePath("group.ppg"));
        QCOMPARE(ws->projects()[0]->name, QString("App"));

        auto *fd = w->findChild<FindDialog *>();
        fd->hide();
        w->closeProjects();
        w->command("search.findInFiles")->trigger();
        QVERIFY(!model->item(2)->isEnabled());
        QVERIFY(model->item(2)->toolTip().contains("No active project"));
        fd->hide();
        e->close();
        pane->hide();
    }

    void findAcrossDocuments()
    {
        EditorChild *a = w->newDocument();
        setText(a->editor(), "nothing here");
        EditorChild *b = w->newDocument();
        setText(b->editor(), "the needle");
        auto *tabs = w->findChild<DocumentTabBar *>();
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), w->editors().size());
        QCOMPARE(tabs->editorAt(tabs->currentIndex()), b);
        tabs->setCurrentIndex(tabs->indexOf(a));   // clicking a tab activates its window
        QCOMPARE(w->activeEditor(), a);
        tabs->setCurrentIndex(tabs->indexOf(b));
        QCOMPARE(w->activeEditor(), b);
        w->command("window.cascade")->trigger();
        QApplication::processEvents();
        // Find Next Current Word stays in the document...
        b->editor()->send(SCI_GOTOPOS, 5);
        w->command("search.findNextCurrentWord")->trigger();
        QCOMPARE(int(b->editor()->send(SCI_GETSELECTIONSTART)), 4);
        for (EditorChild *e : {a, b}) {
            e->editor()->send(SCI_SETSAVEPOINT);
            e->close();
        }
        QTRY_COMPARE(tabs->count(), w->editors().size());
    }

    // Tools > Options and the options that act on windows and files.
    void preferences()
    {
        Prefs::Registry &r = Prefs::Registry::instance();
        QAction *options = w->command("tools.options");
        QVERIFY(options && options->isEnabled());

        // The dialog opens (modal) at an option; Cancel closes it.
        QString page;
        bool focused = false;
        QTimer::singleShot(0, this, [&] {
            auto *dlg = qobject_cast<Prefs::PreferencesDialog *>(w->optionsDialogWindow());
            if (!dlg)
                return;
            (void)QTest::qWaitForWindowActive(dlg);
            QTest::qWait(20);
            page = dlg->currentPage();
            QWidget *c = dlg->control(QStringLiteral("editor.longLines"));
            focused = c && (c == QApplication::focusWidget() || c->isAncestorOf(QApplication::focusWidget()));
            dlg->reject();
        });
        w->optionsDialog(QStringLiteral("editor.longLines"));
        QVERIFY(!w->optionsDialogWindow());
        QCOMPARE(page, QStringLiteral("editor.visualHelp"));
        QVERIFY(focused);

        // Save: strip trailing blanks, final newline, backup.
        const QString path = writeFile("prefs.txt", "old\n");
        w->openFiles({path});
        EditorChild *e = w->activeEditor();
        QVERIFY(e && e->filePath().endsWith("prefs.txt"));
        e->editor()->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>("a  \nb\t"));
        r.setValue("files.stripTrailing", true);
        r.setValue("files.ensureNewline", true);
        r.setValue("general.backups", true);
        QVERIFY(e->save());
        QFile saved(path), bak(path + ".bak");
        QVERIFY(saved.open(QIODevice::ReadOnly) && bak.open(QIODevice::ReadOnly));
        QCOMPARE(saved.readAll(), QByteArray("a\nb\n"));
        QCOMPARE(bak.readAll(), QByteArray("old\n"));
        e->editor()->send(SCI_UNDO);   // one undo step: the strip + newline
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("a  \nb\t"));
        r.reset("files.stripTrailing");
        r.reset("files.ensureNewline");
        r.reset("general.backups");

        // Title with the full path.
        r.setValue("general.fullPath", true);
        QVERIFY(e->windowTitle().startsWith(QDir::toNativeSeparators(path)));
        r.reset("general.fullPath");
        QVERIFY(e->windowTitle().startsWith("prefs.txt"));

        // Live editor options.
        r.setValue("editor.longLines", "line");
        r.setValue("editor.longLineColumn", 100);
        QCOMPARE(e->editor()->send(SCI_GETEDGEMODE), sptr_t(EDGE_LINE));
        QCOMPARE(e->editor()->send(SCI_GETEDGECOLUMN), sptr_t(100));
        r.reset("editor.longLines");
        r.reset("editor.longLineColumn");
        QCOMPARE(e->editor()->send(SCI_GETEDGEMODE), sptr_t(EDGE_NONE));
        r.setValue("editor.blockCaret", true);
        QCOMPARE(e->editor()->send(SCI_GETCARETSTYLE), sptr_t(CARETSTYLE_BLOCK));
        r.reset("editor.blockCaret");

        // View > Minimap switches only the active window (like Line Numbers);
        // the option is the default for new windows.
        QVERIFY(!e->minimapVisible());
        EditorChild *other = w->newDocument();
        w->findChild<QMdiArea *>()->setActiveSubWindow(e);
        w->command("view.minimap")->trigger();
        QVERIFY(e->minimapVisible());
        QVERIFY(!other->minimapVisible());
        QVERIFY(w->command("view.minimap")->isChecked());
        QVERIFY(!r.flag("view.minimap"));
        w->findChild<QMdiArea *>()->setActiveSubWindow(other);
        QTRY_VERIFY(!w->command("view.minimap")->isChecked());
        w->findChild<QMdiArea *>()->setActiveSubWindow(e);
        QTRY_VERIFY(w->command("view.minimap")->isChecked());
        w->command("view.minimap")->trigger();
        QVERIFY(!e->minimapVisible());
        r.setValue("view.minimap", true);
        QVERIFY(!e->minimapVisible());   // open windows keep theirs
        EditorChild *third = w->newDocument();
        QVERIFY(third->minimapVisible());
        r.reset("view.minimap");
        third->close();
        other->close();
        w->findChild<QMdiArea *>()->setActiveSubWindow(e);

        // Autocomplete off: the command says why it is disabled.
        r.setValue("autocomplete.enabled", false);
        QVERIFY(!w->command("edit.autocomplete")->isEnabled());
        QVERIFY(w->command("edit.autocomplete")->toolTip().contains("Options"));
        r.reset("autocomplete.enabled");
        QVERIFY(w->command("edit.autocomplete")->isEnabled());

        // New documents take the defaults.
        r.setValue("editor.tabWidth", 3);
        r.setValue("editor.useTabs", false);
        r.setValue("files.defaultScheme", "cpp");
        EditorChild *n = w->newDocument();
        QCOMPARE(n->editor()->send(SCI_GETTABWIDTH), sptr_t(3));
        QCOMPARE(n->editor()->send(SCI_GETUSETABS), sptr_t(0));
        QCOMPARE(n->schemeName(), QStringLiteral("cpp"));
        r.reset("editor.tabWidth");
        r.reset("editor.useTabs");
        r.reset("files.defaultScheme");
        n->close();
        e->editor()->send(SCI_SETSAVEPOINT);   // no save prompt
        e->close();
    }

    void keyboardMapping()
    {
        Prefs::Keymap *km = w->keymap();
        QVERIFY(km && km->commands().size() > 100);
        const QKeySequence ctrlD(QStringLiteral("Ctrl+D"));
        const QKeySequence f12(QStringLiteral("F12"));
        QAction *dup = w->command("edit.line.duplicate");
        QCOMPARE(km->commandFor(ctrlD), QStringLiteral("edit.line.duplicate"));

        // Overrides are saved; the tooltip follows.
        km->setShortcuts("edit.line.duplicate", {f12});
        QCOMPARE(dup->shortcut(), f12);
        QVERIFY(dup->toolTip().contains("F12"));
        QCOMPARE(Settings::ini().value("keys/edit.line.duplicate").toStringList(), QStringList{"F12"});
        km->setShortcuts("edit.line.duplicate", {});
        QCOMPARE(Settings::ini().value("keys/edit.line.duplicate").toStringList(), QStringList{"none"});
        km->reset("edit.line.duplicate");
        QVERIFY(!Settings::ini().contains("keys/edit.line.duplicate"));
        QCOMPARE(dup->shortcut(), ctrlD);

        // The page: Add moves a key that another command uses.
        Prefs::KeyboardPage page(km);
        QVERIFY(page.select("edit.selection.duplicate"));
        page.addKey(ctrlD);
        QVERIFY(w->command("edit.selection.duplicate")->shortcuts().contains(ctrlD));
        QVERIFY(dup->shortcuts().isEmpty());
        QVERIFY(km->isCustomized("edit.line.duplicate"));
        auto *current = page.findChild<QListWidget *>("keyboard.current");
        QVERIFY(current && current->count() == 2);
        current->item(1)->setSelected(true);   // Ctrl+D, added last
        page.removeSelectedKeys();
        QCOMPARE(w->command("edit.selection.duplicate")->shortcuts(), km->defaults("edit.selection.duplicate"));
        km->resetAll();
        QCOMPARE(dup->shortcut(), ctrlD);

        // Search the Options dialog by key; Cancel takes changes back.
        QString target;
        QString selected;
        QTimer::singleShot(0, this, [&] {
            auto *dlg = qobject_cast<Prefs::PreferencesDialog *>(w->optionsDialogWindow());
            if (!dlg)
                return;
            dlg->setSearchText("ctrl+d");
            for (const Prefs::SearchEntry &e : dlg->results())
                if (e.page != "general.keyboard")
                    target = "wrong page: " + e.page;
            if (target.startsWith("wrong")) {
                dlg->reject();
                return;
            }
            for (const Prefs::SearchEntry &e : dlg->results())
                if (e.target == "keyboard:edit.line.duplicate")
                    target = e.target;
            for (int i = 0; i < dlg->results().size(); ++i)
                if (dlg->results()[i].target == target)
                    while (dlg->currentResult() != i)
                        dlg->nextResult(1);
            dlg->jumpToResult();
            if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
                QTest::qWait(50);
                dlg->grab().save(qEnvironmentVariable("PNQT_SHOTS") + "/prefs-keyboard.png");
            }
            if (auto *kp = dlg->findChild<Prefs::KeyboardPage *>()) {
                selected = kp->selectedCommand();
                kp->addKey(QKeySequence(QStringLiteral("F11")));
            }
            dlg->reject();
        });
        w->optionsDialog("general.keyboard");
        QCOMPARE(target, QStringLiteral("keyboard:edit.line.duplicate"));
        QCOMPARE(selected, QStringLiteral("edit.line.duplicate"));
        QCOMPARE(dup->shortcuts(), QList<QKeySequence>{ctrlD});   // F11 taken back
        QVERIFY(!Settings::ini().contains("keys/edit.line.duplicate"));
    }

    // PN's default dock layout.
    void defaultDockLayout()
    {
        QHash<QDockWidget *, bool> before;
        for (QDockWidget *d : w->findChildren<QDockWidget *>())
            before.insert(d, d->isVisible());
        const bool hadOutput = w->findChild<OutputPane *>() != nullptr;
        const bool hadFind = w->findChild<FindResultsPane *>() != nullptr;
        QCOMPARE(w->dockWidgetArea(w->tagsPane()), Qt::LeftDockWidgetArea);
        QCOMPARE(w->dockWidgetArea(w->scriptsPane()), Qt::RightDockWidgetArea);
        // Output and Find Results share the bottom as tabs (when no saved place).
        QDockWidget *out = w->outputPane();
        out->show();
        QApplication::processEvents();
        QDockWidget *find = w->findResultsPane();
        QCOMPARE(w->dockWidgetArea(find), Qt::BottomDockWidgetArea);
        // Tabbed with Output unless a saved layout placed it (the test config may keep one).
        if (!hadOutput && !hadFind && !Settings::ini().contains(QStringLiteral("window/state")))
            QVERIFY(w->tabifiedDockWidgets(out).contains(find));
        for (QDockWidget *d : w->findChildren<QDockWidget *>())
            d->setVisible(before.value(d, false));
        QApplication::processEvents();
    }

    // Setting a scheme lexes what is shown, not the whole document (a 30 MB
    // file waited 2.8 s); the rest is lexed while the program is idle, and
    // folding all lexes what it needs at once.
    void lexingWhenShownAndIdle()
    {
        EditorChild *e = w->newDocument();
        ScintillaEditBase *sci = e->editor();
        const QByteArray block = "int f(int a) {\n    // a comment\n    return a * 2;\n}\n";
        const QByteArray text = block.repeated(60000);   // 3.5 MB
        SciUtil::setText(sci, text);
        e->setScheme(QStringLiteral("cpp"));
        QVERIFY(sci->send(SCI_GETENDSTYLED) < sci->send(SCI_GETLENGTH) / 2);
        QTRY_COMPARE_WITH_TIMEOUT(sci->send(SCI_GETENDSTYLED), sci->send(SCI_GETLENGTH), 20000);
        // The last comment got its style without being shown.
        const sptr_t comment = sci->send(SCI_GETLENGTH) - block.size() + block.indexOf("//");
        QCOMPARE(sci->send(SCI_GETSTYLEAT, comment), sptr_t(SCE_C_COMMENTLINE));

        // Folding all right after the scheme is set: every fold found.
        e->setScheme(SchemeRegistry::instance().plainText()->name);
        e->setScheme(QStringLiteral("cpp"));
        sci->send(SCI_SETFOLDFLAGS, 0);
        EditorCommands::collapseAllFolds(sci);
        QCOMPARE(sci->send(SCI_GETFOLDEXPANDED, sci->send(SCI_GETLINECOUNT) - 5), sptr_t(0));
        EditorCommands::expandAllFolds(sci);
        sci->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // An option the lexer does not know about takes effect without lexing
    // the text again; one it does know about (folding) marks it as due again
    // (lexed when shown or idle).
    void optionsWithoutLexingAgain()
    {
        EditorChild *e = w->newDocument();
        e->setScheme(QStringLiteral("cpp"));
        ScintillaEditBase *sci = e->editor();
        sci->sends(SCI_SETTEXT, 0, "int main() { return 0; }\n");
        sci->send(SCI_COLOURISE, 0, -1);
        const sptr_t length = sci->send(SCI_GETLENGTH);
        QCOMPARE(sci->send(SCI_GETENDSTYLED), length);

        Prefs::Registry &r = Prefs::Registry::instance();
        const bool block = Prefs::flag(QStringLiteral("editor.blockCaret"));
        r.setValue(QStringLiteral("editor.blockCaret"), !block);
        QCOMPARE(sci->send(SCI_GETCARETSTYLE) & CARETSTYLE_INS_MASK, sptr_t(!block ? CARETSTYLE_BLOCK : CARETSTYLE_LINE));
        QCOMPARE(sci->send(SCI_GETENDSTYLED), length);   // not due again
        r.setValue(QStringLiteral("editor.blockCaret"), block);

        // The caret line color comes back after switching the highlight off and on.
        const bool line = Prefs::flag(QStringLiteral("editor.highlightLine"));
        r.setValue(QStringLiteral("editor.highlightLine"), false);
        QCOMPARE(sci->send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK), sptr_t(0));
        r.setValue(QStringLiteral("editor.highlightLine"), true);
        QCOMPARE(sci->send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK), sptr_t(1));
        QCOMPARE(sci->send(SCI_GETENDSTYLED), length);
        r.setValue(QStringLiteral("editor.highlightLine"), line);

        const bool folding = Prefs::flag(QStringLiteral("editor.folding"));
        r.setValue(QStringLiteral("editor.folding"), !folding);
        QVERIFY(sci->send(SCI_GETENDSTYLED) < length);   // due again
        QTRY_COMPARE(sci->send(SCI_GETENDSTYLED), length);   // and lexed by itself
        r.setValue(QStringLiteral("editor.folding"), folding);
        sci->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // A large file opens without syntax highlighting (and says so); a file
    // above the limit is refused with a message instead of opening empty.
    // One pane table: every row's getter makes the dock it names, and its
    // command exists; every dock of the window is in the table.
    void paneTable()
    {
        QStringList names;
        for (const MainWindow::Pane &p : MainWindow::panes()) {
            QDockWidget *d = p.get(w);
            QVERIFY2(d && d->objectName() == p.dock, qPrintable(p.dock));
            QVERIFY2(w->command(p.command), qPrintable(p.command));
            names << p.dock;
        }
        QCOMPARE(names.size(), 8);
        for (QDockWidget *d : w->findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly))
            if (d->objectName().startsWith("dock."))
                QVERIFY2(names.contains(d->objectName()), qPrintable(d->objectName()));
    }

    // A window closed while a question about it is open (an MCP client can
    // do that): answering must not touch it.
    void windowClosedDuringDialog()
    {
        EditorChild *e = w->newDocument();
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("closed.txt"));
        QVERIFY(TextFile::writeAtomic(path, "text\n"));
        QString error;
        QVERIFY(e->load(path, &error));
        e->editor()->send(SCI_APPENDTEXT, 1, reinterpret_cast<sptr_t>("x"));
        QVERIFY(e->isModified());
        bool answered = false;
        QTimer::singleShot(0, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box);
            e->setSkipSavePrompt(true);
            delete e;
            box->button(QMessageBox::Yes)->click();
            answered = true;
        });
        w->command("file.revert")->trigger();   // the new window is the active one
        QVERIFY(answered);

        e = w->newDocument();
        answered = false;
        QTimer::singleShot(0, [&] {
            auto *dlg = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            delete e;
            dlg->accept();
            answered = true;
        });
        w->command("edit.goto")->trigger();
        QVERIFY(answered);
    }

    void largeFiles()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("big.cpp"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            for (int i = 0; i < 200; ++i)
                f.write("int value = 1; // a line of text\n");
        }
        const qint64 size = QFileInfo(path).size();
        struct Limits {
            ~Limits() { EditorChild::setFileSizeLimits(32ll * 1024 * 1024, 1024ll * 1024 * 1024); }
        } restore;

        EditorChild::setFileSizeLimits(size - 1, size * 2);
        EditorChild *e = w->newDocument();
        QString error;
        QVERIFY2(e->load(path, &error), qPrintable(error));
        QCOMPARE(e->editor()->send(SCI_GETLENGTH), sptr_t(size));
        QVERIFY(!e->viewOptions().highlighting);
        QVERIFY(e->infoBarText().contains(QStringLiteral("large")));
        QCOMPARE(e->editor()->send(SCI_GETSTYLEAT, 0), sptr_t(0));
        // The button of the note switches the highlighting on.
        auto *button = e->infoBar()->findChild<QAbstractButton *>();
        QVERIFY(button);
        button->click();
        QVERIFY(e->viewOptions().highlighting);
        e->editor()->send(SCI_COLOURISE, 0, -1);
        QVERIFY(e->editor()->send(SCI_GETSTYLEAT, 0) != 0);
        e->close();

        // Under the limit: as always.
        EditorChild::setFileSizeLimits(size, size * 2);
        e = w->newDocument();
        QVERIFY(e->load(path, &error));
        QVERIFY(e->viewOptions().highlighting);
        e->close();

        // Too large: refused, the window keeps what it had.
        EditorChild::setFileSizeLimits(100, size - 1);
        e = w->newDocument();
        e->editor()->sends(SCI_SETTEXT, 0, "mine");
        QVERIFY(!e->load(path, &error));
        QVERIFY2(error.contains(QStringLiteral("too large")), qPrintable(error));
        QCOMPARE(EditorCommands::text(e->editor()), QByteArray("mine"));
        e->editor()->send(SCI_SETSAVEPOINT);
        e->close();
    }

    // The README pictures (docs/images/screenshot-light.png, -night.png):
    // only with PNQT_SHOTS=<folder>, on a real display, run alone:
    //   PNQT_SHOTS=/tmp/shots PNQT_BUILD_LOG=<a build log> ./build/tests/tst_mainwindow readmeScreenshots
    void readmeScreenshots()
    {
        if (!qEnvironmentVariableIsSet("PNQT_SHOTS"))
            QSKIP("only with PNQT_SHOTS");
        const QString src = QStringLiteral(PNQT_SOURCE_DIR);
        QIcon icon;
        for (const int size : {16, 24, 32, 48, 64})
            icon.addFile(QStringLiteral(":/icons/pnqt-%1.png").arg(size), QSize(size, size));
        QApplication::setWindowIcon(icon);
        w->resize(1280, 900);
        const QString code = src + "/src/app/MainWindowCommands.cpp";
        const QString cmake = src + "/CMakeLists.txt";
        const QString log = qEnvironmentVariable("PNQT_BUILD_LOG");
        const QString legend = src + "/docs/images/the-legend-of-mdi.md";
        w->openFiles({code, cmake, log, legend});
        QApplication::processEvents();
        EditorChild *a = w->findEditor(code), *b = w->findEditor(cmake), *c = w->findEditor(log), *d = w->findEditor(legend);
        QVERIFY(a && b && c && d);
        for (EditorChild *e : {a, b, c, d})
            e->showNormal();
        QMdiArea *mdi = w->findChild<QMdiArea *>();
        const QSize area = mdi->viewport()->size();
        const int half = area.width() / 2, top = area.height() * 11 / 20;
        a->setGeometry(0, 0, half, area.height());
        b->setGeometry(half, 0, area.width() - half, top);
        c->setGeometry(half, top, area.width() - half, area.height() - top);
        d->setGeometry(area.width() * 3 / 10, area.height() / 9, area.width() * 11 / 20, area.height() * 7 / 10);
        a->setMinimapVisible(true);
        b->setMinimapVisible(true);
        auto showLine = [](EditorChild *e, const QByteArray &needle) {
            ScintillaEditBase *sci = e->editor();
            const QByteArray text = EditorCommands::text(sci);
            const sptr_t pos = text.indexOf(needle);
            const sptr_t line = sci->send(SCI_LINEFROMPOSITION, pos < 0 ? 0 : pos);
            sci->send(SCI_SETFIRSTVISIBLELINE, line);
            sci->send(SCI_GOTOPOS, sci->send(SCI_POSITIONFROMLINE, line + 3));
        };
        showLine(a, "    // Edit\n");
        showLine(b, "add_library(pnqt_core");
        c->editor()->send(SCI_DOCUMENTEND);
        d->editor()->send(SCI_GOTOPOS, 0);
        d->setTransparency(20);
        mdi->setActiveSubWindow(d);
        for (int mode = 0; mode < 2; ++mode) {
            ThemeManager::instance().setMode(mode ? ThemeManager::Mode::Night : ThemeManager::Mode::Light);
            for (int i = 0; i < 20; ++i) {
                QApplication::processEvents();
                QTest::qWait(50);
            }
            QVERIFY(w->grab().save(qEnvironmentVariable("PNQT_SHOTS") + (mode ? "/screenshot-night.png" : "/screenshot-light.png")));
        }
        ThemeManager::instance().setMode(ThemeManager::Mode::Light);
    }
};

QTEST_MAIN(TstMainWindow)
#include "tst_mainwindow.moc"
