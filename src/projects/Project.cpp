#include "projects/Project.h"

#include "editor/TextFile.h"
#include "settings/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>
#include <functional>

namespace Projects {

namespace {

QString absolute(const QString &base, const QString &path)
{
    QString p = path;
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));   // PN files come from Windows
    const QString clean = QDir::cleanPath(QDir(base).absoluteFilePath(p));
    // A path on another computer (//host/share) stays one, also where the
    // system does not know such paths: it is written back as it was read.
    if (p.startsWith(QLatin1String("//")) && !clean.startsWith(QLatin1String("//")))
        return QLatin1Char('/') + clean;
    return clean;
}

QString relative(const QString &base, const QString &path)
{
    if (path.startsWith(QLatin1String("//")))
        return path;
    return QDir(base).relativeFilePath(path);
}

// Copies the current element (reader at its StartElement) verbatim.
// Copies the reader's start element with its attributes and namespace
// declarations (PN's template settings live in the template's namespace;
// the reader does not report xmlns as attributes).
void copyStartElement(const QXmlStreamReader &r, QXmlStreamWriter &w)
{
    w.writeStartElement(r.qualifiedName().toString());
    for (const QXmlStreamNamespaceDeclaration &d : r.namespaceDeclarations()) {
        if (d.prefix().isEmpty())
            w.writeAttribute(QStringLiteral("xmlns"), d.namespaceUri().toString());
        else
            w.writeAttribute(QStringLiteral("xmlns:") + d.prefix().toString(), d.namespaceUri().toString());
    }
    w.writeAttributes(r.attributes());
}

QString captureElement(QXmlStreamReader &r)
{
    QString out;
    QXmlStreamWriter w(&out);
    int depth = 0;
    do {
        switch (r.tokenType()) {
        case QXmlStreamReader::StartElement:
            ++depth;
            copyStartElement(r, w);
            break;
        case QXmlStreamReader::EndElement:
            --depth;
            w.writeEndElement();
            break;
        case QXmlStreamReader::Characters:
            if (!r.isWhitespace())
                w.writeCharacters(r.text().toString());
            break;
        default:
            break;
        }
        if (depth == 0)
            break;
        r.readNext();
    } while (!r.atEnd());
    return out;
}

void writeExtra(QXmlStreamWriter &w, const QStringList &extra)
{
    for (const QString &xml : extra) {
        // Re-emit through a reader so indentation and escaping stay valid.
        QXmlStreamReader r(xml);
        while (!r.atEnd()) {
            r.readNext();
            switch (r.tokenType()) {
            case QXmlStreamReader::StartElement:
                copyStartElement(r, w);
                break;
            case QXmlStreamReader::EndElement:
                w.writeEndElement();
                break;
            case QXmlStreamReader::Characters:
                if (!r.isWhitespace())
                    w.writeCharacters(r.text().toString());
                break;
            default:
                break;
            }
        }
    }
}

} // namespace

// ------------------------------------------------------------ network paths

namespace {
const QString kHostsKey = QStringLiteral("projects/networkHosts");
}

QString networkHost(const QString &path)
{
    QString p = path;
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (!p.startsWith(QLatin1String("//")))
        return {};
    const QStringList parts = p.mid(2).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    QString host = parts.value(0);
    // \\?\UNC\host\share is the long form; \\?\C:\ is this computer.
    if (host == QLatin1String("?") || host == QLatin1String("."))
        host = parts.value(1).compare(QLatin1String("UNC"), Qt::CaseInsensitive) == 0 ? parts.value(2) : QString();
    return host.toLower();
}

bool networkHostAllowed(const QString &host)
{
    return host.isEmpty() || Settings::ini().value(kHostsKey).toStringList().contains(host);
}

void allowNetworkHost(const QString &host)
{
    if (networkHostAllowed(host))
        return;
    QStringList hosts = Settings::ini().value(kHostsKey).toStringList();
    hosts << host;
    Settings::ini().setValue(kHostsKey, hosts);
}

