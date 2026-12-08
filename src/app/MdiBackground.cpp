#include "app/MdiBackground.h"

#include "editor/SnapshotOpacityEffect.h"
#include "prefs/Registry.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QMoveEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>

namespace MdiBackground {

namespace {

QColor mix(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t), float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t));
}

void paintGradient(QPainter &p, const QRect &r, const QColor &c1, const QColor &c2, const QString &direction)
{
    if (direction == QLatin1String("radial")) {
        QRadialGradient g(r.center(), std::hypot(r.width(), r.height()) / 2.0);
        g.setColorAt(0, c1);
        g.setColorAt(1, c2);
        p.fillRect(r, g);
        return;
    }
    QPointF end = r.bottomLeft();
    if (direction == QLatin1String("horizontal"))
        end = r.topRight();
    else if (direction == QLatin1String("diagonal"))
        end = r.bottomRight();
    QLinearGradient g(r.topLeft(), end);
    g.setColorAt(0, c1);
    g.setColorAt(1, c2);
    p.fillRect(r, g);
}

} // namespace

bool Settings::operator==(const Settings &o) const
{
    return mode == o.mode && color1 == o.color1 && color2 == o.color2 && direction == o.direction && image == o.image
           && imageMode == o.imageMode && dim == o.dim && base == o.base && accent == o.accent;
}

Settings fromOptions(bool night, const QColor &base, const QColor &accent)
{
    const QString p = QStringLiteral("background.") + (night ? QStringLiteral("night.") : QStringLiteral("light."));
    Settings s;
    s.mode = Prefs::text(p + QStringLiteral("mode"));
    s.color1 = QColor(Prefs::text(p + QStringLiteral("color1")).trimmed());
    s.color2 = QColor(Prefs::text(p + QStringLiteral("color2")).trimmed());
    s.direction = Prefs::text(p + QStringLiteral("direction"));
    s.image = Prefs::text(p + QStringLiteral("image")).trimmed();
    s.imageMode = Prefs::text(p + QStringLiteral("imageMode"));
    s.dim = Prefs::number(p + QStringLiteral("dim"));
    s.base = base;
    s.accent = accent;
    return s;
}

QPixmap render(const Settings &s, const QSize &size, bool *tiled, QString *error, const QImage *preloaded)
{
    if (tiled)
        *tiled = false;
    const QSize sz = size.expandedTo(QSize(1, 1));
    QPixmap out(sz);
    out.fill(s.base);
    const QRect r(QPoint(0, 0), sz);
    if (s.mode == QLatin1String("plain"))
        return out;
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    if (s.mode == QLatin1String("image") && !s.image.isEmpty()) {
        QImage img;
        if (preloaded) {
            img = *preloaded;
        } else {
            QImageReader reader(s.image);
            reader.setAutoTransform(true);
            img = reader.read();
            if (img.isNull() && error)
                *error = QCoreApplication::translate("MdiBackground", "Background image %1: %2").arg(s.image, reader.errorString());
        }
        if (!img.isNull()) {
            const double dim = std::clamp(s.dim, 0, 90) / 100.0;
            QColor veil = s.base;
            veil.setAlphaF(float(dim));
            if (s.imageMode == QLatin1String("tile")) {
                QPixmap tile = QPixmap::fromImage(img);
                QPainter tp(&tile);
                tp.fillRect(tile.rect(), veil);
                tp.end();
                if (tiled)
                    *tiled = true;
                return tile;
            }
            if (s.imageMode == QLatin1String("stretch")) {
                p.drawImage(r, img);
            } else if (s.imageMode == QLatin1String("center")) {
                p.drawImage(QPoint((sz.width() - img.width()) / 2, (sz.height() - img.height()) / 2), img);
            } else {   // fill: cover the area, crop the overflow evenly
                const QSize scaled = img.size().scaled(sz, Qt::KeepAspectRatioByExpanding);
                const QRect target(QPoint((sz.width() - scaled.width()) / 2, (sz.height() - scaled.height()) / 2), scaled);
                p.drawImage(target, img);
            }
            p.fillRect(r, veil);
            return out;
        }
    }
    // Gradients: own colours, or from the theme: the base colour, slightly
    // lighter at the start and tinted toward the accent at the end.
    QColor c1 = s.color1, c2 = s.color2;
    if (s.mode != QLatin1String("gradient") || !c1.isValid())
        c1 = s.base.lightnessF() < 0.5 ? s.base.lighter(135) : s.base.lighter(112);
    if (s.mode != QLatin1String("gradient") || !c2.isValid())
        c2 = mix(s.base.lightnessF() < 0.5 ? s.base.darker(115) : s.base.darker(108), s.accent, 0.22);
    paintGradient(p, r, c1, c2, s.direction.isEmpty() ? QStringLiteral("diagonal") : s.direction);
    return out;
}

