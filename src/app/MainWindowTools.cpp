// Part of MainWindow (see MainWindow.h).
// Tools and options: the Output pane, running tools, the Options dialog
// and its pages.

#include "app/MainWindow.h"
#include "app/MainWindowParts.h"

#include "app/FileDialogs.h"
#include "schemes/FileAssoc.h"
#include "prefs/PairListPage.h"
#include "app/IntegrationPage.h"
#include "app/FileAssociations.h"
#include "prefs/SchemeOptionsPage.h"
#include "app/PageSetupDialog.h"
#include "editor/Exporter.h"
#include "editor/Printing.h"
#include <QMimeData>
#include <QSpinBox>
#include <QPrintDialog>
#include <QPrinter>
#include "app/AboutDialog.h"
#include "app/WindowArranger.h"
#include "session/SessionManager.h"
#include "session/SessionStore.h"

#include "clips/ClipsPane.h"
#include "app/FileBrowserPane.h"
#include "app/FocusMode.h"
#include "guidance/Guidance.h"
#include "mcp/McpServer.h"
#include "mcp/McpTools.h"
#include "app/OpenFilesPane.h"
#include "prefs/KeyboardPage.h"
#include "prefs/PreferencesDialog.h"
#include "prefs/StylesPage.h"
#include "prefs/Registry.h"
#include "projects/Project.h"
#include "projects/ProjectsPane.h"
#include "clips/ClipSession.h"

#include "app/DocumentTabBar.h"

#include "editor/EditorChild.h"
#include "editor/SciUtil.h"
#include "editor/CharInfo.h"
#include "features/EncodingFixes.h"
#include "editor/CommandBar.h"
#include "help/HelpContext.h"
#include "help/HelpWindow.h"
#include "editor/EditorCommands.h"
#include "editor/MiniToolBar.h"
#include "app/SaveModifiedDialog.h"
#include "app/ToolbarDialog.h"
#include "diff/CompareDialog.h"
#include "tools/ToolDialogs.h"
#include "tools/ToolRunner.h"
#include "diff/DiffWindow.h"
#include "editor/EditorView.h"
#include "features/FileReplace.h"
#include "features/FindResultsPane.h"
#include "features/Follow.h"
#include "features/OverlaySession.h"
#include "features/QuickFindBar.h"
#include "features/Regex.h"
#include "projects/ProjectTemplate.h"
#include "features/JumpToDialog.h"
#include <QPainter>
#include "features/TagsPane.h"
#include "tools/ScriptsPane.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QTimer>
#include <QAction>
#include <QActionGroup>
#include <functional>
#include <QApplication>
#include <QWidgetAction>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDataStream>
#include <QStyleOption>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QPushButton>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMdiArea>
#include <QWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QScrollBar>
#include <QStyle>
#include <QToolBar>
#include <QToolTip>
#include <QSaveFile>
#include <QHelpEvent>
#include <QRegularExpression>
#include <QCheckBox>
#include <QToolButton>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

// ------------------------------------------------------------ Tools

OutputPane *MainWindow::outputPane()
{
    if (!m_output) {
        m_output = new OutputPane(this);
        MainWindowParts::placeDock(this, m_output, Qt::BottomDockWidgetArea, height() / 4);
        QAction *toggle = command(QStringLiteral("view.output"));
        connect(m_output, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_output->isVisible()); });
        connect(m_output->view(), &OutputView::errorActivated, this, &MainWindow::openOutputError);
    }
    return m_output;
}

void MainWindow::setToolStore(const Tools::Store &store)
{
    m_tools = store;
    QString error;
    if (!m_tools.save(Tools::Store::defaultPath(), &error))
        QMessageBox::warning(this, tr("Tools"), tr("The tools could not be saved: %1").arg(error));
    updateToolActions(true);
}

