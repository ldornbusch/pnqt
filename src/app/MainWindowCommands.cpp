// Part of MainWindow (see MainWindow.h).
// The command table: every command with its id, text, shortcut and action,
// the menus and toolbars built from it, and the menus that change.

#include "app/MainWindow.h"
#include "app/CommandText.h"
#include "app/Icons.h"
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

namespace {

const char kProjectUrl[] = "https://github.com/ldornbusch/pnqt";
const char kOriginalPnUrl[] = "https://github.com/simonsteele/pn";

QKeySequence keys(int k) { return QKeySequence(k); }

// Navigate Backward / Forward: an arrow leaving a place (the dot). Drawn
// here: the theme's plain arrows are already Copy Change to Left / Right.
QIcon navIcon(bool forward)
{
    QIcon icon;
    for (int size : {16, 22, 24, 32, 48, 64}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        if (forward) {
            p.translate(size, 0);
            p.scale(-1, 1);
        }
        p.scale(size, size);
        const QColor blue(0x3d, 0x8b, 0xdb);   // reads on light and dark toolbars
        p.setPen(QPen(blue, 0.14, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(0.16, 0.5), QPointF(0.62, 0.5));
        p.drawPolyline(QPolygonF{QPointF(0.40, 0.24), QPointF(0.14, 0.5), QPointF(0.40, 0.76)});
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        p.drawEllipse(QPointF(0.84, 0.5), 0.11, 0.11);
        icon.addPixmap(pm);
    }
    return icon;
}

} // namespace

// ------------------------------------------------------------ Command table

QAction *MainWindow::cmd(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts, Fn fn)
{
    Q_ASSERT(!m_commands.contains(id));
    auto *a = new QAction(text, this);
    a->setObjectName(id);
    a->setShortcuts(shortcuts);
    if (fn)
        connect(a, &QAction::triggered, this, [this, id, fn = std::move(fn)] {
            // Record Script: the command id goes into the macro; the editing
            // it does itself is not recorded (it happens again on replay).
            const bool record = m_recording && !id.startsWith(QLatin1String("tools.recordScript"))
                                && id != QLatin1String("tools.stopRecording");
            if (!record) {
                fn();
                return;
            }
            Scripts::Step step;
            step.command = id;
            m_macro.steps << step;
            QPointer<EditorChild> e = m_recordingEditor;
            if (e)
                e->setRecording(false);
            fn();
            if (e && m_recording)
                e->setRecording(true);
        });
    addAction(a);   // shortcuts work even when the action is in no visible menu
    m_commands.insert(id, a);
    return a;
}

QAction *MainWindow::docCmd(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts,
                            EditorFn fn)
{
    QAction *a = cmd(id, text, shortcuts, [this, fn = std::move(fn)] {
        if (EditorChild *e = activeEditor())
            fn(e);
    });
    m_docActions << a;
    return a;
}

QAction *MainWindow::sciCmd(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts,
                            SciFn fn)
{
    return docCmd(id, text, shortcuts, [fn = std::move(fn)](EditorChild *e) { fn(e->editor()); });
}

QAction *MainWindow::sciMsg(const QString &id, const QString &text, const QList<QKeySequence> &shortcuts,
                            unsigned msg)
{
    return sciCmd(id, text, shortcuts, [msg](ScintillaEditBase *sci) { sci->send(msg); });
}

QAction *MainWindow::checkable(QAction *a)
{
    a->setCheckable(true);
    return a;
}

void MainWindow::createCommands()
{
    using K = QList<QKeySequence>;
    const int C = Qt::CTRL, S = Qt::SHIFT, A = Qt::ALT;

    // ---- File
    cmd(QStringLiteral("file.new"), tr("&Default"), K{keys(C | Qt::Key_N)}, [this] { newDocument(); })
        ->setIcon(Icons::themed("document-new", QStyle::SP_FileIcon));
    cmd(QStringLiteral("file.new.project"), tr("&Project"), {}, [this] { newProjectDialog(); })
        ->setProperty("pnqtDescription", tr("Create a new project"));
    cmd(QStringLiteral("file.new.projectGroup"), tr("Project &Group"), {}, [this] { newProjectGroup(); })
        ->setProperty("pnqtDescription", tr("Start a new, empty project group"));
    cmd(QStringLiteral("file.open"), tr("&Open..."), K{keys(C | Qt::Key_O)}, [this] { openDialog(); })
        ->setIcon(Icons::themed("document-open", QStyle::SP_DialogOpenButton));
    cmd(QStringLiteral("file.openProject"), tr("Open Pro&ject(s)..."), {}, [this] { openProjectDialog(false); })
        ->setProperty("pnqtDescription", tr("Open projects or a project group"));
    cmd(QStringLiteral("file.openWorkspace"), tr("Open Wor&kspace..."), {}, [this] { openProjectDialog(true); })
        ->setProperty("pnqtDescription", tr("Open a project group (.ppg), replacing the current one"));
    docCmd(QStringLiteral("file.revert"), tr("Re&vert"), {}, [this](EditorChild *e) { revert(e); })
        ->setIcon(Icons::themed("document-revert"));
    // In a Diff window, Save saves its changed side (diff.save).
    QAction *save = cmd(QStringLiteral("file.save"), tr("&Save"), K{keys(C | Qt::Key_S)}, [this] {
        if (activeDiff())
            command(QStringLiteral("diff.save"))->trigger();
        else if (EditorChild *e = activeEditor())
            e->save();
    });
    save->setIcon(Icons::themed("document-save", QStyle::SP_DialogSaveButton));
    m_docActions << save;
    docCmd(QStringLiteral("file.saveAs"), tr("Save &As..."), {}, [](EditorChild *e) { e->saveAs(); })
        ->setIcon(Icons::themed("document-save-as"));
    docCmd(QStringLiteral("file.saveAll"), tr("Save A&ll"), K{keys(C | S | Qt::Key_S)}, [this](EditorChild *) { saveAll(); })
        ->setIcon(Icons::themed("document-save-all", QStyle::SP_DialogSaveAllButton));
    cmd(QStringLiteral("file.saveWorkspaceAs"), tr("Save &Workspace As..."), {}, [this] { saveWorkspaceAs(); })
        ->setProperty("pnqtDescription", tr("Save the open projects as a project group (.ppg)"));

    m_encodingGroup = new QActionGroup(this);
    const struct {
        const char *id;
        QString text;
        TextFile::Encoding enc;
    } encodings[] = {
        // The ids keep PN's names: "utf8" is the one with a BOM.
        {"file.encoding.utf8NoMark", tr("UTF-8"), TextFile::Encoding::Utf8},
        {"file.encoding.utf8", tr("UTF-8 with BOM"), TextFile::Encoding::Utf8Bom},
        {"file.encoding.utf16le", tr("UTF-16 Little Endian"), TextFile::Encoding::Utf16LE},
        {"file.encoding.utf16be", tr("UTF-16 Big Endian"), TextFile::Encoding::Utf16BE},
        {"file.encoding.ansi", tr("ANSI"), TextFile::Encoding::Ansi},
    };
    for (const auto &enc : encodings) {
        const TextFile::Encoding value = enc.enc;
        QAction *a = checkable(docCmd(QString::fromLatin1(enc.id), enc.text, {},
                                      [this, value](EditorChild *e) { changeEncoding(e, value); }));
        a->setData(int(value));
        m_encodingGroup->addAction(a);
    }
    docCmd(QStringLiteral("file.export.rtf"), tr("As &RTF..."), {}, [this](EditorChild *e) { exportDocument(e, false); })
        ->setProperty("pnqtDescription", tr("Save the document with its colours as Rich Text (RTF)"));
    docCmd(QStringLiteral("file.export.html"), tr("As HTML..."), {}, [this](EditorChild *e) { exportDocument(e, true); })
        ->setProperty("pnqtDescription", tr("Save the document with its colours as an HTML page"));
    checkable(docCmd(QStringLiteral("file.writeProtect"), tr("Write Protect"), {},
                     [](EditorChild *e) { e->setReadOnly(!e->isReadOnly()); }));
    docCmd(QStringLiteral("file.properties"), tr("Proper&ties..."), K{keys(A | Qt::Key_Return)},
           [this](EditorChild *e) { showProperties(e); });
    docCmd(QStringLiteral("file.close"), tr("&Close"), K{keys(C | Qt::Key_W), keys(C | Qt::Key_F4)},
           [](EditorChild *e) { e->close(); })
        ->setIcon(Icons::themed("document-close", QStyle::SP_DialogCloseButton));
    cmd(QStringLiteral("file.closeProject"), tr("Close P&roject(s)"), {}, [this] { closeProjects(); })
        ->setProperty("pnqtDescription", tr("Close all open projects"));
    docCmd(QStringLiteral("file.closeAll"), tr("Close All"), {}, [this](EditorChild *) {
        if (!saveModified(editors(), false))
            return;
        m_mdi->closeAllSubWindows();
        for (EditorChild *e : editors())   // something (a diff window) cancelled
            e->setSkipSavePrompt(false);
    });
    docCmd(QStringLiteral("file.print"), tr("&Print..."), K{keys(C | Qt::Key_P)}, [this](EditorChild *e) { printDocument(e); })
        ->setIcon(Icons::themed("document-print"));
    cmd(QStringLiteral("file.printSetup"), tr("Print Set&up..."), {}, [this] { pageSetup(); })
        ->setProperty("pnqtDescription", tr("Paper, margins, header and footer for printing"));
    cmd(QStringLiteral("file.exit"), tr("E&xit"), K{keys(A | Qt::Key_F4)}, [this] { close(); });
    cmd(QStringLiteral("file.exit.discard"), tr("Exit and &Discard Unsaved"), {}, [this] { exitDiscardingUnsaved(); })
        ->setProperty("pnqtDescription", tr("Quit without keeping unsaved changes (asks once)"));
    // Named sessions (docs/session-restore.md).
    cmd(QStringLiteral("file.session.save_as"), tr("&Save Session As..."), {}, [this] { saveSessionAs(); })
        ->setProperty("pnqtDescription", tr("Save the open windows, layout and unsaved text as a named session"));
    cmd(QStringLiteral("file.session.open"), tr("&Open Session..."), {}, [this] { openSession(); })
        ->setProperty("pnqtDescription", tr("Save the current session, then open a saved one"));
    cmd(QStringLiteral("file.session.close"), tr("&Close Session"), {}, [this] {
        QString error;
        if (!m_session->close(&error) && !m_session->wasCancelled())
            QMessageBox::warning(this, tr("Close Session"), error);
        updateStatus();
    })->setProperty("pnqtDescription", tr("Save the session and close all windows; continue without a session"));
    docCmd(QStringLiteral("file.copyPath"), tr("Copy &File Path"), {}, [](EditorChild *e) {
        QGuiApplication::clipboard()->setText(e->isUntitled() ? e->displayName()
                                                              : QDir::toNativeSeparators(e->filePath()));
    });
    docCmd(QStringLiteral("file.openContainingFolder"), tr("Open Con&taining Folder"), {}, [](EditorChild *e) {
        if (e->isUntitled())
            return;
#ifdef Q_OS_WIN
        // The full path: a bare name is also looked up in the current folder.
        const QString explorer = QStandardPaths::findExecutable(QStringLiteral("explorer.exe"));
        if (!explorer.isEmpty())
            QProcess::startDetached(explorer,
                                    {QStringLiteral("/select,"), QDir::toNativeSeparators(e->filePath())});
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(e->filePath()).absolutePath()));
#endif
    });
    docCmd(QStringLiteral("file.openInDefaultProgram"), tr("&Open in Default Program"), {}, [](EditorChild *e) {
        if (!e->isUntitled())
            QDesktopServices::openUrl(QUrl::fromLocalFile(e->filePath()));
    });

    // ---- Edit
    sciMsg(QStringLiteral("edit.undo"), tr("&Undo"), K{keys(C | Qt::Key_Z), keys(A | Qt::Key_Backspace)}, SCI_UNDO)
        ->setIcon(Icons::themed("edit-undo"));
    sciMsg(QStringLiteral("edit.redo"), tr("&Redo"), K{keys(C | Qt::Key_Y)}, SCI_REDO)->setIcon(Icons::themed("edit-redo"));
    sciMsg(QStringLiteral("edit.cut"), tr("Cu&t"), K{keys(C | Qt::Key_X), keys(C | S | Qt::Key_X), keys(S | Qt::Key_Delete)}, SCI_CUT)
        ->setIcon(Icons::themed("edit-cut"));
    sciMsg(QStringLiteral("edit.copy"), tr("&Copy"), K{keys(C | Qt::Key_C), keys(C | Qt::Key_Insert)}, SCI_COPY)
        ->setIcon(Icons::themed("edit-copy"));
    docCmd(QStringLiteral("edit.copyRtf"), tr("Copy as RTF"), K{keys(C | A | Qt::Key_C)}, [this](EditorChild *e) { copyAsRtf(e); })
        ->setProperty("pnqtDescription", tr("Copy the selection with its colours (RTF and HTML), e.g. for a word processor"));
    sciMsg(QStringLiteral("edit.paste"), tr("&Paste"), K{keys(C | Qt::Key_V), keys(C | S | Qt::Key_V), keys(S | Qt::Key_Insert)}, SCI_PASTE)
        ->setIcon(Icons::themed("edit-paste"));
    sciCmd(QStringLiteral("edit.clipboardSwap"), tr("Clip&board Swap"), K{keys(C | S | Qt::Key_C)}, EditorCommands::clipboardSwap);
    sciMsg(QStringLiteral("edit.delete"), tr("&Delete"), {}, SCI_CLEAR);
    sciMsg(QStringLiteral("edit.line.cut"), tr("Cu&t Line"), K{keys(C | Qt::Key_L)}, SCI_LINECUT);
    sciMsg(QStringLiteral("edit.line.copy"), tr("&Copy Line"), K{keys(C | S | Qt::Key_T)}, SCI_LINECOPY);
    sciMsg(QStringLiteral("edit.line.delete"), tr("De&lete Line"), K{keys(C | S | Qt::Key_L)}, SCI_LINEDELETE);
    sciMsg(QStringLiteral("edit.line.duplicate"), tr("&Duplicate Line"), K{keys(C | Qt::Key_D)}, SCI_LINEDUPLICATE);
    sciMsg(QStringLiteral("edit.line.transpose"), tr("Transp&ose Lines"), K{keys(C | Qt::Key_T)}, SCI_LINETRANSPOSE);
    sciMsg(QStringLiteral("edit.line.moveUp"), tr("Move Line &Up"), {}, SCI_MOVESELECTEDLINESUP);
    sciMsg(QStringLiteral("edit.line.moveDown"), tr("Move Line Do&wn"), {}, SCI_MOVESELECTEDLINESDOWN);
    sciCmd(QStringLiteral("edit.selection.compressWhitespace"), tr("&Compress Whitespace"), {}, EditorCommands::compressWhitespace);
    sciMsg(QStringLiteral("edit.selection.duplicate"), tr("&Duplicate"), K{keys(A | Qt::Key_D)}, SCI_SELECTIONDUPLICATE);
    sciCmd(QStringLiteral("edit.selection.stripTrailing"), tr("&Strip Trailing Blanks"), K{keys(A | S | Qt::Key_W)}, EditorCommands::stripTrailingBlanks);
    sciCmd(QStringLiteral("edit.selection.removeBlankLines"), tr("Remove Blank &Lines"), {}, EditorCommands::removeBlankLines);
    sciCmd(QStringLiteral("edit.selection.joinLines"), tr("&Join Lines"), {}, EditorCommands::joinLines);
    sciCmd(QStringLiteral("edit.selection.splitLines"), tr("Spli&t Lines"), {},
           [](ScintillaEditBase *sci) { EditorCommands::splitLines(sci, 0); });
    sciMsg(QStringLiteral("edit.lowercase"), tr("Lo&wercase"), K{keys(C | Qt::Key_U)}, SCI_LOWERCASE);
    sciMsg(QStringLiteral("edit.uppercase"), tr("Upp&ercase"), K{keys(C | S | Qt::Key_U)}, SCI_UPPERCASE);
    sciMsg(QStringLiteral("edit.selectAll"), tr("&Select All"), K{keys(C | Qt::Key_A)}, SCI_SELECTALL);
    docCmd(QStringLiteral("edit.comments.line"), tr("&Line"), K{keys(C | Qt::Key_Period)},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::commentLine); });
    docCmd(QStringLiteral("edit.comments.stream"), tr("&Stream"), {},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::commentStream); });
    docCmd(QStringLiteral("edit.comments.block"), tr("&Block"), {},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::commentBlock); });
    docCmd(QStringLiteral("edit.comments.uncomment"), tr("&Uncomment"), K{keys(C | Qt::Key_Comma)},
           [this](EditorChild *e) { commentCommand(e, EditorCommands::uncomment); });
    sciCmd(QStringLiteral("edit.tabsToSpaces"), tr("Convert Tabs to Spaces"), {}, EditorCommands::tabsToSpaces);
    sciCmd(QStringLiteral("edit.spacesToTabs"), tr("Convert Spaces to Tabs"), {}, EditorCommands::spacesToTabs);
    docCmd(QStringLiteral("edit.goto"), tr("&Go to Line"), K{keys(C | Qt::Key_G)}, [this](EditorChild *e) { gotoLineDialog(e); });
    sciCmd(QStringLiteral("edit.gotoBrace"), tr("Go to Matching Brace"), K{keys(A | Qt::Key_BracketLeft)},
           EditorCommands::gotoMatchingBrace);
    docCmd(QStringLiteral("edit.jumpTo"), tr("&Jump To..."), K{keys(A | Qt::Key_G)}, [this](EditorChild *e) { jumpToDialog(e); })
        ->setProperty("pnqtDescription", tr("Jump to a function, class, ... of this document (from ctags)"));
    cmd(QStringLiteral("nav.back"), tr("Navigate Backward"), K{keys(A | Qt::Key_Left)}, [this] { navigateBack(); })
        ->setProperty("pnqtDescription", tr("Go back to where the caret was before the last jump, also in another window"));
    command(QStringLiteral("nav.back"))->setIcon(navIcon(false));
    cmd(QStringLiteral("nav.forward"), tr("Navigate Forward"), K{keys(A | Qt::Key_Right)}, [this] { navigateForward(); })
        ->setProperty("pnqtDescription", tr("Go forward again after Navigate Backward"));
    command(QStringLiteral("nav.forward"))->setIcon(navIcon(true));
    cmd(QStringLiteral("nav.lastEdit"), tr("Go to Last Edit"), K{keys(C | S | Qt::Key_Q)}, [this] { goToLastEdit(); })
        ->setProperty("pnqtDescription", tr("Go to where text was last changed; again: the change before"));
    docCmd(QStringLiteral("edit.headerSwitch"), tr("Switch Header/Source"), K{keys(C | S | Qt::Key_H)},
           [this](EditorChild *e) { switchHeader(e); });
    docCmd(QStringLiteral("edit.autocomplete"), tr("&Autocomplete"), K{keys(C | Qt::Key_Space)},
           [](EditorChild *e) { e->showAutocomplete(e->editor()); });
    docCmd(QStringLiteral("edit.insertClip"), tr("&Insert Text Clip"), K{keys(C | A | Qt::Key_Space)},
           [](EditorChild *e) { e->insertClipCommand(); })
        ->setProperty("pnqtDescription", tr("Insert the text clip whose shortcut is left of the caret, "
                                            "or pick one from a list"));
    sciCmd(QStringLiteral("edit.indent"), tr("&Indent"), {}, [](ScintillaEditBase *s) { EditorCommands::indentLines(s, false); });
    sciCmd(QStringLiteral("edit.unindent"), tr("&Unindent"), {}, [](ScintillaEditBase *s) { EditorCommands::indentLines(s, true); });
    docCmd(QStringLiteral("edit.gotoDefinition"), tr("Go to Definition"), K{keys(Qt::Key_F12)},
           [this](EditorChild *e) { gotoDefinition(e); })
        ->setProperty("pnqtDescription", tr("Jump to where the word at the caret is defined (ctags, open documents)"));
    docCmd(QStringLiteral("edit.useAsScript"), tr("Use As &Script"), {}, [this](EditorChild *e) {
        bool ok = false;
        const QString suggested = e->isUntitled() ? QString() : QFileInfo(e->filePath()).completeBaseName();
        const QPointer<EditorChild> alive(e);   // closed while asking (MCP)?
        const QString name = QInputDialog::getText(this, tr("Use As Script"),
                                                   tr("Script name (it reads the selection on stdin; its output replaces it):"),
                                                   QLineEdit::Normal, suggested, &ok);
        if (ok && alive && !name.trimmed().isEmpty())
            useAsScript(e, name.trimmed());
    })->setProperty("pnqtDescription", tr("Save this document as a script in the Scripts pane"));
    sciCmd(QStringLiteral("edit.openUrl"), tr("Open URL in Default Browser"), {}, [this](ScintillaEditBase *sci) {
        const QString url = EditorCommands::urlAtCaret(sci);
        if (url.isEmpty())
            statusBar()->showMessage(tr("There is no URL at the caret"), kStatusBrief);
        else
            QDesktopServices::openUrl(QUrl(url));   // web and mail addresses only (urlAtCaret)
    });

    // ---- Search
    docCmd(QStringLiteral("search.find"), tr("&Find"), K{keys(C | Qt::Key_F)},
           [this](EditorChild *) { showFind(FindDialog::Mode::Find); })
        ->setIcon(Icons::themed("edit-find"));
    docCmd(QStringLiteral("search.findNext"), tr("Find &Next"), K{keys(Qt::Key_F3)}, [this](EditorChild *) { findAgain(false); });
    docCmd(QStringLiteral("search.findNextCurrentWord"), tr("Find Next Current &Word"), K{keys(C | Qt::Key_F3)},
           [this](EditorChild *) { findCurrentWord(false); });
    docCmd(QStringLiteral("search.findPreviousCurrentWord"), tr("Find Previous &Current Word"), K{keys(C | S | Qt::Key_F3)},
           [this](EditorChild *) { findCurrentWord(true); });
    docCmd(QStringLiteral("search.findPrevious"), tr("Find Pre&vious"), K{keys(S | Qt::Key_F3)}, [this](EditorChild *) { findAgain(true); });
    cmd(QStringLiteral("search.findInFiles"), tr("F&ind in Files"), K{keys(C | S | Qt::Key_F)},
        [this] { showFind(FindDialog::Mode::FindInFiles); })
        ->setIcon(Icons::themed("system-search"));
    cmd(QStringLiteral("search.replaceInFiles"), tr("Replace in Fi&les"), K{keys(C | S | Qt::Key_R)},
        [this] { showFind(FindDialog::Mode::ReplaceInFiles); })
        ->setIcon(Icons::themed("edit-find-replace"));
    cmd(QStringLiteral("search.undoReplaceInFiles"), tr("&Undo Replace in Files"), {}, [this] { undoReplaceInFiles(); })
        ->setProperty("pnqtDescription", tr("Restore the files changed by the last Replace in Files"));
    docCmd(QStringLiteral("search.replace"), tr("R&eplace"), K{keys(C | Qt::Key_R), keys(C | Qt::Key_H)},
           [this](EditorChild *) { showFind(FindDialog::Mode::Replace); })
        ->setIcon(Icons::themed("edit-find-replace"));
    docCmd(QStringLiteral("search.quickFind"), tr("&Quick Find"), K{keys(C | Qt::Key_Slash)}, [this](EditorChild *e) {
        // Seed with the selection (single line only), like PN.
        const bool empty = e->editor()->send(SCI_GETSELECTIONEMPTY) != 0;
        m_quickFind->activate(empty ? QString() : Search::wordAtCaret(e->editor()));
    });

    // ---- View
    // Panes created on first use; the toggle shows or hides them.
    auto paneToggle = [this](const char *id, const QString &text, const QString &what, std::function<QDockWidget *()> pane) {
        QAction *a = checkable(cmd(QString::fromLatin1(id), text, {}, {}));
        a->setProperty("pnqtDescription", what);
        connect(a, &QAction::triggered, this, [pane](bool on) {
            QDockWidget *d = pane();
            d->setVisible(on);
            if (on)
                d->raise();
        });
    };
    paneToggle("view.windows.tags", tr("T&ags"), tr("Show or hide the Tags pane (functions, classes, ... from ctags)"),
               [this] { return tagsPane(); });
    paneToggle("view.windows.scripts", tr("&Scripts"), tr("Show or hide the Scripts pane"), [this] { return scriptsPane(); });
    paneToggle("view.windows.fileBrowser", tr("File &Browser"), tr("Show or hide the File Browser pane"),
               [this] { return fileBrowserPane(); });
    paneToggle("view.windows.openFiles", tr("Open Fi&les"), tr("Show or hide the Open Files pane"),
               [this] { return openFilesPane(); });
    QAction *projectsToggle = checkable(cmd(QStringLiteral("view.windows.project"), tr("&Project"),
                                            K{keys(A | Qt::Key_F6)}, {}));
    projectsToggle->setProperty("pnqtDescription", tr("Show or hide the Projects pane"));
    connect(projectsToggle, &QAction::triggered, this, [this](bool on) {
        projectsPane()->setVisible(on);
        if (on)
            projectsPane()->raise();
    });
    QAction *clipsToggle = checkable(cmd(QStringLiteral("view.windows.textClips"), tr("&Text Clips"),
                                         K{keys(A | Qt::Key_F7)}, {}));
    clipsToggle->setProperty("pnqtDescription", tr("Show or hide the Text Clips pane"));
    connect(clipsToggle, &QAction::triggered, this, [this](bool on) {
        clipsPane()->setVisible(on);
        if (on)
            clipsPane()->raise();
    });
    QAction *findResults = checkable(cmd(QStringLiteral("view.windows.findResults"), tr("&Find Results"),
                                         K{keys(A | Qt::Key_F8)}, {}));
    findResults->setProperty("pnqtDescription", tr("Show or hide the Find Results pane"));
    connect(findResults, &QAction::triggered, this, [this](bool on) { findResultsPane()->setVisible(on); });
    command(QStringLiteral("view.windows.tags"))->setShortcut(keys(A | Qt::Key_F9));
    command(QStringLiteral("view.windows.scripts"))->setShortcut(keys(A | Qt::Key_F10));
    docCmd(QStringLiteral("view.currentEditor"), tr("Current &Editor"), K{keys(S | Qt::Key_Escape)},
           [](EditorChild *e) { e->editor()->setFocus(); });
    // Focus mode: frameless full screen, panes and toolbars as panels.
    m_focusMode = new FocusMode(this);
    QAction *focusAct = checkable(cmd(QStringLiteral("view.focusMode"), tr("&Focus Mode"), K{keys(C | S | Qt::Key_F11)},
                                      [this] { m_focusMode->toggle(); }));
    focusAct->setProperty("pnqtDescription",
                          tr("Full screen without frame, menus and bars; Alt or the top edge shows the menu, Esc leaves"));
    connect(m_focusMode, &FocusMode::activeChanged, focusAct, &QAction::setChecked);
    QAction *statusAct = checkable(cmd(QStringLiteral("view.statusBar"), tr("&Status Bar"), {}, {}));
    statusAct->setChecked(Settings::ini().value(QStringLiteral("window/statusbar"), true).toBool());
    statusBar()->setVisible(statusAct->isChecked());
    connect(statusAct, &QAction::toggled, this, [this](bool on) {
        statusBar()->setVisible(on);
        Settings::ini().setValue(QStringLiteral("window/statusbar"), on);
    });
    using VO = EditorChild::ViewOptions;
    const struct {
        const char *id;
        QString text;
        bool VO::*member;
    } toggles[] = {
        {"view.eolMarkers", tr("Line &End Markers"), &VO::eolMarkers},
        {"view.lineNumbers", tr("&Line Numbers"), &VO::lineNumbers},
        {"view.whitespace", tr("&Mark WhiteSpace"), &VO::whitespace},
        {"view.syntaxHighlighting", tr("Syntax &Highlighting"), &VO::highlighting},
        {"view.wordWrap", tr("Word W&rap"), &VO::wordWrap},
    };
    for (const auto &t : toggles) {
        bool VO::*member = t.member;
        checkable(docCmd(QString::fromLatin1(t.id), t.text, {}, [this, member](EditorChild *e) {
            setViewOption(member, !(e->viewOptions().*member));
        }));
    }
    sciCmd(QStringLiteral("view.bookmarks.toggle"), tr("Toggle &Bookmark"), K{keys(C | Qt::Key_F2)}, EditorCommands::toggleBookmark);
    sciCmd(QStringLiteral("view.bookmarks.next"), tr("Next Boo&kmark"), K{keys(Qt::Key_F2)}, EditorCommands::nextBookmark);
    sciCmd(QStringLiteral("view.bookmarks.previous"), tr("&Previous Bookmark"), K{keys(S | Qt::Key_F2)}, EditorCommands::previousBookmark);
    sciCmd(QStringLiteral("view.bookmarks.clear"), tr("&Clear Bookmarks"), {}, EditorCommands::clearBookmarks);
    for (int n = 0; n < 10; ++n) {
        const int digit = Qt::Key_0 + n;
        sciCmd(QStringLiteral("view.bookmarks.set%1").arg(n), tr("Set Bookmark %1").arg(n),
               K{QKeySequence(C | Qt::Key_K, digit)}, [n](ScintillaEditBase *s) { EditorCommands::setNumberedBookmark(s, n); });
        sciCmd(QStringLiteral("view.bookmarks.jump%1").arg(n), tr("Jump to Bookmark %1").arg(n),
               K{QKeySequence(C | Qt::Key_Q, digit)}, [this, n](ScintillaEditBase *s) {
                   if (!EditorCommands::jumpToNumberedBookmark(s, n))
                       statusBar()->showMessage(tr("Bookmark %1 is not set").arg(n), kStatusBrief);
               });
    }
    // PN: Ctrl+NumPad+ / Ctrl+NumPad- (as well as the standard keys).
    sciMsg(QStringLiteral("view.zoomIn"), tr("&Zoom In"),
           K{QKeySequence(QKeySequence::ZoomIn), QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::KeypadModifier, Qt::Key_Plus))}, SCI_ZOOMIN)->setIcon(Icons::themed("zoom-in"));
    sciMsg(QStringLiteral("view.zoomOut"), tr("Zoom O&ut"),
           K{QKeySequence(QKeySequence::ZoomOut), QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::KeypadModifier, Qt::Key_Minus))}, SCI_ZOOMOUT)->setIcon(Icons::themed("zoom-out"));
    sciCmd(QStringLiteral("view.folding.toggle"), tr("Toggle Fold"),
           K{keys(C | Qt::Key_Asterisk), keys(C | Qt::KeypadModifier | Qt::Key_Asterisk)}, EditorCommands::toggleFoldAtCaret);
    sciCmd(QStringLiteral("view.folding.collapseAll"), tr("Collapse All Folds"),
           K{keys(C | A | Qt::Key_Minus), keys(C | A | Qt::KeypadModifier | Qt::Key_Minus)}, EditorCommands::collapseAllFolds);
    sciCmd(QStringLiteral("view.folding.expandAll"), tr("Expand All Folds"),
           K{keys(C | A | Qt::Key_Plus), keys(C | A | Qt::KeypadModifier | Qt::Key_Plus)}, EditorCommands::expandAllFolds);
    // PN-Qt addition: minimap beside the views of the active window (like
    // Line Numbers; Options > Minimap is the default for new windows).
    checkable(docCmd(QStringLiteral("view.minimap"), tr("Minim&ap"), {},
                     [](EditorChild *e) { e->setMinimapVisible(!e->minimapVisible()); }))
        ->setProperty("pnqtDescription", tr("Show an overview of the whole file beside this window's text"));
    // PN-Qt addition: a live view of a growing file (docs/follow-mode.md).
    // No Alt letter: every letter of it is taken in the View menu (also in German).
    checkable(docCmd(QStringLiteral("view.follow"), tr("Follow File"), K{keys(C | S | Qt::Key_F12)},
                     [this](EditorChild *e) { toggleFollow(e); }))
        ->setProperty("pnqtDescription", tr("Show new lines of the file as they are written, like tail -f"));
    // PN-Qt addition: the file's bytes below the text (docs/hex-view.md).
    // No Alt letter, like Follow File.
    checkable(docCmd(QStringLiteral("view.byteView"), tr("Byte View"), {},
                     [](EditorChild *e) { e->setByteViewVisible(!e->byteViewVisible()); }))
        ->setProperty("pnqtDescription", tr("Show the bytes of the file below the text, linked to it: offset, hex and characters"));
    checkable(docCmd(QStringLiteral("view.individualOutput"), tr("&Individual Output"), K{keys(S | Qt::Key_F8)},
                     [](EditorChild *e) { e->setIndividualOutputVisible(!e->individualOutputVisible()); }))
        ->setProperty("pnqtDescription", tr("Show this window's own tool output below the text"));
    QAction *outputToggle = checkable(cmd(QStringLiteral("view.output"), tr("&Output"), K{keys(Qt::Key_F8)}, [this] {
        OutputPane *o = outputPane();
        o->setVisible(!o->isVisible());
        if (o->isVisible())
            o->raise();
    }));
    outputToggle->setProperty("pnqtDescription", tr("Show or hide the Output pane (tool output)"));
    cmd(QStringLiteral("view.nightMode.toggle"), tr("&Toggle Night Mode"), K{keys(C | A | Qt::Key_N)}, [] {
        ThemeManager &tm = ThemeManager::instance();
        tm.setMode(tm.isNight() ? ThemeManager::Mode::Light : ThemeManager::Mode::Night);
    });

    // ---- Tools
    m_eolGroup = new QActionGroup(this);
    const struct {
        const char *id;
        QString text;
        TextFile::Eol eol;
    } eols[] = {
        {"tools.lineEndings.crlf", tr("&Windows (CRLF)"), TextFile::Eol::CrLf},
        {"tools.lineEndings.lf", tr("&Unix (LF)"), TextFile::Eol::Lf},
        {"tools.lineEndings.cr", tr("&Macintosh (CR)"), TextFile::Eol::Cr},
    };
    for (const auto &eol : eols) {
        const TextFile::Eol value = eol.eol;
        QAction *a = checkable(docCmd(QString::fromLatin1(eol.id), eol.text, {}, [this, value](EditorChild *e) {
            e->setEol(value, command(QStringLiteral("tools.lineEndings.convert"))->isChecked());
        }));
        a->setData(int(value));
        m_eolGroup->addAction(a);
    }
    // PN-Qt addition (docs/hex-view.md): fixes for characters you can't see
    // or can't tell apart, and for bytes that are not valid UTF-8; the
    // selection, or the whole document without one; one undo step each.
    const QString nothingToFix = tr("Nothing to fix: no %1 found");
    auto fixCmd = [this, nothingToFix](const char *id, const QString &text, EncodingFixes::Fix fix, const QString &description) {
        docCmd(QString::fromLatin1(id), text, {}, [this, fix, nothingToFix](EditorChild *e) {
            QString error;
            const int n = EncodingFixes::applyTo(e, fix, &error);
            statusBar()->showMessage(!error.isEmpty() ? error
                                     : n == 0       ? nothingToFix.arg(EncodingFixes::fixName(fix))
                                                    : tr("Fixed %n character(s)", nullptr, n),
                                     kStatusError);
        })->setProperty("pnqtDescription", description);
    };
    fixCmd("tools.fix.spaces", tr("Replace Unusual &Spaces"), EncodingFixes::Fix::Spaces,
           tr("Make non-breaking and other unusual spaces plain spaces"));
    fixCmd("tools.fix.invisible", tr("Remove &Invisible Characters"), EncodingFixes::Fix::Invisible,
           tr("Remove zero-width characters, soft hyphens, byte order marks inside the text and direction controls"));
    fixCmd("tools.fix.lookAlikes", tr("Replace &Look-Alikes with ASCII"), EncodingFixes::Fix::LookAlikes,
           tr("Make curly quotes, dashes, ellipses, full-width letters and Cyrillic or Greek letters in Latin words plain ASCII"));
    fixCmd("tools.fix.invalidReplace", tr("Replace Invalid &Bytes with U+FFFD"), EncodingFixes::Fix::InvalidReplace,
           tr("Replace bytes that are not valid UTF-8 with the replacement character"));
    fixCmd("tools.fix.invalidRemove", tr("&Remove Invalid Bytes"), EncodingFixes::Fix::InvalidRemove,
           tr("Remove bytes that are not valid UTF-8"));
    fixCmd("tools.fix.invalidAnsi", tr("Read Invalid Bytes as &ANSI"), EncodingFixes::Fix::InvalidAnsi,
           tr("Read bytes that are not valid UTF-8 as ANSI (Windows-1252) characters, e.g. a Latin-1 \u00E9 in a UTF-8 file"));
    docCmd(QStringLiteral("tools.fix.lineEndings"), tr("&Normalize Line Endings"), {}, [this](EditorChild *e) {
        QString error;
        const int n = EncodingFixes::normalizeLineEndings(e, &error);
        statusBar()->showMessage(!error.isEmpty() ? error
                                 : n == 0       ? tr("All line endings are already %1").arg(TextFile::eolName(e->eol()))
                                                : tr("Changed %n line ending(s) to %1", nullptr, n).arg(TextFile::eolName(e->eol())),
                                 kStatusError);
    })->setProperty("pnqtDescription", tr("Make every line ending the document's line ending (Tools > Line Endings)"));
    // File > Encoding > Reinterpret As: the same bytes read as another encoding.
    const struct {
        const char *id;
        QString text;
        TextFile::Encoding encoding;
    } reinterpret[] = {
        {"file.reinterpret.utf8", tr("Reinterpret as &UTF-8"), TextFile::Encoding::Utf8},
        {"file.reinterpret.utf16le", tr("Reinterpret as UTF-16 &Little Endian"), TextFile::Encoding::Utf16LE},
        {"file.reinterpret.utf16be", tr("Reinterpret as UTF-16 &Big Endian"), TextFile::Encoding::Utf16BE},
        {"file.reinterpret.ansi", tr("Reinterpret as &ANSI"), TextFile::Encoding::Ansi},
    };
    for (const auto &r : reinterpret) {
        const TextFile::Encoding to = r.encoding;
        docCmd(QString::fromLatin1(r.id), r.text, {}, [this, to](EditorChild *e) {
            QString error;
            if (!EncodingFixes::reinterpretAs(e, to, &error))
                statusBar()->showMessage(error, kStatusError);
        })->setProperty("pnqtDescription", tr("Read the file's bytes again as %1, e.g. to fix text that shows \u00C3\u00A9 "
                                              "instead of \u00E9").arg(TextFile::encodingName(to)));
    }
    QAction *convert = checkable(cmd(QStringLiteral("tools.lineEndings.convert"), tr("&Convert Automatically"), {}, {}));
    convert->setChecked(Settings::ini().value(QStringLiteral("editor/convert_line_endings"), true).toBool());
    connect(convert, &QAction::toggled, this,
            [](bool on) { Settings::ini().setValue(QStringLiteral("editor/convert_line_endings"), on); });
    checkable(docCmd(QStringLiteral("tools.useTabs"), tr("Use &Tabs"), {}, [](EditorChild *e) { e->setUseTabs(!e->useTabs()); }));
    cmd(QStringLiteral("tools.addTools"), tr("&Add Tools..."), {}, [this] { toolsDialog(); })
        ->setProperty("pnqtDescription", tr("Add, edit or remove the external tools of the Tools menu"));
    cmd(QStringLiteral("tools.stopTools"), tr("&Stop Tools"), K{keys(C | S | Qt::Key_K)}, [this] { stopTools(); })
        ->setProperty("pnqtDescription", tr("Stop all running tools"));
    docCmd(QStringLiteral("tools.recordScript"), tr("&Record Script"), {}, [this](EditorChild *) { startRecording(); })
        ->setProperty("pnqtDescription", tr("Record commands and typing as a replayable macro (Scripts pane)"));
    cmd(QStringLiteral("tools.stopRecording"), tr("Stop R&ecording"), {}, [this] {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Stop Recording"), tr("Save the macro as:"), QLineEdit::Normal,
                                                   tr("Macro %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh-mm"))),
                                                   &ok);
        if (ok && !name.trimmed().isEmpty()) {
            finishRecording(name.trimmed());
        } else {
            m_recording = false;
            if (m_recordingEditor)
                m_recordingEditor->setRecording(false);
            m_macro = {};
            updateRecordingState();
            statusBar()->showMessage(tr("Recording discarded"), kStatusNote);
        }
    })->setProperty("pnqtDescription", tr("Stop recording and save the macro"));
    docCmd(QStringLiteral("tools.commandMode"), tr("Command &Mode"), K{keys(A | Qt::Key_X)},
           [](EditorChild *e) { e->activateCommandBar(); })
        ->setProperty("pnqtDescription", tr("Type a command: names with completion, :42, /find, s/old/new/g, w, q"));
    cmd(QStringLiteral("tools.customizeToolbar"), tr("&Customize Toolbar..."), {}, [this] { customizeToolbar(); })
        ->setProperty("pnqtDescription", tr("Choose the buttons on the toolbar and their order"));
    cmd(QStringLiteral("tools.options"), tr("&Options"), {}, [this] { optionsDialog(); })
        ->setProperty("pnqtDescription", tr("Change the settings (with a search box)"));

    // ---- Window
    cmd(QStringLiteral("window.cascade"), tr("&Cascade"), {}, [this] { m_mdi->cascadeSubWindows(); });
    // PN: Ctrl+F6 / Ctrl+Shift+F6 (Ctrl+Tab also works, handled by QMdiArea);
    // the order follows Options > General "Tab order controlled by recent use".
    cmd(QStringLiteral("window.next"), tr("Ne&xt Window"), K{keys(C | Qt::Key_F6)}, [this] { m_mdi->activateNextSubWindow(); })
        ->setProperty("pnqtDescription", tr("Switch to the next document window"));
    cmd(QStringLiteral("window.previous"), tr("Previo&us Window"), K{keys(C | S | Qt::Key_F6)},
        [this] { m_mdi->activatePreviousSubWindow(); })
        ->setProperty("pnqtDescription", tr("Switch to the previous document window"));
    // PN: F6 / Shift+F6 (ID_NEXT_PANE): the document's views and output, then the visible panes.
    cmd(QStringLiteral("window.nextPane"), tr("Nex&t Pane"), K{keys(Qt::Key_F6)}, [this] { focusPane(1); })
        ->setProperty("pnqtDescription", tr("Switch to the next window pane"));
    cmd(QStringLiteral("window.previousPane"), tr("Previous P&ane"), K{keys(S | Qt::Key_F6)}, [this] { focusPane(-1); })
        ->setProperty("pnqtDescription", tr("Switch to the previous window pane"));
    cmd(QStringLiteral("window.tileHorizontal"), tr("Tile &Horizontal"), {}, [this] { tile(Qt::Horizontal); });
    cmd(QStringLiteral("window.tileVertical"), tr("Tile Ve&rtical"), {}, [this] { tile(Qt::Vertical); });
    cmd(QStringLiteral("window.arrangeIcons"), tr("Arrange &Icons"), {}, [this] { arrangeIcons(); });
    cmd(QStringLiteral("window.arrangeNaturally"), tr("Arran&ge Naturally"), {}, [this] { arrangeNaturally(); })
        ->setProperty("pnqtDescription", tr("Size the windows by their content: as many as possible shown completely, "
                                            "the rest sharing the space"));
    docCmd(QStringLiteral("window.splitHorizontal"), tr("&Split Horizontal"), {}, [](EditorChild *e) { e->split(Qt::Horizontal); });
    docCmd(QStringLiteral("window.splitVertical"), tr("Split V&ertical"), {}, [](EditorChild *e) { e->split(Qt::Vertical); });
    docCmd(QStringLiteral("window.closeView"), tr("Close Vie&w"), {}, [](EditorChild *e) { e->closeView(); });
    docCmd(QStringLiteral("window.stopOverlay"), tr("Stop Overla&y"), {}, [](EditorChild *e) { e->stopOverlay(); })
        ->setIcon(Icons::themed("window-close", QStyle::SP_DialogCloseButton));
    auto overlayCmd = [this](const char *id, const QString &text, const QList<QKeySequence> &k,
                             std::function<void(OverlaySession *)> fn) {
        return docCmd(QString::fromLatin1(id), text, k, [fn](EditorChild *e) {
            if (OverlaySession *s = e->overlaySession())
                fn(s);
        });
    };
    overlayCmd("window.overlay.swap", tr("Swap Over&lay Windows"), {}, [](OverlaySession *s) { s->swap(); })
        ->setIcon(Icons::themed("object-flip-vertical", QStyle::SP_BrowserReload));
    // Next/previous difference: in the Diff window or the window overlay.
    auto difference = [this](bool next) {
        if (DiffWindow *d = activeDiff())
            next ? d->nextChange() : d->previousChange();
        else if (EditorChild *e = activeEditor(); e && e->overlaySession())
            next ? e->overlaySession()->nextDifference() : e->overlaySession()->previousDifference();
    };
    cmd(QStringLiteral("diff.next"), tr("&Next Difference"), K{keys(Qt::Key_F7)}, [difference] { difference(true); })
        ->setIcon(Icons::themed("go-down", QStyle::SP_ArrowDown));
    cmd(QStringLiteral("diff.previous"), tr("&Previous Difference"), K{keys(S | Qt::Key_F7)},
        [difference] { difference(false); })
        ->setIcon(Icons::themed("go-up", QStyle::SP_ArrowUp));
    QAction *colours = checkable(overlayCmd("window.overlay.diffColours", tr("&Diff Colours"), {},
                                            [](OverlaySession *s) { s->setDiffColours(!s->diffColours()); }));
    colours->setProperty("pnqtDescription", tr("Colour the differences: green = only in your file, red = only in the other"));
    command(QStringLiteral("window.overlay.swap"))->setProperty("pnqtDescription", tr("Swap: put the other window on top"));
    command(QStringLiteral("diff.next"))->setProperty("pnqtDescription", tr("Go to the next difference"));
    command(QStringLiteral("diff.previous"))->setProperty("pnqtDescription", tr("Go to the previous difference"));
    command(QStringLiteral("window.stopOverlay"))->setProperty("pnqtDescription", tr("Stop the overlay and move the windows apart"));
    // Transparency: of the window overlay, or of a Diff window's overlay view.
    auto transparency = [this](int delta) {
        if (DiffWindow *d = activeDiff()) {
            if (d->viewMode() == DiffWindow::ViewMode::Overlay)
                d->setTransparency(d->transparency() + delta);
        } else if (EditorChild *e = activeEditor(); e && e->overlaySession()) {
            e->overlaySession()->setTransparency(e->overlaySession()->transparency() + delta);
        }
    };
    cmd(QStringLiteral("window.overlay.moreTransparent"), tr("More Transparent"), K{keys(C | A | Qt::Key_Down)},
        [transparency] { transparency(10); });
    cmd(QStringLiteral("window.overlay.lessTransparent"), tr("Less Transparent"), K{keys(C | A | Qt::Key_Up)},
        [transparency] { transparency(-10); });
    cmd(QStringLiteral("window.closeAllOther"), tr("Close All &Other Windows"), {}, [this] { closeAllOther(); });

    // ---- Diff (PN-Qt addition)
    cmd(QStringLiteral("tools.compareFiles"), tr("Compare &Files..."), K{keys(C | A | Qt::Key_D)}, [this] { compareDialog(); })
        ->setProperty("pnqtDescription", tr("Compare two files or open windows side by side"));
    docCmd(QStringLiteral("tools.compareSaved"), tr("Compare with Saved &Version"), {}, [this](EditorChild *e) {
        compareWithSaved(e);
    })->setProperty("pnqtDescription", tr("What did I change? Compare the document with its file on disk"));
    docCmd(QStringLiteral("tools.compareClipboard"), tr("Compare &with Clipboard"), {}, [this](EditorChild *e) {
        openDiff(DiffWindow::fromText(tr("Clipboard"), QApplication::clipboard()->text().toUtf8()), DiffWindow::fromEditor(e));
    });
    auto diffCmd = [this](const char *id, const QString &text, const QList<QKeySequence> &k,
                          std::function<void(DiffWindow *)> fn) {
        return cmd(QString::fromLatin1(id), text, k, [this, fn] {
            if (DiffWindow *d = activeDiff())
                fn(d);
        });
    };
    diffCmd("diff.copyToLeft", tr("Copy Change to &Left"), K{keys(A | Qt::Key_Left)},
            [](DiffWindow *d) { d->copyChangeTo(DiffWindow::Left); })
        ->setIcon(Icons::themed("go-previous", QStyle::SP_ArrowLeft));
    diffCmd("diff.copyToRight", tr("Copy Change to &Right"), K{keys(A | Qt::Key_Right)},
            [](DiffWindow *d) { d->copyChangeTo(DiffWindow::Right); })
        ->setIcon(Icons::themed("go-next", QStyle::SP_ArrowRight));
    diffCmd("diff.copyAllToLeft", tr("Copy All to Left"), {}, [](DiffWindow *d) { d->copyAllTo(DiffWindow::Left); });
    diffCmd("diff.copyAllToRight", tr("Copy All to Right"), {}, [](DiffWindow *d) { d->copyAllTo(DiffWindow::Right); });
    checkable(diffCmd("diff.ignoreWhitespace", tr("&Ignore Whitespace"), {},
                      [](DiffWindow *d) { d->setIgnoreWhitespace(!d->ignoreWhitespace()); }))
        ->setProperty("pnqtDescription", tr("Ignore differences in spaces and tabs"));
    checkable(diffCmd("diff.ignoreCase", tr("Ignore &Case"), {}, [](DiffWindow *d) { d->setIgnoreCase(!d->ignoreCase()); }))
        ->setProperty("pnqtDescription", tr("Ignore differences between upper and lower case"));
    checkable(diffCmd("diff.viewOverlay", tr("&Overlay View"), {}, [](DiffWindow *d) {
        d->setViewMode(d->viewMode() == DiffWindow::ViewMode::Overlay ? DiffWindow::ViewMode::SideBySide
                                                                     : DiffWindow::ViewMode::Overlay);
    }))->setIcon(Icons::themed("view-dual", QStyle::SP_TitleBarNormalButton));
    command(QStringLiteral("diff.viewOverlay"))
        ->setProperty("pnqtDescription", tr("Overlay view: lay the two sides on top of each other (off: side by side)"));
    diffCmd("diff.overlayFlip", tr("&Flip Overlay"), {}, [](DiffWindow *d) { d->flipOverlay(); })
        ->setIcon(Icons::themed("object-flip-vertical", QStyle::SP_BrowserReload));
    command(QStringLiteral("diff.overlayFlip"))->setProperty("pnqtDescription", tr("Put the other side on top"));
    diffCmd("diff.swap", tr("S&wap Sides"), {}, [](DiffWindow *d) { d->swapSides(); })
        ->setIcon(Icons::themed("object-flip-horizontal", QStyle::SP_BrowserReload));
    diffCmd("diff.exportPatch", tr("&Export Unified Diff..."), {}, [this](DiffWindow *d) { exportPatch(d); })
        ->setIcon(Icons::themed("document-save-as", QStyle::SP_DialogSaveButton));
    command(QStringLiteral("diff.exportPatch"))->setProperty("pnqtDescription", tr("Save the differences as a unified diff (.patch)"));
    diffCmd("diff.copyPatch", tr("Copy as Unified Diff"), {},
            [](DiffWindow *d) { QApplication::clipboard()->setText(QString::fromUtf8(d->unifiedDiff())); });
    diffCmd("diff.save", tr("&Save Changed Side"), {}, [this](DiffWindow *d) {
        QString error;
        if (!d->save(d->saveTarget(), &error))
            QMessageBox::warning(this, tr("Save"), error);
    })->setIcon(Icons::themed("document-save", QStyle::SP_DialogSaveButton));
    command(QStringLiteral("diff.save"))->setProperty("pnqtDescription", tr("Save the changed side back to its file (the side with the caret first)"));
    for (const char *id : {"window.cascade", "window.tileHorizontal", "window.tileVertical", "window.arrangeIcons",
                           "window.arrangeNaturally", "window.next", "window.previous"})
        m_docActions << command(QString::fromLatin1(id));

    // ---- Help
    {
        QAction *contents = cmd(QStringLiteral("help.contents"), tr("&Contents"), K{keys(Qt::Key_F1)}, [] { HelpWindow::open(); });
        contents->setProperty("pnqtDescription",
                              tr("Open the help. F1 shows the help for whatever you are working with"));
        // Plain F1 is context help (help/HelpContext takes it before the
        // shortcut); mapped to another key, this opens the contents.
    }
    auto url = [](const QString &u) { return [u] { QDesktopServices::openUrl(QUrl(u)); }; };
    const QString project = QString::fromLatin1(kProjectUrl);
    cmd(QStringLiteral("help.homePage"), tr("PN-Qt &Home Page"), {}, url(project));
    cmd(QStringLiteral("help.github"), tr("Original PN on &Github"), {}, url(QString::fromLatin1(kOriginalPnUrl)));
    cmd(QStringLiteral("help.onlineHelp"), tr("&Online Help"), {}, url(project + QStringLiteral("/wiki")))
        ->setProperty("pnqtDescription", tr("The help in the project wiki, in your browser"));
    cmd(QStringLiteral("help.checkForUpdates"), tr("Check for &Updates"), {}, url(project + QStringLiteral("/releases")));
    cmd(QStringLiteral("help.reportBug"), tr("Report a &bug..."), {}, url(project + QStringLiteral("/issues")));
    cmd(QStringLiteral("help.about"), tr("&About PN-Qt..."), {}, [this] { about(); });
    cmd(QStringLiteral("help.showMeHow"), tr("&Show Me How..."), K{keys(S | Qt::Key_F1)}, [this] {
        Guidance::ShowMeHowDialog dlg(guide(), this);
        dlg.exec();
    })->setProperty("pnqtDescription", tr("Find a command or setting and see step by step where it is"));

    // Tooltips for commands whose name alone says little (set where none was given).
    const QList<QPair<const char *, QString>> descriptions = {
        {"file.revert", tr("Reload the file from disk, discarding your changes")},
        {"file.saveAll", tr("Save every modified document")},
        {"file.writeProtect", tr("Protect this document from changes, or allow them again")},
        {"file.properties", tr("File name, size, scheme, encoding and line endings of this document")},
        {"file.closeAll", tr("Close every document window")},
        {"file.exit", tr("Quit; open documents, including unsaved changes, come back next time")},
        {"file.exit.discard", tr("Quit and throw away all unsaved changes")},
        {"search.findNext", tr("Find the next match of the last search")},
        {"search.findPrevious", tr("Find the previous match of the last search")},
        {"search.findNextCurrentWord", tr("Find the next occurrence of the word at the caret")},
        {"search.findPreviousCurrentWord", tr("Find the previous occurrence of the word at the caret")},
        {"search.quickFind", tr("Search as you type, in a bar at the bottom of the window")},
        {"window.cascade", tr("Arrange the windows overlapping, one behind the other")},
        {"window.tileHorizontal", tr("Arrange the windows one above the other")},
        {"window.tileVertical", tr("Arrange the windows side by side")},
        {"window.arrangeIcons", tr("Line up the minimized windows at the bottom")},
        {"window.splitHorizontal", tr("Show this document a second time, below")},
        {"window.splitVertical", tr("Show this document a second time, beside it")},
        {"window.closeView", tr("Close the active view of a split window")},
        {"window.closeAllOther", tr("Close every window except the active one")},
        {"window.overlay.moreTransparent", tr("Let more of the window underneath shine through")},
        {"window.overlay.lessTransparent", tr("Let less of the window underneath shine through")},
        {"tools.compareClipboard", tr("Compare this document with the text on the clipboard")},
        {"diff.copyToLeft", tr("Copy the change at the caret to the left side")},
        {"diff.copyToRight", tr("Copy the change at the caret to the right side")},
        {"diff.copyAllToLeft", tr("Copy every change to the left side")},
        {"diff.copyAllToRight", tr("Copy every change to the right side")},
        {"diff.swap", tr("Swap the left and right side")},
        {"diff.copyPatch", tr("Copy the differences as a patch (unified diff) to the clipboard")},
    };
    for (const auto &[id, text] : descriptions)
        if (QAction *a = command(QString::fromLatin1(id)); a && a->property("pnqtDescription").toString().isEmpty()) {
            a->setProperty("pnqtDescription", text);
            updateToolTip(a);
        }
}

