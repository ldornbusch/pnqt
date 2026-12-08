#include "session/SessionManager.h"

#include "app/DocumentTabBar.h"
#include "app/MainWindow.h"
#include "diff/DiffWindow.h"
#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "prefs/Registry.h"
#include "projects/Project.h"
#include "session/SessionStore.h"
#include "features/FindResultsPane.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QUuid>
#include <QCoreApplication>
#include <QStatusBar>
#include <QScopeGuard>
#include <QThread>
#include "settings/Settings.h"
#include <QSettings>
#include <QTimer>

#include <memory>

namespace {

QJsonObject rectJson(const QRect &r)
{
    return {{QStringLiteral("x"), r.x()}, {QStringLiteral("y"), r.y()},
            {QStringLiteral("width"), r.width()}, {QStringLiteral("height"), r.height()}};
}

QRect jsonRect(const QJsonValue &v)
{
    const QJsonObject o = v.toObject();
    return QRect(o.value(QStringLiteral("x")).toInt(), o.value(QStringLiteral("y")).toInt(),
                 o.value(QStringLiteral("width")).toInt(), o.value(QStringLiteral("height")).toInt());
}

QString stateName(QMdiSubWindow *w)
{
    return w->isMaximized() ? QStringLiteral("maximized") : w->isMinimized() ? QStringLiteral("minimized")
                                                                            : QStringLiteral("normal");
}

// Undo history as JSON (Scintilla's undo serialisation): the actions,
// then the save point, detach, tentative and current positions.
QByteArray saveUndo(ScintillaEditBase *sci)
{
    QJsonArray actions;
    const int n = int(sci->send(SCI_GETUNDOACTIONS));
    for (int i = 0; i < n; ++i) {
        const sptr_t len = sci->send(SCI_GETUNDOACTIONTEXT, i, 0);
        QByteArray text(int(len), Qt::Uninitialized);
        if (len > 0)
            sci->send(SCI_GETUNDOACTIONTEXT, i, reinterpret_cast<sptr_t>(text.data()));
        actions.append(QJsonObject{{QStringLiteral("type"), int(sci->send(SCI_GETUNDOACTIONTYPE, i))},
                                   {QStringLiteral("pos"), double(sci->send(SCI_GETUNDOACTIONPOSITION, i))},
                                   {QStringLiteral("text"), QString::fromLatin1(text.toBase64())}});
    }
    const QJsonObject j{{QStringLiteral("actions"), actions},
                        {QStringLiteral("savePoint"), int(sci->send(SCI_GETUNDOSAVEPOINT))},
                        {QStringLiteral("detach"), int(sci->send(SCI_GETUNDODETACH))},
                        {QStringLiteral("tentative"), int(sci->send(SCI_GETUNDOTENTATIVE))},
                        {QStringLiteral("current"), int(sci->send(SCI_GETUNDOCURRENT))}};
    return QJsonDocument(j).toJson(QJsonDocument::Compact);
}

bool restoreUndo(ScintillaEditBase *sci, const QByteArray &bytes)
{
    const QJsonObject j = QJsonDocument::fromJson(bytes).object();
    const QJsonArray actions = j.value(QStringLiteral("actions")).toArray();
    if (actions.isEmpty())
        return false;
    sci->send(SCI_EMPTYUNDOBUFFER);
    for (const QJsonValue &v : actions) {
        const QJsonObject a = v.toObject();
        const QByteArray text = QByteArray::fromBase64(a.value(QStringLiteral("text")).toString().toLatin1());
        sci->send(SCI_PUSHUNDOACTIONTYPE, a.value(QStringLiteral("type")).toInt(), sptr_t(a.value(QStringLiteral("pos")).toDouble()));
        sci->send(SCI_CHANGELASTUNDOACTIONTEXT, text.size(), reinterpret_cast<sptr_t>(text.constData()));
    }
    sci->send(SCI_SETUNDOSAVEPOINT, j.value(QStringLiteral("savePoint")).toInt(-1));
    sci->send(SCI_SETUNDODETACH, j.value(QStringLiteral("detach")).toInt(-1));
    sci->send(SCI_SETUNDOTENTATIVE, j.value(QStringLiteral("tentative")).toInt(-1));
    sci->send(SCI_SETUNDOCURRENT, j.value(QStringLiteral("current")).toInt());
    return true;
}

QJsonObject diskJson(const EditorChild::DiskState &d)
{
    return {{QStringLiteral("size"), double(d.size)}, {QStringLiteral("mtime"), double(d.mtime)},
            {QStringLiteral("sha1"), QString::fromLatin1(d.sha1)}};
}

EditorChild::DiskState jsonDisk(const QJsonObject &o)
{
    EditorChild::DiskState d;
    if (o.isEmpty())
        return d;
    d.size = qint64(o.value(QStringLiteral("size")).toDouble(-1));
    d.mtime = qint64(o.value(QStringLiteral("mtime")).toDouble());
    d.sha1 = o.value(QStringLiteral("sha1")).toString().toLatin1();
    return d;
}

} // namespace

