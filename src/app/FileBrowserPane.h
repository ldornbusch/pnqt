#pragma once

#include <QDockWidget>

class QComboBox;
class QFileSystemModel;
class QToolButton;
class QTreeView;

// PN's File Browser pane (View > Windows > File Browser). PN showed the
// Windows shell tree; here: a file system tree (QFileSystemModel, which
// watches the disk, so it stays current) with a folder box on top
// (home, the file system root or drives, recent folders, typed paths) and
// a button that goes to the active document's folder. Double-click opens a
// file (or switches to it). Right-click: Open, Open Containing Folder,
// Copy Path, Show Hidden Files, Refresh.
class FileBrowserPane : public QDockWidget {
    Q_OBJECT
public:
    explicit FileBrowserPane(QWidget *parent = nullptr);

    QString rootPath() const;
    void setRootPath(const QString &dir);
    // Shows `file` (selects it), changing the root if it is outside.
    void reveal(const QString &file);
    QTreeView *tree() const { return m_tree; }
    QFileSystemModel *model() const { return m_model; }
    void setShowHidden(bool on);

signals:
    void openRequested(const QStringList &files);
    void followRequested(const QStringList &files);   // Open and Follow
    // The pane wants the active document's path (for "go to current file").
    void currentFileRequested();

private:
    void showMenu(const QPoint &pos);
    void fillRoots();

    QFileSystemModel *m_model;
    QTreeView *m_tree;
    QComboBox *m_root;
    QToolButton *m_up;
    QToolButton *m_current;
};