bool userReached(Node *node)
{
    bool changed = false;
    for (Node *n = node; n; n = n->parent)
        if (!networkHostAllowed(n->netHost)) {
            allowNetworkHost(n->netHost);
            changed = true;
        }
    return changed;
}

// ------------------------------------------------------------ Node

bool Node::waitsForUser() const
{
    for (const Node *n = this; n; n = n->parent)
        if (!networkHostAllowed(n->netHost))
            return true;
    return false;
}

bool Node::inMagicFolder() const
{
    return generated || kind == MagicFolderNode;
}

Project *Node::project() const
{
    const Node *n = this;
    while (n->parent)
        n = n->parent;
    return n->kind == ProjectNode ? static_cast<Project *>(const_cast<Node *>(n)) : nullptr;
}

QString Node::baseDir() const
{
    if (kind == MagicFolderNode || (generated && kind == FolderNode))
        return path;
    if (kind == FileNode)
        return QFileInfo(path).absolutePath();
    if (kind == ProjectNode)
        return QFileInfo(static_cast<const Project *>(this)->fileName).absolutePath();
    return parent ? parent->baseDir() : QDir::currentPath();
}

QString Node::displayName() const
{
    return kind == FileNode ? QFileInfo(path).fileName() : name;
}

Node *Node::add(std::unique_ptr<Node> child)
{
    child->parent = this;
    Node *raw = child.get();
    // Folders before files (as PN); otherwise in insertion order.
    auto pos = children.end();
    if (raw->isFolder())
        pos = std::find_if(children.begin(), children.end(), [](const auto &c) { return !c->isFolder(); });
    children.insert(pos, std::move(child));
    return raw;
}

std::unique_ptr<Node> Node::take(Node *child)
{
    auto it = std::find_if(children.begin(), children.end(), [child](const auto &c) { return c.get() == child; });
    if (it == children.end())
        return nullptr;
    std::unique_ptr<Node> out = std::move(*it);
    children.erase(it);
    out->parent = nullptr;
    return out;
}

int Node::indexOf(const Node *child) const
{
    for (size_t i = 0; i < children.size(); ++i)
        if (children[i].get() == child)
            return int(i);
    return -1;
}

QString Node::key() const
{
    QString k = QString::number(int(kind)) + QLatin1Char(':') + (kind == FileNode ? path : name);
    return parent ? parent->key() + QLatin1Char('/') + k : k;
}

// ------------------------------------------------------------ magic folders

bool matches(const QString &patterns, const QString &name)
{
    const QStringList list = patterns.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    if (list.isEmpty())
        return true;
#ifdef Q_OS_WIN
    const auto cs = QRegularExpression::CaseInsensitiveOption;
#else
    const auto cs = QRegularExpression::NoPatternOption;
#endif
    for (const QString &p : list) {
        const QString t = p.trimmed();
        if (t.isEmpty())
            continue;
        if (t == QLatin1String("*.*") || t == QLatin1String("*"))
            return true;
        const QRegularExpression re(QRegularExpression::wildcardToRegularExpression(t), cs);
        if (re.match(name).hasMatch())
            return true;
    }
    return false;
}