SessionManager::SessionManager(MainWindow *window)
    : QObject(window), m_window(window), m_name(QStringLiteral("default")), m_autosaveTimer(new QTimer(this))
{
    connect(m_autosaveTimer, &QTimer::timeout, this, &SessionManager::autosave);
    connect(window->m_mdi, &QMdiArea::subWindowActivated, this, &SessionManager::retryMissing);
    connect(&Prefs::Registry::instance(), &Prefs::Registry::changed, this, [this](const QString &id) {
        if (id == QLatin1String("general.autosaveSeconds"))
            updateAutosaveInterval();
    });
}

SessionManager::~SessionManager()
{
    if (m_writer)
        m_writer->wait();
}

QString SessionManager::windowId(QMdiSubWindow *w)
{
    QString id = w->property("pnqtSessionId").toString();
    if (id.isEmpty()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        w->setProperty("pnqtSessionId", id);
    }
    return id;
}

// ------------------------------------------------------------ capture

QJsonObject SessionManager::captureWindow(QMdiSubWindow *w)
{
    QJsonObject j;
    j.insert(QStringLiteral("id"), windowId(w));
    // The normal geometry also for maximised/minimised windows.
    // (MainWindow tracks it: QWidget::normalGeometry() is for top-level windows only.)
    const QRect normal = w->isMaximized() || w->isMinimized() ? m_window->normalGeometryOf(w) : w->geometry();
    j.insert(QStringLiteral("geometry"), rectJson(normal.isValid() ? normal : w->geometry()));
    j.insert(QStringLiteral("state"), stateName(w));
    if (auto *e = qobject_cast<EditorChild *>(w)) {
        j.insert(QStringLiteral("kind"), QStringLiteral("document"));
        const bool unsaved = e->isUntitled() || e->isModified();
        if (unsaved && m_unsaved == Unsaved::Discard && e->isUntitled())
            return {};   // dropped
        if (e->isUntitled())
            j.insert(QStringLiteral("untitled"), e->untitledNumber());
        else
            j.insert(QStringLiteral("path"), e->filePath());
        if (unsaved && m_unsaved == Unsaved::Keep) {
            // The text itself (UTF-8 as in the editor, byte-exact) and the
            // file as it was when the edits started.
            const QString id = windowId(w);
            const QString file = id + QStringLiteral(".txt");
            const quint64 version = e->contentVersion();
            const qint64 bytes = e->editor()->send(SCI_GETLENGTH);
            const qint64 limit = qint64(Prefs::number(QStringLiteral("general.maxBufferMB"))) * 1024 * 1024;
            const bool written = m_written.value(file, ~quint64(0)) == version
                                 && QFileInfo::exists(SessionStore::dir(m_name) + QStringLiteral("/buffers/") + file);
            if (m_periodic && bytes > limit && !written) {
                // Large: kept only when quitting (the status bar says so once).
                if (!m_largeNoted.contains(id)) {
                    m_largeNoted.insert(id);
                    m_notes << tr("%1 is larger than %2 MB: its unsaved changes are kept only when quitting")
                                   .arg(e->displayName())
                                   .arg(Prefs::number(QStringLiteral("general.maxBufferMB")));
                }
                j.insert(QStringLiteral("modified"), e->isModified());
            } else {
                // The text itself (UTF-8 as in the editor, byte-exact) and
                // the file as it was when the edits started; written only
                // if it changed since the last save.
                if (!written) {
                    m_buffers.insert(file, EditorCommands::text(e->editor()));
                    m_versions.insert(file, version);
                }
                m_referenced.insert(file);
                j.insert(QStringLiteral("buffer"), file);
                j.insert(QStringLiteral("modified"), e->isModified());
                if (!e->isUntitled() && e->diskState().isValid())
                    j.insert(QStringLiteral("base"), diskJson(e->diskState()));
                if (Prefs::flag(QStringLiteral("general.storeUndo"))) {
                    const QString undo = id + QStringLiteral(".undo");
                    if (!written || !m_written.contains(undo)) {
                        m_buffers.insert(undo, saveUndo(e->editor()));
                        m_versions.insert(undo, version);
                    }
                    m_referenced.insert(undo);
                    j.insert(QStringLiteral("undo"), undo);
                }
            }
        }
        // A placeholder keeps the state it was restored with.
        j.insert(QStringLiteral("document"), e->isMissing() || e->isPending()
                                                 ? QJsonObject::fromVariantMap(e->property("pnqtPendingState").toMap())
                                                 : e->sessionState());
    } else if (auto *d = qobject_cast<DiffWindow *>(w)) {
        // Diff Result: the two sources, recomputed on restore.
        j.insert(QStringLiteral("kind"), QStringLiteral("diff"));
        QJsonArray sides;
        for (int side : {0, 1}) {
            const DiffWindow::Source &s = d->source(side);
            QJsonObject o{{QStringLiteral("title"), s.title}, {QStringLiteral("path"), s.path},
                          {QStringLiteral("scheme"), s.schemeName},
                          {QStringLiteral("readOnlyReason"), s.readOnlyReason}};
            if (s.editor) {
                o.insert(QStringLiteral("editor"), windowId(s.editor));
            } else if (s.path.isEmpty()) {
                // Text from elsewhere (the clipboard): kept as a buffer.
                const QString file = windowId(w) + QStringLiteral("-%1.txt").arg(side);
                if (!m_written.contains(file)) {
                    m_buffers.insert(file, s.utf8);
                    m_versions.insert(file, 0);
                }
                m_referenced.insert(file);
                o.insert(QStringLiteral("buffer"), file);
            }
            sides.append(o);
        }
        j.insert(QStringLiteral("sides"), sides);
        j.insert(QStringLiteral("viewMode"), d->viewMode() == DiffWindow::ViewMode::Overlay ? QStringLiteral("overlay")
                                                                                           : QStringLiteral("sideBySide"));
    }
    return j;
}

