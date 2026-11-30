#include "app/MainWindow.h"

#include "editor/EditorChild.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMdiArea>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>
#include <QUrl>

#include <cmath>

namespace {

// PN's Tile Horizontal / Tile Vertical: windows stacked in one column or
// placed side by side in one row (QMdiArea::tileSubWindows only does a grid).
void tile(QMdiArea *mdi, Qt::Orientation orientation)
{
    QList<QMdiSubWindow *> windows;
    for (QMdiSubWindow *w : mdi->subWindowList())
        if (w->isVisible() && !w->isMinimized())
            windows << w;
    if (windows.isEmpty())
        return;
    const QRect area = mdi->viewport()->rect();
    const int n = int(windows.size());
    for (int i = 0; i < n; ++i) {
        QMdiSubWindow *w = windows[i];
        if (w->isMaximized())
            w->showNormal();
        QRect r;
        if (orientation == Qt::Horizontal) {
            const int h = area.height() / n;
            r = QRect(0, i * h, area.width(), i == n - 1 ? area.height() - i * h : h);
        } else {
            const int wdt = area.width() / n;
            r = QRect(i * wdt, 0, i == n - 1 ? area.width() - i * wdt : wdt, area.height());
        }
        w->setGeometry(r);
    }
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_mdi(new QMdiArea(this))
{
    setWindowTitle(tr("Programmer's Notepad"));
    setAcceptDrops(true);
    m_mdi->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_mdi->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setCentralWidget(m_mdi);

    m_posLabel = new QLabel(this);
    m_schemeLabel = new QLabel(this);
    m_encodingLabel = new QLabel(this);
    m_eolLabel = new QLabel(this);
    for (QLabel *l : {m_posLabel, m_schemeLabel, m_encodingLabel, m_eolLabel}) {
        l->setContentsMargins(6, 0, 6, 0);
        statusBar()->addPermanentWidget(l);
    }

    createActions();

    connect(m_mdi, &QMdiArea::subWindowActivated, this, [this] { updateStatus(); });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        updateNightModeActions();
        updateMdiBackground();
    });
    updateMdiBackground();
    connect(&SchemeRegistry::instance(), &SchemeRegistry::reloaded, this, [this] {
        updateStatus();
        const QStringList errors = SchemeRegistry::instance().errors();
        statusBar()->showMessage(errors.isEmpty() ? tr("Schemes reloaded")
                                                  : tr("Scheme error: %1").arg(errors.first()),
                                 errors.isEmpty() ? 3000 : 15000);
    });

    QSettings &ini = Settings::ini();
    m_lastDir = ini.value(QStringLiteral("files/last_dir")).toString();
    if (!restoreGeometry(ini.value(QStringLiteral("window/geometry")).toByteArray()))
        resize(1000, 700);
    restoreState(ini.value(QStringLiteral("window/state")).toByteArray());
    updateStatus();
}

