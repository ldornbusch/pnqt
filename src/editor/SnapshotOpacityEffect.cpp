#include "editor/SnapshotOpacityEffect.h"

#include <QPainter>

void SnapshotOpacityEffect::setFrozen(bool on)
{
    if (on == m_frozen)
        return;
    m_frozen = on;
    m_shot = {};
    if (!on)
        update();   // what changed meanwhile
}

void SnapshotOpacityEffect::draw(QPainter *painter)
{
    if (!m_frozen) {
        ++m_renders;
        QGraphicsOpacityEffect::draw(painter);
        return;
    }
    // In the window's own coordinates, so the picture stays right when it
    // moves. A new one when the window was resized.
    const QSize size = sourceBoundingRect(Qt::LogicalCoordinates).size().toSize();
    if (m_shot.isNull() || m_shot.deviceIndependentSize().toSize() != size) {
        m_shot = sourcePixmap(Qt::LogicalCoordinates, &m_offset, QGraphicsEffect::NoPad);
        ++m_renders;
    }
    painter->save();
    painter->setOpacity(opacity());
    painter->drawPixmap(m_offset, m_shot);
    painter->restore();
}