void MainWindow::createMenus()
{
    auto add = [this](QMenu *menu, const char *id) { menu->addAction(command(QString::fromLatin1(id))); };
    auto addAll = [&](QMenu *menu, std::initializer_list<const char *> ids) {
        for (const char *id : ids) {
            if (!*id)
                menu->addSeparator();
            else
                add(menu, id);
        }
    };
    auto menu = [this](QMenu *parent, const char *source) {
        const QString title = tr(source);
        QMenu *m = parent ? parent->addMenu(title) : menuBar()->addMenu(title);
        m->installEventFilter(this);   // tooltips explaining disabled items, see eventFilter()
        // "menu.edit", "menu.edit.line": the help pages and F1 find menus by
        // it, so it comes from the English text, not the translated title.
        QString name = QString::fromUtf8(source).toLower();
        name.remove(QLatin1Char('&'));
        name.remove(QRegularExpression(QStringLiteral("[^a-z0-9]+")));
        m->setObjectName((parent ? parent->objectName() : QStringLiteral("menu")) + QLatin1Char('.') + name);
        return m;
    };

    // File
    QMenu *file = menu(nullptr, QT_TR_NOOP("&File"));
    m_newMenu = menu(file, QT_TR_NOOP("&New"));
    m_newMenu->setObjectName(QStringLiteral("menu.new"));
    connect(m_newMenu, &QMenu::aboutToShow, this, &MainWindow::updateNewMenu);
    updateNewMenu();
    addAll(file, {"file.open", "file.openProject", "file.openWorkspace", "file.revert", "",
                  "file.save", "file.saveAs", "file.saveAll", "file.saveWorkspaceAs"});
    QMenu *enc = menu(file, QT_TR_NOOP("Encodin&g"));
    m_docActions << enc->menuAction();
    addAll(enc, {"file.encoding.ansi", "file.encoding.utf8", "file.encoding.utf16be",
                 "file.encoding.utf16le", "file.encoding.utf8NoMark", ""});
    QMenu *reinterpretMenu = menu(enc, QT_TR_NOOP("&Reinterpret As"));
    addAll(reinterpretMenu, {"file.reinterpret.utf8", "file.reinterpret.utf16le", "file.reinterpret.utf16be",
                             "file.reinterpret.ansi"});
    QMenu *exp = menu(file, QT_TR_NOOP("&Export"));
    addAll(exp, {"file.export.rtf", "file.export.html"});
    addAll(file, {"file.writeProtect", "", "file.properties", "", "file.close", "file.closeProject",
                  "file.closeAll", "", "file.print", "file.printSetup", ""});
    m_recentMenu = menu(file, QT_TR_NOOP("Recent &Files"));
    updateRecentMenu();
    m_recentProjectsMenu = menu(file, QT_TR_NOOP("Recent Projects"));
    updateRecentProjectsMenu();
    m_sessionsMenu = menu(file, QT_TR_NOOP("Sess&ions"));
    connect(m_sessionsMenu, &QMenu::aboutToShow, this, &MainWindow::updateSessionsMenu);
    updateSessionsMenu();
    file->addSeparator();
    add(file, "file.exit");
    add(file, "file.exit.discard");

    // Edit
    QMenu *edit = menu(nullptr, QT_TR_NOOP("&Edit"));
    addAll(edit, {"edit.undo", "edit.redo", "", "edit.cut", "edit.copy", "edit.copyRtf", "edit.paste",
                  "edit.clipboardSwap", ""});
    QMenu *line = menu(edit, QT_TR_NOOP("&Line"));
    m_docActions << line->menuAction();
    addAll(line, {"edit.line.cut", "edit.line.copy", "edit.line.delete", "edit.line.duplicate", "",
                  "edit.line.transpose", "edit.line.moveUp", "edit.line.moveDown"});
    QMenu *sel = menu(edit, QT_TR_NOOP("Selecti&on"));
    m_docActions << sel->menuAction();
    addAll(sel, {"edit.selection.compressWhitespace", "edit.selection.duplicate", "edit.selection.stripTrailing",
                 "edit.selection.removeBlankLines", "edit.selection.joinLines", "edit.selection.splitLines"});
    addAll(edit, {"", "edit.lowercase", "edit.uppercase", "", "edit.selectAll", ""});
    QMenu *comments = menu(edit, QT_TR_NOOP("Com&ments"));
    m_docActions << comments->menuAction();
    addAll(comments, {"edit.comments.line", "edit.comments.stream", "edit.comments.block", "edit.comments.uncomment"});
    addAll(edit, {"", "edit.tabsToSpaces", "edit.spacesToTabs", "", "edit.goto", "edit.jumpTo",
                  "nav.back", "nav.forward", "nav.lastEdit", "", "edit.autocomplete", "edit.insertClip"});

    // Search
    QMenu *search = menu(nullptr, QT_TR_NOOP("&Search"));
    addAll(search, {"search.find", "search.findNext", "search.findNextCurrentWord", "search.findPreviousCurrentWord",
                    "search.findPrevious", "search.findInFiles", "", "search.replace", "search.replaceInFiles",
                    "search.undoReplaceInFiles", "", "search.quickFind"});

    // View
    QMenu *view = menu(nullptr, QT_TR_NOOP("&View"));
    m_toolbarSlot = view->addSeparator();   // "Toolbar" is inserted here by createToolbar()
    QMenu *panes = menu(view, QT_TR_NOOP("&Windows"));
    addAll(panes, {"view.windows.project", "view.windows.textClips", "view.windows.findResults", "view.windows.tags",
                   "view.windows.scripts", "view.windows.fileBrowser", "view.windows.openFiles", "",
                   "view.currentEditor"});
    addAll(view, {"view.statusBar", "view.focusMode", "", "view.eolMarkers", "view.lineNumbers", "view.whitespace",
                  "view.syntaxHighlighting", "view.wordWrap", "view.minimap", "view.follow", "view.byteView", "", "view.bookmarks.toggle", "view.bookmarks.next",
                  "view.bookmarks.previous", "view.bookmarks.clear", "", "view.zoomIn", "view.zoomOut"});
    QMenu *folding = menu(view, QT_TR_NOOP("Fol&ding"));
    m_docActions << folding->menuAction();
    addAll(folding, {"view.folding.toggle", "view.folding.collapseAll", "view.folding.expandAll"});
    view->addSeparator();
    m_schemeMenu = menu(view, QT_TR_NOOP("Chan&ge Scheme"));   // PN's name
    m_schemeMenu->setObjectName(QStringLiteral("menu.schemes"));
    connect(m_schemeMenu, &QMenu::aboutToShow, this, &MainWindow::updateSchemeMenu);
    m_docActions << m_schemeMenu->menuAction();
    // PN-Qt addition: night mode.
    QMenu *night = menu(view, QT_TR_NOOP("&Night Mode"));
    m_nightGroup = new QActionGroup(this);
    const struct {
        const char *id;
        QString text;
        ThemeManager::Mode mode;
    } modes[] = {
        {"view.nightMode.system", tr("Follow &System"), ThemeManager::Mode::FollowSystem},
        {"view.nightMode.light", tr("&Light"), ThemeManager::Mode::Light},
        {"view.nightMode.night", tr("&Night"), ThemeManager::Mode::Night},
    };
    for (const auto &m : modes) {
        const ThemeManager::Mode mode = m.mode;
        QAction *a = checkable(cmd(QString::fromLatin1(m.id), m.text, {}, [mode] { ThemeManager::instance().setMode(mode); }));
        a->setData(int(mode));
        m_nightGroup->addAction(a);
        night->addAction(a);
    }
    night->addSeparator();
    add(night, "view.nightMode.toggle");
    updateNightModeActions();
    addAll(view, {"", "view.individualOutput", "view.output"});

    // Tools
    QMenu *tools = m_toolsMenu = menu(nullptr, QT_TR_NOOP("&Tools"));
    QMenu *eol = menu(tools, QT_TR_NOOP("&Line Endings"));
    m_docActions << eol->menuAction();
    addAll(eol, {"tools.lineEndings.crlf", "tools.lineEndings.lf", "tools.lineEndings.cr", "", "tools.lineEndings.convert"});
    QMenu *fixes = menu(tools, QT_TR_NOOP("Fi&x Characters"));
    m_docActions << fixes->menuAction();
    addAll(fixes, {"tools.fix.spaces", "tools.fix.invisible", "tools.fix.lookAlikes", "", "tools.fix.invalidReplace",
                   "tools.fix.invalidRemove", "tools.fix.invalidAnsi", "", "tools.fix.lineEndings"});
    addAll(tools, {"tools.useTabs", "", "tools.addTools", "tools.stopTools", "", "tools.recordScript",
                   "tools.stopRecording"});
    // Scripts from <config>/scripts, read when the menu opens.
    QMenu *scriptsMenu = menu(tools, QT_TR_NOOP("Scri&pts"));
    scriptsMenu->setObjectName(QStringLiteral("menu.scripts"));
    m_docActions << scriptsMenu->menuAction();
    connect(scriptsMenu, &QMenu::aboutToShow, this, [this, scriptsMenu] {
        scriptsMenu->clear();
        QString group;
        const QVector<Scripts::Script> scripts = Scripts::scan();
        for (const Scripts::Script &s : scripts) {
            if (s.group != group) {
                scriptsMenu->addSection(s.group);
                group = s.group;
            }
            scriptsMenu->addAction(s.name, this, [this, s] { runScript(s); })->setToolTip(QDir::toNativeSeparators(s.path));
        }
        if (scripts.isEmpty())
            scriptsMenu->addAction(tr("(no scripts: see the Scripts pane)"))->setEnabled(false);
        scriptsMenu->addSeparator();
        scriptsMenu->addAction(command(QStringLiteral("view.windows.scripts")));
    });
    addAll(tools, {"", "tools.commandMode", ""});
    // PN-Qt addition: file diff.
    addAll(tools, {"tools.compareFiles", "tools.compareSaved", "tools.compareClipboard"});
    QMenu *diffMenu = menu(tools, QT_TR_NOOP("&Diff"));
    addAll(diffMenu, {"diff.next", "diff.previous", "", "diff.copyToLeft", "diff.copyToRight", "diff.copyAllToLeft",
                      "diff.copyAllToRight", "", "diff.ignoreWhitespace", "diff.ignoreCase", "diff.swap", "",
                      "diff.viewOverlay", "diff.overlayFlip", "window.overlay.lessTransparent",
                      "window.overlay.moreTransparent", "",
                      "diff.save", "diff.exportPatch", "diff.copyPatch"});
    addAll(tools, {"", "tools.customizeToolbar", "tools.options"});

    // Window
    m_windowMenu = menu(nullptr, QT_TR_NOOP("&Window"));
    addAll(m_windowMenu, {"window.cascade", "window.tileHorizontal", "window.tileVertical", "window.arrangeIcons",
                          "window.arrangeNaturally", "",
                          "window.splitHorizontal", "window.splitVertical", "window.closeView", "",
                          "window.next", "window.previous", "window.nextPane", "window.previousPane", "",
                          "window.closeAllOther"});
    // PN-Qt addition: overlay two windows to compare them visually.
    m_windowMenu->addSeparator();
    QMenu *overlay = menu(m_windowMenu, QT_TR_NOOP("O&verlay on"));
    m_docActions << overlay->menuAction();
    connect(overlay, &QMenu::aboutToShow, this, [this, overlay] {
        if (EditorChild *e = activeEditor())
            e->fillOverlayMenu(overlay);
    });
    addAll(m_windowMenu, {"window.overlay.swap", "diff.next", "diff.previous",
                          "window.overlay.diffColours", "window.stopOverlay"});
    m_windowListSeparator = m_windowMenu->addSeparator();
    connect(m_windowMenu, &QMenu::aboutToShow, this, &MainWindow::updateWindowList);

    // Help
    QMenu *help = menu(nullptr, QT_TR_NOOP("&Help"));
    addAll(help, {"help.showMeHow", "help.contents", "", "help.homePage", "help.github", "help.onlineHelp", "help.checkForUpdates", "",
                  "help.reportBug", "", "help.about"});
}

