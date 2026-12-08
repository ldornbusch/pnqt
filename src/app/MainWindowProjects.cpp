// Part of MainWindow (see MainWindow.h).
// Projects, workspaces and sessions.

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

// ------------------------------------------------------------ projects

ProjectsPane *MainWindow::projectsPane()
{
    if (!m_projects) {
        m_projects = new ProjectsPane(m_workspace, this);
        MainWindowParts::placeDock(this, m_projects, Qt::LeftDockWidgetArea, 260);
        QAction *toggle = command(QStringLiteral("view.windows.project"));
        connect(m_projects, &QDockWidget::visibilityChanged, toggle,
                [this, toggle] { toggle->setChecked(m_projects->isVisible()); });
        connect(m_projects, &ProjectsPane::openFiles, this, &MainWindow::openFiles);
        connect(m_projects, &ProjectsPane::followFiles, this, &MainWindow::openAndFollow);
        connect(m_projects, &ProjectsPane::compareFiles, this, &MainWindow::compareFiles);
        connect(m_projects, &ProjectsPane::fileRenamed, this, &MainWindow::filesRenamed);
        connect(m_projects, &ProjectsPane::newProjectRequested, this, &MainWindow::newProjectDialog);
        connect(m_projects, &ProjectsPane::addExistingProjectRequested, this, [this] { openProjectDialog(false); });
    }
    return m_projects;
}

void MainWindow::compareFiles(const QString &a, const QString &b)
{
    // Open documents are compared as they are in the editor (unsaved edits too).
    QString error;
    auto source = [this, &error](const QString &path) {
        if (EditorChild *e = findEditor(path))
            return DiffWindow::fromEditor(e);
        return DiffWindow::fromFile(path, &error);
    };
    const DiffWindow::Source left = source(a);
    const DiffWindow::Source right = error.isEmpty() ? source(b) : DiffWindow::Source{};
    if (!error.isEmpty()) {
        QMessageBox::warning(this, tr("Compare"), error);
        return;
    }
    openDiff(left, right);
}

void MainWindow::filesRenamed(const QString &from, const QString &to)
{
    // Open documents follow (also files inside a renamed folder).
    for (EditorChild *e : editors()) {
        const QString path = e->filePath();
        if (path == from)
            e->setFilePath(to);
        else if (path.startsWith(from + QLatin1Char('/')))
            e->setFilePath(to + path.mid(from.size()));
    }
}

QList<EditorChild *> MainWindow::projectEditors() const
{
    QList<EditorChild *> out;
    if (Projects::Project *p = m_workspace ? m_workspace->activeProject() : nullptr)
        for (EditorChild *e : editors())
            if (!e->isUntitled() && Projects::findFile(p, e->filePath()))
                out << e;
    return out;
}

bool MainWindow::openProjectFile(const QString &path)
{
    const QString abs = QFileInfo(path).absoluteFilePath();
    QString error;
    if (QFileInfo(abs).suffix().compare(QLatin1String("ppg"), Qt::CaseInsensitive) == 0) {
        if (!askSaveProjects())
            return false;
        if (!m_workspace->load(abs, &error)) {
            QMessageBox::warning(this, tr("Open Project Group"),
                                 tr("Could not open %1:\n%2").arg(QDir::toNativeSeparators(abs), error));
            return false;
        }
    } else {
        Projects::Project *p = m_workspace->openProject(abs, &error);
        if (p->missing) {
            QMessageBox::warning(this, tr("Open Project"),
                                 tr("Could not open %1:\n%2").arg(QDir::toNativeSeparators(abs), error));
            m_workspace->removeProject(p);
            return false;
        }
        if (m_workspace->name.isEmpty())
            m_workspace->name = tr("New Project Group");
    }
    addRecentProject(abs);
    projectsPane()->show();
    projectsPane()->raise();
    return true;
}

