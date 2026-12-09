// Part of MainWindow (see MainWindow.h).
// The docking panes (clips, open files, file browser, scripts, tags), and
// what belongs to them: scripts, macros and tags.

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

namespace MainWindowParts {
void placeDock(QMainWindow *mw, QDockWidget *dock, Qt::DockWidgetArea area, int size)
{
    QDockWidget *buddy = nullptr;
    for (QDockWidget *d : mw->findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly))
        if (d != dock && !d->isFloating() && mw->dockWidgetArea(d) == area && d->isVisible())
            buddy = d;
    mw->addDockWidget(area, dock);
    // restoreDockWidget() also says true for panes the saved layout never
    // had; only trust it when the layout names this pane.
    QByteArray name;
    {
        QDataStream ds(&name, QIODevice::WriteOnly);
        ds << dock->objectName();   // length + UTF-16
    }
    const QByteArray state = mw->property("pnqtSavedState").toByteArray();
    if (state.contains(name.mid(4)) && mw->restoreDockWidget(dock))
        return;
    if (buddy)
        mw->tabifyDockWidget(buddy, dock);
    else
        mw->resizeDocks({dock}, {size}, area == Qt::BottomDockWidgetArea || area == Qt::TopDockWidgetArea
                                             ? Qt::Vertical : Qt::Horizontal);
}

void placePane(QMainWindow *mw, QDockWidget *dock)
{
    for (const MainWindow::Pane &p : MainWindow::panes())
        if (p.dock == dock->objectName()) {
            placeDock(mw, dock, p.area, p.size > 0 ? p.size : mw->height() / 4);
            return;
        }
    Q_ASSERT_X(false, "placePane", "a pane missing from MainWindow::panes()");
}
}   // namespace MainWindowParts

const QList<MainWindow::Pane> &MainWindow::panes()
{
    // (Lambdas in a member function: they may call the private getters.)
    static const QList<Pane> table{
        {QStringLiteral("dock.projects"), QStringLiteral("view.windows.project"), Qt::LeftDockWidgetArea, 260,
         [](MainWindow *w) -> QDockWidget * { return w->projectsPane(); }},
        {QStringLiteral("dock.textClips"), QStringLiteral("view.windows.textClips"), Qt::LeftDockWidgetArea, 260,
         [](MainWindow *w) -> QDockWidget * { return w->clipsPane(); }},
        {QStringLiteral("dock.findResults"), QStringLiteral("view.windows.findResults"), Qt::BottomDockWidgetArea, 0,
         [](MainWindow *w) -> QDockWidget * { return w->findResultsPane(); }},
        {QStringLiteral("dock.tags"), QStringLiteral("view.windows.tags"), Qt::LeftDockWidgetArea, 240,
         [](MainWindow *w) -> QDockWidget * { return w->tagsPane(); }},
        {QStringLiteral("dock.scripts"), QStringLiteral("view.windows.scripts"), Qt::RightDockWidgetArea, 240,
         [](MainWindow *w) -> QDockWidget * { return w->scriptsPane(); }},
        {QStringLiteral("dock.fileBrowser"), QStringLiteral("view.windows.fileBrowser"), Qt::LeftDockWidgetArea, 260,
         [](MainWindow *w) -> QDockWidget * { return w->fileBrowserPane(); }},
        {QStringLiteral("dock.openFiles"), QStringLiteral("view.windows.openFiles"), Qt::RightDockWidgetArea, 200,
         [](MainWindow *w) -> QDockWidget * { return w->openFilesPane(); }},
        {QStringLiteral("dock.output"), QStringLiteral("view.output"), Qt::BottomDockWidgetArea, 0,
         [](MainWindow *w) -> QDockWidget * { return w->outputPane(); }}};
    return table;
}

