#pragma once

#include <QDialog>
#include <QImage>
#include <QPixmap>
#include <QTextDocument>
#include <QWidget>

class QTimer;

// Help > About: "The Legend of the Multiple Document Interface" on an old
// parchment scroll: an upright sheet with torn, burnt edges between a thin
// top roll and a thicker bottom roll (spiral ends, light from the top
// left). The sheet is gently curved (half a sine wave, kCurve pixels) and
// the text follows the curve: it comes out from behind the bottom roll,
// rises slowly (one line about every two seconds) and disappears where the
// paper bends back into the top roll; after the end it starts over. It
// pauses while the mouse is over it; the wheel or dragging scrolls by hand.
// Darker parchment in night mode.
class LegendScroll : public QWidget {
    Q_OBJECT
public:
    explicit LegendScroll(QWidget *parent = nullptr);

    void setMarkdown(const QString &markdown);
    QString plainText() const { return m_doc.toPlainText(); }

    // Top of the visible text in document pixels (negative: the text is
    // still coming in from the bottom).
    qreal offset() const { return m_offset; }
    void setOffset(qreal offset);
    qreal speed() const { return m_speed; }   // pixels per second
    bool isPaused() const { return m_hovered || m_dragging; }
    QRect textRect() const;                     // where the text is drawn
    qreal documentHeight() const { return m_doc.size().height(); }

    QSize sizeHint() const override { return {460, 560}; }

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void step();
    void applyTheme();
    void layoutText();
    void wrapAround();
    // Geometry (widget coordinates, before the curve).
    struct Layout {
        QRectF sheet;      // between the roll centres
        QRectF topRoll;
        QRectF bottomRoll;
        QRect text;        // text area: from the top roll's upper edge to under the bottom roll
        qreal radius = 0;  // of the top roll
        qreal axis = 0;    // y of the top roll's axis: above it the sheet runs over the roll
        qreal arc = 0;     // length of paper over the visible quarter of the roll
    };
    static qreal surfaceRow(const Layout &l, qreal y, qreal *step, qreal *angle);
    Layout geometry() const;
    qreal curve(qreal y) const;   // horizontal shift of row y
    void buildLayers();
    // `smoothTop`: rows at the top that go over the top roll (clean edges).
    void paintSheet(QPainter &p, const QRectF &r, qreal smoothTop) const;
    void paintTopRoll(QPainter &p, const QRectF &r) const;
    void paintBottomRoll(QPainter &p, const QRectF &r) const;
    // The end of a roll seen end-on; `clockwise`: the paper goes in from
    // above (bottom roll), else it comes out downwards (top roll). The
    // outer layer leaves the disc at the back, towards `tailTo` (y; the
    // centre's y: not drawn).
    void paintSpiral(QPainter &p, const QPointF &centre, qreal rx, qreal ry, qreal turns, bool clockwise,
                     qreal tailTo) const;

    QTextDocument m_doc;
    QString m_markdown;
    QTimer *m_timer;
    qint64 m_lastTick = 0;
    qreal m_offset = 0;
    qreal m_speed = 10;
    bool m_hovered = false;
    bool m_dragging = false;
    int m_dragY = 0;
    QPixmap m_back;      // cached: the curved sheet with its shadow (size / theme)
    QPixmap m_front;     // cached: the rolls, drawn over the text
    bool m_night = false;
    QColor m_ink, m_heading, m_paper, m_paperEdge, m_paperBurnt;
};

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(QWidget *parent = nullptr);
    LegendScroll *scroll() const { return m_scroll; }

private:
    void showLicences();
    LegendScroll *m_scroll;
};