void MainWindow::createToolbar()
{
    // PN's default toolbar: New, Open | Save, Save All | Close | Undo, Redo |
    // Cut, Copy, Paste | scheme | Find in Files, find box, Find; and ours:
    // Navigate Backward, Forward after Paste.
    // Tools > Customize Toolbar changes the buttons (saved in the settings).
    QToolBar *tb = addToolBar(tr("Standard"));
    m_toolbar = tb;
    tb->setObjectName(QStringLiteral("toolbar.standard"));
    tb->setIconSize(QSize(16, 16));
    // The widgets on it are actions of their own, so they can be moved too.
    auto widgetAction = [this](const QString &id, QWidget *w, const QString &text) {
        auto *a = new QWidgetAction(this);
        a->setObjectName(id);
        a->setText(text);
        a->setDefaultWidget(w);
        m_toolbarWidgets.insert(id, a);
    };

    auto *newButton = new QToolButton;
    newButton->setObjectName(QStringLiteral("toolbar.new"));
    newButton->setDefaultAction(command(QStringLiteral("file.new")));
    newButton->setMenu(m_newMenu);
    newButton->setPopupMode(QToolButton::MenuButtonPopup);
    CommandText::keepToolTip(newButton, [] {
        return tr("New document%1\nThe arrow picks the scheme").arg(CommandText::suffix(QStringLiteral("file.new")));
    });
    newButton->setAutoRaise(true);
    widgetAction(QStringLiteral("file.new"), newButton, tr("New (with the scheme menu)"));

    m_schemeCombo = new QComboBox;
    m_schemeCombo->setObjectName(QStringLiteral("toolbar.scheme"));
    m_schemeCombo->setToolTip(tr("Scheme (syntax highlighting) of the current document"));
    m_schemeCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_schemeCombo, &QComboBox::activated, this, [this](int index) {
        if (EditorChild *e = activeEditor()) {
            e->setScheme(m_schemeCombo->itemData(index).toString());
            e->editor()->setFocus();
        }
    });
    widgetAction(QStringLiteral("toolbar.scheme"), m_schemeCombo, tr("Scheme Box"));
    updateSchemeCombo();

    m_findCombo = new QComboBox;
    m_findCombo->setObjectName(QStringLiteral("toolbar.find"));
    m_findCombo->setEditable(true);
    m_findCombo->setInsertPolicy(QComboBox::NoInsert);
    m_findCombo->setMinimumWidth(160);
    m_findCombo->lineEdit()->setPlaceholderText(tr("Find"));
    m_findCombo->setToolTip(tr("Text to find in the current document; Enter finds the next match"));
    connect(m_findCombo->lineEdit(), &QLineEdit::returnPressed, this, &MainWindow::toolbarFind);
    widgetAction(QStringLiteral("toolbar.find"), m_findCombo, tr("Find Box"));
    QAction *findGo = cmd(QStringLiteral("toolbar.findGo"), tr("Find"), {}, [this] { toolbarFind(); });
    findGo->setIcon(Icons::themed("edit-find", QStyle::SP_ArrowRight));
    findGo->setProperty("pnqtDescription", tr("Find the text in the box; the arrow searches the web"));
    m_docActions << findGo;
    // PN's drop-down on the find button: search the web for the text.
    QAction *web = cmd(QStringLiteral("search.web"), tr("Search the &Web (Google)"), {}, [this] {
        QString text = m_findCombo->currentText().trimmed();
        if (text.isEmpty())
            if (EditorChild *e = activeEditor())
                text = Search::wordAtCaret(e->editor());
        QUrl url(QStringLiteral("https://www.google.com/search"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("q"), text);
        url.setQuery(q);
        QDesktopServices::openUrl(url);
    });
    web->setProperty("pnqtDescription", tr("Search the web for the text of the find box (or the word at the caret)"));
    auto *webMenu = new QMenu(this);
    webMenu->setObjectName(QStringLiteral("menu.findGo"));
    webMenu->addAction(web);
    findGo->setMenu(webMenu);
    const QStringList saved = Settings::ini().value(QStringLiteral("toolbar/standard")).toStringList();
    setToolbarItems(saved.isEmpty() ? defaultToolbarItems() : saved);

    QAction *tbAct = tb->toggleViewAction();
    tbAct->setText(tr("&Toolbar"));
    tbAct->setObjectName(QStringLiteral("view.toolbar"));
    m_commands.insert(tbAct->objectName(), tbAct);
    if (QMenu *view = qobject_cast<QMenu *>(m_toolbarSlot->parent())) {
        view->insertAction(m_toolbarSlot, tbAct);
        m_toolbarSlot->setVisible(false);
    }
}

