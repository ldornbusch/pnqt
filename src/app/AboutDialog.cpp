#include "app/AboutDialog.h"

#include "schemes/ThemeManager.h"

#include <QAbstractTextDocumentLayout>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFile>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QFontDatabase>
#include <QTabWidget>
#include <QPushButton>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <cmath>
#include <utility>

namespace {

constexpr qreal kCurve = 16;     // amplitude of the sheet's curve (pixels)
constexpr int kTopRoll = 40;     // thickness of the top roll (the sheet curls back over it)
constexpr int kBottomRoll = 42;  // thickness of the bottom roll
constexpr qreal kTextInset = 0.10;   // text inset from the sheet's edges (of its width)

} // namespace

LegendScroll::LegendScroll(QWidget *parent) : QWidget(parent), m_timer(new QTimer(this))
{
    setObjectName(QStringLiteral("about.legend"));
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setMinimumSize(360, 240);
    setCursor(Qt::OpenHandCursor);
    setToolTip(tr("The Legend of the Multiple Document Interface: pauses while the mouse is here; "
                  "use the wheel or drag to scroll"));
    m_timer->setInterval(33);
    connect(m_timer, &QTimer::timeout, this, &LegendScroll::step);
    m_timer->start();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        applyTheme();
        update();
    });
    applyTheme();
}

void LegendScroll::setMarkdown(const QString &markdown)
{
    m_markdown = markdown;
    applyTheme();
    m_offset = 0;
    update();
}

void LegendScroll::applyTheme()
{
    m_night = ThemeManager::instance().isNight();
    if (m_night) {
        // The same parchment by candlelight: darker, light ink.
        m_paper = QColor(0x5e, 0x4e, 0x36);
        m_paperEdge = QColor(0x46, 0x37, 0x24);
        m_paperBurnt = QColor(0x24, 0x1a, 0x0f);
        m_ink = QColor(0xea, 0xd9, 0xb0);
        m_heading = QColor(0xe9, 0xa8, 0x5c);
    } else {
        m_paper = QColor(0xd9, 0xc3, 0x9a);
        m_paperEdge = QColor(0xa8, 0x86, 0x5a);
        m_paperBurnt = QColor(0x7a, 0x5a, 0x35);
        m_ink = QColor(0x4a, 0x34, 0x20);
        m_heading = QColor(0x6e, 0x2a, 0x12);
    }
    m_back = QPixmap();
    m_front = QPixmap();
    layoutText();
}

void LegendScroll::layoutText()
{
    // Old-book look: a serif face, headings centred in red-brown ink,
    // quotes in italics, the code line in a typewriter face.
    QFont body(QStringLiteral("Georgia"));
    body.setStyleHint(QFont::Serif);
    body.setFamilies({QStringLiteral("Georgia"), QStringLiteral("Palatino Linotype"), QStringLiteral("Palatino"),
                      QStringLiteral("URW Palladio L"), QStringLiteral("DejaVu Serif"), QStringLiteral("serif")});
    body.setPointSizeF(11.5);
    m_doc.setDefaultFont(body);
    m_doc.setDocumentMargin(0);
    m_doc.setMarkdown(m_markdown);
    QTextCursor c(&m_doc);
    for (QTextBlock b = m_doc.begin(); b.isValid(); b = b.next()) {
        c.setPosition(b.position());
        c.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
        QTextBlockFormat bf = b.blockFormat();
        QTextCharFormat cf;
        cf.setForeground(m_ink);
        if (bf.headingLevel() > 0) {
            bf.setAlignment(Qt::AlignHCenter);
            bf.setTopMargin(bf.headingLevel() == 1 ? 0 : 14);
            bf.setBottomMargin(8);
            cf.setForeground(m_heading);
            cf.setFontPointSize(bf.headingLevel() == 1 ? 17 : 13.5);
            cf.setFontWeight(QFont::Bold);
        } else if (bf.nonBreakableLines()) {   // the code line
            cf.setFontFamilies({QStringLiteral("DejaVu Sans Mono"), QStringLiteral("Consolas"), QStringLiteral("monospace")});
            cf.setFontPointSize(10);
            cf.setForeground(m_heading);
            bf.setAlignment(Qt::AlignHCenter);
            bf.setBackground(Qt::transparent);
        } else {
            bf.setLineHeight(118, QTextBlockFormat::ProportionalHeight);
            bf.setBottomMargin(6);
        }
        c.setBlockFormat(bf);
        c.mergeCharFormat(cf);
    }
    m_doc.setTextWidth(qMax(100, textRect().width()));
    // About one line every two seconds.
    m_speed = QFontMetricsF(body).lineSpacing() * 1.18 / 2.0;
}

