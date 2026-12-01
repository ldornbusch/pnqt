#pragma once

#include <QDialog>
#include <QImage>
#include <QPixmap>
#include <QTextDocument>
#include <QWidget>

class QTimer;

// Help > About: "The Legend of the Multiple Document Interface" on a
// parchment scroll, scrolling slowly (one line about every two seconds),
// starting over after the end. It pauses while the mouse is over it; the
// wheel or dragging scrolls by hand. Darker parchment in night mode.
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

    QSize sizeHint() const override { return {560, 380}; }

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
    void paintRod(QPainter &p, const QRect &r) const;

    QTextDocument m_doc;
    QString m_markdown;
    QTimer *m_timer;
    qint64 m_lastTick = 0;
    qreal m_offset = 0;
    qreal m_speed = 10;
    bool m_hovered = false;
    bool m_dragging = false;
    int m_dragY = 0;
    QPixmap m_paper;     // cached parchment (size / theme)
    bool m_night = false;
    QColor m_ink, m_heading, m_paperLight, m_paperDark, m_wood, m_woodDark;
};

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(QWidget *parent = nullptr);
    LegendScroll *scroll() const { return m_scroll; }

private:
    LegendScroll *m_scroll;
};