QStringList MainWindow::defaultToolbarItems()
{
    // PN's default toolbar: New, Open | Save, Save All | Close | Undo, Redo |
    // Cut, Copy, Paste | scheme | Find in Files, find box, Find; and ours:
    // Navigate Backward, Forward after Paste.
    return {QStringLiteral("file.new"),   QStringLiteral("file.open"),   QStringLiteral("-"),
            QStringLiteral("file.save"),  QStringLiteral("file.saveAll"), QStringLiteral("-"),
            QStringLiteral("file.close"), QStringLiteral("-"),
            QStringLiteral("edit.undo"),  QStringLiteral("edit.redo"),   QStringLiteral("-"),
            QStringLiteral("edit.cut"),   QStringLiteral("edit.copy"),   QStringLiteral("edit.paste"),
            QStringLiteral("-"),          QStringLiteral("nav.back"),    QStringLiteral("nav.forward"),
            QStringLiteral("-"),          QStringLiteral("toolbar.scheme"), QStringLiteral("-"),
            QStringLiteral("search.findInFiles"), QStringLiteral("toolbar.find"), QStringLiteral("toolbar.findGo")};
}

QStringList MainWindow::toolbarItems() const
{
    QStringList out;
    for (QAction *a : m_toolbar->actions())
        out << (a->isSeparator() ? QStringLiteral("-") : a->objectName());
    return out;
}

