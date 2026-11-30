#pragma once

#include <QTabBar>

class QMdiSubWindow;

// PN's document tabs above (or below) the MDI area: one tab per window,
// kept in sync by MainWindow. Middle-click closes, tabs can be reordered,
// right-click opens the tab context menu.
class DocumentTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit DocumentTabBar(QWidget *parent = nullptr);

    void addEditor(QMdiSubWindow *e);
    void removeEditor(QMdiSubWindow *e);
    void updateEditor(QMdiSubWindow *e);   // title, tooltip
    void setCurrentEditor(QMdiSubWindow *e);
    QMdiSubWindow *editorAt(int index) const;
    int indexOf(QMdiSubWindow *e) const;

signals:
    void editorActivated(QMdiSubWindow *e);
    void editorCloseRequested(QMdiSubWindow *e);
    void editorContextMenu(QMdiSubWindow *e, const QPoint &globalPos);

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
};