Projects::Project *MainWindow::createProject(const QString &name, const QString &folder, bool magicFolder)
{
    QDir().mkpath(folder);
    auto p = std::make_unique<Projects::Project>();
    p->name = name;
    p->fileName = QDir(folder).absoluteFilePath(name + QStringLiteral(".pnproj"));
    if (magicFolder) {
        auto m = std::make_unique<Projects::Node>();
        m->kind = Projects::Node::MagicFolderNode;
        m->path = QDir::cleanPath(QDir(folder).absolutePath());
        m->name = QFileInfo(m->path).fileName();
        m->excludeFolders = QStringLiteral("CVS;.svn;.hg;.git");
        p->add(std::move(m));
    }
    QString error;
    if (!p->save(&error)) {
        QMessageBox::warning(this, tr("New Project"), tr("The project could not be created: %1").arg(error));
        return nullptr;
    }
    const QString file = p->fileName;
    if (m_workspace->name.isEmpty())
        m_workspace->name = tr("New Project Group");
    Projects::Project *raw = m_workspace->addProject(std::move(p));
    addRecentProject(file);
    return raw;
}

void MainWindow::newProjectDialog()
{
    EditorChild *e = activeEditor();
    const QString folder = e && !e->isUntitled() ? QFileInfo(e->filePath()).absolutePath()
                                                 : (m_lastDir.isEmpty() ? QDir::homePath() : m_lastDir);
    NewProjectDialog dlg(folder, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (Projects::Project *p = createProject(dlg.name(), dlg.folder(), dlg.magicFolder())) {
        if (!dlg.templateId().isEmpty()) {
            p->typeId = dlg.templateId();
            QString error;
            if (!p->save(&error))
                QMessageBox::warning(this, tr("New Project"), error);
        }
        projectsPane()->show();
        projectsPane()->raise();
    }
}

void MainWindow::newProjectGroup()
{
    if (!closeProjects())
        return;
    m_workspace->name = tr("New Project Group");
    projectsPane()->show();
    projectsPane()->raise();
    statusBar()->showMessage(tr("New project group: add projects with File > New > Project or File > Open Project(s)"), 6000);
}

void MainWindow::openProjectDialog(bool workspaceOnly)
{
    const QString filter = workspaceOnly
                               ? tr("Project Group Files (*.ppg);;All Files (*)")
                               : tr("Projects and Project Groups (*.pnproj *.ppg);;Project Files (*.pnproj);;"
                                    "Project Group Files (*.ppg);;All Files (*)");
    const QString title = workspaceOnly ? tr("Open Project Group") : tr("Open Project/Project Group");
    const QStringList files = workspaceOnly
                                  ? QStringList{QFileDialog::getOpenFileName(this, title, m_lastDir, filter)}
                                  : QFileDialog::getOpenFileNames(this, title, m_lastDir, filter);
    for (const QString &f : files)
        if (!f.isEmpty()) {
            m_lastDir = QFileInfo(f).absolutePath();
            openProjectFile(f);
        }
}

bool MainWindow::saveWorkspaceAs(const QString &fileArg)
{
    if (m_workspace->isEmpty())
        return false;
    QString file = fileArg;
    if (file.isEmpty()) {
        QString start = m_workspace->fileName;
        if (start.isEmpty() && m_workspace->activeProject())
            start = QFileInfo(m_workspace->activeProject()->fileName).absolutePath() + QLatin1Char('/')
                    + (m_workspace->name.isEmpty() ? tr("New Project Group") : m_workspace->name) + QStringLiteral(".ppg");
        file = QFileDialog::getSaveFileName(this, tr("Save Workspace As"), start, tr("Project Group Files (*.ppg)"));
        if (file.isEmpty())
            return false;
        if (QFileInfo(file).suffix().isEmpty())
            file += QStringLiteral(".ppg");
    }
    if (m_workspace->name.isEmpty() || m_workspace->name == tr("New Project Group"))
        m_workspace->name = QFileInfo(file).completeBaseName();
    QString error;
    if (!m_workspace->save(file, &error)) {
        QMessageBox::warning(this, tr("Save Workspace"), tr("Could not save %1:\n%2").arg(QDir::toNativeSeparators(file), error));
        return false;
    }
    addRecentProject(m_workspace->fileName);
    m_workspace->notifyChanged();
    return true;
}

bool MainWindow::saveModified(const QList<EditorChild *> &docs, bool projects)
{
    QList<EditorChild *> modifiedDocs;
    for (EditorChild *e : docs)
        if (e->isModified())
            modifiedDocs << e;
    const QList<Projects::Project *> modifiedProjects = projects ? m_workspace->modifiedProjects()
                                                                 : QList<Projects::Project *>();
    const bool group = projects && m_workspace->modified && !m_workspace->fileName.isEmpty() && !m_workspace->isEmpty();
    if (modifiedDocs.isEmpty() && modifiedProjects.isEmpty() && !group)
        return true;
    QList<SaveModifiedDialog::Item> items;
    const QIcon docIcon = style()->standardIcon(QStyle::SP_FileIcon);
    for (EditorChild *e : std::as_const(modifiedDocs)) {
        SaveModifiedDialog::Item it{e->displayName(), {}, {}, docIcon};
        if (e->isUntitled()) {
            it.description = tr("New File: %1").arg(e->scheme()->title);
        } else {
            it.description = QDir::toNativeSeparators(e->filePath());
            it.modified = QFileInfo(e->filePath()).lastModified();
        }
        items << it;
    }
    const QIcon projectIcon = style()->standardIcon(QStyle::SP_DirIcon);
    for (Projects::Project *p : modifiedProjects)
        items << SaveModifiedDialog::Item{p->name, tr("Project: %1").arg(QDir::toNativeSeparators(p->fileName)),
                                          QFileInfo(p->fileName).lastModified(), projectIcon};
    if (group)
        items << SaveModifiedDialog::Item{m_workspace->name,
                                          tr("Project Group: %1").arg(QDir::toNativeSeparators(m_workspace->fileName)),
                                          QFileInfo(m_workspace->fileName).lastModified(), projectIcon};
    SaveModifiedDialog dlg(items, this);
    const SaveModifiedDialog::Answer answer = dlg.ask();
    if (answer == SaveModifiedDialog::Cancel)
        return false;
    if (answer == SaveModifiedDialog::Yes) {
        const QList<int> ticked = dlg.ticked();
        for (int i : ticked) {
            if (i < modifiedDocs.size()) {
                EditorChild *e = modifiedDocs.at(i);
                e->ensureLoaded();
                if (!e->save())   // Save As cancelled or an error (already shown)
                    return false;
            } else if (i < modifiedDocs.size() + modifiedProjects.size()) {
                QString error;
                if (!modifiedProjects.at(i - modifiedDocs.size())->save(&error)) {
                    QMessageBox::warning(this, tr("Projects"), tr("The project could not be saved: %1").arg(error));
                    return false;
                }
            } else if (!saveWorkspaceAs(m_workspace->fileName)) {
                return false;
            }
        }
    }
    // Asked once: the windows close without their own question.
    for (EditorChild *e : std::as_const(modifiedDocs))
        e->setSkipSavePrompt(true);
    return true;
}

bool MainWindow::askSaveProjects()
{
    for (Projects::Project *p : m_workspace->modifiedProjects()) {
        const auto answer = QMessageBox::question(
            this, tr("Projects"), tr("The project \"%1\" has unsaved changes. Save them?").arg(p->name),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
        if (answer == QMessageBox::Cancel)
            return false;
        if (answer == QMessageBox::Yes) {
            QString error;
            if (!p->save(&error)) {
                QMessageBox::warning(this, tr("Projects"), tr("The project could not be saved: %1").arg(error));
                return false;
            }
        }
    }
    // A saved group whose project list changed: save it too.
    if (m_workspace->modified && !m_workspace->fileName.isEmpty() && !m_workspace->isEmpty()) {
        const auto answer = QMessageBox::question(
            this, tr("Projects"), tr("The project group \"%1\" has changed. Save it?").arg(m_workspace->name),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
        if (answer == QMessageBox::Cancel)
            return false;
        if (answer == QMessageBox::Yes && !saveWorkspaceAs(m_workspace->fileName))
            return false;
    }
    return true;
}

bool MainWindow::closeProjects()
{
    if (!askSaveProjects())
        return false;
    m_workspace->clear();
    return true;
}

void MainWindow::updateSessionsMenu()
{
    m_sessionsMenu->clear();
    for (const char *id : {"file.session.save_as", "file.session.open", "file.session.close"})
        m_sessionsMenu->addAction(command(QString::fromLatin1(id)));
    const QStringList recent = SessionManager::recent();
    if (!recent.isEmpty())
        m_sessionsMenu->addSection(tr("Recent Sessions"));
    for (int i = 0; i < recent.size(); ++i) {
        const QString name = recent.at(i);
        QAction *a = m_sessionsMenu->addAction(QStringLiteral("&%1 %2").arg(i + 1).arg(name));
        a->setCheckable(true);
        a->setChecked(m_session && name == m_session->name());
        connect(a, &QAction::triggered, this, [this, name] { openSession(name); });
    }
}

void MainWindow::saveSessionAs()
{
    const QString current = m_session->name();
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Save Session As"), tr("Session name:"), QLineEdit::Normal,
                                               current.isEmpty() || current == QLatin1String("default") ? QString() : current,
                                               &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    if (name != current && SessionStore::exists(name)
        && QMessageBox::question(this, tr("Save Session As"), tr("Replace the session \"%1\"?").arg(name))
               != QMessageBox::Yes)
        return;
    QString error;
    if (!m_session->saveAs(name, &error))
        QMessageBox::warning(this, tr("Save Session As"), error);
    else
        statusBar()->showMessage(tr("Session saved as \"%1\"").arg(name), 5000);
    updateStatus();
}

void MainWindow::openSession(const QString &given)
{
    QString name = given;
    if (name.isEmpty()) {
        const QStringList names = SessionStore::names();
        if (names.isEmpty()) {
            QMessageBox::information(this, tr("Open Session"), tr("No sessions have been saved yet."));
            return;
        }
        bool ok = false;
        name = QInputDialog::getItem(this, tr("Open Session"), tr("Session:"), names,
                                     std::max(0, int(names.indexOf(m_session->name()))), false, &ok);
        if (!ok)
            return;
    }
    if (name == m_session->name())
        return;
    QString error;
    if (!m_session->open(name, &error) && !m_session->wasCancelled())
        QMessageBox::warning(this, tr("Open Session"), error);
    updateStatus();
}

int MainWindow::restoreSession()
{
    // The last session (docs/session-restore.md): windows, layout, documents.
    if (!Prefs::flag(QStringLiteral("general.rememberSession")))
        return 0;
    return m_session->start(m_session->name());
}

void MainWindow::updateRecentProjectsMenu()
{
    m_recentProjectsMenu->clear();
    const QStringList files = m_recentProjects.files();
    m_recentProjectsMenu->setEnabled(!files.isEmpty());
    m_recentProjectsMenu->menuAction()->setVisible(!files.isEmpty() || !Prefs::flag(QStringLiteral("classic.hideEmptyRecent")));
    m_recentProjectsMenu->menuAction()->setToolTip(files.isEmpty() ? tr("No projects opened yet") : QString());
    for (int i = 0; i < files.size(); ++i) {
        const QString path = files[i];
        QString label = QDir::toNativeSeparators(path);
        label.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction *a = m_recentProjectsMenu->addAction(i < 9 ? QStringLiteral("&%1 %2").arg(i + 1).arg(label) : label);
        connect(a, &QAction::triggered, this, [this, path] {
            if (!QFileInfo::exists(path)) {
                QMessageBox::warning(this, tr("Recent Projects"),
                                     tr("%1 no longer exists and was removed from the list.")
                                         .arg(QDir::toNativeSeparators(path)));
                m_recentProjects.remove(path);
                m_recentProjects.save(Settings::ini(), QStringLiteral("files/recent_projects"));
                updateRecentProjectsMenu();
                return;
            }
            openProjectFile(path);
        });
    }
}

void MainWindow::addRecentProject(const QString &path)
{
    m_recentProjects.add(path);
    m_recentProjects.save(Settings::ini(), QStringLiteral("files/recent_projects"));
    if (m_recentProjectsMenu)
        updateRecentProjectsMenu();
}