LegendScroll::Layout LegendScroll::geometry() const
{
    // An upright sheet (about 2:3) in the middle; room at the sides for
    // the curve and the wider bottom roll.
    Layout l;
    const qreal h = height() - 8;
    const qreal maxWidth = width() - 2 * (kCurve + 16);
    const qreal sheetWidth = qMax<qreal>(120, qMin(maxWidth, h * 2.0 / 3.0));
    const qreal left = (width() - sheetWidth) / 2.0;
    l.topRoll = QRectF(left + 8, 4, sheetWidth - 16, kTopRoll);
    l.bottomRoll = QRectF(left - 10, height() - 4 - kBottomRoll, sheetWidth + 20, kBottomRoll);
    l.sheet = QRectF(left, l.topRoll.center().y(), sheetWidth, l.bottomRoll.center().y() - l.topRoll.center().y());
    const int inset = int(sheetWidth * kTextInset);
    // The text starts at the top roll's upper edge: there it disappears
    // over the roll.
    l.text = QRect(int(left) + inset, int(l.topRoll.top()), int(sheetWidth) - 2 * inset,
                   int(l.bottomRoll.center().y() - l.topRoll.top()));
    l.radius = kTopRoll / 2.0;
    l.axis = l.topRoll.center().y();
    l.arc = l.radius * M_PI / 2;
    return l;
}

qreal LegendScroll::surfaceRow(const Layout &l, qreal y, qreal *step, qreal *angle)
{
    // The sheet seen from the front: flat below the top roll's axis; above
    // it, the paper runs over the front quarter of the roll (radius R) and
    // turns away: screen y = axis - R sin(phi), arc length R phi. Returns
    // the arc length from the roll's top edge (0) down to row y.
    if (y >= l.axis) {
        *step = 1;
        *angle = 0;
        return l.arc + (y - l.axis);
    }
    const qreal phi = std::asin(qBound<qreal>(0, (l.axis - y) / l.radius, 1));
    *angle = phi;
    *step = 1 / qMax<qreal>(0.12, std::cos(phi));
    return l.arc - l.radius * phi;
}

qreal LegendScroll::curve(qreal y) const
{
    // sin from pi/2 (top) to 3pi/2 (bottom): the sheet leans gently.
    const Layout l = geometry();
    const qreal t = qBound<qreal>(0, (y - l.sheet.top()) / qMax<qreal>(1, l.sheet.height()), 1);
    return kCurve * std::sin(M_PI / 2 + M_PI * t);
}

QRect LegendScroll::textRect() const
{
    return geometry().text;
}

void LegendScroll::setOffset(qreal offset)
{
    m_offset = offset;
    wrapAround();
    update();
}

void LegendScroll::wrapAround()
{
    // After the end, the story comes in again from the bottom; scrolling
    // back above the start goes to the end.
    const qreal h = textRect().height();
    const qreal total = documentHeight();
    if (m_offset > total)
        m_offset = -h;
    else if (m_offset < -h)
        m_offset = total;
}

void LegendScroll::step()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 dt = m_lastTick ? qMin<qint64>(now - m_lastTick, 200) : 0;
    m_lastTick = now;
    if (isPaused() || !isVisible())
        return;
    m_offset += m_speed * dt / 1000.0;
    wrapAround();
    update();
}

