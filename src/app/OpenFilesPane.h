#pragma once

#include <QDockWidget>

class QListWidget;
class QListWidgetItem;
class QMdiArea;
class QMdiSubWindow;

// PN's Open Files pane (View > Windows > Open Files): one row per document
// window, newest first, with an icon for modified / read-only and the full
// path as tooltip. A click switches to the window, right-click shows the
// tab menu for that window. Follows the active window.
class OpenFilesPane : public QDockWidget {
    Q_OBJECT
public:
    explicit OpenFilesPane(QMdiArea *mdi, QWidget *parent = nullptr);

    // Called for every new document window (MainWindow::addChild, diffs).
    void addWindow(QMdiSubWindow *w);
    QListWidget *list() const { return m_list; }
    QMdiSubWindow *windowAt(int row) const;

signals:
    // Right-click on a row: the window is active now; show the tab menu.
    void contextMenuRequested(QMdiSubWindow *w, const QPoint &globalPos);

private:
    QListWidgetItem *itemFor(const QMdiSubWindow *w) const;
    void updateRow(QMdiSubWindow *w);   // name, icon and tooltip of its row
    void activate(QListWidgetItem *item);
    void follow(QMdiSubWindow *w);

    QMdiArea *m_mdi;
    QListWidget *m_list;
};