void scan(Node *folder)
{
    // Settings come from the magic folder itself.
    const Node *magic = folder;
    while (magic && magic->kind != Node::MagicFolderNode)
        magic = magic->parent;
    if (!magic || folder->waitsForUser())
        return;
    folder->children.clear();
    folder->scanned = true;
    QDir dir(folder->path);
    const auto entries = dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
                                           QDir::Name | QDir::IgnoreCase | QDir::DirsFirst);
    for (const QFileInfo &fi : entries) {
        auto n = std::make_unique<Node>();
        n->generated = true;
        n->path = fi.absoluteFilePath();
        if (fi.isDir()) {
            // Not through links to folders: a link back up the tree would
            // have no end, and what is behind one is not part of this folder.
            if (fi.isSymLink() || fi.isJunction())
                continue;
            if (!magic->excludeFolders.isEmpty() && matches(magic->excludeFolders, fi.fileName()))
                continue;
            n->kind = Node::FolderNode;
            n->name = fi.fileName();
        } else {
            if (!matches(magic->filter, fi.fileName()))
                continue;
            if (!magic->excludeFiles.isEmpty() && matches(magic->excludeFiles, fi.fileName()))
                continue;
            n->kind = Node::FileNode;
        }
        folder->add(std::move(n));
    }
}

QStringList allFiles(Node *node)
{
    QStringList out;
    if (node->waitsForUser())
        return out;
    if (node->kind == Node::FileNode) {
        out << node->path;
        return out;
    }
    if (node->inMagicFolder() && !node->scanned)
        scan(node);
    for (const auto &c : node->children)
        out << allFiles(c.get());
    return out;
}

Node *findFile(Node *node, const QString &absolutePath)
{
    if (node->kind == Node::FileNode)
        return node->path == absolutePath ? node : nullptr;
    if (node->inMagicFolder()) {
        // Only look into magic folders that contain the path.
        if (!absolutePath.startsWith(node->path + QLatin1Char('/')))
            return nullptr;
        if (!node->scanned)
            scan(node);
    }
    for (const auto &c : node->children)
        if (Node *n = findFile(c.get(), absolutePath))
            return n;
    return nullptr;
}

// ------------------------------------------------------------ Project XML

bool Project::fromXml(const QByteArray &xml, const QString &file, QString *error)
{
    children.clear();
    extraXml.clear();
    fileName = QFileInfo(file).absoluteFilePath();
    const QString base = QFileInfo(fileName).absolutePath();
    QXmlStreamReader r(xml);
    std::vector<Node *> stack;
    bool seenProject = false;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const QStringView tag = r.name();
            const auto a = r.attributes();
            if (!seenProject) {
                if (tag != QLatin1String("Project")) {
                    if (error)
                        *error = QCoreApplication::translate("Projects", "Not a project file");
                    return false;
                }
                seenProject = true;
                name = a.value(QLatin1String("name")).toString();
                typeId = a.value(QLatin1String("typeId")).toString();
                stack.push_back(this);
                continue;
            }
            Node *parent = stack.back();
            auto n = std::make_unique<Node>();
            if (tag == QLatin1String("Folder")) {
                n->kind = FolderNode;
                n->name = a.value(QLatin1String("name")).toString();
            } else if (tag == QLatin1String("MagicFolder")) {
                n->kind = MagicFolderNode;
                n->name = a.value(QLatin1String("name")).toString();
                n->path = absolute(parent->baseDir(), a.value(QLatin1String("path")).toString());
                n->netHost = networkHost(a.value(QLatin1String("path")).toString());
                n->filter = a.value(QLatin1String("filter")).toString();
                n->excludeFiles = a.value(QLatin1String("excludeFiles")).toString();
                n->excludeFolders = a.value(QLatin1String("excludeFolders")).toString();
            } else if (tag == QLatin1String("File")) {
                n->kind = FileNode;
                n->path = absolute(base, a.value(QLatin1String("path")).toString());
                n->netHost = networkHost(a.value(QLatin1String("path")).toString());
            } else {
                parent->extraXml << captureElement(r);
                continue;
            }
            Node *raw = parent->add(std::move(n));
            stack.push_back(raw);
        } else if (r.isEndElement()) {
            if (!stack.empty())
                stack.pop_back();
        }
    }
    if (r.hasError() || !seenProject) {
        if (error)
            *error = r.hasError() ? QCoreApplication::translate("Projects", "Line %1: %2").arg(r.lineNumber()).arg(r.errorString()) : QCoreApplication::translate("Projects", "Not a project file");
        return false;
    }
    if (name.isEmpty())
        name = QFileInfo(fileName).completeBaseName();
    modified = false;
    missing = false;
    return true;
}

