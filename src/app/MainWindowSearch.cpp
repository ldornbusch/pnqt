// Part of MainWindow (see MainWindow.h).
// Find and replace: the Find dialog, Find in Files, Replace in Files, the
// Find Results pane, quick find.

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
#include <QProgressDialog>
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

// ------------------------------------------------------------ Search

FindDialog *MainWindow::findDialog()
{
    if (!m_findDialog) {
        m_findDialog = new FindDialog(this);
        connect(m_findDialog, &FindDialog::findNextRequested, this, &MainWindow::dialogFindNext);
        connect(m_findDialog, &FindDialog::markAllRequested, this, &MainWindow::dialogMarkAll);
        connect(m_findDialog, &FindDialog::replaceRequested, this, &MainWindow::dialogReplace);
        connect(m_findDialog, &FindDialog::replaceAllRequested, this, &MainWindow::dialogReplaceAll);
        connect(m_findDialog, &FindDialog::findInFilesRequested, this, &MainWindow::dialogFindInFiles);
        connect(m_findDialog, &FindDialog::replaceInFilesRequested, this, &MainWindow::dialogReplaceInFiles);
    }
    return m_findDialog;
}

// PN's dock layout: Text Clips, Projects, Tags and File Browser tabbed on
// the left, Scripts and Open Files on the right, Output and Find Results
// tabbed at the bottom. A pane joins a visible one in its area as a tab;
// a saved position (restoreDockWidget) wins.
FindResultsPane *MainWindow::findResultsPane()
{
    // Created on first use (startup budget); placed where it was last time.
    if (!m_findResults) {
        m_findResults = new FindResultsPane(this);
        MainWindowParts::placePane(this, m_findResults);
        QAction *toggle = command(QStringLiteral("view.windows.findResults"));
        connect(m_findResults, &QDockWidget::visibilityChanged, toggle, [this, toggle] {
            toggle->setChecked(m_findResults->isVisible());
        });
        connect(m_findResults, &FindResultsPane::openRequested, this, &MainWindow::openAt);
        connect(m_findResults, &FindResultsPane::compareRequested, this, &MainWindow::compareFiles);
        connect(m_findResults, &FindResultsPane::replaceSelectedRequested, this, [this] { replaceSelected(true); });
        connect(m_findResults->searcher(), &FileSearch::Searcher::finished, this, [this](const FileSearch::Summary &s) {
            // Replace All without preview: the preview is complete, apply all of it.
            if (m_replaceWithoutPreview && m_findResults->isPreview() && !s.cancelled)
                replaceSelected(false);   // already confirmed in the dialog
            m_replaceWithoutPreview = false;
        });
        connect(m_findResults, &FindResultsPane::message, this, [this](const QString &text) {
            statusBar()->showMessage(text, kStatusError);
        });
    }
    return m_findResults;
}

bool MainWindow::fileSearchRequest(FileSearch::Request &r)
{
    FindDialog *d = findDialog();
    const Search::Options o = d->options();
    r.findText = o.findText;
    r.matchCase = o.matchCase;
    r.wholeWord = o.wholeWord;
    r.regex = o.regex;
    r.backslashes = o.backslashes;
    r.subfolders = d->subfolders();
    r.includeHidden = d->includeHidden();
    r.masks = d->fileTypes();

    EditorChild *e = activeEditor();
    switch (d->where()) {
    case FindDialog::Where::CurrentFile:
        if (!e) {
            d->setStatus(tr("There is no current file"), true);
            return false;
        }
        r.files << (e->isUntitled() ? e->displayName() : e->filePath());
        r.masks.clear();
        break;
    case FindDialog::Where::CurrentFolder: {
        const QString dir = e && !e->isUntitled() ? QFileInfo(e->filePath()).absolutePath()
                                                  : (m_lastDir.isEmpty() ? QDir::currentPath() : m_lastDir);
        r.folders << dir;
        break;
    }
    case FindDialog::Where::CurrentProject: {
        Projects::Project *p = m_workspace->activeProject();
        if (!p) {
            d->setStatus(tr("There is no active project: open one with File > Open Project(s)"), true);
            return false;
        }
        r.files = Projects::allFiles(p);
        if (r.files.isEmpty()) {
            d->setStatus(tr("The project %1 has no files").arg(p->name), true);
            return false;
        }
        break;
    }
    case FindDialog::Where::OpenFiles:
        for (EditorChild *ed : editors())
            r.files << (ed->isUntitled() ? ed->displayName() : ed->filePath());
        r.masks.clear();
        break;
    case FindDialog::Where::Path: {
        const QFileInfo fi(d->wherePath());
        if (d->wherePath().isEmpty() || !fi.exists()) {
            d->setStatus(tr("The folder \"%1\" does not exist").arg(QDir::toNativeSeparators(d->wherePath())), true);
            return false;
        }
        if (fi.isDir())
            r.folders << fi.absoluteFilePath();
        else
            r.files << fi.absoluteFilePath();
        break;
    }
    }
    if (const QString error = FileSearch::validate(r); !error.isEmpty()) {
        d->setStatus(error, true);
        return false;
    }
    // Open documents are searched as they are in the editor, saved or not.
    for (EditorChild *ed : editors())
        r.openDocuments.insert(ed->isUntitled() ? ed->displayName() : ed->filePath(),
                               EditorCommands::text(ed->editor()));
    return true;
}

