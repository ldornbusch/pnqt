#pragma once

#include <QColor>
#include <QDateTime>
#include <QImage>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QPixmap>
#include <QPointer>
#include <QSize>
#include <QString>

// The background behind the document windows (Options > Fonts and Colours >
// Window Background), separately for light and night mode: a gradient from
// the theme (default), the plain theme colour, an own gradient, or an image
// (fill, stretch, centre, tile) blended toward the theme colour by `dim`.
//
// Rendered once per size and settings into a pixmap (cached), so painting
// the MDI area costs nothing.
namespace MdiBackground {

struct Settings {
    QString mode = QStringLiteral("theme");      // theme, plain, gradient, image
    QColor color1, color2;                       // invalid: from the theme
    QString direction = QStringLiteral("diagonal");   // vertical, horizontal, diagonal, radial
    QString image;
    QString imageMode = QStringLiteral("fill");  // fill, stretch, center, tile
    int dim = 0;                                 // 0..90 %
    // From the theme / palette:
    QColor base;                                 // the plain background (palette Dark)
    QColor accent;                               // tint of the theme gradient (palette Highlight)

    bool operator==(const Settings &o) const;
};

// Reads the options for light (`night` false) or night mode; `base` and
// `accent` come from the current palette.
Settings fromOptions(bool night, const QColor &base, const QColor &accent);

// The background for an area of `size`. Tiled images return the (dimmed)
// tile itself; `tiled` tells the caller to use it as a repeating brush.
// `image`: the decoded image if the caller has it (else it is read).
QPixmap render(const Settings &s, const QSize &size, bool *tiled = nullptr, QString *error = nullptr,
               const QImage *image = nullptr);

// Cache: renders only when settings or size changed.
class Cache {
public:
    QPixmap get(const Settings &s, const QSize &size, bool *tiled, QString *error = nullptr);
    void clear() { m_pixmap = {}; }
    int renders() const { return m_renders; }   // for tests

private:
    Settings m_settings;
    QSize m_size;
    QPixmap m_pixmap;
    bool m_tiled = false;
    QString m_error;
    int m_renders = 0;
    // The decoded image, read once per file (and again when it changes).
    QString m_imagePath;
    QDateTime m_imageTime;
    QImage m_image;
    QString m_imageError;
};

// The MDI area with this background. The picture is made for the whole area
// (maximumViewportSize(), as if there were no scroll bars) and painted 1:1:
// scroll bars that come and go while a window is dragged over the edge only
// crop it at the right and bottom, nothing is rendered or scaled again. It
// also stays fixed to the visible area: QMdiArea would otherwise scroll the painted pixels along with the
// windows (when one sticks out and scroll bars appear) and fill only the newly
// exposed strip, so the picture tore apart.
class Area : public QMdiArea {
public:
    using QMdiArea::QMdiArea;
    void setPicture(const QPixmap &picture, bool tiled);
    // Sees the events of the document windows (QMdiArea filters them).
    // While the mouse drags or resizes one, its moves are kept from
    // QMdiArea, which would adjust the scroll bars for every step: they are
    // painted each time, with the frame and main window behind them, and
    // coming and going they resize the visible area. That made dragging a
    // window over the edge stutter. The scroll bars follow at the drop.
    // See-through windows are frozen for the same time (freeze()).
    bool eventFilter(QObject *object, QEvent *event) override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void scrollContentsBy(int dx, int dy) override;

private:
    void dropped();
    void freeze(bool on);

    QPointer<QMdiSubWindow> m_dragged;   // the left button is down on this window
    bool m_held = false;                 // moves were kept back
    QPixmap m_picture;
    bool m_tiled = false;
};

} // namespace MdiBackground