void Area::setPicture(const QPixmap &picture, bool tiled)
{
    m_picture = picture;
    m_tiled = tiled;
    viewport()->update();
}

void Area::paintEvent(QPaintEvent *event)
{
    QPainter p(viewport());
    if (m_picture.isNull()) {
        p.fillRect(event->rect(), background());
        return;
    }
    if (m_tiled)
        p.fillRect(event->rect(), QBrush(m_picture));
    else if (m_picture.size() == maximumViewportSize())
        p.drawPixmap(event->rect(), m_picture, event->rect());   // 1:1, scroll bars crop it
    else   // the window is being resized: scaled while a new one is on its way
        p.drawPixmap(QRect(QPoint(0, 0), maximumViewportSize()), m_picture);
}

bool Area::eventFilter(QObject *object, QEvent *event)
{
    auto *window = qobject_cast<QMdiSubWindow *>(object);
    if (!window)
        return QMdiArea::eventFilter(object, event);
    switch (event->type()) {
    case QEvent::MouseButtonPress:
        if (static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
            dropped();   // a release we never saw
            m_dragged = window;
        }
        break;
    case QEvent::MouseButtonRelease:
        if (static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
            const bool result = QMdiArea::eventFilter(object, event);
            dropped();
            return result;
        }
        break;
    case QEvent::Move:
    case QEvent::Resize:
        // Moved without a button down: the release went somewhere else
        // (the focus was taken during the drag). The drag is over.
        if (window == m_dragged && !(QGuiApplication::mouseButtons() & Qt::LeftButton))
            dropped();
        if (window == m_dragged && !window->isMaximized() && !window->isMinimized()) {
            if (!m_held)
                freeze(true);
            m_held = true;
            return false;   // the window gets it, QMdiArea not yet
        }
        break;
    case QEvent::Hide:
    case QEvent::WindowStateChange:
        if (window == m_dragged)
            dropped();
        break;
    default:
        break;
    }
    return QMdiArea::eventFilter(object, event);
}

// See-through windows draw a picture of themselves while one is dragged:
// the dragged one and those it passes over (SnapshotOpacityEffect).
void Area::freeze(bool on)
{
    for (QMdiSubWindow *w : subWindowList())
        for (SnapshotOpacityEffect *effect : w->findChildren<SnapshotOpacityEffect *>())
            effect->setFrozen(on);
}

void Area::dropped()
{
    QMdiSubWindow *window = m_dragged;
    const bool held = m_held;
    m_dragged = nullptr;
    m_held = false;
    if (held)
        freeze(false);
    if (window && held) {
        // What QMdiArea missed: one move with the final position.
        QMoveEvent move(window->pos(), window->pos());
        QMdiArea::eventFilter(window, &move);
    }
}

void Area::scrollContentsBy(int dx, int dy)
{
    QMdiArea::scrollContentsBy(dx, dy);
    viewport()->update();   // repaint all of it, not just the uncovered strip
}

QPixmap Cache::get(const Settings &s, const QSize &size, bool *tiled, QString *error)
{
    if (m_pixmap.isNull() || !(s == m_settings) || (!m_tiled && size != m_size)) {
        m_settings = s;
        m_size = size;
        m_error.clear();
        const QImage *img = nullptr;
        if (s.mode == QLatin1String("image") && !s.image.isEmpty()) {
            const QDateTime time = QFileInfo(s.image).lastModified();
            if (s.image != m_imagePath || time != m_imageTime) {
                m_imagePath = s.image;
                m_imageTime = time;
                QImageReader reader(s.image);
                reader.setAutoTransform(true);
                m_image = reader.read();
                m_imageError = m_image.isNull() ? QCoreApplication::translate("MdiBackground", "Background image %1: %2")
                                                      .arg(s.image, reader.errorString())
                                                : QString();
            }
            img = m_image.isNull() ? nullptr : &m_image;
            m_error = m_imageError;
        }
        m_pixmap = render(s, size, &m_tiled, img ? nullptr : &m_error, img);
        ++m_renders;
    }
    if (tiled)
        *tiled = m_tiled;
    if (error)
        *error = m_error;
    return m_pixmap;
}

} // namespace MdiBackground