bool Project::load(const QString &file, QString *error)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        fileName = QFileInfo(file).absoluteFilePath();
        name = QFileInfo(file).completeBaseName();
        missing = true;
        loadError = f.errorString();
        if (error)
            *error = loadError;
        return false;
    }
    QString err;
    if (!fromXml(f.readAll(), file, &err)) {
        name = QFileInfo(file).completeBaseName();
        missing = true;
        loadError = err;
        if (error)
            *error = err;
        return false;
    }
    loadError.clear();
    return true;
}

QByteArray Project::toXml() const
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(true);
    w.setAutoFormattingIndent(1);
    w.writeStartDocument();
    const QString base = QFileInfo(fileName).absolutePath();
    std::function<void(const Node *)> contents = [&](const Node *n) {
        writeExtra(w, n->extraXml);
        for (const auto &c : n->children) {
            if (c->generated)
                continue;
            switch (c->kind) {
            case FolderNode:
                w.writeStartElement(QStringLiteral("Folder"));
                w.writeAttribute(QStringLiteral("name"), c->name);
                contents(c.get());
                w.writeEndElement();
                break;
            case MagicFolderNode:
                w.writeStartElement(QStringLiteral("MagicFolder"));
                w.writeAttribute(QStringLiteral("name"), c->name);
                w.writeAttribute(QStringLiteral("path"), relative(n->baseDir(), c->path));
                w.writeAttribute(QStringLiteral("filter"), c->filter);
                w.writeAttribute(QStringLiteral("excludeFiles"), c->excludeFiles);
                w.writeAttribute(QStringLiteral("excludeFolders"), c->excludeFolders);
                writeExtra(w, c->extraXml);   // its generated children are not saved
                w.writeEndElement();
                break;
            case FileNode:
                w.writeStartElement(QStringLiteral("File"));
                w.writeAttribute(QStringLiteral("path"), relative(base, c->path));
                writeExtra(w, c->extraXml);
                w.writeEndElement();
                break;
            case ProjectNode:
                break;
            }
        }
    };
    w.writeStartElement(QStringLiteral("Project"));
    w.writeAttribute(QStringLiteral("name"), name);
    if (!typeId.isEmpty())
        w.writeAttribute(QStringLiteral("typeId"), typeId);
    contents(this);
    w.writeEndElement();
    w.writeEndDocument();
    return out;
}

bool Project::save(QString *error)
{
    if (!TextFile::writeAtomic(fileName, toXml(), error))
        return false;
    modified = false;
    missing = false;
    return true;
}

// ------------------------------------------------------------ Workspace

void Workspace::setActiveProject(Project *p)
{
    if (m_active == p)
        return;
    m_active = p;
    emit activeProjectChanged(p);
}

Project *Workspace::addProject(std::unique_ptr<Project> p)
{
    Project *raw = p.get();
    m_projects.push_back(std::move(p));
    modified = true;
    if (!m_active)
        setActiveProject(raw);
    emit changed(nullptr);
    return raw;
}

Project *Workspace::openProject(const QString &file, QString *error)
{
    // Asked for by name: wherever it is, the user reached for it.
    allowNetworkHost(networkHost(file));
    const QString abs = QFileInfo(file).absoluteFilePath();
    for (const auto &p : m_projects)
        if (p->fileName == abs) {
            // One a project group named on a network computer: now the
            // user asks for it.
            if (userReached(p.get())) {
                p->load(abs, error);
                emit changed(nullptr);
            }
            return p.get();
        }
    auto p = std::make_unique<Project>();
    p->load(abs, error);   // a missing project is still listed (grayed out), as PN
    return addProject(std::move(p));
}