void LegendScroll::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_back = QPixmap();
    m_front = QPixmap();
    m_doc.setTextWidth(qMax(100, textRect().width()));
}

void LegendScroll::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    QWidget::enterEvent(event);
}

void LegendScroll::leaveEvent(QEvent *event)
{
    m_hovered = false;
    QWidget::leaveEvent(event);
}

void LegendScroll::wheelEvent(QWheelEvent *event)
{
    const qreal line = QFontMetricsF(m_doc.defaultFont()).lineSpacing();
    setOffset(m_offset - event->angleDelta().y() / 120.0 * 3 * line);
    event->accept();
}

void LegendScroll::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return QWidget::mousePressEvent(event);
    m_dragging = true;
    m_dragY = event->position().toPoint().y();
    setCursor(Qt::ClosedHandCursor);
}

void LegendScroll::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging)
        return QWidget::mouseMoveEvent(event);
    const int y = event->position().toPoint().y();
    setOffset(m_offset - (y - m_dragY));
    m_dragY = y;
}

void LegendScroll::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    setCursor(Qt::OpenHandCursor);
    QWidget::mouseReleaseEvent(event);
}

void LegendScroll::paintSpiral(QPainter &p, const QPointF &c, qreal rx, qreal ry, qreal turns, bool clockwise,
                               qreal tailTo) const
{
    // The rolled paper seen end-on: a lit disc with the spiral of its layers.
    QRadialGradient face(c - QPointF(rx * 0.4, ry * 0.4), qMax(rx, ry) * 1.3);
    face.setColorAt(0, m_paper.lighter(108));
    face.setColorAt(0.7, m_paperEdge);
    face.setColorAt(1, m_paperBurnt);
    p.setPen(Qt::NoPen);
    p.setBrush(face);
    p.drawEllipse(c, rx, ry);
    QPainterPath spiral;
    const int steps = int(turns * 48);
    for (int i = 0; i <= steps; ++i) {
        const qreal t = qreal(i) / steps;
        // Ends at the back (left) of the disc, where the paper leaves it:
        // going down (anticlockwise from the inside) or up (clockwise).
        const qreal angle = (clockwise ? 1 : -1) * t * turns * 2 * M_PI;
        const qreal r = 0.12 + 0.86 * t;
        const QPointF pt(c.x() + rx * r * std::cos(angle), c.y() + ry * r * std::sin(angle));
        if (i == 0)
            spiral.moveTo(pt);
        else
            spiral.lineTo(pt);
    }
    QColor line = m_paperBurnt.darker(130);
    line.setAlpha(170);
    p.setPen(QPen(line, 1.1));
    p.setBrush(Qt::NoBrush);
    p.drawPath(spiral);
}

void LegendScroll::paintTopRoll(QPainter &p, const QRectF &r) const
{
    // The top roll is the sheet curling backward over itself (drawn with
    // the sheet). Here only its ends: at the left the rolled paper seen
    // end-on, its outer layer leaving at the front and going straight down
    // as the sheet; at the right the paper tapers and curls down a little.
    const qreal rad = r.height() / 2;
    // The disc's topmost point sits on the sheet's edge (1.5 px in over
    // the roll, paintSheet); its right half lies in front of the paper.
    const QPointF centre(r.left() + 1.5, r.center().y());
    paintSpiral(p, centre, rad * 0.5, rad, 2.0, true, centre.y());
    // Right: the edge itself (5.5 px in at the top, 1.5 at the axis)
    // bending down a little at the corner.
    QPainterPath tip;
    const qreal top = r.right() - 5.5, axis = r.right() - 1.5;
    tip.moveTo(top - 1, r.top() + 1);
    tip.quadTo(r.right() + 4, r.top() + 2, r.right() + 3, r.center().y() - 3);
    tip.quadTo(r.right() + 2, r.center().y() + 4, axis - 1, r.center().y() + 3);
    tip.lineTo(axis - 1, r.center().y());
    tip.closeSubpath();
    QLinearGradient g(top, 0, r.right() + 4, 0);
    g.setColorAt(0, m_paperEdge);
    g.setColorAt(1, m_paperBurnt);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(tip);
}