ClipsPane *MainWindow::clipsPane()
{
    if (!m_clips) {
        m_clips = new ClipsPane(this);
        MainWindowParts::placePane(this, m_clips);
        QAction *toggle = command(QStringLiteral("view.windows.textClips"));
        connect(m_clips, &QDockWidget::visibilityChanged, toggle, [this, toggle] { toggle->setChecked(m_clips->isVisible()); });
        connect(m_clips, &ClipsPane::clipActivated, this, [this](const TextClips::Clip &clip) {
            if (EditorChild *e = activeEditor()) {
                e->insertClip(clip);
                e->editor()->setFocus();
            } else {
                statusBar()->showMessage(tr("Open a document to insert a clip into"), 4000);
            }
        });
        if (EditorChild *e = activeEditor())
            m_clips->setScheme(e->schemeName());
    }
    return m_clips;
}

OpenFilesPane *MainWindow::openFilesPane()
{
    if (!m_openFiles) {
        m_openFiles = new OpenFilesPane(m_mdi, this);
        MainWindowParts::placePane(this, m_openFiles);
        QAction *toggle = command(QStringLiteral("view.windows.openFiles"));
        connect(m_openFiles, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_openFiles->isVisible()); });
        connect(m_openFiles, &OpenFilesPane::contextMenuRequested, this, [this](QMdiSubWindow *, const QPoint &pos) {
            updateCommandStates();
            m_tabMenu->exec(pos);
        });
    }
    return m_openFiles;
}

FileBrowserPane *MainWindow::fileBrowserPane()
{
    if (!m_fileBrowser) {
        m_fileBrowser = new FileBrowserPane(this);
        MainWindowParts::placePane(this, m_fileBrowser);
        QAction *toggle = command(QStringLiteral("view.windows.fileBrowser"));
        connect(m_fileBrowser, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_fileBrowser->isVisible()); });
        connect(m_fileBrowser, &FileBrowserPane::openRequested, this, &MainWindow::openFiles);
        connect(m_fileBrowser, &FileBrowserPane::followRequested, this, &MainWindow::openAndFollow);
        connect(m_fileBrowser, &FileBrowserPane::currentFileRequested, this, [this] {
            if (EditorChild *e = activeEditor(); e && !e->filePath().isEmpty())
                m_fileBrowser->reveal(e->filePath());
            else
                statusBar()->showMessage(tr("The active document has not been saved to a file yet"), 4000);
        });
    }
    return m_fileBrowser;
}

ScriptsPane *MainWindow::scriptsPane()
{
    if (!m_scriptsPane) {
        m_scriptsPane = new ScriptsPane(this);
        MainWindowParts::placePane(this, m_scriptsPane);
        QAction *toggle = command(QStringLiteral("view.windows.scripts"));
        connect(m_scriptsPane, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_scriptsPane->isVisible()); });
        connect(m_scriptsPane, &ScriptsPane::runRequested, this, &MainWindow::runScript);
        connect(m_scriptsPane, &ScriptsPane::editRequested, this, [this](const QString &path) { openFiles({path}); });
        connect(m_scriptsPane, &ScriptsPane::newScriptRequested, this, &MainWindow::newScript);
    }
    return m_scriptsPane;
}

bool MainWindow::isScriptRunning() const
{
    return m_scriptRunner && m_scriptRunner->isRunning();
}