void MainWindow::setToolbarItems(const QStringList &ids)
{
    for (QAction *a : m_toolbar->actions()) {
        m_toolbar->removeAction(a);
        if (a->isSeparator() && a->parent() == m_toolbar)
            delete a;
    }
    for (const QString &id : ids) {
        if (id == QLatin1String("-"))
            m_toolbar->addSeparator();
        else if (QWidgetAction *wa = m_toolbarWidgets.value(id))
            m_toolbar->addAction(wa);
        else if (QAction *a = command(id))
            m_toolbar->addAction(a);   // unknown ids (an old command) are left out
    }
    // Buttons with a drop-down (Find: search the web) click as usual; the arrow opens the menu.
    for (QAction *a : m_toolbar->actions())
        if (a->menu())
            if (auto *b = qobject_cast<QToolButton *>(m_toolbar->widgetForAction(a)))
                b->setPopupMode(QToolButton::MenuButtonPopup);
    QSettings &ini = Settings::ini();
    if (ids == defaultToolbarItems())
        ini.remove(QStringLiteral("toolbar/standard"));
    else
        ini.setValue(QStringLiteral("toolbar/standard"), ids);
}

void MainWindow::customizeToolbar()
{
    // PN's extra buttons first, then every other command in menu order.
    const QStringList pnExtras{QStringLiteral("file.new.project"), QStringLiteral("file.new.projectGroup"),
                               QStringLiteral("view.zoomIn"), QStringLiteral("view.zoomOut"),
                               QStringLiteral("tools.recordScript"), QStringLiteral("tools.stopRecording"),
                               QStringLiteral("file.revert")};
    // Names with their menu path ("File > New > Project"): one walk of the menus.
    const auto plain = &Prefs::Keymap::plainText;
    QHash<QAction *, QString> paths;
    std::function<void(QMenu *, const QString &)> walk = [&](QMenu *menu, const QString &prefix) {
        const QString here = prefix + plain(menu->title());
        for (QAction *a : menu->actions()) {
            if (a->menu())
                walk(a->menu(), here + QStringLiteral(" > "));
            else if (!a->isSeparator() && !paths.contains(a))
                paths.insert(a, here + QStringLiteral(" > ") + plain(a->text()));
        }
    };
    for (QAction *top : menuBar()->actions())
        if (top->menu())
            walk(top->menu(), QString());
    QList<ToolbarDialog::Item> all;
    QStringList seen;
    auto addItem = [&](const QString &id) {
        if (seen.contains(id))
            return;
        QString text;
        QIcon icon;
        if (QWidgetAction *wa = m_toolbarWidgets.value(id)) {
            text = wa->text();
        } else if (QAction *a = command(id)) {
            text = paths.value(a, plain(a->text()));
            icon = a->icon();
        } else {
            return;
        }
        seen << id;
        all << ToolbarDialog::Item{id, text, icon};
    };
    for (const QString &id : defaultToolbarItems())
        if (id != QLatin1String("-"))
            addItem(id);
    for (const QString &id : pnExtras)
        addItem(id);
    for (const QString &id : MiniToolBar::commandIds())   // PN's editor toggles
        addItem(id);
    for (QAction *a : m_keymap->commands())
        addItem(a->objectName());
    ToolbarDialog dlg(all, toolbarItems(), defaultToolbarItems(), this);
    connect(&dlg, &ToolbarDialog::changed, this, &MainWindow::setToolbarItems);
    m_toolbar->show();
    dlg.exec();
}