void MainWindow::updateToolActions(bool force)
{
    EditorChild *e = activeEditor();
    const QString scheme = e ? e->schemeName() : QString();
    const bool projectOpen = m_workspace && m_workspace->activeProject() != nullptr;
    const QString projectTemplate = projectOpen ? m_workspace->activeProject()->typeId : QString();
    const QString key = scheme + QLatin1Char('|') + QString::number(projectOpen) + QLatin1Char('|') + projectTemplate;
    if (!force && key == m_toolActionsKey)
        return;
    m_toolActionsKey = key;
    qDeleteAll(m_toolActions);
    m_toolActions.clear();
    QAction *before = command(QStringLiteral("tools.addTools"));
    const QList<Tools::Tool> list = m_tools.menuTools(scheme, projectOpen, projectTemplate);
    for (int i = 0; i < list.size(); ++i) {
        const Tools::Tool t = list.at(i);
        auto *a = new QAction(t.name, this);
        a->setObjectName(QStringLiteral("tools.user.%1").arg(i));
        a->setShortcut(t.shortcut);
        QString line = t.command;
        if (!t.params.isEmpty())
            line += QLatin1Char(' ') + t.params;
        a->setStatusTip(line);
        a->setToolTip(t.shortcut.isEmpty() ? QStringLiteral("%1\n%2").arg(t.name, line)
                                           : QStringLiteral("%1 (%2)\n%3")
                                                 .arg(t.name, t.shortcut.toString(QKeySequence::NativeText), line));
        connect(a, &QAction::triggered, this, [this, t] { runTool(t); });
        m_toolsMenu->insertAction(before, a);
        addAction(a);   // shortcuts work without opening the menu
        m_toolActions << a;
    }
    if (!m_toolActions.isEmpty()) {
        auto *sep = new QAction(this);
        sep->setSeparator(true);
        m_toolsMenu->insertAction(before, sep);
        m_toolActions << sep;
    }
}