void MainWindow::runScript(const Scripts::Script &script)
{
    EditorChild *e = activeEditor();
    if (script.kind == Scripts::Script::Kind::Macro) {
        QFile f(script.path);
        Scripts::Macro m;
        QString error;
        if (!f.open(QIODevice::ReadOnly) || !Scripts::fromJson(f.readAll(), &m, &error)) {
            QMessageBox::warning(this, tr("Run Script"), tr("Cannot read %1: %2").arg(script.path, error.isEmpty() ? f.errorString() : error));
            return;
        }
        runMacro(m);
        return;
    }
    if (!e && script.input != QLatin1String("none") && script.output != QLatin1String("new")
        && script.output != QLatin1String("output")) {
        statusBar()->showMessage(tr("Open a document to run \"%1\" on").arg(script.name), 4000);
        return;
    }
    if (!m_scriptRunner)
        m_scriptRunner = new Scripts::Runner(this);
    // Input: the selection (the whole document if nothing is selected).
    sptr_t from = 0, to = 0;
    QByteArray input;
    if (e) {
        ScintillaEditBase *sci = e->editor();
        from = sci->send(SCI_GETSELECTIONSTART);
        to = sci->send(SCI_GETSELECTIONEND);
        if (script.input == QLatin1String("document") || from == to) {
            from = 0;
            to = sci->send(SCI_GETLENGTH);
        }
        if (script.input != QLatin1String("none"))
            input = QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, from, to - from)), int(to - from));
    }
    const QByteArray before = e ? EditorCommands::text(e->editor()) : QByteArray();
    QString error;
    const QString dir = e && !e->isUntitled() ? QFileInfo(e->filePath()).absolutePath() : QDir::homePath();
    // One script at a time: said here, before the handler below is connected
    // (it would otherwise take the running script's result away).
    if (m_scriptRunner->isRunning()) {
        statusBar()->showMessage(tr("Cannot run \"%1\": %2").arg(script.name, tr("another script is still running")), 6000);
        return;
    }
    connect(m_scriptRunner, &Scripts::Runner::finished, this,
            [this, script, doc = QPointer<EditorChild>(e), from, to, before, input](int code, const QByteArray &out, const QByteArray &err) {
                m_scriptRunner->disconnect(this);
                if (!err.isEmpty() || code != 0) {
                    OutputView *view = outputPane()->view();
                    outputPane()->show();
                    view->appendInfo(tr("> %1").arg(script.name));
                    view->append(QString::fromUtf8(err));
                    if (code != 0)
                        view->appendInfo(tr("> Exit code: %1").arg(code));
                }
                if (code != 0) {
                    statusBar()->showMessage(tr("Script \"%1\" failed (exit code %2); the document is unchanged")
                                                 .arg(script.name).arg(code), 6000);
                    return;
                }
                QByteArray result = out;
                // `sort`, `tr` & co. add a final newline the selection did not have.
                if (!input.isEmpty() && !input.endsWith('\n') && result.endsWith('\n'))
                    result.chop(result.endsWith("\r\n") ? 2 : 1);
                const QString mode = script.output;
                if (mode == QLatin1String("none"))
                    return;
                if (mode == QLatin1String("output")) {
                    outputPane()->show();
                    outputPane()->view()->appendInfo(tr("> %1").arg(script.name));
                    outputPane()->view()->append(QString::fromUtf8(out));
                    return;
                }
                if (mode == QLatin1String("new")) {
                    EditorChild *n = newDocument(doc ? doc->schemeName() : QString());
                    SciUtil::setText(n->editor(), result);
                    return;
                }
                if (!doc) {
                    statusBar()->showMessage(tr("The document of script \"%1\" was closed").arg(script.name), 5000);
                    return;
                }
                ScintillaEditBase *sci = doc->editor();
                if (EditorCommands::text(sci) != before) {
                    statusBar()->showMessage(tr("The document changed while \"%1\" ran; its output was not applied")
                                                 .arg(script.name), 6000);
                    return;
                }
                // Keep the document's line endings.
                const int eolMode = int(sci->send(SCI_GETEOLMODE));
                const QByteArray eol = eolMode == SC_EOL_CRLF ? "\r\n" : eolMode == SC_EOL_CR ? "\r" : "\n";
                result.replace("\r\n", "\n");
                if (eol != "\n")
                    result.replace("\n", eol);
                sci->send(SCI_BEGINUNDOACTION);
                if (mode == QLatin1String("insert")) {
                    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
                    sci->send(SCI_INSERTTEXT, pos, reinterpret_cast<sptr_t>(result.constData()));
                    sci->send(SCI_GOTOPOS, pos + result.size());
                } else {
                    sci->send(SCI_SETTARGETRANGE, from, to);
                    sci->send(SCI_REPLACETARGET, result.size(), reinterpret_cast<sptr_t>(result.constData()));
                    sci->send(SCI_SETSEL, from, from + result.size());
                }
                sci->send(SCI_ENDUNDOACTION);
                statusBar()->showMessage(tr("Ran \"%1\"").arg(script.name), 3000);
            });
    if (!m_scriptRunner->start(script, input, dir, &error)) {
        m_scriptRunner->disconnect(this);
        statusBar()->showMessage(tr("Cannot run \"%1\": %2").arg(script.name, error), 6000);
    }
}

