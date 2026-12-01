#pragma once

#include <QByteArray>
#include <QFrame>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QRect>

class QDockWidget;
class QGraphicsOpacityEffect;
class QLabel;
class QMainWindow;
class QPropertyAnimation;
class QTimer;
class QToolBar;
class QToolButton;

// A pane or toolbar shown as a panel inside the window during focus mode:
// a title bar to drag it (inside the window), a close button and a size
// grip. Panels stay inside our own window, so this works the same on
// Wayland (no positioning of top-level windows).
class FocusPanel : public QFrame {
    Q_OBJECT
public:
    FocusPanel(const QString &title, QWidget *content, bool resizable, QWidget *parent);
    QWidget *content() const { return m_content; }
    QWidget *takeContent();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QWidget *m_content;
    QWidget *m_title = nullptr;
    QPoint m_dragOffset;
    bool m_dragging = false;
};

// View > Focus Mode (Ctrl+Shift+F11): the window goes full screen without a
// frame; menu bar, toolbars, panes and status bar step aside. The visible
// toolbars and panes float as panels at about their docked positions. The
// menu bar comes back with Alt or at the top edge; a small exit button
// fades in near the top-right corner; Esc leaves when nothing else needs
// it. Leaving restores the exact layout (window state, geometry, docks,
// toolbars).
class FocusMode : public QObject {
    Q_OBJECT
public:
    explicit FocusMode(QMainWindow *window);
    ~FocusMode() override;

    bool isActive() const { return m_active; }
    void enter();
    void leave();
    void toggle() { m_active ? leave() : enter(); }

    // For tests.
    QList<FocusPanel *> panels() const;
    QToolButton *exitButton() const { return m_exit; }
    bool menuBarShown() const;
    // Shows/hides the menu bar and exit button for the cursor position
    // (window coordinates); called by a timer.
    void track(const QPoint &pos);

signals:
    void activeChanged(bool active);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Moved {
        QPointer<QDockWidget> dock;      // a pane, or
        QPointer<QToolBar> toolBar;      // a toolbar
        QPointer<FocusPanel> panel;
        QWidget *content = nullptr;      // the dock's widget while it is in the panel
        Qt::ToolBarArea toolBarArea = Qt::TopToolBarArea;
    };
    void adopt(QDockWidget *dock, const QRect &before, const QSize &oldSize);
    void adopt(QToolBar *tb, const QRect &before, const QSize &oldSize);
    QRect placed(const QRect &before, const QSize &oldSize, const QSize &panelSize) const;
    bool escapeIsFree() const;
    void showExit(bool show);
    void adoptNewDocks();

    QMainWindow *m_window;
    bool m_active = false;
    // Saved on entry.
    Qt::WindowStates m_windowState;
    QByteArray m_geometry;
    QByteArray m_state;
    bool m_menuVisible = true;
    bool m_statusVisible = true;
    QList<Moved> m_moved;
    QToolButton *m_exit = nullptr;
    QGraphicsOpacityEffect *m_exitOpacity = nullptr;
    QPropertyAnimation *m_exitFade = nullptr;
    bool m_exitShown = false;
    bool m_menuAuto = false;      // shown by Alt or the top edge
    QTimer *m_tracker = nullptr;
    bool m_altAlone = false;
};