void MainWindow::registerOptionPages()
{
    // The pages belong to the whole program but are built by a main
    // window: once per window, so they never refer to one that is gone.
    static QPointer<MainWindow> owner;
    if (owner == this)
        return;
    owner = this;
    // Pages that are not lists of options.
    const auto note = [](QWidget *parent, const QString &text) {
        auto *w = new QWidget(parent);
        auto *l = new QVBoxLayout(w);
        auto *label = new QLabel(text, w);
        label->setWordWrap(true);
        label->setTextFormat(Qt::RichText);
        l->addWidget(label);
        return std::pair{w, l};
    };
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("general.keyboard"),
                                            Prefs::KeyboardPage::customPage(m_keymap));
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("styles.edit"), Prefs::StylesPage::customPage());
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("styles.advanced"), Prefs::SchemeOptionsPage::customPage());
    // PN's lists on the Files pages.
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("files"),
        Prefs::pairListPage({QStringLiteral("prefs.fileTypes"), tr("File Types"),
                             tr("Which scheme a file gets, before the schemes' own extensions. Match: an extension "
                                "(.inc), a file name (SConstruct) or a wildcard (*.conf)."),
                             tr("Match"), tr("Scheme"), tr("&Match:"), tr("&Scheme:"), true, &FileAssoc::fileTypes,
                             &FileAssoc::setFileTypes, {},
                             {tr("file types"), tr("extension"), tr("association"), tr("language"), tr("scheme")}}));
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("files.newFiles"),
        Prefs::pairListPage({QStringLiteral("prefs.smartStart"), tr("SmartStart Phrases"), {},
                             tr("Starting Phrase"), tr("Scheme"), tr("Starting &phrase:"), tr("&Scheme:"), true,
                             &FileAssoc::smartStart, &FileAssoc::setSmartStart, &FileAssoc::defaultSmartStart,
                             {tr("smart start"), tr("phrase"), tr("shebang"), tr("detect language")}}));
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("files.alternate"),
        Prefs::pairListPage({QStringLiteral("prefs.alternateFiles"), tr("Alternate Files"),
                             tr("Edit > Switch Header/Source (Ctrl+Shift+H) opens the file "
                                "with the same name and an extension from the other list. Lists: extensions with "
                                "dots, separated by semicolons."),
                             tr("Files"), tr("Alternates"), tr("&Files:"), tr("&Alternates:"), false,
                             &FileAssoc::alternates, &FileAssoc::setAlternates, &FileAssoc::defaultAlternates,
                             {tr("header"), tr("source"), tr("switch"), tr("alternate")}}));
    // PN edits the tools on the Tools page itself; applied with OK.
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("tools"),
        {[this](QWidget *parent) -> QWidget * {
             EditorChild *e = activeEditor();
             auto *tools = new ToolsDialog(m_tools, e ? e->schemeName() : Tools::kGlobal,
                                           [this](const QKeySequence &k) { return shortcutUser(k); }, parent);
             tools->setObjectName(QStringLiteral("prefs.tools"));
             tools->embed();
             if (auto *dlg = qobject_cast<QDialog *>(parent->window()))
                 connect(dlg, &QDialog::accepted, this, [this, tools = QPointer<ToolsDialog>(tools)] {
                     if (tools && !(tools->store().groups == m_tools.groups))
                         setToolStore(tools->store());
                 });
             return tools;
         },
         [this] {
             return QList<Prefs::SearchEntry>{
                 {{}, QStringLiteral("tools.list"), tr("External tools"),
                  tr("edit tools add tools external tools compiler build run scheme tools")}};
         },
         {},
         {}});
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("tools.projectTools"),
        {[this, note](QWidget *parent) {
             auto [w, l] = note(parent, tr("Project tools appear in the Tools menu while a project is open: the "
                                           "tools for all projects, and those for projects of the active "
                                           "project's template (Project Properties > Template)."));
             auto *edit = new QPushButton(tr("&Edit Project Tools..."), w);
             edit->setObjectName(QStringLiteral("prefs.projectTools.edit"));
             edit->setToolTip(tr("Add, edit or remove project tools (PN: Tools > Project Tools)"));
             connect(edit, &QPushButton::clicked, this, [this] {
                 const Projects::Project *p = m_workspace ? m_workspace->activeProject() : nullptr;
                 toolsDialog(p && !p->typeId.isEmpty() ? Tools::projectGroup(p->typeId) : Tools::kAllProjects);
             });
             l->addWidget(edit, 0, Qt::AlignLeft);
             l->addStretch();
             return w;
         },
         [this] {
             return QList<Prefs::SearchEntry>{{{}, QStringLiteral("prefs.projectTools.edit"), tr("Edit Project Tools"),
                                               tr("project tools template build external tools")}};
         },
         {},
         {}});
    Prefs::PreferencesDialog::setCustomPage(QStringLiteral("integration"), IntegrationPage::customPage());
    Prefs::PreferencesDialog::setCustomPage(
        QStringLiteral("extensions"),
        {[note](QWidget *parent) {
             auto [w, l] = note(parent, tr("<p>PN-Qt has no extensions (PN's plugins and PyPN are not carried "
                                           "over).</p><p>Instead: tools with text filters (Tools > Add Tools), "
                                           "script hooks, and the built-in MCP server for AI assistants "
                                           "(Options > MCP Server).</p>"));
             l->addStretch();
             return w;
         },
         {},
         {},
         {}});
}

void MainWindow::optionsDialog(const QString &optionId)
{
    registerOptionPages();
    Prefs::PreferencesDialog dlg(this);
    if (!optionId.isEmpty() && !dlg.showOption(optionId))
        dlg.showPage(optionId);
    m_optionsDialog = &dlg;
    dlg.exec();
    m_optionsDialog = nullptr;
}

void MainWindow::checkAssociations(bool force)
{
    const QList<FileAssociations::Entry> list = FileAssociations::load();
    if (list.isEmpty() || (!force && !Prefs::flag(QStringLiteral("integration.checkOnStart"))))
        return;
    const QList<FileAssociations::Entry> missing = FileAssociations::conflicts(list);
    if (missing.isEmpty())
        return;
    // PN's IDD_FILEASSOC_INFO.
    QStringList names;
    for (const auto &e : missing)
        names << QStringLiteral(".") + e.extension;
    QMessageBox box(QMessageBox::Question, tr("PN-Qt File Associations"),
                    tr("PN-Qt is not the handler for these extensions:\n\n%1\n\n"
                       "Do you want to associate these extensions with PN-Qt now?")
                        .arg(names.join(QStringLiteral("  "))),
                    QMessageBox::Yes | QMessageBox::No, this);
    box.setObjectName(QStringLiteral("dialog.fileAssociations"));
    auto *dontAsk = new QCheckBox(tr("Do not &ask me again"), &box);
    box.setCheckBox(dontAsk);
    const int answer = box.exec();
    if (dontAsk->isChecked())
        Prefs::Registry::instance().setValue(QStringLiteral("integration.checkOnStart"), false);
    if (answer != QMessageBox::Yes)
        return;
    QString error;
    if (!FileAssociations::apply(list, &error))
        QMessageBox::warning(this, tr("PN-Qt File Associations"), error);
}