void LegendScroll::paintBottomRoll(QPainter &p, const QRectF &r) const
{
    // A thicker roll, the paper rolling forward and under: lit on top,
    // dark underneath, a soft shadow below; spiral at the left end, plain
    // rounded at the right.
    const qreal rad = r.height() / 2;
    for (int i = 1; i <= 4; ++i) {   // soft drop shadow
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 14));
        p.drawRoundedRect(r.translated(1 + i, 2 + i).adjusted(4, rad * 0.6, 0, 0), rad * 0.5, rad);
    }
    // Body and rounded right end are one shape, so every shading covers
    // both and there is no seam where they meet.
    const QRectF body = r.adjusted(0, 0, -rad * 0.5, 0);
    const QPointF endCentre(body.right(), r.center().y());
    QPainterPath shape, end;
    shape.addRect(body);
    end.addEllipse(endCentre, rad * 0.5, rad);
    shape = shape.united(end);
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, m_paper.lighter(110));
    g.setColorAt(0.25, m_paper.lighter(104));
    g.setColorAt(0.55, m_paper.darker(104));
    g.setColorAt(0.85, m_paperEdge.darker(110));
    g.setColorAt(1, m_paperBurnt.darker(110));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(shape);
    // Light from the left, over the whole length including the end.
    QLinearGradient side(r.topLeft(), r.topRight());
    side.setColorAt(0, QColor(255, 255, 255, 24));
    side.setColorAt(0.45, QColor(255, 255, 255, 0));
    side.setColorAt(1, QColor(0, 0, 0, 36));
    p.setBrush(side);
    p.drawPath(shape);
    // The end curves away: darker towards its outline, starting from
    // nothing where the body ends (no jump).
    QLinearGradient round(body.right(), 0, r.right(), 0);
    round.setColorAt(0, QColor(0, 0, 0, 0));
    round.setColorAt(1, QColor(0, 0, 0, 45));
    p.setBrush(round);
    p.drawPath(shape);
    // The outer layer's edge where the sheet goes in, running to the
    // outline of the rounded end.
    QColor seam = m_paperBurnt;
    seam.setAlpha(110);
    p.setPen(QPen(seam, 1.2));
    const qreal seamY = r.top() + rad * 0.35;
    const qreal dy = (seamY - endCentre.y()) / rad;
    const qreal seamEnd = body.right() + rad * 0.5 * std::sqrt(qMax<qreal>(0, 1 - dy * dy)) - 1;
    p.drawLine(QPointF(r.left() + rad, seamY), QPointF(seamEnd, seamY));
    // The sheet goes in at the back, then forward and under (no flap).
    paintSpiral(p, QPointF(r.left(), r.center().y()), rad * 0.52, rad, 3.5, true, r.center().y());
}

