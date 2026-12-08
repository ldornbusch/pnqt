#pragma once

#include "projects/Project.h"
#include "projects/ProjectTemplate.h"

#include <QDialog>
#include <QDockWidget>
#include <QFileIconProvider>
#include <QPointer>
#include <QTreeWidget>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QListWidget;
class QTabWidget;
class QTreeWidget;

// PN's New Project dialog: the project templates as an icon list, name and
// folder (plus: start with a magic folder of that folder, so the project
// shows its files at once).
class NewProjectDialog : public QDialog {
    Q_OBJECT
public:
    explicit NewProjectDialog(const QString &folder, QWidget *parent = nullptr);
    QString name() const;
    QString folder() const;
    QString fileName() const;   // folder/name.pnproj
    bool magicFolder() const;
    QString templateId() const;   // "" = no template

private:
    void validate();
    QLineEdit *m_name;
    QComboBox *m_folder;
    QCheckBox *m_magic;
    QListWidget *m_template;
    QPushButton *m_ok;
};

// Properties of a project node: name and path, magic-folder filters, and
// the settings of the project's template (PN's project/file properties):
// projects choose their template. As PN: a tree of the pages (General and
// each template group, with its categories) on the left, the page on the
// right; plus a Help button.
class NodePropertiesDialog : public QDialog {
    Q_OBJECT
public:
    explicit NodePropertiesDialog(Projects::Node *node, QWidget *parent = nullptr);
    // Applies the edits; true if something changed.
    bool apply(Projects::Node *node) const;
    QTabWidget *tabs() const { return m_tabs; }   // the pages (tab bar hidden)
    QTreeWidget *pageTree() const { return m_pages; }

private:
    struct Field {
        QString group, category, name;
        Projects::TemplateProperty::Type type;
        QWidget *widget;
        QString initial;
    };
    void buildTemplateTabs(const Projects::ProjectTemplate *t);
    void syncPageTree();
    static QString fieldValue(const Field &f);

    Projects::Node *m_node;
    QTabWidget *m_tabs = nullptr;
    QTreeWidget *m_pages = nullptr;
    QComboBox *m_template = nullptr;
    QVector<Field> m_fields;
    QString m_ns;
    QLineEdit *m_name = nullptr;
    QLineEdit *m_filter = nullptr;
    QLineEdit *m_excludeFiles = nullptr;
    QLineEdit *m_excludeFolders = nullptr;
};

// Accepts dropped files (add them) and internal moves.
class ProjectTree : public QTreeWidget {
    Q_OBJECT
public:
    using QTreeWidget::QTreeWidget;
    std::function<bool(QDropEvent *)> dropHandler;
    std::function<bool(QDragMoveEvent *)> dragHandler;

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
};

// The Projects pane (View > Windows > Project, Alt+F6): the project group,
// its projects, folders, magic folders and files, with PN's context menus.
class ProjectsPane : public QDockWidget {
    Q_OBJECT
public:
    explicit ProjectsPane(Projects::Workspace *workspace, QWidget *parent = nullptr);

    QTreeWidget *tree() const { return m_tree; }
    Projects::Node *nodeOf(QTreeWidgetItem *item) const;
    QTreeWidgetItem *itemOf(const Projects::Node *node) const;
    QList<Projects::Node *> selectedNodes() const;
    // Shows the menu PN shows for these nodes (tests call it with exec = false).
    QMenu *contextMenu(QTreeWidgetItem *item, QWidget *parent);
    void rebuild();

    // Context menu commands (public for tests and MainWindow).
    void addFiles(Projects::Node *folder, const QStringList &files);
    Projects::Node *addFolder(Projects::Node *parent, const QString &name);
    Projects::Node *addMagicFolder(Projects::Node *parent, const QString &dir);
    bool renameNode(Projects::Node *node, const QString &name, QString *error);
    void removeNode(Projects::Node *node);
    bool deleteNode(Projects::Node *node, QString *error);   // from disk (to the trash)
    void sortFolders(Projects::Node *folder);
    bool moveNode(Projects::Node *node, Projects::Node *target);

signals:
    void openFiles(const QStringList &files);
    void followFiles(const QStringList &files);   // Open and Follow
    void compareFiles(const QString &left, const QString &right);
    void fileRenamed(const QString &from, const QString &to);
    void fileDeleted(const QString &path);
    void newProjectRequested();
    void addExistingProjectRequested();

private:
    void fillItem(QTreeWidgetItem *item, Projects::Node *node);
    QTreeWidgetItem *makeItem(Projects::Node *node);
    void addChildren(QTreeWidgetItem *item, Projects::Node *node);
    void reached(Projects::Node *node);
    void openAll(Projects::Node *node);
    void changed(Projects::Node *node);   // marks the project modified, refreshes
    void startRename(QTreeWidgetItem *item);
    void showProperties(Projects::Node *node);
    void addFilesDialog(Projects::Node *folder);
    void addMagicFolderDialog(Projects::Node *folder);
    void newFileInMagicFolder(Projects::Node *folder);
    void newFolder(Projects::Node *folder);
    QIcon iconFor(const Projects::Node *node) const;

    QPointer<Projects::Workspace> m_ws;
    ProjectTree *m_tree;
    QTreeWidgetItem *m_root = nullptr;
    bool m_building = false;
    QFileIconProvider m_icons;
};
