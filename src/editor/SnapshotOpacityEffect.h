#pragma once

#include <QGraphicsOpacityEffect>
#include <QPixmap>
#include <QPoint>

// The transparency of a document window. Qt renders a widget with an effect
// anew, all of it with its children, every time any part of it is painted:
// when it moves, and when a window above or below it moves. Dragging a
// see-through window, or a window over one, cost a full rendering of the
// editor (and its minimap) per step.
//
// While frozen the effect draws a picture of the window taken at the first
// paint instead. The MDI area freezes all of them while the mouse drags a
// window (MdiBackground::Area) and releases them at the drop.
class SnapshotOpacityEffect : public QGraphicsOpacityEffect {
    Q_OBJECT
public:
    using QGraphicsOpacityEffect::QGraphicsOpacityEffect;

    void setFrozen(bool on);
    bool isFrozen() const { return m_frozen; }
    int renders() const { return m_renders; }   // of the window, for tests

protected:
    void draw(QPainter *painter) override;

private:
    bool m_frozen = false;
    QPixmap m_shot;
    QPoint m_offset;
    int m_renders = 0;
};
