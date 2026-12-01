#pragma once

#include "tools/Scripts.h"

#include <QDockWidget>

class QFileSystemWatcher;
class QTimer;
class QTreeWidget;

// PN's Scripts pane (View > Windows > Scripts, Alt+F10): groups -> scripts
// from <config>/scripts (updated when the folder changes). Double-click or
// Enter runs a script on the active document. Context menu: Run, Edit,
// New Script, Open Scripts Folder, Refresh.
class ScriptsPane : public QDockWidget {
    Q_OBJECT
public:
    explicit ScriptsPane(QWidget *parent = nullptr);

    QTreeWidget *tree() const { return m_tree; }
    void refresh();

signals:
    void runRequested(const Scripts::Script &script);
    void editRequested(const QString &path);
    void newScriptRequested();

private:
    void showMenu(const QPoint &pos);
    void watch();

    QTreeWidget *m_tree;
    QVector<Scripts::Script> m_scripts;
    QFileSystemWatcher *m_watcher;
    QTimer *m_reload;
};