QMenu *MainWindow::createPopupMenu()
{
    // Right-click on a toolbar or pane title: the toolbars and panes, then
    // Customize Toolbar (as on Windows).
    QMenu *menu = QMainWindow::createPopupMenu();
    if (menu) {
        menu->addSeparator();
        menu->addAction(command(QStringLiteral("tools.customizeToolbar")));
    }
    return menu;
}

void MainWindow::createOverlayToolbar()
{
    // Window overlay controls (PN-Qt addition). A normal dockable toolbar,
    // shown only while the current window is overlaid on another one.
    m_overlayBar = new QToolBar(tr("Overlay"), this);
    m_overlayBar->setObjectName(QStringLiteral("toolbar.overlay"));
    m_overlayBar->setIconSize(QSize(16, 16));
    addToolBarBreak(Qt::TopToolBarArea);   // own row: it has a slider and several buttons
    addToolBar(Qt::TopToolBarArea, m_overlayBar);
    m_overlayTitle = new QLabel(m_overlayBar);
    m_overlayTitle->setObjectName(QStringLiteral("overlay.title"));
    m_overlayTitle->setContentsMargins(6, 0, 6, 0);
    m_overlayBar->addWidget(m_overlayTitle);
    m_overlayBar->addSeparator();
    auto *label = new QLabel(tr("Transparency"), m_overlayBar);
    label->setContentsMargins(4, 0, 4, 0);
    auto transparencyTip = [] {
        return tr("Transparency of the top window%1")
            .arg(CommandText::suffix({QStringLiteral("window.overlay.lessTransparent"), QStringLiteral("window.overlay.moreTransparent")}));
    };
    CommandText::keepToolTip(label, transparencyTip);
    m_overlayBar->addWidget(label);
    m_overlaySlider = new QSlider(Qt::Horizontal, m_overlayBar);
    m_overlaySlider->setObjectName(QStringLiteral("overlay.transparency"));
    m_overlaySlider->setRange(0, 90);
    m_overlaySlider->setPageStep(10);
    m_overlaySlider->setFixedWidth(140);
    CommandText::keepToolTip(m_overlaySlider, transparencyTip);
    m_overlayBar->addWidget(m_overlaySlider);
    m_overlayValue = new QLabel(m_overlayBar);
    m_overlayValue->setToolTip(label->toolTip());
    m_overlayValue->setMinimumWidth(QFontMetrics(m_overlayValue->font()).horizontalAdvance(QStringLiteral(" 100 % ")));
    m_overlayBar->addWidget(m_overlayValue);
    connect(m_overlaySlider, &QSlider::valueChanged, this, [this](int v) {
        if (EditorChild *e = activeEditor(); e && e->overlaySession())
            e->overlaySession()->setTransparency(v);
    });
    m_overlayBar->addSeparator();
    m_overlayBar->addAction(command(QStringLiteral("window.overlay.swap")));
    m_overlayBar->addAction(command(QStringLiteral("diff.previous")));
    m_overlayBar->addAction(command(QStringLiteral("diff.next")));
    m_overlayCount = new QLabel(m_overlayBar);
    m_overlayCount->setContentsMargins(6, 0, 6, 0);
    m_overlayCount->setToolTip(tr("Number of blocks of differing lines"));
    m_overlayBar->addWidget(m_overlayCount);
    m_overlayBar->addSeparator();
    m_overlayColours = new QCheckBox(tr("Diff colours"), m_overlayBar);
    m_overlayColours->setObjectName(QStringLiteral("overlay.diffColours"));
    m_overlayColours->setToolTip(command(QStringLiteral("window.overlay.diffColours"))->property("pnqtDescription").toString());
    connect(m_overlayColours, &QCheckBox::toggled, this, [this](bool on) {
        if (EditorChild *e = activeEditor(); e && e->overlaySession())
            e->overlaySession()->setDiffColours(on);
    });
    m_overlayBar->addWidget(m_overlayColours);
    m_overlayBar->addSeparator();
    m_overlayBar->addAction(command(QStringLiteral("window.stopOverlay")));
    m_overlayBar->toggleViewAction()->setVisible(false);   // shown and hidden with the overlay
    m_overlayBar->hide();
}