void MainWindow::dialogFindInFiles()
{
    FileSearch::Request r;
    if (!fileSearchRequest(r))
        return;
    findDialog()->hide();   // PN: the results go to the Find Results pane
    findResultsPane()->start(r);
}

void MainWindow::dialogReplaceInFiles(bool withoutPreview)
{
    FindDialog *d = findDialog();
    FileSearch::Request r;
    if (!fileSearchRequest(r))
        return;
    r.replaceText = d->options().replaceText;
    r.preview = true;
    m_replaceBackups = d->backups();
    if (withoutPreview) {
        const auto answer = QMessageBox::question(
            d, tr("Replace in Files"),
            tr("Replace every match of \"%1\" with \"%2\" without a preview?\n\n"
               "Open documents are changed in the editor; other files are written to disk. "
               "Search > Undo Replace in Files can restore them.")
                .arg(r.findText, r.replaceText));
        if (answer != QMessageBox::Yes)
            return;
    }
    m_replaceWithoutPreview = withoutPreview;
    d->hide();
    findResultsPane()->start(r);
}

ScintillaEditBase *MainWindow::openDocumentEditor(const QString &file) const
{
    if (EditorChild *e = findEditor(file))
        return e->editor();
    for (EditorChild *e : editors())
        if (e->isUntitled() && e->displayName() == file)
            return e->editor();
    return nullptr;
}

void MainWindow::recordReplaceInFiles(const FileReplace::Batch &batch)
{
    if (!batch.isEmpty())
        m_lastReplace = batch;
    updateCommandStates();
}

