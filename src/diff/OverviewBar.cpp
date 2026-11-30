#include "diff/OverviewBar.h"

#include <QMouseEvent>
#include <QPainter>

OverviewBar::OverviewBar(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("overviewBar"));
    setFixedWidth(14);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Overview of all changes: click to go there"));
}

void OverviewBar::setRows(int rows)
{
    m_rows = std::max(1, rows);
    update();
}

void OverviewBar::setMarks(std::vector<Mark> marks)
{
    m_marks = std::move(marks);
    update();
}

void OverviewBar::setVisibleRows(int first, int count)
{
    if (first == m_first && count == m_visible)
        return;
    m_first = first;
    m_visible = count;
    update();
}

int OverviewBar::yOf(int row) const
{
    return int(double(row) / m_rows * height());
}

int OverviewBar::rowAt(int y) const
{
    return std::clamp(int(double(y) / std::max(1, height()) * m_rows), 0, m_rows - 1);
}

void OverviewBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QPalette &pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));
    // The visible part.
    QColor shade = pal.color(QPalette::Text);
    shade.setAlpha(40);
    p.fillRect(QRect(0, yOf(m_first), width(), std::max(3, yOf(m_first + m_visible) - yOf(m_first))), shade);
    // Marks: at least 3 px tall, so single lines in long files show.
    for (const Mark &m : m_marks) {
        const int y = yOf(m.first);
        const int h = std::max(3, yOf(m.first + m.count) - y);
        p.fillRect(QRect(2, y, width() - 4, h), m.colour);
    }
    p.setPen(pal.color(QPalette::Mid));
    p.drawLine(0, 0, 0, height());
}

void OverviewBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        emit rowRequested(rowAt(int(event->position().y())));
}

void OverviewBar::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton)
        emit rowRequested(rowAt(int(event->position().y())));
}