void MainWindow::updateOverlayToolbar()
{
    EditorChild *e = activeEditor();
    OverlaySession *session = e ? e->overlaySession() : nullptr;
    if (session != m_trackedOverlay) {
        if (m_trackedOverlay)
            disconnect(m_trackedOverlay, nullptr, this, nullptr);
        m_trackedOverlay = session;
        if (session)
            connect(session, &OverlaySession::changed, this, &MainWindow::updateStatus);
    }
    m_overlayBar->setVisible(session != nullptr);
    if (!session)
        return;
    // Top window first (Swap changes the order); each name keeps its colour:
    // green = your file (primary), red = the other file (secondary).
    EditorChild *top = session->top() ? session->top() : session->primary();
    EditorChild *bottom = session->partnerOf(top);
    auto name = [session](EditorChild *c) {
        const QString colour = c == session->primary() ? QStringLiteral("#2e9a3e") : QStringLiteral("#c83c3c");
        return QStringLiteral("<b><span style='color:%1'>%2</span></b>").arg(colour, c->displayName().toHtmlEscaped());
    };
    m_overlayTitle->setText(name(top) + QStringLiteral(" ⇄ ") + name(bottom));
    m_overlayTitle->setToolTip(tr("%1 lies on top of %2.\nGreen: lines only in %3 (your file). Red: lines only in %4.\n"
                                  "Changed lines are coloured on both sides and blend to yellow/orange.")
                                   .arg(top->displayName(), bottom->displayName(), session->primary()->displayName(),
                                        session->secondary()->displayName()));
    {
        const QSignalBlocker block(m_overlayColours);
        m_overlayColours->setChecked(session->diffColours());
    }
    command(QStringLiteral("window.overlay.diffColours"))->setChecked(session->diffColours());
    {
        const QSignalBlocker block(m_overlaySlider);
        m_overlaySlider->setValue(session->transparency());
    }
    m_overlayValue->setText(QStringLiteral(" %1 % ").arg(session->transparency()));
    const int n = session->differenceCount();
    m_overlayCount->setText(n == 0 ? tr("identical") : tr("%n difference(s)", nullptr, n));
}

void MainWindow::createEditorContextMenu()
{
    // PN's tab context menu (IDR_POPUP_TABS).
    m_tabMenu = new QMenu(this);
    m_tabMenu->installEventFilter(this);
    for (const char *id : {"file.close", "file.closeAll", "window.closeAllOther", "", "file.copyPath",
                           "file.openContainingFolder", "file.openInDefaultProgram", "", "view.follow", "file.properties"}) {
        if (!*id)
            m_tabMenu->addSeparator();
        else
            m_tabMenu->addAction(command(QString::fromLatin1(id)));
    }

    // PN's editor context menu (IDR_POPUP_EDITOR).
    m_editorMenu = new QMenu(this);
    m_editorMenu->installEventFilter(this);
    auto add = [this](QMenu *m, std::initializer_list<const char *> ids) {
        for (const char *id : ids) {
            if (!*id)
                m->addSeparator();
            else
                m->addAction(command(QString::fromLatin1(id)));
        }
    };
    add(m_editorMenu, {"edit.cut", "edit.copy", "edit.paste", "edit.delete", "edit.selectAll", ""});
    add(m_editorMenu->addMenu(tr("&Indentation")), {"edit.indent", "edit.unindent"});
    add(m_editorMenu->addMenu(tr("Trans&form")), {"edit.uppercase", "edit.lowercase"});
    add(m_editorMenu->addMenu(tr("Com&ments")),
        {"edit.comments.line", "edit.comments.stream", "edit.comments.block", "edit.comments.uncomment"});
    add(m_editorMenu, {"", "edit.gotoDefinition", "", "edit.useAsScript", "", "file.copyPath",
                       "file.openContainingFolder", "file.openInDefaultProgram", "edit.openUrl", "",
                       "file.properties", "", "file.close"});
}