void MainWindow::runMacro(const Scripts::Macro &macro)
{
    if (m_recording) {
        statusBar()->showMessage(tr("Stop recording before running a macro"), 4000);
        return;
    }
    EditorChild *start = activeEditor();
    if (start)
        start->editor()->send(SCI_BEGINUNDOACTION);
    int skipped = 0;
    for (const Scripts::Step &s : macro.steps) {
        if (!s.command.isEmpty()) {
            QAction *a = command(s.command);
            if (a && a->isEnabled())
                a->trigger();
            else
                ++skipped;
            continue;
        }
        EditorChild *e = activeEditor();
        if (!e) {
            ++skipped;
            continue;
        }
        if (!Scripts::replayable(s.message)) {
            ++skipped;
            continue;
        }
        ScintillaEditBase *sci = e->editor();
        if (s.hasText) {
            const QByteArray text = s.text;
            const sptr_t w = s.message == SCI_ADDTEXT || s.message == SCI_APPENDTEXT ? text.size() : s.wParam;
            sci->send(s.message, w, reinterpret_cast<sptr_t>(text.constData()));
        } else {
            sci->send(s.message, s.wParam, s.lParam);
        }
    }
    if (start)
        start->editor()->send(SCI_ENDUNDOACTION);
    statusBar()->showMessage(skipped ? tr("Ran \"%1\" (%2 steps skipped: command unknown or disabled)").arg(macro.name).arg(skipped)
                                     : tr("Ran \"%1\"").arg(macro.name),
                             4000);
}

void MainWindow::recordInto(EditorChild *e)
{
    if (m_recordingEditor == e)
        return;
    if (m_recordingEditor) {
        m_recordingEditor->setRecording(false);
        m_recordingEditor->disconnect(this, nullptr);
        disconnect(m_recordingEditor, &EditorChild::macroRecorded, this, nullptr);
    }
    m_recordingEditor = e;
    if (!e)
        return;
    connect(e, &EditorChild::macroRecorded, this, [this](int message, qint64 w, qint64 l) {
        if (m_recording)
            Scripts::appendMessage(m_macro, message, w, l,
                                   Scripts::messageHasText(message) ? reinterpret_cast<const char *>(l) : nullptr);
    });
    e->setRecording(true);
}

void MainWindow::startRecording()
{
    if (m_recording)
        return;
    m_macro = {};
    m_recording = true;
    recordInto(activeEditor());
    updateRecordingState();
    statusBar()->showMessage(tr("Recording: type and use commands, then Tools > Stop Recording"), 5000);
}

void MainWindow::updateRecordingState()
{
    m_recLabel->setVisible(m_recording);
    updateCommandStates();
}

QString MainWindow::finishRecording(const QString &name)
{
    if (!m_recording)
        return {};
    m_recording = false;
    if (m_recordingEditor) {
        m_recordingEditor->setRecording(false);
        disconnect(m_recordingEditor, &EditorChild::macroRecorded, this, nullptr);
    }
    m_recordingEditor = nullptr;
    m_macro.name = name;
    const QString file = Scripts::safeFileName(name);
    const QString dir = Scripts::directory() + QStringLiteral("/Recorded");
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/') + file + QStringLiteral(".pnmacro");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(Scripts::toJson(m_macro)) < 0) {
        QMessageBox::warning(this, tr("Stop Recording"), tr("Cannot save %1: %2").arg(path, f.errorString()));
        updateRecordingState();
        return {};
    }
    f.close();
    statusBar()->showMessage(tr("Saved macro \"%1\" (%2 steps) in the Scripts pane").arg(name).arg(m_macro.steps.size()), 5000);
    m_macro = {};
    updateRecordingState();
    if (m_scriptsPane)
        m_scriptsPane->refresh();
    return path;
}