void LegendScroll::paintSheet(QPainter &p, const QRectF &r, qreal smoothTop) const
{
    // The sheet (straight; curved when it is copied): torn, burnt edges
    // with nicks and cracks, stains and fibres, darker towards the edges.
    QRandomGenerator rng(1817);   // the same parchment every time
    auto ragged = [&](bool right) {
        QVector<QPointF> pts;
        qreal off = 2;
        for (qreal y = r.top(); y <= r.bottom(); y += 3) {
            off = qBound<qreal>(0.5, off + (rng.bounded(100) - 50) / 40.0, 7);
            qreal depth = off;
            if (rng.bounded(100) < 4)   // a nick
                depth += 3 + rng.bounded(6);
            // Over the top roll (the first `smoothTop` rows) the edge is not
            // torn: a clean edge the end spiral can sit on; the right one
            // narrows a little towards the top. The tearing fades in below.
            const qreal along = y - r.top();
            const qreal smooth = 1.5 + (right ? 4 * qMax<qreal>(0, 1 - along / qMax<qreal>(1, smoothTop)) : 0);
            const qreal w = qBound<qreal>(0, (along - smoothTop) / 14, 1);
            depth = smooth * (1 - w) + depth * w;
            pts << QPointF(right ? r.right() - depth : r.left() + depth, y);
        }
        return pts;
    };
    const QVector<QPointF> left = ragged(false);
    const QVector<QPointF> right = ragged(true);
    QPainterPath edge;
    edge.moveTo(left.first());
    for (const QPointF &pt : right)
        edge.lineTo(pt.x(), pt.y());
    for (int i = int(left.size()) - 1; i >= 0; --i)
        edge.lineTo(left.at(i));
    edge.closeSubpath();

    // A soft shadow behind it.
    for (int i = 1; i <= 4; ++i) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 10));
        p.drawPath(edge.translated(1.5 * i, 2.0 * i));
    }

    p.save();
    p.setClipPath(edge);
    QLinearGradient across(r.topLeft(), r.topRight());
    // Only a gentle darkening across: the dark, burnt edges follow the
    // torn outline (the strokes below), never straight columns.
    across.setColorAt(0, m_paper.darker(110));
    across.setColorAt(0.25, m_paper.darker(102));
    across.setColorAt(0.5, m_paper.lighter(104));
    across.setColorAt(0.75, m_paper.darker(102));
    across.setColorAt(1, m_paper.darker(110));
    p.setPen(Qt::NoPen);
    p.setBrush(across);
    p.drawRect(r);
    // Blotchy stains.
    for (int i = 0; i < 26; ++i) {
        const QPointF c(r.left() + rng.bounded(r.width()), r.top() + rng.bounded(r.height()));
        const qreal size = 18 + rng.bounded(70);
        QColor stain = rng.bounded(3) ? m_paperEdge : m_paper.lighter(108);
        stain.setAlpha(16 + rng.bounded(26));
        QColor none = stain;
        none.setAlpha(0);
        QRadialGradient blot(c, size);
        blot.setColorAt(0, stain);
        blot.setColorAt(0.6, stain);
        blot.setColorAt(1, none);
        p.setBrush(blot);
        p.drawEllipse(c, size * (0.7 + rng.bounded(60) / 100.0), size * (0.5 + rng.bounded(60) / 100.0));
    }
    // Fibres and grain.
    QColor fibre = m_paperBurnt;
    for (int i = 0; i < int(r.width() * r.height() / 260); ++i) {
        const QPointF a(r.left() + rng.bounded(r.width()), r.top() + rng.bounded(r.height()));
        fibre.setAlpha(10 + rng.bounded(22));
        p.setPen(QPen(fibre, 0.7));
        if (i % 3)
            p.drawPoint(a);
        else
            p.drawLine(a, a + QPointF(rng.bounded(11) - 5, (rng.bounded(5) - 2) * 0.5));
    }
    // Burnt edges: dark strokes along the torn outline, fading inwards.
    QColor burn = m_paperBurnt.darker(120);
    for (const auto &[width, alpha] : {std::pair{34.0, 22}, {20.0, 30}, {11.0, 44}, {5.0, 70}, {2.0, 130}}) {
        burn.setAlpha(alpha);
        p.setPen(QPen(burn, width));
        p.setBrush(Qt::NoBrush);
        p.drawPath(edge);
    }
    // Cracks running a little way in from the edges.
    for (int i = 0; i < 7; ++i) {
        const bool fromRight = rng.bounded(2);
        const QVector<QPointF> &side = fromRight ? right : left;
        // Not over the top roll, where the edge is clean.
        const int first = qMin(int(side.size()) - 1, int(smoothTop / 3) + 6);
        QPointF pt = side.at(first + rng.bounded(qMax(1, int(side.size()) - first)));
        QPainterPath crack(pt);
        const int length = 8 + rng.bounded(22);
        for (int k = 0; k < length; k += 4) {
            pt += QPointF(fromRight ? -4 : 4, (rng.bounded(7) - 3) * 0.8);
            crack.lineTo(pt);
        }
        burn.setAlpha(120);
        p.setPen(QPen(burn, 0.9));
        p.drawPath(crack);
    }
    // No shadow band above the bottom roll; the top roll is the sheet
    // itself, lit where it turns towards the light (buildLayers).
    p.restore();
}

