#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

// PN projects: .pnproj files (one project) and .ppg project groups
// ("workspaces"), same XML as PN 2.4 so files can be shared:
//
//   <Project name="App" typeId="...">
//     <Folder name="Docs"> <File path="docs/readme.txt"/> </Folder>
//     <MagicFolder name="src" path="src" filter="*.cpp;*.h"
//                  excludeFiles="*.o" excludeFolders="CVS;.svn;.hg;.git"/>
//     <File path="main.cpp"/>
//   </Project>
//
//   <Workspace name="All"> <Project path="app/App.pnproj"/> </Workspace>
//
// Paths are stored relative to the project file (magic folders: relative
// to their parent's folder). Elements we do not know (PN's per-node user
// data, project-template settings) are kept as they are and written back.
namespace Projects {

class Project;

struct Node {
    enum Kind { ProjectNode, FolderNode, MagicFolderNode, FileNode };
    Kind kind = FileNode;
    QString name;            // folders, projects (files: file name)
    QString path;            // files: absolute file; magic folders: absolute dir
    // Magic folders: semicolon-separated wildcards.
    QString filter;          // include (empty: all)
    QString excludeFiles;
    QString excludeFolders;
    QStringList extraXml;    // unknown child elements, verbatim
    Node *parent = nullptr;
    std::vector<std::unique_ptr<Node>> children;
    bool scanned = false;    // magic folders (and their sub folders): read from disk
    bool generated = false;  // part of a magic folder (not saved)
    // The network computer a path from a project file is on (see
    // networkHost); empty for everything else.
    QString netHost;

    // On a network computer the user has not reached for yet (this node or
    // a folder above it): its path is not looked at.
    bool waitsForUser() const;

    bool isFolder() const { return kind != FileNode; }
    bool inMagicFolder() const;   // generated, or a magic folder itself
    Project *project() const;
    // The folder new files/folders are relative to.
    QString baseDir() const;
    QString displayName() const;
    Node *add(std::unique_ptr<Node> child);   // keeps folders before files
    std::unique_ptr<Node> take(Node *child);
    int indexOf(const Node *child) const;
    // A stable id for view state: kind:name/... from the project.
    QString key() const;
};

class Project : public Node {
public:
    Project() { kind = ProjectNode; }

    QString fileName;        // the .pnproj
    QString typeId;
    bool modified = false;
    bool missing = false;    // could not be loaded (shown greyed out)
    QString loadError;

    bool load(const QString &file, QString *error = nullptr);
    bool save(QString *error = nullptr);   // to fileName
    QByteArray toXml() const;
    bool fromXml(const QByteArray &xml, const QString &file, QString *error = nullptr);
};

// A project file can name paths on other computers (\\host\share\..., also
// written //host/share/...). Looking at such a path, even to ask whether it
// exists, makes Windows log in at that computer, which gives it the user's
// password hash. So what a project file names there is left alone (no icon,
// no "does it exist", no reading of folders, not in searches) until the
// user reaches for it: opens the file, expands the folder. From then on
// that computer is known, also after a restart.
QString networkHost(const QString &path);   // lower case; empty: this computer
bool networkHostAllowed(const QString &host);
void allowNetworkHost(const QString &host);
// The user reached for this node: its computer is known from now on.
// Returns whether that changed anything.
bool userReached(Node *node);

// Fills (or refills) a magic folder from disk: sub folders become generated
// folders that fill themselves when first expanded (scan(child)).
void scan(Node *magicFolder);
// Wildcard list matching ("*.cpp;*.h"; empty matches everything).
bool matches(const QString &patterns, const QString &name);

// Every file of a node (magic folders: scanned completely); without what
// waits for the user.
QStringList allFiles(Node *node);
// The node of a file anywhere below `node`, or null.
Node *findFile(Node *node, const QString &absolutePath);

class Workspace : public QObject {
    Q_OBJECT
public:
    QString name;            // shown as the tree root
    QString fileName;        // the .ppg, empty if never saved
    bool modified = false;   // the project list or name changed

    const std::vector<std::unique_ptr<Project>> &projects() const { return m_projects; }
    Project *activeProject() const { return m_active; }
    void setActiveProject(Project *p);
    Project *addProject(std::unique_ptr<Project> p);
    Project *openProject(const QString &file, QString *error = nullptr);   // already open: that one
    void removeProject(Project *p);
    bool isEmpty() const { return m_projects.empty(); }
    void clear();

    bool load(const QString &file, QString *error = nullptr);
    bool save(const QString &file, QString *error = nullptr);
    QByteArray toXml(const QString &file) const;
    // Projects with unsaved changes.
    QList<Project *> modifiedProjects() const;

    // Something changed: structure (node null: everything) or names.
    void notifyChanged(Node *node = nullptr) { emit changed(node); }

signals:
    void changed(Projects::Node *node);
    void activeProjectChanged(Projects::Project *p);

private:
    std::vector<std::unique_ptr<Project>> m_projects;
    Project *m_active = nullptr;
};

} // namespace Projects