void MainWindow::toolsDialog(const QString &group)
{
    EditorChild *e = activeEditor();
    ToolsDialog dlg(m_tools, !group.isEmpty() ? group : e ? e->schemeName() : Tools::kGlobal,
                    [this](const QKeySequence &k) { return shortcutUser(k); }, this);
    if (dlg.exec() == QDialog::Accepted)
        setToolStore(dlg.store());
}

QString MainWindow::shortcutUser(const QKeySequence &seq) const
{
    for (QAction *a : m_commands)
        if (a->shortcuts().contains(seq))
            return Prefs::Keymap::displayName(a);
    return QString();
}

Tools::Context MainWindow::toolContext() const
{
    Tools::Context ctx;
    if (EditorChild *e = activeEditor()) {
        ctx.filePath = e->filePath();
        ctx.line = e->caretLine();
        ctx.column = e->caretColumn();
        ctx.word = Search::wordAtCaret(e->editor());
    }
    if (Projects::Project *p = m_workspace ? m_workspace->activeProject() : nullptr) {
        ctx.projectFile = p->fileName;
        ctx.projectName = p->name;
        const QString file = ctx.filePath;
        ctx.templateProperty = [p, file](bool fileProp, const QString &key, bool *known) -> QString {
            *known = false;
            const Projects::ProjectTemplate *t = Projects::templateById(p->typeId);
            if (!t)
                return {};
            if (!fileProp)
                return Projects::propertyValue(*p, *t, false, key, known);
            Projects::Node *n = file.isEmpty() ? nullptr : Projects::findFile(p, file);
            if (!n) {
                // Not in the project: the template's default.
                bool k = false;
                Projects::Node empty;
                const QString v = Projects::propertyValue(empty, *t, true, key, &k);
                *known = k;
                return v;
            }
            return Projects::propertyValue(*n, *t, true, key, known);
        };
    }
    if (m_workspace && !m_workspace->fileName.isEmpty()) {
        ctx.groupFile = m_workspace->fileName;
        ctx.groupName = m_workspace->name;
    }
    ctx.askParameters = [this](QString *out) {
        bool ok = false;
        *out = QInputDialog::getText(const_cast<MainWindow *>(this), tr("Tool Parameters"), tr("Parameters:"),
                                     QLineEdit::Normal, QString(), &ok);
        return ok;
    };
    return ctx;
}

int MainWindow::runningTools() const
{
    int n = 0;
    for (const QPointer<ToolRun> &r : m_runs)
        if (r && r->isRunning())
            ++n;
    return n;
}