void MainWindow::createActions()
{
    QStyle *st = style();
    auto add = [this](QMenu *menu, const QString &text, const QKeySequence &key, auto slot,
                      bool needsDoc = false) {
        QAction *a = menu->addAction(text);
        if (!key.isEmpty())
            a->setShortcut(key);
        connect(a, &QAction::triggered, this, slot);
        if (needsDoc)
            m_docActions << a;
        return a;
    };
    auto sci = [this](unsigned int msg) {
        return [this, msg] {
            if (EditorChild *e = activeEditor())
                e->editor()->send(msg);
        };
    };

    // File
    QMenu *file = menuBar()->addMenu(tr("&File"));
    QAction *newAct = add(file, tr("&New"), QKeySequence::New, [this] { newDocument(); });
    newAct->setIcon(st->standardIcon(QStyle::SP_FileIcon));
    QAction *openAct = add(file, tr("&Open..."), QKeySequence::Open, [this] { openDialog(); });
    openAct->setIcon(st->standardIcon(QStyle::SP_DialogOpenButton));
    file->addSeparator();
    QAction *saveAct = add(file, tr("&Save"), QKeySequence::Save, [this] {
        if (EditorChild *e = activeEditor())
            e->save();
    }, true);
    saveAct->setIcon(st->standardIcon(QStyle::SP_DialogSaveButton));
    add(file, tr("Save &As..."), QKeySequence(), [this] {
        if (EditorChild *e = activeEditor())
            e->saveAs();
    }, true);
    add(file, tr("Save A&ll"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), [this] { saveAll(); }, true);
    file->addSeparator();
    add(file, tr("&Close"), QKeySequence(Qt::CTRL | Qt::Key_F4), [this] { m_mdi->closeActiveSubWindow(); }, true);
    add(file, tr("Close A&ll"), QKeySequence(), [this] { m_mdi->closeAllSubWindows(); }, true);
    file->addSeparator();
    add(file, tr("E&xit"), QKeySequence(Qt::ALT | Qt::Key_F4), [this] { close(); });

    // Edit
    QMenu *edit = menuBar()->addMenu(tr("&Edit"));
    add(edit, tr("&Undo"), QKeySequence::Undo, sci(SCI_UNDO), true);
    add(edit, tr("&Redo"), QKeySequence(Qt::CTRL | Qt::Key_Y), sci(SCI_REDO), true);
    edit->addSeparator();
    add(edit, tr("Cu&t"), QKeySequence::Cut, sci(SCI_CUT), true);
    add(edit, tr("&Copy"), QKeySequence::Copy, sci(SCI_COPY), true);
    add(edit, tr("&Paste"), QKeySequence::Paste, sci(SCI_PASTE), true);
    edit->addSeparator();
    add(edit, tr("Select &All"), QKeySequence::SelectAll, sci(SCI_SELECTALL), true);

    // View
    QMenu *view = menuBar()->addMenu(tr("&View"));
    m_toolbarMenuSlot = view->addSeparator();   // "Toolbar" goes here, see below
    QAction *statusAct = view->addAction(tr("&Status Bar"));
    statusAct->setCheckable(true);
    statusAct->setChecked(Settings::ini().value(QStringLiteral("window/statusbar"), true).toBool());
    statusBar()->setVisible(statusAct->isChecked());
    connect(statusAct, &QAction::toggled, this, [this](bool on) {
        statusBar()->setVisible(on);
        Settings::ini().setValue(QStringLiteral("window/statusbar"), on);
    });
    view->addSeparator();
    QMenu *night = view->addMenu(tr("&Night Mode"));
    m_nightGroup = new QActionGroup(this);
    const struct {
        QString text;
        ThemeManager::Mode mode;
    } modes[] = {
        {tr("Follow &System"), ThemeManager::Mode::FollowSystem},
        {tr("&Light"), ThemeManager::Mode::Light},
        {tr("&Night"), ThemeManager::Mode::Night},
    };
    for (const auto &m : modes) {
        QAction *a = night->addAction(m.text);
        a->setCheckable(true);
        a->setData(int(m.mode));
        m_nightGroup->addAction(a);
        const ThemeManager::Mode mode = m.mode;
        connect(a, &QAction::triggered, this, [mode] { ThemeManager::instance().setMode(mode); });
    }
    night->addSeparator();
    add(night, tr("&Toggle Night Mode"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N), [] {
        ThemeManager &tm = ThemeManager::instance();
        tm.setMode(tm.isNight() ? ThemeManager::Mode::Light : ThemeManager::Mode::Night);
    });
    updateNightModeActions();

    m_schemeMenu = view->addMenu(tr("Sc&hemes"));
    connect(m_schemeMenu, &QMenu::aboutToShow, this, &MainWindow::updateSchemeMenu);
    m_docActions << m_schemeMenu->menuAction();
    view->addSeparator();
    add(view, tr("Zoom &In"), QKeySequence::ZoomIn, sci(SCI_ZOOMIN), true);
    add(view, tr("Zoom &Out"), QKeySequence::ZoomOut, sci(SCI_ZOOMOUT), true);

    // Window
    m_windowMenu = menuBar()->addMenu(tr("&Window"));
    connect(m_windowMenu, &QMenu::aboutToShow, this, &MainWindow::updateWindowMenu);
    updateWindowMenu();

    // Help
    QMenu *help = menuBar()->addMenu(tr("&Help"));
    add(help, tr("&About Programmer's Notepad..."), QKeySequence(), [this] { about(); });

    // Toolbar
    QToolBar *tb = addToolBar(tr("Standard"));
    tb->setObjectName(QStringLiteral("toolbar.standard"));
    tb->addAction(newAct);
    tb->addAction(openAct);
    tb->addAction(saveAct);
    QAction *tbAct = tb->toggleViewAction();
    tbAct->setText(tr("&Toolbar"));
    view->insertAction(m_toolbarMenuSlot, tbAct);
    m_toolbarMenuSlot->setVisible(false);
}

