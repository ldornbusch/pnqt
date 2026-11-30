#pragma once

#include <QMainWindow>
#include <QStringList>

class EditorChild;
class QActionGroup;
class QLabel;
class QMdiArea;
class QMenu;

// PN's main frame: MDI area with document windows, menus, toolbar and
// status bar. Milestone 1 has the core File/Edit/View/Window commands; the
// full PN menu set follows in milestone 2.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    EditorChild *newDocument();
    // Opens files (or activates them if already open). Errors are shown.
    void openFiles(const QStringList &paths);
    EditorChild *activeEditor() const;
    QList<EditorChild *> editors() const;

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void createActions();
    EditorChild *addChild(EditorChild *child);
    EditorChild *findEditor(const QString &path) const;
    void updateStatus();
    void updateSchemeMenu();
    void updateWindowMenu();
    void updateNightModeActions();
    void updateMdiBackground();
    void openDialog();
    void saveAll();
    void about();

    QMdiArea *m_mdi;
    QAction *m_toolbarMenuSlot = nullptr;
    QMenu *m_schemeMenu = nullptr;
    QMenu *m_windowMenu = nullptr;
    QActionGroup *m_nightGroup = nullptr;
    QList<QAction *> m_docActions;   // enabled only with an active document
    QLabel *m_posLabel;
    QLabel *m_schemeLabel;
    QLabel *m_encodingLabel;
    QLabel *m_eolLabel;
    QString m_lastDir;
};