void Workspace::removeProject(Project *p)
{
    auto it = std::find_if(m_projects.begin(), m_projects.end(), [p](const auto &x) { return x.get() == p; });
    if (it == m_projects.end())
        return;
    std::unique_ptr<Project> keep = std::move(*it);   // alive during the signals
    m_projects.erase(it);
    modified = true;
    if (m_active == p)
        setActiveProject(m_projects.empty() ? nullptr : m_projects.front().get());
    emit changed(nullptr);
}

void Workspace::clear()
{
    // Alive until everyone has heard about it.
    std::vector<std::unique_ptr<Project>> old = std::move(m_projects);
    m_projects.clear();
    name.clear();
    fileName.clear();
    modified = false;
    setActiveProject(nullptr);
    emit changed(nullptr);
}

QList<Project *> Workspace::modifiedProjects() const
{
    QList<Project *> out;
    for (const auto &p : m_projects)
        if (p->modified)
            out << p.get();
    return out;
}

QByteArray Workspace::toXml(const QString &file) const
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(true);
    w.setAutoFormattingIndent(1);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("Workspace"));
    w.writeAttribute(QStringLiteral("name"), name);
    const QString base = QFileInfo(file).absolutePath();
    for (const auto &p : m_projects) {
        w.writeStartElement(QStringLiteral("Project"));
        w.writeAttribute(QStringLiteral("path"), relative(base, p->fileName));
        w.writeEndElement();
    }
    w.writeEndElement();
    w.writeEndDocument();
    return out;
}

bool Workspace::save(const QString &file, QString *error)
{
    if (!TextFile::writeAtomic(file, toXml(file), error))
        return false;
    fileName = QFileInfo(file).absoluteFilePath();
    modified = false;
    return true;
}

bool Workspace::load(const QString &file, QString *error)
{
    allowNetworkHost(networkHost(file));
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    QXmlStreamReader r(&f);
    QStringList paths, hosts;
    QString wsName;
    bool seen = false;
    const QString base = QFileInfo(file).absolutePath();
    while (!r.atEnd()) {
        r.readNext();
        if (!r.isStartElement())
            continue;
        if (!seen) {
            if (r.name() != QLatin1String("Workspace")) {
                if (error)
                    *error = QCoreApplication::translate("Projects", "Not a project group file");
                return false;
            }
            seen = true;
            wsName = r.attributes().value(QLatin1String("name")).toString();
        } else if (r.name() == QLatin1String("Project")) {
            paths << absolute(base, r.attributes().value(QLatin1String("path")).toString());
            hosts << networkHost(r.attributes().value(QLatin1String("path")).toString());
        }
    }
    if (r.hasError() || !seen) {
        if (error)
            *error = r.hasError() ? QCoreApplication::translate("Projects", "Line %1: %2").arg(r.lineNumber()).arg(r.errorString()) : QCoreApplication::translate("Projects", "Not a project group file");
        return false;
    }
    clear();
    QSignalBlocker block(this);
    name = wsName.isEmpty() ? QFileInfo(file).completeBaseName() : wsName;
    for (int i = 0; i < paths.size(); ++i) {
        if (networkHostAllowed(hosts[i])) {
            openProject(paths[i]);
            continue;
        }
        // On a network computer the user has not reached for: listed, not read.
        auto p = std::make_unique<Project>();
        p->fileName = paths[i];
        p->name = QFileInfo(paths[i]).completeBaseName();
        p->netHost = hosts[i];
        p->missing = true;
        p->loadError = QCoreApplication::translate("Projects", "It is on the network computer \"%1\" and was not read. "
                                                               "Open it with File > Open Project(s) to load it.")
                           .arg(hosts[i]);
        addProject(std::move(p));
    }
    fileName = QFileInfo(file).absoluteFilePath();
    modified = false;
    block.unblock();
    emit activeProjectChanged(m_active);
    emit changed(nullptr);
    return true;
}

} // namespace Projects