void MainWindow::updateMdiBackground()
{
    // QMdiArea copies its background from the palette only once, when it is
    // created, so it has to be set again on every theme change.
    m_mdi->setBackground(QApplication::palette().brush(QPalette::Dark));
}

void MainWindow::updateNightModeActions()
{
    const int mode = int(ThemeManager::instance().mode());
    for (QAction *a : m_nightGroup->actions())
        a->setChecked(a->data().toInt() == mode);
}

void MainWindow::updateSchemeMenu()
{
    m_schemeMenu->clear();
    EditorChild *e = activeEditor();
    if (!e)
        return;
    auto *group = new QActionGroup(m_schemeMenu);
    for (const Scheme *s : SchemeRegistry::instance().schemes()) {
        QAction *a = m_schemeMenu->addAction(s->title);
        a->setCheckable(true);
        a->setChecked(s->name == e->schemeName());
        group->addAction(a);
        const QString name = s->name;
        connect(a, &QAction::triggered, this, [this, name] {
            if (EditorChild *cur = activeEditor())
                cur->setScheme(name);
        });
    }
}

void MainWindow::updateWindowMenu()
{
    m_windowMenu->clear();
    const bool any = !m_mdi->subWindowList().isEmpty();
    QAction *a = m_windowMenu->addAction(tr("&Cascade"), m_mdi, &QMdiArea::cascadeSubWindows);
    a->setEnabled(any);
    a = m_windowMenu->addAction(tr("Tile &Horizontal"), this, [this] { tile(m_mdi, Qt::Horizontal); });
    a->setEnabled(any);
    a = m_windowMenu->addAction(tr("Tile &Vertical"), this, [this] { tile(m_mdi, Qt::Vertical); });
    a->setEnabled(any);
    a = m_windowMenu->addAction(tr("Close &All Other Windows"), this, [this] {
        QMdiSubWindow *keep = m_mdi->activeSubWindow();
        for (QMdiSubWindow *w : m_mdi->subWindowList())
            if (w != keep)
                w->close();
    });
    a->setEnabled(m_mdi->subWindowList().size() > 1);

    const QList<EditorChild *> list = editors();
    if (!list.isEmpty())
        m_windowMenu->addSeparator();
    for (int i = 0; i < list.size(); ++i) {
        EditorChild *e = list[i];
        const QString text = i < 9 ? QStringLiteral("&%1 %2").arg(i + 1).arg(e->windowTitle())
                                   : e->windowTitle();
        QAction *w = m_windowMenu->addAction(text, this, [this, e] { m_mdi->setActiveSubWindow(e); });
        w->setCheckable(true);
        w->setChecked(e == activeEditor());
    }
}

EditorChild *MainWindow::addChild(EditorChild *child)
{
    // PN default: new windows open maximised, like the one they replace.
    QMdiSubWindow *prev = m_mdi->activeSubWindow();
    const bool maximize = !prev || prev->isMaximized();
    m_mdi->addSubWindow(child);
    connect(child, &EditorChild::stateChanged, this, [this, child] {
        if (child == activeEditor())
            updateStatus();
    });
    connect(child, &EditorChild::saved, this, [this](const QString &path) {
        m_lastDir = QFileInfo(path).absolutePath();
    });
    connect(child->editor(), &ScintillaEditBase::uriDropped, this, [this](const QString &uri) {
        const QUrl url(uri);
        openFiles({url.isLocalFile() ? url.toLocalFile() : uri});
    });
    if (maximize)
        child->showMaximized();
    else
        child->show();
    child->editor()->setFocus();
    return child;
}