QString MainWindow::useAsScript(EditorChild *e, const QString &name)
{
    const QByteArray text = EditorCommands::text(e->editor());
    // The file's extension, or the scheme's; a #! line needs none.
    QString suffix = e->isUntitled() ? QString() : QFileInfo(e->filePath()).suffix();
    if (suffix.isEmpty() && !text.startsWith("#!") && e->scheme() && !e->scheme()->extensions.isEmpty())
        suffix = e->scheme()->extensions.first();
    QString file = Scripts::safeFileName(name);
    if (!suffix.isEmpty() && !file.endsWith(QLatin1Char('.') + suffix))
        file += QLatin1Char('.') + suffix;
    const QString path = Scripts::directory() + QLatin1Char('/') + file;
    if (QFileInfo::exists(path)
        && QMessageBox::question(this, tr("Use As Script"), tr("%1 exists. Replace it?").arg(QDir::toNativeSeparators(path)))
               != QMessageBox::Yes)
        return {};
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(text) < 0) {
        QMessageBox::warning(this, tr("Use As Script"), tr("Cannot save %1: %2").arg(path, f.errorString()));
        return {};
    }
    f.close();
    if (text.startsWith("#!"))
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
    QString why;
    QStringList args;
    if (Scripts::program(path, &args, &why).isEmpty())
        statusBar()->showMessage(tr("Saved as script, but: %1").arg(why), 8000);
    else
        statusBar()->showMessage(tr("Saved as script \"%1\" (Scripts pane, Tools > Scripts)").arg(name), 5000);
    if (m_scriptsPane)
        m_scriptsPane->refresh();
    return path;
}

void MainWindow::newScript()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, tr("New Script"),
                                         tr("File name (.py, .sh, .pl, .rb, .js, .lua; a subfolder/ makes a group):"),
                                         QLineEdit::Normal, QStringLiteral("my-filter.py"), &ok)
                       .trimmed();
    if (!ok || name.isEmpty())
        return;
    if (QFileInfo(name).suffix().isEmpty())
        name += QStringLiteral(".py");
    // A subfolder is fine, a way out of the scripts folder ("../") is not.
    const QString root = QDir(Scripts::directory()).absolutePath();
    const QString path = QDir::cleanPath(root + QLatin1Char('/') + name);
    if (!path.startsWith(root + QLatin1Char('/'))) {
        QMessageBox::warning(this, tr("New Script"),
                             tr("A script belongs into the scripts folder %1.").arg(QDir::toNativeSeparators(root)));
        return;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!QFileInfo::exists(path)) {
        const QString base = QFileInfo(path).completeBaseName();
        const QString ext = QFileInfo(path).suffix().toLower();
        QString body;
        const QString header = QStringLiteral("pnqt-name: %1\n%2 pnqt-input: selection\n%2 pnqt-output: replace\n");
        if (ext == QLatin1String("sh") || ext == QLatin1String("bash"))
            body = QStringLiteral("#!/bin/sh\n# ") + header.arg(base, QStringLiteral("#"))
                   + QStringLiteral("# The selection (or the document) is on stdin; stdout replaces it.\ntr '[:lower:]' '[:upper:]'\n");
        else if (ext == QLatin1String("py"))
            body = QStringLiteral("#!/usr/bin/env python3\n# ") + header.arg(base, QStringLiteral("#"))
                   + QStringLiteral("# The selection (or the document) is on stdin; stdout replaces it.\nimport sys\n\n"
                                    "text = sys.stdin.read()\nsys.stdout.write(text.upper())\n");
        else
            body = QStringLiteral("# ") + header.arg(base, QStringLiteral("#"));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(body.toUtf8());
            f.close();
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
        }
    }
    openFiles({path});
    if (m_scriptsPane)
        m_scriptsPane->refresh();
}