ToolRun *MainWindow::runTool(const Tools::Tool &tool)
{
    EditorChild *e = activeEditor();
    // Save first, as the tool asks.
    if (tool.has(Tools::SaveAll) || tool.has(Tools::SaveProjectGroup)) {
        for (EditorChild *ed : editors())
            if (ed->isModified() && !ed->save())
                return nullptr;
    } else if (tool.has(Tools::SaveOne) && e && e->isModified() && !e->save()) {
        return nullptr;
    }
    ToolRun::Spec spec;
    QStringList unknown;
    if (!ToolRun::prepare(tool, toolContext(), &spec, &unknown))
        return nullptr;   // %? cancelled
    if (!unknown.isEmpty())
        statusBar()->showMessage(tr("Unknown constant: $(%1).").arg(unknown.first()), 8000);

    // Where the output goes.
    const bool filter = tool.has(Tools::IsTextFilter);
    OutputView *out = nullptr;
    if (tool.has(Tools::Capture) || filter) {
        if (filter || tool.has(Tools::GlobalOutput) || !e) {
            out = outputPane()->view();
            if (!filter) {
                outputPane()->show();
                outputPane()->raise();
            }
        } else {
            out = e->individualOutput(true);
            e->setIndividualOutputVisible(true);
        }
        if (tool.has(Tools::ClearOutput) && !filter)
            out->clear();
    }
    spec.output = out;

    // Standard input: the selection, or the whole document.
    sptr_t selStart = 0, selEnd = 0;
    QByteArray fingerprint;
    if (e) {
        ScintillaEditBase *sci = e->editor();
        selStart = sci->send(SCI_GETSELECTIONSTART);
        selEnd = sci->send(SCI_GETSELECTIONEND);
        if (selStart == selEnd) {
            selStart = 0;
            selEnd = sci->send(SCI_GETLENGTH);
        }
        if (tool.has(Tools::WantStdin) || filter) {
            const QByteArray text = EditorCommands::text(sci).mid(int(selStart), int(selEnd - selStart));
            if (tool.has(Tools::WantStdin))
                spec.input = text;
            fingerprint = FileSearch::fingerprint(EditorCommands::text(sci));
        }
    }

    auto *run = new ToolRun(spec, this);
    m_runs << run;
    QPointer<EditorChild> target = e;
    connect(run, &ToolRun::finished, this, [=](int exitCode, bool ok) {
        // PN: a tool may have changed the files.
        QTimer::singleShot(0, this, [this] { checkDiskChanges(); });
        if (filter && target) {
            ScintillaEditBase *sci = target->editor();
            if (!ok || exitCode != 0) {
                outputPane()->view()->appendInfo(QStringLiteral("> ")
                                                 + tr("%1 failed (exit code %2): the text was not changed")
                                                       .arg(tool.name)
                                                       .arg(exitCode));
                outputPane()->show();
            } else if (FileSearch::fingerprint(EditorCommands::text(sci)) != fingerprint) {
                outputPane()->view()->appendInfo(QStringLiteral("> ")
                                                 + tr("%1: the document changed while it ran; the result was not inserted")
                                                       .arg(tool.name));
                outputPane()->show();
            } else {
                const QByteArray result = run->standardOutput();
                sci->send(SCI_BEGINUNDOACTION);
                sci->send(SCI_SETTARGETRANGE, selStart, selEnd);
                sci->send(SCI_REPLACETARGET, result.size(), reinterpret_cast<sptr_t>(result.constData()));
                sci->send(SCI_ENDUNDOACTION);
                sci->send(SCI_SETSEL, selStart, selStart + result.size());
            }
        } else if (tool.has(Tools::IsFilter) && target && !target->isUntitled()) {
            // The tool changed the file: reload it (unless there are unsaved edits).
            QString error;
            if (target->isModified()) {
                if (out)
                    out->appendInfo(QStringLiteral("> ") + tr("%1 has unsaved changes and was not reloaded")
                                                               .arg(target->displayName()));
            } else if (!target->revert(&error) && out) {
                out->appendInfo(QStringLiteral("> ") + error);
            }
        }
        run->deleteLater();
        updateCommandStates();
    });
    run->start();
    updateCommandStates();
    return run;
}

void MainWindow::stopTools()
{
    for (const QPointer<ToolRun> &r : std::as_const(m_runs))
        if (r)
            r->stop();
}

void MainWindow::openOutputError(const Output::ErrorRef &ref)
{
    // Relative names: the tool's folder, then the active document's folder.
    QStringList candidates;
    if (QFileInfo(ref.file).isAbsolute()) {
        candidates << ref.file;
    } else {
        if (!ref.baseDir.isEmpty())
            candidates << QDir(ref.baseDir).filePath(ref.file);
        if (EditorChild *e = activeEditor(); e && !e->isUntitled())
            candidates << QFileInfo(e->filePath()).dir().filePath(ref.file);
        candidates << QDir::current().filePath(ref.file);
    }
    for (const QString &c : std::as_const(candidates)) {
        if (QFileInfo(c).isFile()) {
            const int col = std::max(0, ref.column - 1);
            openAt(QFileInfo(c).absoluteFilePath(), ref.line, col, ref.line, col);
            return;
        }
    }
    statusBar()->showMessage(tr("Could not locate %1. If the file exists, see help under \"Output\" to fix this.")
                                 .arg(ref.file),
                             10000);
}