QJsonObject SessionManager::captureProjects() const
{
    Projects::Workspace *ws = m_window->m_workspace;
    QJsonObject p;
    if (!ws || ws->isEmpty())
        return p;
    if (!ws->fileName.isEmpty() && !ws->modified) {
        p.insert(QStringLiteral("group"), ws->fileName);
    } else {
        QJsonArray files;
        for (const auto &project : ws->projects())
            files.append(project->fileName);
        p.insert(QStringLiteral("open"), files);
        p.insert(QStringLiteral("name"), ws->name);
    }
    if (Projects::Project *a = ws->activeProject())
        p.insert(QStringLiteral("active"), a->fileName);
    return p;
}

QJsonObject SessionManager::capture(Unsaved unsaved)
{
    MainWindow *w = m_window;
    m_unsaved = unsaved;
    m_buffers.clear();
    m_versions.clear();
    m_referenced.clear();
    QJsonObject json;
    QJsonObject app;
    app.insert(QStringLiteral("geometry"), QString::fromLatin1(w->saveGeometry().toBase64()));
    app.insert(QStringLiteral("state"), QString::fromLatin1(w->saveState().toBase64()));
    QJsonArray panes;
    for (QDockWidget *d : w->findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly))
        if (d->isVisible())
            panes.append(d->objectName());
    app.insert(QStringLiteral("panes"), panes);
    json.insert(QStringLiteral("app"), app);

    QJsonArray windows;
    const QList<QMdiSubWindow *> created = w->m_mdi->subWindowList(QMdiArea::CreationOrder);
    const QList<QMdiSubWindow *> stacking = w->m_mdi->subWindowList(QMdiArea::StackingOrder);
    for (QMdiSubWindow *sub : created) {
        QJsonObject j = captureWindow(sub);
        if (j.isEmpty() || !j.contains(QStringLiteral("kind")))
            continue;
        j.insert(QStringLiteral("z"), int(stacking.indexOf(sub)));
        j.insert(QStringLiteral("tab"), w->m_tabs->indexOf(sub));
        j.insert(QStringLiteral("active"), sub == w->m_mdi->currentSubWindow());
        windows.append(j);
    }
    json.insert(QStringLiteral("windows"), windows);
    json.insert(QStringLiteral("projects"), captureProjects());
    if (Prefs::flag(QStringLiteral("general.restoreFindResults")) && w->m_findResults) {
        const QJsonObject results = w->m_findResults->saveResults();
        if (!results.isEmpty())
            json.insert(QStringLiteral("findResults"), results);
    }
    return json;
}

bool SessionManager::save(QString *error, Unsaved unsaved)
{
    if (m_name.isEmpty())
        return true;
    waitForWriter();
    m_periodic = false;
    const QJsonObject json = capture(unsaved);
    const WriteJob job{m_name, m_buffers, m_versions, m_referenced, json};
    QString err;
    const bool ok = writeJob(job, &err);
    if (ok)
        written(job);
    else if (error)
        *error = err;
    return ok;
}

bool SessionManager::writeJob(const WriteJob &job, QString *error)
{
    // Buffers first: session.json never points at a file not yet written.
    for (auto it = job.buffers.cbegin(); it != job.buffers.cend(); ++it)
        if (!SessionStore::writeBuffer(job.name, it.key(), it.value(), error))
            return false;
    if (!SessionStore::write(job.name, job.json, error))
        return false;
    SessionStore::removeBuffersExcept(job.name, job.referenced);
    return true;
}