TagsPane *MainWindow::tagsPane()
{
    if (!m_tagsPane) {
        m_tagsPane = new TagsPane(this);
        MainWindowParts::placePane(this, m_tagsPane);
        QAction *toggle = command(QStringLiteral("view.windows.tags"));
        connect(m_tagsPane, &QDockWidget::visibilityChanged, toggle, [this, toggle](bool visible) {
            toggle->setChecked(m_tagsPane->isVisible());
            if (visible)
                showActiveTags();
        });
        connect(m_tagsPane, &TagsPane::tagActivated, this, [this](const Tags::Tag &t) {
            // All-files mode: the tag's own document.
            if (!t.file.isEmpty())
                for (EditorChild *e : editors())
                    if (e->filePath() == t.file) {
                        jumpToTag(e, t);
                        return;
                    }
            if (EditorChild *e = activeEditor())
                jumpToTag(e, t);
        });
        connect(m_tagsPane, &TagsPane::refreshRequested, this, [this] {
            Tags::resetCheck();
            m_tagsUnavailable = Tags::unavailableReason();
            updateCommandStates();
            if (EditorChild *e = activeEditor())
                refreshTags(e, true);
        });
        showActiveTags();
    }
    return m_tagsPane;
}

void MainWindow::showAllFileTags()
{
    // PN: every open saved file with its tags.
    QList<TagsPane::FileTags> files;
    for (EditorChild *e : editors()) {
        if (e->isUntitled())
            continue;
        files.append({QFileInfo(e->filePath()).fileName(), m_tagsManager->tags(e)});
    }
    m_tagsPane->setFiles(files);
}

void MainWindow::showActiveTags()
{
    if (!m_tagsPane)
        return;
    if (Prefs::flag(QStringLiteral("classic.tagsAllFiles"))) {
        if (!m_tagsPane->isVisible())
            return;
        showAllFileTags();
        for (EditorChild *e : editors())
            if (!e->isUntitled())
                refreshTags(e);
        return;
    }
    EditorChild *e = activeEditor();
    if (!e) {
        m_tagsPane->setMessage(tr("No document"));
        return;
    }
    if (!m_tagsPane->isVisible())
        return;
    if (m_tagsManager->hasTags(e))
        m_tagsPane->setTags(m_tagsManager->tags(e));
    else
        m_tagsPane->setTags({});
    refreshTags(e);
}

void MainWindow::refreshTags(EditorChild *e, bool force)
{
    if (!e)
        return;
    const QByteArray text = EditorCommands::text(e->editor());
    const size_t hash = qHash(text) ^ qHash(e->schemeName()) ^ qHash(e->filePath());
    if (!force && m_tagsSeen.value(e) == hash && (m_tagsManager->hasTags(e) || m_tagsManager->isRunning(e)))
        return;
    if (!m_tagsSeen.contains(e))
        connect(e, &QObject::destroyed, this, [this, e] { m_tagsSeen.remove(e); });
    m_tagsSeen[e] = hash;
    const Scheme *s = e->scheme();
    m_tagsManager->update(e, text, e->filePath(), s && !s->extensions.isEmpty() ? s->extensions.first() : QString());
}

QVector<Tags::Tag> MainWindow::currentTags(EditorChild *e)
{
    refreshTags(e);
    m_tagsManager->waitFor(e, 5000);
    return m_tagsManager->tags(e);
}

void MainWindow::jumpToTag(EditorChild *e, const Tags::Tag &tag)
{
    if (!e || tag.line <= 0)
        return;
    if (e->isMinimized())
        e->showNormal();
    m_mdi->setActiveSubWindow(e);
    ScintillaEditBase *sci = e->editor();
    const sptr_t line = tag.line - 1;
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, line);
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, line);
    const sptr_t end = sci->send(SCI_GETLINEENDPOSITION, line);
    // Select the name on its line (the caret goes to the line start otherwise).
    const QByteArray text(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, start, end - start)), int(end - start));
    const QByteArray name = tag.name.toUtf8();
    int at = -1;
    for (int from = 0; (at = text.indexOf(name, from)) >= 0; from = at + 1) {
        const auto isWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
        if ((at == 0 || !isWord(text[at - 1])) && (at + name.size() >= text.size() || !isWord(text[at + name.size()])))
            break;
    }
    // Put the line a few lines below the top, like PN.
    sci->send(SCI_SETFIRSTVISIBLELINE, std::max<sptr_t>(0, sci->send(SCI_VISIBLEFROMDOCLINE, line) - 3));
    if (at >= 0)
        sci->send(SCI_SETSEL, start + at, start + at + name.size());
    else
        sci->send(SCI_GOTOLINE, line);
    sci->setFocus();
}

