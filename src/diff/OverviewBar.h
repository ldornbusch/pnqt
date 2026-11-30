#pragma once

#include <QColor>
#include <QWidget>

#include <vector>

// A narrow strip showing where marks are in a whole document (or in the
// aligned rows of a Diff window): one coloured tick per range, the visible
// part shaded. Click or drag to scroll there.
class OverviewBar : public QWidget {
    Q_OBJECT
public:
    struct Mark {
        int first = 0;    // row
        int count = 1;    // rows
        QColor colour;
    };

    explicit OverviewBar(QWidget *parent = nullptr);

    void setRows(int rows);
    void setMarks(std::vector<Mark> marks);
    void setVisibleRows(int first, int count);
    int rows() const { return m_rows; }
    const std::vector<Mark> &marks() const { return m_marks; }

    // The row at a y position (for tests and clicks).
    int rowAt(int y) const;

    QSize sizeHint() const override { return QSize(14, 100); }

signals:
    // Asks to show this row in the middle of the view.
    void rowRequested(int row);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

private:
    int yOf(int row) const;

    int m_rows = 1;
    int m_first = 0;
    int m_visible = 0;
    std::vector<Mark> m_marks;
};