// ------------------------------------------------------------ Menus that change

namespace {

// Adds schemes (sorted by title) to a menu. A letter with several schemes
// becomes a submenu "&C" (C / C++, C#, CMake, CSS); a letter with only one
// stays a plain entry, so the menu is short without hiding single entries.
// `add` creates the action for one scheme in the given (sub)menu.
void addSchemesByLetter(QMenu *menu, const QList<const Scheme *> &schemes,
                        const std::function<QAction *(QMenu *, const Scheme *)> &add)
{
    // Options > Classic or Modern: PN's one flat list.
    if (Prefs::flag(QStringLiteral("classic.flatSchemeMenus"))) {
        for (const Scheme *s : schemes)
            add(menu, s);
        return;
    }
    auto letterOf = [](const Scheme *s) {
        const QChar c = s->title.isEmpty() ? QChar() : s->title.at(0).toUpper();
        return c.isLetter() ? c : QLatin1Char('#');
    };
    for (int i = 0; i < schemes.size();) {
        const QChar letter = letterOf(schemes[i]);
        int end = i;
        while (end < schemes.size() && letterOf(schemes[end]) == letter)
            ++end;
        if (end - i == 1) {
            add(menu, schemes[i]);
        } else {
            QMenu *sub = menu->addMenu(QLatin1Char('&') + letter);
            sub->setObjectName(QStringLiteral("schemes.") + letter);
            QStringList titles;
            for (int k = i; k < end; ++k) {
                add(sub, schemes[k]);
                titles << schemes[k]->title;
            }
            sub->menuAction()->setToolTip(titles.join(QStringLiteral(", ")));
        }
        i = end;
    }
}

} // namespace

void MainWindow::updateNewMenu()
{
    // PN: Default (Ctrl+N), Project, Project Group, then one entry per scheme.
    qDeleteAll(m_newMenu->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly));
    m_newMenu->clear();
    m_newMenu->addAction(command(QStringLiteral("file.new")));
    m_newMenu->addAction(command(QStringLiteral("file.new.project")));
    m_newMenu->addAction(command(QStringLiteral("file.new.projectGroup")));
    m_newMenu->addSeparator();
    const SchemeRegistry &reg = SchemeRegistry::instance();
    QList<const Scheme *> list{reg.plainText()};
    for (const Scheme *s : reg.schemes())
        if (s != reg.plainText())
            list << s;
    // Plain text first (PN's "Default"), the rest grouped by letter.
    auto add = [this](QMenu *menu, const Scheme *s) {
        const QString name = s->name;
        return menu->addAction(s->title, this, [this, name] { newDocument(name); });
    };
    add(m_newMenu, list.takeFirst());
    addSchemesByLetter(m_newMenu, list, add);
}

void MainWindow::updateSchemeMenu()
{
    // clear() keeps the letter submenus (children): delete them too.
    qDeleteAll(m_schemeMenu->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly));
    m_schemeMenu->clear();
    EditorChild *e = activeEditor();
    if (!e)
        return;
    auto *group = new QActionGroup(m_schemeMenu);
    const std::vector<const Scheme *> all = SchemeRegistry::instance().schemes();
    addSchemesByLetter(m_schemeMenu, QList<const Scheme *>(all.begin(), all.end()),
                       [this, e, group](QMenu *menu, const Scheme *s) {
        QAction *a = menu->addAction(s->title);
        a->setCheckable(true);
        a->setChecked(s->name == e->schemeName());
        group->addAction(a);
        if (a->isChecked() && menu != m_schemeMenu) {
            // The current scheme's letter is marked too, so it can be found.
            menu->menuAction()->setCheckable(true);
            menu->menuAction()->setChecked(true);
        }
        const QString name = s->name;
        connect(a, &QAction::triggered, this, [this, name] {
            if (EditorChild *cur = activeEditor())
                cur->setScheme(name);
        });
        return a;
    });
}

void MainWindow::updateSchemeCombo()
{
    if (!m_schemeCombo)
        return;
    m_schemeCombo->blockSignals(true);
    m_schemeCombo->clear();
    for (const Scheme *s : SchemeRegistry::instance().schemes())
        m_schemeCombo->addItem(s->title, s->name);
    if (EditorChild *e = activeEditor())
        m_schemeCombo->setCurrentIndex(m_schemeCombo->findData(e->schemeName()));
    m_schemeCombo->blockSignals(false);
}

void MainWindow::updateWindowList()
{
    qDeleteAll(m_windowListActions);
    m_windowListActions.clear();
    setCommandEnabled(QStringLiteral("window.closeAllOther"), m_mdi->subWindowList().size() > 1,
                      tr("There is no other window"));
    const QList<QMdiSubWindow *> list = m_mdi->subWindowList(QMdiArea::CreationOrder);
    m_windowListSeparator->setVisible(!list.isEmpty());
    for (int i = 0; i < list.size(); ++i) {
        QMdiSubWindow *e = list[i];
        const QString text = i < 9 ? QStringLiteral("&%1 %2").arg(i + 1).arg(e->windowTitle()) : e->windowTitle();
        QAction *a = m_windowMenu->addAction(text, this, [this, e] { m_mdi->setActiveSubWindow(e); });
        a->setCheckable(true);
        a->setChecked(e == m_mdi->currentSubWindow());
        m_windowListActions << a;
    }
}

void MainWindow::updateRecentMenu()
{
    fillRecentMenu(m_recentMenu, m_recent, QStringLiteral("files/recent"), tr("Recent Files"), tr("No files opened yet"),
                   false, [this](const QString &path) { openFiles({path}); }, [this] { updateRecentMenu(); });
}

void MainWindow::fillRecentMenu(QMenu *menu, RecentFiles &list, const QString &iniKey, const QString &title,
                                const QString &emptyReason, bool mayHide, const std::function<void(const QString &)> &open,
                                const std::function<void()> &refresh)
{
    menu->clear();
    const QStringList files = list.files();
    menu->setEnabled(!files.isEmpty());
    menu->menuAction()->setVisible(!files.isEmpty() || !mayHide || !Prefs::flag(QStringLiteral("classic.hideEmptyRecent")));
    menu->menuAction()->setToolTip(files.isEmpty() ? emptyReason : QString());
    for (int i = 0; i < files.size(); ++i) {
        const QString path = files[i];
        QString label = QDir::toNativeSeparators(path);
        label.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction *a = menu->addAction(i < 9 ? QStringLiteral("&%1 %2").arg(i + 1).arg(label) : label);
        connect(a, &QAction::triggered, this, [this, &list, iniKey, title, open, refresh, path] {
            if (!QFileInfo::exists(path)) {
                QMessageBox::warning(this, title,
                                     tr("%1 no longer exists and was removed from the list.").arg(QDir::toNativeSeparators(path)));
                list.remove(path);
                list.save(Settings::ini(), iniKey);
                refresh();
                return;
            }
            open(path);
        });
    }
}

void MainWindow::addRecent(const QString &path)
{
    m_recent.add(path);
    m_recent.save(Settings::ini(), QStringLiteral("files/recent"));
    updateRecentMenu();
}

void MainWindow::updateMdiBackground()
{
    // QMdiArea copies its background from the palette only once, when it is
    // created, so it has to be set again on every theme change. The picture
    // is rendered once per size and settings (MdiBackground::Cache).
    const QPalette pal = QApplication::palette();
    const MdiBackground::Settings s = MdiBackground::fromOptions(ThemeManager::instance().isNight(),
                                                                 pal.color(QPalette::Dark), pal.color(QPalette::Highlight));
    bool tiled = false;
    QString error;
    // For the area without scroll bars: they only crop the picture.
    const QPixmap px = m_background.get(s, m_mdi->maximumViewportSize(), &tiled, &error);
    m_backgroundSize = m_mdi->maximumViewportSize();
    m_mdi->setBackground(QBrush(px));   // for anything that reads it
    static_cast<MdiBackground::Area *>(m_mdi)->setPicture(px, tiled);
    if (!error.isEmpty() && error != m_backgroundError)
        statusBar()->showMessage(error, kStatusWarning);
    m_backgroundError = error;
}

void MainWindow::updateTabBar()
{
    // PN options (General page): show tabs, only when the windows are
    // maximised, tabs at the bottom.
    const bool show = Prefs::flag(QStringLiteral("general.tabs"));
    const bool onlyMaximized = Prefs::flag(QStringLiteral("general.tabsOnlyMaximized"));
    const bool bottom = Prefs::flag(QStringLiteral("general.tabsBottom"));
    QMdiSubWindow *cur = m_mdi->currentSubWindow();
    if (m_restoring) {
        m_tabStrip->hide();   // a hidden tab bar does not lay out every added tab
        return;
    }
    m_tabStrip->setVisible(show && m_tabs->count() > 0 && (!onlyMaximized || (cur && cur->isMaximized())));
    m_tabs->setShape(bottom ? QTabBar::RoundedSouth : QTabBar::RoundedNorth);
    const int wanted = bottom ? 1 : 0;   // above or below the MDI area
    if (m_centralLayout->indexOf(m_tabStrip) != wanted) {
        m_centralLayout->removeWidget(m_tabStrip);
        m_centralLayout->insertWidget(wanted, m_tabStrip);
    }
}

void MainWindow::preferenceChanged(const QString &id)
{
    if (id == QLatin1String("classic.tagsAllFiles")) {
        showActiveTags();
    } else if (id.startsWith(QLatin1String("mcp."))) {
        updateMcp();
    } else if (id.startsWith(QLatin1String("background."))) {
        updateMdiBackground();
    } else if (id == QLatin1String("tags.ctags")) {
        Tags::resetCheck();
        m_tagsUnavailable = Tags::unavailableReason();
        m_tagsSeen.clear();
        updateCommandStates();
        showActiveTags();
    } else if (id == QLatin1String("general.tabOrderRecent")) {
        m_mdi->setActivationOrder(Prefs::flag(id) ? QMdiArea::ActivationHistoryOrder : QMdiArea::CreationOrder);
    } else if (id.startsWith(QLatin1String("general.tabs"))) {
        updateTabBar();
    } else if (id == QLatin1String("general.mruSize")) {
        const int n = Prefs::number(id);
        m_recent.setMaxSize(n);
        m_recent.save(Settings::ini(), QStringLiteral("files/recent"));
        m_recentProjects.setMaxSize(n);
        m_recentProjects.save(Settings::ini(), QStringLiteral("files/recent_projects"));
        updateRecentMenu();
        if (m_recentProjectsMenu)
            updateRecentProjectsMenu();
    } else if (id == QLatin1String("view.nightMode")) {
        const QString m = Prefs::text(id);
        ThemeManager::instance().setMode(m == QLatin1String("light")   ? ThemeManager::Mode::Light
                                         : m == QLatin1String("night") ? ThemeManager::Mode::Night
                                                                       : ThemeManager::Mode::FollowSystem);
    } else if (id == QLatin1String("view.lightTheme") || id == QLatin1String("view.nightTheme")) {
        ThemeManager::instance().setThemeNames(Prefs::text(QStringLiteral("view.lightTheme")),
                                               Prefs::text(QStringLiteral("view.nightTheme")));
    } else if (id.startsWith(QLatin1String("autocomplete."))) {
        updateCommandStates();
    }
}

void MainWindow::updateNightModeActions()
{
    const int mode = int(ThemeManager::instance().mode());
    for (QAction *a : m_nightGroup->actions())
        a->setChecked(a->data().toInt() == mode);
}
