#include "session/SessionManager.h"

#include "app/DocumentTabBar.h"
#include "app/MainWindow.h"
#include "diff/DiffWindow.h"
#include "editor/EditorChild.h"
#include "prefs/Registry.h"
#include "projects/Project.h"
#include "session/SessionStore.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QDockWidget>
#include <QFileInfo>
#include <QJsonArray>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QUuid>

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

} // namespace

SessionManager::SessionManager(MainWindow *window) : QObject(window), m_window(window), m_name(QStringLiteral("default")) {}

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
    const QRect normal = w->isMaximized() || w->isMinimized() ? w->normalGeometry() : w->geometry();
    j.insert(QStringLiteral("geometry"), rectJson(normal.isValid() ? normal : w->geometry()));
    j.insert(QStringLiteral("state"), stateName(w));
    if (auto *e = qobject_cast<EditorChild *>(w)) {
        j.insert(QStringLiteral("kind"), QStringLiteral("document"));
        if (e->isUntitled())
            j.insert(QStringLiteral("untitled"), e->untitledNumber());
        else
            j.insert(QStringLiteral("path"), e->filePath());
        j.insert(QStringLiteral("modified"), e->isModified());
        j.insert(QStringLiteral("state"), stateName(w));
        j.insert(QStringLiteral("document"), e->sessionState());
    } else if (auto *d = qobject_cast<DiffWindow *>(w)) {
        // Diff Result: the two sources, recomputed on restore.
        j.insert(QStringLiteral("kind"), QStringLiteral("diff"));
        QJsonArray sides;
        for (int side : {0, 1}) {
            const DiffWindow::Source &s = d->source(side);
            QJsonObject o{{QStringLiteral("title"), s.title}, {QStringLiteral("path"), s.path},
                          {QStringLiteral("scheme"), s.schemeName},
                          {QStringLiteral("readOnlyReason"), s.readOnlyReason}};
            if (s.editor)
                o.insert(QStringLiteral("editor"), windowId(s.editor));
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

QJsonObject SessionManager::capture()
{
    MainWindow *w = m_window;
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
    return json;
}

bool SessionManager::save(QString *error)
{
    if (m_name.isEmpty())
        return true;
    return SessionStore::write(m_name, capture(), error);
}

// ------------------------------------------------------------ restore

EditorChild *SessionManager::restoreDocument(const QJsonObject &j)
{
    const QString path = j.value(QStringLiteral("path")).toString();
    if (path.isEmpty() || !QFileInfo(path).isFile())
        return nullptr;
    auto *e = new EditorChild;
    QString error;
    if (!e->load(path, &error)) {
        delete e;
        return nullptr;
    }
    m_window->addChild(e);
    e->applySessionState(j.value(QStringLiteral("document")).toObject());
    return e;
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
        } else {
            return nullptr;   // the text came from somewhere that is gone (clipboard, closed window)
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
            const QString id = j.value(QStringLiteral("id")).toString();
            if (!id.isEmpty())
                sub->setProperty("pnqtSessionId", id);
            if (auto *e = qobject_cast<EditorChild *>(sub))
                documents.insert(id, e);
            restored << Restored{sub, j};
            ++count;
        }
    }
    for (const QJsonObject &j : diffs)
        if (QMdiSubWindow *sub = restoreWindow(j, documents)) {
            sub->setProperty("pnqtSessionId", j.value(QStringLiteral("id")).toString());
            restored << Restored{sub, j};
        }

    // Geometry (normal first; maximised windows last, as the MDI area
    // maximises every window that becomes active after a maximised one).
    QMdiSubWindow *active = nullptr;
    bool activeMaximized = false;
    for (const Restored &r : restored) {
        const QRect g = jsonRect(r.json.value(QStringLiteral("geometry")));
        r.window->showNormal();
        if (g.isValid())
            r.window->setGeometry(g);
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
        w->m_mdi->setActiveSubWindow(r.window);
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