void SessionManager::written(const WriteJob &job)
{
    // Forget files no longer referenced, remember the versions written.
    for (auto it = m_written.begin(); it != m_written.end();)
        it = job.referenced.contains(it.key()) ? std::next(it) : m_written.erase(it);
    for (auto it = job.versions.cbegin(); it != job.versions.cend(); ++it)
        m_written.insert(it.key(), it.value());
    m_lastJson = QJsonDocument(job.json).toJson(QJsonDocument::Compact);
}

void SessionManager::waitForWriter()
{
    if (m_writer) {
        m_writer->wait();
        QCoreApplication::sendPostedEvents(this);   // its finished() handler
    }
}

void SessionManager::autosave()
{
    // Periodic save (crash recovery): only when something changed; the
    // files are written in a background thread.
    if (m_name.isEmpty() || m_writer || !Prefs::flag(QStringLiteral("general.rememberSession")))
        return;
    m_periodic = true;
    const QJsonObject json = capture(Prefs::flag(QStringLiteral("general.keepUnsaved")) ? Unsaved::Keep : Unsaved::Discard);
    m_periodic = false;
    for (const QString &note : std::as_const(m_notes))
        m_window->statusBar()->showMessage(note, 10000);
    m_notes.clear();
    if (m_buffers.isEmpty() && QJsonDocument(json).toJson(QJsonDocument::Compact) == m_lastJson)
        return;
    auto job = std::make_shared<WriteJob>(WriteJob{m_name, m_buffers, m_versions, m_referenced, json});
    auto result = std::make_shared<QString>();
    auto ok = std::make_shared<bool>(false);
    m_writer = QThread::create([job, result, ok] { *ok = writeJob(*job, result.get()); });
    connect(m_writer, &QThread::finished, this, [this, job, result, ok] {
        if (*ok)
            written(*job);
        else
            m_window->statusBar()->showMessage(tr("The session could not be saved: %1").arg(*result), 10000);
        m_writer->deleteLater();
        m_writer = nullptr;
        ++m_autosaves;
    });
    m_writer->start();
}

void SessionManager::updateAutosaveInterval()
{
    const int seconds = Prefs::number(QStringLiteral("general.autosaveSeconds"));
    if (seconds > 0 && !m_name.isEmpty())
        m_autosaveTimer->start(seconds * 1000);
    else
        m_autosaveTimer->stop();
}

int SessionManager::start(const QString &name)
{
    // The lock: another PN-Qt has this session open (multiple instances)
    // -> run without a session; left behind -> the last run crashed.
    switch (SessionStore::lockState(name)) {
    case SessionStore::Lock::Held:
        m_name.clear();
        return 0;
    case SessionStore::Lock::Stale:
        m_crashed = true;
        break;
    case SessionStore::Lock::Free:
        m_crashed = false;
        break;
    }
    m_name = name;
    SessionStore::lock(name);
    const int n = load(name);
    if (name != QLatin1String("default"))
        addRecent(name);
    if (m_crashed && m_restoredUnsaved > 0)
        m_window->statusBar()->showMessage(
            tr("Recovered %n unsaved document(s) after an unexpected exit", nullptr, m_restoredUnsaved), 30000);
    updateAutosaveInterval();
    return n;
}

bool SessionManager::startEmpty(const QString &name)
{
    if (SessionStore::lockState(name) == SessionStore::Lock::Held) {
        m_name.clear();
        return false;
    }
    m_name = name;
    m_crashed = false;
    SessionStore::lock(name);
    updateAutosaveInterval();
    return true;
}

void SessionManager::forgetWritten()
{
    // Another folder: every buffer has to be written there again.
    m_written.clear();
    m_lastJson.clear();
    m_largeNoted.clear();
}

void SessionManager::addRecent(const QString &name)
{
    QSettings &ini = Settings::ini();
    QStringList list = ini.value(QStringLiteral("sessions/recent")).toStringList();
    list.removeAll(name);
    list.prepend(name);
    while (list.size() > 8)
        list.removeLast();
    ini.setValue(QStringLiteral("sessions/recent"), list);
}

QStringList SessionManager::recent()
{
    QStringList out;
    for (const QString &n : Settings::ini().value(QStringLiteral("sessions/recent")).toStringList())
        if (SessionStore::exists(n))
            out << n;
    return out;
}