void LegendScroll::buildLayers()
{
    const qreal dpr = devicePixelRatioF();
    const Layout l = geometry();
    // The sheet drawn flat (by arc length, including the part over the top
    // roll), then copied row by row: shifted along the curve, and over the
    // roll squeezed as the paper turns away.
    const int pad = 14;
    const qreal length = l.arc + l.sheet.height();
    QImage flat((QSizeF(l.sheet.width() + 2 * pad, length + pad) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    flat.setDevicePixelRatio(dpr);
    flat.fill(Qt::transparent);
    {
        QPainter fp(&flat);
        fp.setRenderHint(QPainter::Antialiasing);
        paintSheet(fp, QRectF(pad, 0, l.sheet.width(), length), l.arc);
    }
    m_back = QPixmap(size() * dpr);
    m_back.setDevicePixelRatio(dpr);
    m_back.fill(Qt::transparent);
    {
        QPainter bp(&m_back);
        bp.setRenderHint(QPainter::SmoothPixmapTransform);
        const qreal top = l.axis - l.radius;
        const int rows = int((l.sheet.bottom() + pad - top) * dpr);
        for (int row = 0; row < rows; ++row) {
            const qreal y = top + row / dpr;
            qreal step, phi;
            const qreal source = surfaceRow(l, y, &step, &phi);
            const QRectF target(l.sheet.left() - pad + curve(y), y, flat.width() / dpr, 1 / dpr);
            bp.drawImage(target, flat, QRectF(0, source * dpr, flat.width(), step));
            if (phi > 0) {
                // Over the roll: lighter as the paper turns up towards the
                // light, darker right at the edge where it goes behind.
                bp.setCompositionMode(QPainter::CompositionMode_SourceAtop);
                const qreal rim = 0.95;
                if (phi < rim)
                    bp.fillRect(target, QColor(255, 250, 235, int(95 * std::sin(phi / rim * M_PI))));
                else
                    bp.fillRect(target, QColor(40, 25, 10, int(170 * std::pow((phi - rim) / (M_PI / 2 - rim), 1.3))));
                bp.setCompositionMode(QPainter::CompositionMode_SourceOver);
            }
        }
    }
    m_front = QPixmap(size() * dpr);
    m_front.setDevicePixelRatio(dpr);
    m_front.fill(Qt::transparent);
    {
        QPainter fp(&m_front);
        fp.setRenderHint(QPainter::Antialiasing);
        const qreal shift = curve(l.axis);
        paintTopRoll(fp, QRectF(l.sheet.left() + shift, l.axis - l.radius, l.sheet.width(), 2 * l.radius));
        paintBottomRoll(fp, l.bottomRoll.translated(curve(l.sheet.bottom()), 0));
    }
}

void LegendScroll::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (m_back.isNull() || m_back.size() != size() * devicePixelRatioF())
        buildLayers();
    p.drawPixmap(0, 0, m_back);

    // The text: drawn flat into an image by arc length (row 0 = the top
    // roll's upper edge), then row by row like the sheet: along the curve,
    // and over the roll squeezed and dimmed until it disappears at its top
    // edge. At the bottom the roll covers it.
    const Layout l = geometry();
    const QRect tr = l.text;
    const qreal dpr = devicePixelRatioF();
    const qreal bend = l.arc;
    const qreal length = bend + (tr.bottom() - l.axis);
    QImage text((QSizeF(tr.width(), length) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    text.setDevicePixelRatio(dpr);
    text.fill(Qt::transparent);
    {
        QPainter tp(&text);
        tp.setRenderHint(QPainter::TextAntialiasing);
        tp.translate(0, -(m_offset - bend));
        QAbstractTextDocumentLayout::PaintContext ctx;
        ctx.palette.setColor(QPalette::Text, m_ink);
        ctx.clip = QRectF(0, m_offset - bend, tr.width(), length);
        m_doc.documentLayout()->draw(&tp, ctx);
    }
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const int rows = int(tr.height() * dpr);
    for (int row = 0; row < rows; ++row) {
        const qreal y = tr.top() + row / dpr;
        qreal step, phi;
        const qreal source = surfaceRow(l, y, &step, &phi);
        p.setOpacity(std::sqrt(std::cos(phi)));
        p.drawImage(QRectF(tr.left() + curve(y), y, tr.width(), 1 / dpr), text, QRectF(0, source * dpr, text.width(), step));
    }
    p.setOpacity(1);
    p.drawPixmap(0, 0, m_front);
}

// The licence texts compiled into the program (:/licenses), one per tab.
void AboutDialog::showLicences()
{
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("dialog.licences"));
    dlg.setWindowTitle(tr("Licences"));
    auto *tabs = new QTabWidget(&dlg);
    tabs->setObjectName(QStringLiteral("licences.tabs"));
    const std::pair<QString, QString> pages[] = {
        {tr("PN-Qt"), QStringLiteral(":/licenses/LICENSE")},
        {tr("Third-party notices"), QStringLiteral(":/licenses/THIRD-PARTY-NOTICES.txt")},
        {tr("LGPL 3 (Qt)"), QStringLiteral(":/licenses/licenses/LGPL-3.0.txt")},
        {tr("GPL 3 (Qt)"), QStringLiteral(":/licenses/licenses/GPL-3.0.txt")},
    };
    for (const auto &[title, path] : pages) {
        auto *text = new QPlainTextEdit(tabs);
        text->setReadOnly(true);
        text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            text->setPlainText(QString::fromUtf8(f.readAll()));
        tabs->addTab(text, title);
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto *layout = new QVBoxLayout(&dlg);
    layout->addWidget(tabs, 1);
    layout->addWidget(buttons);
    dlg.resize(680, 600);
    dlg.exec();
}

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent), m_scroll(new LegendScroll(this))
{
    setObjectName(QStringLiteral("dialog.about"));
    setWindowTitle(tr("About PN-Qt"));
    QFile f(QStringLiteral(":/about/the-legend-of-mdi.md"));
    if (f.open(QIODevice::ReadOnly))
        m_scroll->setMarkdown(QString::fromUtf8(f.readAll()));
    auto *info = new QLabel(
        tr("<h3>PN-Qt %1</h3>"
           "<p>by ldornbusch, based on Simon Steele's Programmer's Notepad 2.4</p>"
           "<p>Built with Qt %2, Scintilla, Lexilla and toml++. BSD-3-Clause License.</p>")
            .arg(QStringLiteral(PNQT_VERSION), QString::fromLatin1(qVersion())),
        this);
    info->setObjectName(QStringLiteral("about.info"));
    info->setAlignment(Qt::AlignHCenter);
    info->setWordWrap(true);
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *licences = buttons->addButton(tr("&Licences..."), QDialogButtonBox::ActionRole);
    licences->setObjectName(QStringLiteral("about.licences"));
    licences->setToolTip(tr("The licence of PN-Qt and of the parts it contains or is shipped with"));
    connect(licences, &QPushButton::clicked, this, &AboutDialog::showLicences);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_scroll, 1);
    layout->addWidget(info);
    layout->addWidget(buttons);
    resize(560, 800);
}