void MainWindow::gotoDefinition(EditorChild *e)
{
    const QString word = Search::wordAtCaret(e->editor()).trimmed();
    if (word.isEmpty()) {
        statusBar()->showMessage(tr("Put the caret on a name first"), 4000);
        return;
    }
    // The active document first, then the other open documents.
    QList<std::pair<EditorChild *, Tags::Tag>> hits;
    QList<EditorChild *> docs{e};
    for (EditorChild *other : editors())
        if (other != e)
            docs << other;
    for (EditorChild *d : std::as_const(docs))
        refreshTags(d);
    for (EditorChild *d : std::as_const(docs)) {
        m_tagsManager->waitFor(d, 3000);
        for (const Tags::Tag &t : m_tagsManager->tags(d))
            if (t.name == word)
                hits.append({d, t});
    }
    if (hits.isEmpty()) {
        statusBar()->showMessage(m_tagsUnavailable.isEmpty()
                                     ? tr("No definition of \"%1\" in the open documents").arg(word)
                                     : tr("Tags %1").arg(m_tagsUnavailable),
                                 5000);
        return;
    }
    // Definitions before declarations (prototypes, extern variables).
    auto isDeclaration = [](const Tags::Tag &t) {
        return t.kind == QLatin1String("prototype") || t.kind == QLatin1String("externvar");
    };
    std::stable_partition(hits.begin(), hits.end(), [&](const auto &h) { return !isDeclaration(h.second); });
    const qsizetype definitions = std::count_if(hits.cbegin(), hits.cend(), [&](const auto &h) { return !isDeclaration(h.second); });
    if (hits.size() == 1 || definitions == 1) {
        jumpToTag(hits.first().first, hits.first().second);
        return;
    }
    // Several: pick one (PN shows a list at the caret).
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("menu.definitions"));
    for (const auto &[doc, t] : std::as_const(hits)) {
        const QString where = doc == e ? tr("line %1").arg(t.line) : tr("%1, line %2").arg(doc->displayName()).arg(t.line);
        QAction *a = menu.addAction(tr("%1 (%2) — %3").arg(Tags::qualifiedName(t) + t.signature, t.kind, where));
        connect(a, &QAction::triggered, this, [this, doc = QPointer<EditorChild>(doc), t = t] {
            if (doc)
                jumpToTag(doc, t);
        });
    }
    ScintillaEditBase *sci = e->editor();
    const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
    const QPoint at(int(sci->send(SCI_POINTXFROMPOSITION, 0, pos)),
                    int(sci->send(SCI_POINTYFROMPOSITION, 0, pos) + sci->send(SCI_TEXTHEIGHT, 0)));
    menu.exec(sci->mapToGlobal(at));
}

void MainWindow::jumpToDialog(EditorChild *e)
{
    const QVector<Tags::Tag> tags = currentTags(e);
    if (tags.isEmpty()) {
        statusBar()->showMessage(m_tagsUnavailable.isEmpty() ? tr("No tags in this document")
                                                             : tr("Tags %1").arg(m_tagsUnavailable),
                                 5000);
        return;
    }
    auto *dlg = new JumpToDialog(tags, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    connect(dlg, &QDialog::accepted, this, [this, dlg, doc = QPointer<EditorChild>(e)] {
        if (doc)
            jumpToTag(doc, dlg->selected());
    });
    dlg->open();
    dlg->filter()->setFocus();
}
