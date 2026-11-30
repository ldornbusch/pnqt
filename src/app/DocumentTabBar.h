#pragma once

#include <QTabBar>

class EditorChild;

// PN's document tabs above (or below) the MDI area: one tab per window,
// kept in sync by MainWindow. Middle-click closes, tabs can be reordered,
// right-click opens the tab context menu.
class DocumentTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit DocumentTabBar(QWidget *parent = nullptr);

    void addEditor(EditorChild *e);
    void removeEditor(EditorChild *e);
    void updateEditor(EditorChild *e);   // title, tooltip
    void setCurrentEditor(EditorChild *e);
    EditorChild *editorAt(int index) const;
    int indexOf(EditorChild *e) const;

signals:
    void editorActivated(EditorChild *e);
    void editorCloseRequested(EditorChild *e);
    void editorContextMenu(EditorChild *e, const QPoint &globalPos);

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
};