bool SessionManager::saveAs(const QString &name, QString *error)
{
    if (!SessionStore::isValidName(name)) {
        if (error)
            *error = tr("A session name uses letters, digits, spaces, - _ and . (up to 64)");
        return false;
    }
    if (name != m_name && SessionStore::lockState(name) == SessionStore::Lock::Held) {
        if (error)
            *error = tr("Session \"%1\" is open in another PN-Qt").arg(name);
        return false;
    }
    waitForWriter();
    const QString old = m_name;
    const bool existed = QFileInfo::exists(SessionStore::dir(name));
    if (name != old) {
        forgetWritten();
        if (!old.isEmpty())
            SessionStore::unlock(old);
        m_name = name;
        SessionStore::lock(name);
    }
    if (!save(error, Unsaved::Keep)) {
        // Back to the session we had, as if nothing happened; a folder
        // made just now goes again.
        if (name != old) {
            SessionStore::unlock(name);
            if (!existed)
                SessionStore::remove(name);
            m_name = old;
            forgetWritten();
            if (!old.isEmpty())
                SessionStore::lock(old);
        }
        return false;
    }
    addRecent(name);
    updateAutosaveInterval();
    m_window->updateStatus();
    return true;
}

bool SessionManager::closeAllWindows(QString *error)
{
    // Everything is in the saved session, so nothing asks; projects may ask
    // about their own unsaved changes (and can cancel).
    MainWindow *w = m_window;
    if (!w->closeProjects()) {
        m_cancelled = true;
        if (error)
            *error = tr("Cancelled");
        return false;
    }
    for (QMdiSubWindow *sub : w->m_mdi->subWindowList())
        if (auto *e = qobject_cast<EditorChild *>(sub))
            e->setSkipSavePrompt(true);
    w->m_mdi->closeAllSubWindows();
    // Gone now, not at the next event loop round (the new session's
    // windows are created right away).
    for (QMdiSubWindow *sub : w->m_mdi->subWindowList()) {
        w->m_mdi->removeSubWindow(sub);
        sub->deleteLater();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return true;
}

bool SessionManager::open(const QString &name, QString *error)
{
    m_cancelled = false;
    if (!SessionStore::exists(name)) {
        if (error)
            *error = tr("There is no session \"%1\"").arg(name);
        return false;
    }
    if (name != m_name && SessionStore::lockState(name) == SessionStore::Lock::Held) {
        if (error)
            *error = tr("Session \"%1\" is open in another PN-Qt").arg(name);
        return false;
    }
    if (!m_name.isEmpty() && !save(error, Unsaved::Keep))
        return false;
    if (!closeAllWindows(error))
        return false;
    m_autosaveTimer->stop();
    if (!m_name.isEmpty() && m_name != name)
        SessionStore::unlock(m_name);
    forgetWritten();
    m_name = name;
    SessionStore::lock(name);
    load(name);
    // What was just read is what is on disk.
    m_lastJson = QJsonDocument(capture(Unsaved::Keep)).toJson(QJsonDocument::Compact);
    m_buffers.clear();
    addRecent(name);
    updateAutosaveInterval();
    m_window->updateStatus();
    return true;
}

bool SessionManager::close(QString *error)
{
    m_cancelled = false;
    if (m_name.isEmpty()) {
        if (error)
            *error = tr("No session is open");
        return false;
    }
    if (!save(error, Unsaved::Keep))
        return false;
    if (!closeAllWindows(error))
        return false;
    m_autosaveTimer->stop();
    SessionStore::unlock(m_name);
    forgetWritten();
    m_name.clear();
    m_window->updateStatus();
    return true;
}

void SessionManager::finish()
{
    // Clean exit: no more autosaves, the lock goes.
    m_autosaveTimer->stop();
    waitForWriter();
    if (!m_name.isEmpty())
        SessionStore::unlock(m_name);
}

// ------------------------------------------------------------ restore

EditorChild *SessionManager::restoreDocument(const QJsonObject &j)
{
    const QString path = j.value(QStringLiteral("path")).toString();
    const QString bufferFile = j.value(QStringLiteral("buffer")).toString();
    bool haveBuffer = false;
    const QByteArray buffer = bufferFile.isEmpty() ? QByteArray() : SessionStore::readBuffer(m_name, bufferFile, &haveBuffer);
    const bool onDisk = !path.isEmpty() && QFileInfo(path).isFile();
    if (!onDisk && !haveBuffer && path.isEmpty() && !j.contains(QStringLiteral("untitled")))
        return nullptr;
    if (!onDisk && !haveBuffer && !path.isEmpty()) {
        // Gone (or on a mount that is not there): a placeholder, unless
        // Options > General > Session says to leave such files out.
        if (Prefs::text(QStringLiteral("general.missingFiles")) == QLatin1String("drop"))
            return nullptr;
        return restoreMissing(path, j.value(QStringLiteral("document")).toObject());
    }

    const QJsonObject pendingState = j.value(QStringLiteral("document")).toObject();
    if (onDisk && !haveBuffer && m_lazy) {
        // Lazy: the window now, the text when it is first shown or used.
        auto *e = new EditorChild;
        e->setFilePath(path);
        e->setProperty("pnqtPendingState", pendingState.toVariantMap());
        m_window->addChild(e);
        e->setPendingLoad(
            [path, pendingState](EditorChild *doc) {
                doc->setProperty("pnqtPendingState", QVariant());
                QString err;
                if (doc->load(path, &err))
                    doc->applySessionState(pendingState);
                else
                    doc->setMissing(true);
            },
            false);
        return e;
    }

    auto *e = new EditorChild;
    QString error;
    if (onDisk && !e->load(path, &error)) {
        delete e;
        return nullptr;
    }
    if (!onDisk && !path.isEmpty())
        e->setFilePath(path);   // the file is missing: keep the path, the text is unsaved
    if (j.contains(QStringLiteral("untitled")))
        e->setUntitledNumber(j.value(QStringLiteral("untitled")).toInt());
    m_window->addChild(e);
    const QJsonObject state = j.value(QStringLiteral("document")).toObject();
    if (haveBuffer) {
        e->restoreUnsavedText(buffer);
        bool haveUndo = false;
        const QString undoFile = j.value(QStringLiteral("undo")).toString();
        const QByteArray undo = undoFile.isEmpty() ? QByteArray() : SessionStore::readBuffer(m_name, undoFile, &haveUndo);
        if (!haveUndo || !restoreUndo(e->editor(), undo)) {
            // Unmodified new documents stay unmodified.
            if (!j.value(QStringLiteral("modified")).toBool(true))
                e->editor()->send(SCI_SETSAVEPOINT);
        }
        // The disk version the edits started from (for "changed on disk").
        const EditorChild::DiskState base = jsonDisk(j.value(QStringLiteral("base")).toObject());
        if (base.isValid())
            e->setDiskState(base);
        if (e->isModified())
            ++m_restoredUnsaved;
        if (onDisk && base.isValid() && EditorChild::diskStateOf(path).sha1 != base.sha1 && e->isModified())
            offerConflict(e);
        else if (!onDisk && !path.isEmpty())
            e->showInfoBar(tr("%1 no longer exists on disk. Your unsaved text is kept; saving writes the file again.")
                               .arg(QDir::toNativeSeparators(path)),
                           {{tr("Save"), tr("Write the file again"), [e] { if (e->save()) e->hideInfoBar(); }},
                            {tr("Save As..."), tr("Save the text under another name"),
                             [e] { if (e->saveAs()) e->hideInfoBar(); }}});
    }
    e->applySessionState(state);
    return e;
}

void SessionManager::offerConflict(EditorChild *e)
{
    // The file changed on disk since the unsaved edits started.
    e->setProperty("pnqtDiskWarning", true);
    QPointer<EditorChild> doc(e);
    MainWindow *w = m_window;
    auto done = [doc] {
        if (!doc)
            return;
        doc->setProperty("pnqtDiskWarning", false);
        doc->hideInfoBar();
        emit doc->stateChanged();
    };
    e->showInfoBar(
        tr("File changed on disk since your edits."),
        {{tr("Compare"), tr("Show your text and the file on disk side by side (Diff Result)"),
          [w, doc] {
              if (!doc)
                  return;
              QString error;
              const DiffWindow::Source disk = DiffWindow::fromSavedVersion(doc, &error);
              if (error.isEmpty())
                  w->openDiff(DiffWindow::fromEditor(doc), disk);
          }},
         {tr("Keep Mine"), tr("Keep your text; saving will overwrite the file on disk"),
          [doc, done] {
              if (doc)
                  doc->setDiskState(EditorChild::diskStateOf(doc->filePath()));
              done();
          }},
         {tr("Load Disk Version"), tr("Replace your text with the file on disk (Undo brings your text back)"),
          [doc, done] {
              QString error;
              if (doc && doc->loadDiskVersion(&error))
                  done();
          }}});
    emit e->stateChanged();
}

EditorChild *SessionManager::restoreMissing(const QString &path, const QJsonObject &state)
{
    // A placeholder: no text, greyed tab; Locate... picks the file, Close
    // closes it. Activating the window tries the path again (network or
    // removable drives that come back).
    auto *e = new EditorChild;
    e->setFilePath(path);
    e->setMissing(true);
    e->setProperty("pnqtPendingState", state.toVariantMap());
    m_window->addChild(e);
    QPointer<EditorChild> doc(e);
    e->showInfoBar(tr("File not found: %1").arg(QDir::toNativeSeparators(path)),
                   {{tr("Locate..."), tr("Choose where the file is now"),
                     [this, doc] {
                         if (!doc)
                             return;
                         const QString found = QFileDialog::getOpenFileName(
                             m_window, tr("Locate %1").arg(QFileInfo(doc->filePath()).fileName()),
                             QFileInfo(doc->filePath()).absolutePath());
                         if (!found.isEmpty())
                             loadMissing(doc, found);
                     }},
                    {tr("Close"), tr("Close this window"), [doc] {
                         if (doc)
                             doc->close();
                     }}});
    return e;
}

bool SessionManager::loadMissing(EditorChild *e, const QString &path)
{
    if (!e || !e->isMissing() || !QFileInfo(path).isFile())
        return false;
    e->setMissing(false);
    e->setReadOnly(false);
    QString error;
    if (!e->load(path, &error)) {
        e->setMissing(true);
        return false;
    }
    e->hideInfoBar();
    e->applySessionState(QJsonObject::fromVariantMap(e->property("pnqtPendingState").toMap()));
    e->setProperty("pnqtPendingState", QVariant());
    return true;
}

void SessionManager::retryMissing(QMdiSubWindow *w)
{
    if (auto *e = qobject_cast<EditorChild *>(w); e && e->isMissing())
        loadMissing(e, e->filePath());
}

QMdiSubWindow *SessionManager::restoreWindow(const QJsonObject &j, const QHash<QString, EditorChild *> &documents)
{
    const QString kind = j.value(QStringLiteral("kind")).toString();
    if (kind == QLatin1String("document"))
        return restoreDocument(j);
    if (kind != QLatin1String("diff"))
        return nullptr;
    const QJsonArray sides = j.value(QStringLiteral("sides")).toArray();
    if (sides.size() != 2)
        return nullptr;
    DiffWindow::Source src[2];
    for (int i = 0; i < 2; ++i) {
        const QJsonObject o = sides[i].toObject();
        EditorChild *e = documents.value(o.value(QStringLiteral("editor")).toString());
        const QString path = o.value(QStringLiteral("path")).toString();
        if (e) {
            src[i] = DiffWindow::fromEditor(e);
        } else if (!path.isEmpty() && QFileInfo(path).isFile()) {
            QString error;
            src[i] = DiffWindow::fromFile(path, &error);
            if (!error.isEmpty())
                return nullptr;
            src[i].readOnlyReason = o.value(QStringLiteral("readOnlyReason")).toString();
        } else if (o.contains(QStringLiteral("buffer"))) {
            bool ok = false;
            const QByteArray text = SessionStore::readBuffer(m_name, o.value(QStringLiteral("buffer")).toString(), &ok);
            if (!ok)
                return nullptr;
            src[i] = DiffWindow::fromText(o.value(QStringLiteral("title")).toString(), text);
        } else {
            return nullptr;   // the text came from a window that is gone
        }
        const QString title = o.value(QStringLiteral("title")).toString();
        if (!title.isEmpty())
            src[i].title = title;
        const QString scheme = o.value(QStringLiteral("scheme")).toString();
        if (!scheme.isEmpty())
            src[i].schemeName = scheme;
    }
    DiffWindow *d = m_window->openDiff(src[0], src[1]);
    if (d && j.value(QStringLiteral("viewMode")).toString() == QLatin1String("overlay"))
        d->setViewMode(DiffWindow::ViewMode::Overlay);
    return d;
}

void SessionManager::restoreProjects(const QJsonObject &p)
{
    Projects::Workspace *ws = m_window->m_workspace;
    if (!ws || !ws->isEmpty() || p.isEmpty())
        return;
    const QString group = p.value(QStringLiteral("group")).toString();
    if (!group.isEmpty()) {
        ws->load(group);
    } else {
        for (const QJsonValue &f : p.value(QStringLiteral("open")).toArray())
            ws->openProject(f.toString());
        ws->name = p.value(QStringLiteral("name")).toString();
        ws->modified = false;
    }
    const QString active = p.value(QStringLiteral("active")).toString();
    for (const auto &project : ws->projects())
        if (project->fileName == active)
            ws->setActiveProject(project.get());
    if (!ws->isEmpty())
        ws->notifyChanged();
}

int SessionManager::restore(const QJsonObject &json)
{
    MainWindow *w = m_window;
    m_restoredUnsaved = 0;
    // No status bar/command updates per window: they would load every
    // lazily restored document. One update at the end.
    w->m_restoring = true;
    w->m_mdi->setUpdatesEnabled(false);
    w->m_tabStrip->hide();
    if (Prefs::flag(QStringLiteral("general.restoreFindResults")) && json.contains(QStringLiteral("findResults")))
        w->findResultsPane()->restoreResults(json.value(QStringLiteral("findResults")).toObject());
    const auto restoring = qScopeGuard([w] {
        w->m_restoring = false;
        w->m_mdi->setUpdatesEnabled(true);
        w->updateTabBar();
        w->updateStatus();
    });
    const QJsonObject app = json.value(QStringLiteral("app")).toObject();
    if (!app.isEmpty()) {
        w->restoreGeometry(QByteArray::fromBase64(app.value(QStringLiteral("geometry")).toString().toLatin1()));
        w->restoreState(QByteArray::fromBase64(app.value(QStringLiteral("state")).toString().toLatin1()));
        QStringList panes;
        for (const QJsonValue &p : app.value(QStringLiteral("panes")).toArray())
            panes << p.toString();
        w->m_startPanes = panes;   // created after the first paint
    }

    // Documents first (diff windows may refer to them), in creation order.
    struct Restored {
        QMdiSubWindow *window;
        QJsonObject json;
    };
    QList<Restored> restored;
    QHash<QString, EditorChild *> documents;
    QList<QJsonObject> diffs;
    int count = 0;
    for (const QJsonValue &v : json.value(QStringLiteral("windows")).toArray()) {
        const QJsonObject j = v.toObject();
        if (j.value(QStringLiteral("kind")).toString() == QLatin1String("diff")) {
            diffs << j;
            continue;
        }
        if (QMdiSubWindow *sub = restoreWindow(j, documents)) {
            // The id becomes part of file names when the session is saved:
            // one that is not a plain name is replaced by a new one.
            const QString id = j.value(QStringLiteral("id")).toString();
            if (SessionStore::isFileName(id))
                sub->setProperty("pnqtSessionId", id);
            if (auto *e = qobject_cast<EditorChild *>(sub))
                documents.insert(id, e);
            restored << Restored{sub, j};
            ++count;
        }
    }
    for (const QJsonObject &j : diffs)
        if (QMdiSubWindow *sub = restoreWindow(j, documents)) {
            if (SessionStore::isFileName(j.value(QStringLiteral("id")).toString()))
                sub->setProperty("pnqtSessionId", j.value(QStringLiteral("id")).toString());
            restored << Restored{sub, j};
        }

    // Geometry (normal first; maximised windows last, as the MDI area
    // maximises every window that becomes active after a maximised one).
    QMdiSubWindow *active = nullptr;
    bool activeMaximized = false;
    for (const Restored &r : restored) {
        QRect g = jsonRect(r.json.value(QStringLiteral("geometry")));
        // Sessions saved before the fix kept minimized windows at icon size.
        if (g.isValid() && MainWindow::looksIconic(r.window, g))
            g = w->normalGeometryOf(r.window);
        r.window->showNormal();
        if (g.isValid()) {
            r.window->setGeometry(g);
            r.window->setProperty("pnqtNormalGeometry", g);
        }
        if (r.json.value(QStringLiteral("active")).toBool()) {
            active = r.window;
            activeMaximized = r.json.value(QStringLiteral("state")).toString() == QLatin1String("maximized");
        }
    }
    // Z-order: activate from the bottom up; then the active one on top.
    QList<Restored> byZ = restored;
    std::stable_sort(byZ.begin(), byZ.end(), [](const Restored &a, const Restored &b) {
        return a.json.value(QStringLiteral("z")).toInt() < b.json.value(QStringLiteral("z")).toInt();
    });
    for (const Restored &r : byZ)
        r.window->raise();   // stacking order; activating each would be slower
    for (const Restored &r : restored)
        if (r.json.value(QStringLiteral("state")).toString() == QLatin1String("minimized"))
            r.window->showMinimized();
    // Tab order as it was.
    QList<Restored> byTab = restored;
    std::stable_sort(byTab.begin(), byTab.end(), [](const Restored &a, const Restored &b) {
        return a.json.value(QStringLiteral("tab")).toInt(INT_MAX) < b.json.value(QStringLiteral("tab")).toInt(INT_MAX);
    });
    for (int i = 0; i < byTab.size(); ++i) {
        const int from = w->m_tabs->indexOf(byTab[i].window);
        if (from >= 0 && from != i)
            w->m_tabs->moveTab(from, i);
    }
    if (active) {
        w->m_mdi->setActiveSubWindow(active);
        if (activeMaximized)
            active->showMaximized();
    }
    restoreProjects(json.value(QStringLiteral("projects")).toObject());
    return count;
}

int SessionManager::load(const QString &name)
{
    m_name = name;
    QJsonObject json;
    bool fromBackup = false;
    if (!SessionStore::read(name, &json, &fromBackup, nullptr)) {
        if (name != QLatin1String("default"))
            return 0;
        json = SessionStore::migrateFromIni();   // version 0: pnqt.ini
        if (json.isEmpty())
            return 0;
    }
    return restore(json);
}