EditorChild *MainWindow::newDocument()
{
    return addChild(new EditorChild);
}

EditorChild *MainWindow::findEditor(const QString &path) const
{
    const QString abs = QFileInfo(path).absoluteFilePath();
    for (EditorChild *e : editors())
        if (!e->isUntitled() && e->filePath() == abs)
            return e;
    return nullptr;
}

void MainWindow::openFiles(const QStringList &paths)
{
    for (const QString &path : paths) {
        if (EditorChild *existing = findEditor(path)) {
            m_mdi->setActiveSubWindow(existing);
            continue;
        }
        // Replace an untouched blank document, as PN does.
        EditorChild *blank = activeEditor();
        if (blank && !(blank->isUntitled() && !blank->isModified()
                       && blank->editor()->send(SCI_GETLENGTH) == 0))
            blank = nullptr;

        auto *child = new EditorChild;
        QString error;
        if (!child->load(path, &error)) {
            delete child;
            QMessageBox::critical(this, tr("Open"),
                                  tr("Could not open %1:\n%2").arg(QDir::toNativeSeparators(path), error));
            continue;
        }
        m_lastDir = QFileInfo(path).absolutePath();
        addChild(child);
        if (blank)
            blank->close();
    }
}

void MainWindow::openDialog()
{
    QString dir = m_lastDir;
    if (EditorChild *e = activeEditor(); e && !e->isUntitled())
        dir = QFileInfo(e->filePath()).absolutePath();
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Open"), dir);
    if (!files.isEmpty())
        openFiles(files);
}

void MainWindow::saveAll()
{
    for (EditorChild *e : editors())
        if (e->isModified() && !e->save())
            return;
}

EditorChild *MainWindow::activeEditor() const
{
    return qobject_cast<EditorChild *>(m_mdi->activeSubWindow());
}

QList<EditorChild *> MainWindow::editors() const
{
    QList<EditorChild *> out;
    for (QMdiSubWindow *w : m_mdi->subWindowList(QMdiArea::CreationOrder))
        if (auto *e = qobject_cast<EditorChild *>(w))
            out << e;
    return out;
}

void MainWindow::updateStatus()
{
    EditorChild *e = activeEditor();
    for (QAction *a : std::as_const(m_docActions))
        a->setEnabled(e != nullptr);
    if (!e) {
        for (QLabel *l : {m_posLabel, m_schemeLabel, m_encodingLabel, m_eolLabel})
            l->clear();
        setWindowTitle(tr("Programmer's Notepad"));
        return;
    }
    m_posLabel->setText(tr("[%1:%2]").arg(e->caretLine()).arg(e->caretColumn()));
    m_schemeLabel->setText(e->scheme()->title);
    m_encodingLabel->setText(TextFile::encodingName(e->encoding()));
    m_eolLabel->setText(TextFile::eolName(e->eol()));
    setWindowTitle(tr("%1 - Programmer's Notepad").arg(e->windowTitle()));
}

void MainWindow::about()
{
    QMessageBox::about(
        this, tr("About Programmer's Notepad"),
        tr("<h3>Programmer's Notepad (PN-Qt) %1</h3>"
           "<p>A cross-platform rewrite of Programmer's Notepad 2.4 by Simon Steele.</p>"
           "<p>Built with Qt %2, Scintilla and Lexilla.</p>"
           "<p>BSD-3-Clause License.</p>")
            .arg(QStringLiteral(PNQT_VERSION), QString::fromLatin1(qVersion())));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_mdi->closeAllSubWindows();
    if (m_mdi->currentSubWindow()) {   // the user cancelled a save prompt
        event->ignore();
        return;
    }
    QSettings &ini = Settings::ini();
    ini.setValue(QStringLiteral("window/geometry"), saveGeometry());
    ini.setValue(QStringLiteral("window/state"), saveState());
    ini.setValue(QStringLiteral("files/last_dir"), m_lastDir);
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls())
        if (url.isLocalFile())
            paths << url.toLocalFile();
    openFiles(paths);
    event->acceptProposedAction();
}