void MainWindow::replaceSelected(bool confirm)
{
    FindResultsPane *pane = findResultsPane();
    FileReplace::Options opt;
    opt.backups = m_replaceBackups;
    opt.openDocument = [this](const QString &file) { return openDocumentEditor(file); };
    const QVector<FileReplace::Selection> selections = pane->previewModel()->selections();
    if (confirm) {
        int changes = 0, disk = 0, open = 0;
        for (const FileReplace::Selection &sel : selections) {
            changes += int(sel.changes.size());
            (opt.openDocument(sel.file) ? open : disk) += 1;
        }
        QString where;
        if (disk > 0)
            where += QLatin1Char('\n') + (disk == 1 ? tr("1 file will be written to disk.")
                                                     : tr("%1 files will be written to disk.").arg(disk));
        if (open > 0)
            where += QLatin1Char('\n') + (open == 1 ? tr("1 open document will be changed in the editor (not saved).")
                                                     : tr("%1 open documents will be changed in the editor (not saved).").arg(open));
        const QString what = (changes == 1 ? tr("Replace 1 change") : tr("Replace %1 changes").arg(changes))
                             + QLatin1Char(' ')
                             + (selections.size() == 1 ? tr("in 1 file?") : tr("in %1 files?").arg(selections.size()));
        const auto answer = QMessageBox::question(this, tr("Replace in Files"),
                                                  what + QLatin1Char('\n') + where + QLatin1Char('\n') + QLatin1Char('\n')
                                                      + tr("Search > Undo Replace in Files can restore them."));
        if (answer != QMessageBox::Yes)
            return;
    }
    // Many files take a while: a progress window with Cancel after half a
    // second. What is replaced when Cancel is pressed stays (and can be undone).
    QProgressDialog progress(tr("Replacing in files..."), tr("Cancel"), 0, int(selections.size()), this);
    progress.setObjectName(QStringLiteral("dialog.replaceProgress"));
    progress.setWindowTitle(tr("Replace in Files"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(500);
    opt.progress = [&progress](int done, int) {
        progress.setValue(done);   // also lets the window repaint and take the Cancel click
        return !progress.wasCanceled();
    };
    const FileReplace::Outcome o = FileReplace::apply(pane->previewRequest(), selections, opt);
    progress.reset();
    if (!o.batch.isEmpty())
        m_lastReplace = o.batch;
    QString text = (o.cancelled ? tr("Cancelled.") + QLatin1Char(' ') : QString()) + (o.replaced == 1 ? tr("Replaced 1 match") : tr("Replaced %1 matches").arg(o.replaced))
                   + QLatin1Char(' ') + (o.files == 1 ? tr("in 1 file.") : tr("in %1 files.").arg(o.files));
    if (o.openDocuments > 0)
        text += QLatin1Char(' ')
                + (o.openDocuments == 1 ? tr("1 open document was changed in the editor; save it to keep the change.")
                                        : tr("%1 open documents were changed in the editor; save them to keep the changes.")
                                              .arg(o.openDocuments));
    if (!o.skipped.isEmpty())
        text += QLatin1Char(' ') + tr("Skipped: %1 (hover for details).").arg(o.skipped.size());
    pane->showReplaceOutcome(text, o.skipped);
    statusBar()->showMessage(text, kStatusError);
    updateCommandStates();
}

void MainWindow::undoReplaceInFiles()
{
    const FileReplace::UndoOutcome u = FileReplace::undo(m_lastReplace);
    m_lastReplace = {};
    QString text = u.restored == 1 ? tr("Undo Replace in Files: 1 file restored.")
                                   : tr("Undo Replace in Files: %1 files restored.").arg(u.restored);
    if (!u.skipped.isEmpty())
        text += QLatin1Char(' ') + tr("Not restored because they changed since: %1 (hover for details).").arg(u.skipped.size());
    findResultsPane()->showReplaceOutcome(text, u.skipped);
    statusBar()->showMessage(text, kStatusError);
    updateCommandStates();
}

void MainWindow::openAt(const QString &file, int line, int column, int endLine, int endColumn)
{
    EditorChild *e = findEditor(file);
    if (!e)
        for (EditorChild *ed : editors())
            if (ed->isUntitled() && ed->displayName() == file)
                e = ed;
    if (!e) {
        openFiles({file});
        e = findEditor(file);
    }
    if (!e)
        return;
    m_mdi->setActiveSubWindow(e);
    ScintillaEditBase *sci = e->editor();
    // Columns are UTF-16 units of the line (QString), Scintilla positions bytes.
    auto position = [sci](int line1, int col) {
        const sptr_t index = std::max(0, line1 - 1);
        const sptr_t lineStart = sci->send(SCI_POSITIONFROMLINE, index);
        if (lineStart < 0)
            return sci->send(SCI_GETLENGTH);
        return std::min(sci->send(SCI_GETLINEENDPOSITION, index),
                        sci->send(SCI_POSITIONRELATIVECODEUNITS, lineStart, col));
    };
    const sptr_t lineIndex = std::max(0, line - 1);
    const sptr_t start = position(line, column);
    // A match that ends with a line break ends at the start of the next line.
    const sptr_t end = endColumn == 0 && endLine > line ? sci->send(SCI_POSITIONFROMLINE, endLine - 1) < 0
                                                              ? sci->send(SCI_GETLENGTH)
                                                              : sci->send(SCI_POSITIONFROMLINE, endLine - 1)
                                                        : position(endLine, endColumn);
    sci->send(SCI_ENSUREVISIBLEENFORCEPOLICY, lineIndex);
    sci->send(SCI_SETSEL, start, end);
    sci->send(SCI_SCROLLCARET);
    sci->setFocus();
}

void MainWindow::showFind(FindDialog::Mode mode)
{
    EditorChild *e = activeEditor();
    QString text;
    bool multiLine = false;
    if (e) {
        ScintillaEditBase *sci = e->editor();
        const sptr_t s = sci->send(SCI_GETSELECTIONSTART), end = sci->send(SCI_GETSELECTIONEND);
        multiLine = sci->send(SCI_LINEFROMPOSITION, s) != sci->send(SCI_LINEFROMPOSITION, end);
        if (!multiLine)
            text = Search::wordAtCaret(sci);
    }
    findDialog()->setProjectAvailable(m_workspace->activeProject() != nullptr,
                                      tr("No active project: open one with File > Open Project(s)"));
    findDialog()->showMode(mode, text, multiLine);
}

QList<EditorChild *> MainWindow::scopeEditors(FindDialog::Scope scope) const
{
    if (scope == FindDialog::Scope::AllDocuments)
        return editors();
    if (scope == FindDialog::Scope::CurrentProject)
        return projectEditors();
    if (EditorChild *e = activeEditor())
        return {e};
    return {};
}

Search::Result MainWindow::find(const Search::Options &opt, bool allDocuments)
{
    EditorChild *start = activeEditor();
    if (!start)
        return Search::Result::NotFound;
    if (!allDocuments)
        return Search::findNext(start->editor(), opt);
    if (m_lastSearchProject && !projectEditors().contains(start)) {
        // Not in the project: the project's documents from their start.
        for (EditorChild *e : projectEditors()) {
            ScintillaEditBase *sci = e->editor();
            const sptr_t from = opt.searchUp ? sci->send(SCI_GETLENGTH) : 0;
            sci->send(SCI_SETSEL, from, from);
            Search::Options noWrap = opt;
            noWrap.wrap = false;
            if (Search::findNext(sci, noWrap) == Search::Result::Found) {
                m_mdi->setActiveSubWindow(e);
                return Search::Result::Found;
            }
        }
        return Search::Result::NotFound;
    }

    // All open documents: the rest of this one, then the others in window
    // order, then wrap around to the start of this one.
    Search::Options noWrap = opt;
    noWrap.wrap = false;
    Search::Result r = Search::findNext(start->editor(), noWrap);
    if (r != Search::Result::NotFound)
        return r;
    QList<EditorChild *> list = m_lastSearchProject ? projectEditors() : editors();
    int i = int(list.indexOf(start));
    const int n = int(list.size());
    for (int step = 1; step < n; ++step) {
        EditorChild *e = list[(((opt.searchUp ? i - step : i + step) % n) + n) % n];
        ScintillaEditBase *sci = e->editor();
        const sptr_t from = opt.searchUp ? sci->send(SCI_GETLENGTH) : 0;
        sci->send(SCI_SETSEL, from, from);
        if (Search::findNext(sci, noWrap) == Search::Result::Found) {
            m_mdi->setActiveSubWindow(e);
            return Search::Result::FoundAfterWrap;
        }
    }
    r = Search::findNext(start->editor(), opt);
    return r == Search::Result::Found ? Search::Result::FoundAfterWrap : r;
}

void MainWindow::reportFind(Search::Result r, const QString &text)
{
    QString msg;
    bool error = false;
    switch (r) {
    case Search::Result::Found:
        break;
    case Search::Result::FoundAfterWrap:
        msg = tr("Passed the end of the document");
        break;
    case Search::Result::NotFound:
        msg = tr("Cannot find \"%1\"").arg(text);
        error = true;
        QApplication::beep();
        break;
    case Search::Result::BadPattern:
        msg = tr("Invalid regular expression \"%1\": %2").arg(text, Regex::errorText(Regex::compile(text, true, false)));
        error = true;
        break;
    }
    if (msg.isEmpty())
        statusBar()->clearMessage();
    else
        statusBar()->showMessage(msg, kStatusNote);
    if (m_findDialog && m_findDialog->isVisible())
        m_findDialog->setStatus(msg, error);
    if (r == Search::Result::NotFound && Prefs::flag(QStringLiteral("classic.findMessageBox"))) {
        QWidget *parent = m_findDialog && m_findDialog->isVisible() ? static_cast<QWidget *>(m_findDialog) : this;
        QMessageBox box(QMessageBox::Information, tr("Programmer's Notepad"),
                        tr("The specified text '%1' was not found.").arg(text), QMessageBox::Ok, parent);
        box.setObjectName(QStringLiteral("dialog.findNotFound"));
        box.exec();
    }
}

void MainWindow::findNextWith(const Search::Options &opt)
{
    m_lastSearch = opt;
    m_lastSearchAllDocs = false;
    m_lastSearchProject = false;
    reportFind(find(opt, false), opt.findText);
}

void MainWindow::dialogFindNext()
{
    m_lastSearch = m_findDialog->options();
    m_lastSearchProject = m_findDialog->scope() == FindDialog::Scope::CurrentProject;
    m_lastSearchAllDocs = m_findDialog->scope() == FindDialog::Scope::AllDocuments || m_lastSearchProject;
    reportFind(find(m_lastSearch, m_lastSearchAllDocs), m_lastSearch.findText);
}

void MainWindow::dialogMarkAll()
{
    const Search::Options opt = m_findDialog->options();
    const QList<EditorChild *> targets = scopeEditors(m_findDialog->scope());
    int total = 0;
    for (EditorChild *e : targets) {
        const int n = Search::markAll(e->editor(), opt);
        if (n < 0) {
            reportFind(Search::Result::BadPattern, opt.findText);
            return;
        }
        total += n;
    }
    const QString msg = tr("Marked %n occurrence(s)", nullptr, total);
    statusBar()->showMessage(msg, kStatusNote);
    m_findDialog->setStatus(msg, total == 0);
}

void MainWindow::dialogReplace()
{
    EditorChild *e = activeEditor();
    if (!e)
        return;
    m_lastSearch = m_findDialog->options();
    m_lastSearchAllDocs = false;
    reportFind(Search::replace(e->editor(), m_lastSearch), m_lastSearch.findText);
}

void MainWindow::dialogReplaceAll()
{
    const Search::Options opt = m_findDialog->options();
    const QList<EditorChild *> targets = scopeEditors(m_findDialog->scope());
    int total = 0, docs = 0;
    for (EditorChild *e : targets) {
        if (e->isReadOnly())
            continue;
        const int n = Search::replaceAll(e->editor(), opt);
        if (n < 0) {
            reportFind(Search::Result::BadPattern, opt.findText);
            return;
        }
        total += n;
        docs += n > 0;
    }
    const QString msg = targets.size() > 1
                            ? tr("Replaced %n occurrence(s)", nullptr, total) + tr(" in %n document(s)", nullptr, docs)
                            : tr("Replaced %n occurrence(s)", nullptr, total);
    statusBar()->showMessage(msg, kStatusNote);
    m_findDialog->setStatus(msg, total == 0);
}

void MainWindow::findAgain(bool backwards)
{
    if (m_lastSearch.findText.isEmpty()) {
        showFind(FindDialog::Mode::Find);
        return;
    }
    Search::Options opt = m_lastSearch;
    if (backwards)
        opt.searchUp = !opt.searchUp;
    reportFind(find(opt, m_lastSearchAllDocs), opt.findText);
}

void MainWindow::findCurrentWord(bool backwards)
{
    EditorChild *e = activeEditor();
    if (!e)
        return;
    ScintillaEditBase *sci = e->editor();
    const QString word = Search::wordAtCaret(sci);
    if (word.isEmpty())
        return;
    if (sci->send(SCI_GETSELECTIONEMPTY)) {   // search from the word, not from inside it
        const sptr_t pos = sci->send(SCI_GETCURRENTPOS);
        sci->send(SCI_SETSEL, sci->send(SCI_WORDSTARTPOSITION, pos, 1), sci->send(SCI_WORDENDPOSITION, pos, 1));
    }
    m_lastSearch.findText = word;
    m_lastSearch.regex = false;
    m_lastSearch.backslashes = false;
    m_lastSearch.searchUp = false;
    m_lastSearchAllDocs = false;
    Search::Options opt = m_lastSearch;
    opt.searchUp = backwards;
    reportFind(find(opt, false), word);
}

void MainWindow::quickFind(bool backwards, bool incremental)
{
    EditorChild *e = activeEditor();
    if (!e)
        return;
    ScintillaEditBase *sci = e->editor();
    Search::Options opt;
    opt.findText = m_quickFind->text();
    opt.matchCase = m_quickFind->matchCase();
    opt.wholeWord = m_quickFind->wholeWord();
    opt.searchUp = backwards;
    if (opt.findText.isEmpty()) {
        m_quickFind->setNotFound(false);
        return;
    }
    if (incremental) {   // grow the current match as the user types
        const sptr_t s = sci->send(SCI_GETSELECTIONSTART);
        sci->send(SCI_SETSEL, s, s);
    }
    const Search::Result r = Search::findNext(sci, opt);
    m_quickFind->setNotFound(r == Search::Result::NotFound);
    // PN: the note in the bar itself (and the status bar).
    m_quickFind->setMessage(r == Search::Result::FoundAfterWrap ? tr("Passed the end of the document")
                            : r == Search::Result::NotFound    ? tr("Not found")
                                                               : QString());
    if (r == Search::Result::FoundAfterWrap)
        statusBar()->showMessage(tr("Passed the end of the document"), kStatusBrief);
    m_lastSearch = opt;
    m_lastSearch.searchUp = false;
    m_lastSearchAllDocs = false;
}

void MainWindow::toolbarFind()
{
    const QString text = m_findCombo->currentText();
    if (text.isEmpty() || !activeEditor())
        return;
    const int existing = m_findCombo->findText(text);
    if (existing != 0) {
        if (existing > 0)
            m_findCombo->removeItem(existing);
        m_findCombo->insertItem(0, text);
        m_findCombo->setCurrentIndex(0);
    }
    Search::Options opt = m_findDialog ? m_findDialog->options() : m_lastSearch;
    opt.findText = text;
    opt.searchUp = false;
    m_lastSearch = opt;
    m_lastSearchAllDocs = false;
    reportFind(find(opt, false), text);
}
