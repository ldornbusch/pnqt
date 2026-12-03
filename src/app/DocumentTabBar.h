#pragma once

#include <QTabBar>
#include <QWidget>

class QAction;
class QMdiSubWindow;
class QToolButton;

// PN's document tabs above (or below) the MDI area: one tab per window,
// kept in sync by MainWindow. As PN: middle-click or double-click closes a
// tab, double-click on the empty strip makes a new document, tabs can be
// reordered, right-click opens the tab context menu, the selected tab is
// bold and a write-protected document shows a lock.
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
    void newDocumentRequested();

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
};

// The tab bar with PN's fixed buttons at its right end: scroll left,
// scroll right (always there, disabled when all tabs fit) and close (the
// active document). Qt's own scroll arrows are kept but take no space; ours
// press them.
class DocumentTabStrip : public QWidget {
    Q_OBJECT
public:
    explicit DocumentTabStrip(QWidget *parent = nullptr);
    DocumentTabBar *tabBar() const { return m_tabs; }
    // File > Close: icon, tooltip (with shortcut) and enabled state follow it.
    void setCloseAction(QAction *close);
    QToolButton *scrollLeftButton() const { return m_left; }
    QToolButton *scrollRightButton() const { return m_right; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void findQtArrows();
    void updateArrows();

    DocumentTabBar *m_tabs;
    QToolButton *m_left;
    QToolButton *m_right;
    QToolButton *m_close;
    QToolButton *m_qtLeft = nullptr;   // QTabBar's own scroll buttons
    QToolButton *m_qtRight = nullptr;
};
