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
constexpr int kTopRoll = 22;     // thickness of the top roll
constexpr int kBottomRoll = 42;  // thickness of the bottom roll
constexpr int kBend = 30;        // rows where the paper bends back into the top roll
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
    l.text = QRect(int(left) + inset, int(l.topRoll.bottom()), int(sheetWidth) - 2 * inset,
                   int(l.bottomRoll.center().y() - l.topRoll.bottom()));
    l.bend = kBend;
    return l;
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
    // The outer layer leaving the roll at the back, straight down (top
    // roll) or up (bottom roll) towards the sheet: drawn first, the disc
    // covers its root.
    const qreal back = c.x() - rx;
    const qreal dir = tailTo > c.y() ? 1 : -1;
    QPainterPath layer;
    layer.moveTo(back, c.y());
    layer.lineTo(back, tailTo);
    layer.lineTo(back + rx * 0.9, tailTo);
    layer.lineTo(c.x(), c.y() + dir * ry);
    layer.closeSubpath();
    QLinearGradient lg(back, 0, c.x(), 0);
    lg.setColorAt(0, m_paperBurnt);
    lg.setColorAt(1, m_paperEdge);
    p.setPen(Qt::NoPen);
    if (!qFuzzyCompare(tailTo, c.y())) {
        p.setBrush(lg);
        p.drawPath(layer);
    }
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
    // A thin roll, the paper curling backward over itself; the right end
    // tapers and curls down a little, the left end shows the spiral.
    const qreal rad = r.height() / 2;
    const qreal taper = r.width() * 0.12;
    QPainterPath body;
    body.moveTo(r.left(), r.top());
    body.lineTo(r.right() - taper, r.top());
    body.cubicTo(r.right() - taper * 0.4, r.top() + rad * 0.2, r.right(), r.center().y(), r.right() - 2, r.bottom() + 3);
    body.cubicTo(r.right() - taper * 0.5, r.bottom(), r.right() - taper, r.bottom(), r.right() - taper * 1.2, r.bottom());
    body.lineTo(r.left(), r.bottom());
    body.closeSubpath();
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, m_paper.lighter(112));
    g.setColorAt(0.35, m_paper);
    g.setColorAt(0.8, m_paperEdge);
    g.setColorAt(1, m_paperBurnt);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(body);
    // Light from the left, the far end in shade.
    QLinearGradient side(r.topLeft(), r.topRight());
    side.setColorAt(0, QColor(255, 255, 255, 26));
    side.setColorAt(0.5, QColor(255, 255, 255, 0));
    side.setColorAt(1, QColor(0, 0, 0, 40));
    p.setBrush(side);
    p.drawPath(body);
    // The sheet hangs from the back of this roll: seen end-on, the spiral
    // winds the other way than the bottom roll's and the paper leaves it
    // at the back, straight down.
    paintSpiral(p, QPointF(r.left(), r.center().y()), rad * 0.5, rad, 2.5, false, r.bottom() + rad * 0.6);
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
        p.drawRoundedRect(r.translated(2 + i, 2 + i).adjusted(4, rad * 0.6, -2, 0), rad, rad);
    }
    const QRectF body = r.adjusted(0, 0, -rad * 0.5, 0);
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, m_paper.lighter(110));
    g.setColorAt(0.25, m_paper.lighter(104));
    g.setColorAt(0.55, m_paper.darker(104));
    g.setColorAt(0.85, m_paperEdge.darker(110));
    g.setColorAt(1, m_paperBurnt.darker(110));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRect(body);
    p.drawEllipse(QPointF(body.right(), r.center().y()), rad * 0.5, rad);   // the plain right end
    QLinearGradient side(r.topLeft(), r.topRight());
    side.setColorAt(0, QColor(255, 255, 255, 24));
    side.setColorAt(0.45, QColor(255, 255, 255, 0));
    side.setColorAt(1, QColor(0, 0, 0, 36));
    p.setBrush(side);
    p.drawRect(body);
    // The outer layer's edge where the sheet goes in.
    QColor seam = m_paperBurnt;
    seam.setAlpha(110);
    p.setPen(QPen(seam, 1.2));
    p.drawLine(QPointF(r.left() + rad, r.top() + rad * 0.35), QPointF(body.right(), r.top() + rad * 0.35));
    // The sheet goes in at the back, then forward and under (no flap).
    paintSpiral(p, QPointF(r.left(), r.center().y()), rad * 0.52, rad, 3.5, true, r.center().y());
}

void LegendScroll::paintSheet(QPainter &p, const QRectF &r) const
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
    across.setColorAt(0, m_paperBurnt);
    across.setColorAt(0.05, m_paperEdge);
    across.setColorAt(0.22, m_paper.darker(103));
    across.setColorAt(0.5, m_paper.lighter(104));
    across.setColorAt(0.78, m_paper.darker(103));
    across.setColorAt(0.95, m_paperEdge);
    across.setColorAt(1, m_paperBurnt);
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
    for (const auto &[width, alpha] : {std::pair{18.0, 26}, {10.0, 40}, {5.0, 70}, {2.0, 130}}) {
        burn.setAlpha(alpha);
        p.setPen(QPen(burn, width));
        p.setBrush(Qt::NoBrush);
        p.drawPath(edge);
    }
    // Cracks running a little way in from the edges.
    for (int i = 0; i < 7; ++i) {
        const bool fromRight = rng.bounded(2);
        const QVector<QPointF> &side = fromRight ? right : left;
        QPointF pt = side.at(rng.bounded(int(side.size())));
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
    // Shading: where the paper bends back into the top roll, and the
    // shadow of the bottom roll.
    p.setPen(Qt::NoPen);
    QLinearGradient top(0, r.top(), 0, r.top() + kTopRoll / 2.0 + kBend);
    top.setColorAt(0, QColor(0, 0, 0, 110));
    top.setColorAt(1, QColor(0, 0, 0, 0));
    p.setBrush(top);
    p.drawRect(r);
    QLinearGradient bottom(0, r.bottom() - kBottomRoll / 2.0 - 16, 0, r.bottom() - kBottomRoll / 2.0);
    bottom.setColorAt(0, QColor(0, 0, 0, 0));
    bottom.setColorAt(1, QColor(0, 0, 0, 90));
    p.setBrush(bottom);
    p.drawRect(r);
    p.restore();
}

void LegendScroll::buildLayers()
{
    const qreal dpr = devicePixelRatioF();
    const Layout l = geometry();
    // The sheet, drawn straight with a margin, then copied row by row
    // shifted along the curve.
    const int pad = 14;
    const QRectF straight(pad, 0, l.sheet.width(), l.sheet.height());
    QImage flat((QSizeF(l.sheet.width() + 2 * pad, l.sheet.height() + pad) * dpr).toSize(),
                QImage::Format_ARGB32_Premultiplied);
    flat.setDevicePixelRatio(dpr);
    flat.fill(Qt::transparent);
    {
        QPainter fp(&flat);
        fp.setRenderHint(QPainter::Antialiasing);
        paintSheet(fp, straight);
    }
    m_back = QPixmap(size() * dpr);
    m_back.setDevicePixelRatio(dpr);
    m_back.fill(Qt::transparent);
    {
        QPainter bp(&m_back);
        bp.setRenderHint(QPainter::SmoothPixmapTransform);
        const int rows = flat.height();
        for (int row = 0; row < rows; ++row) {
            const qreal y = l.sheet.top() + row / dpr;
            bp.drawImage(QRectF(l.sheet.left() - pad + curve(y), y, flat.width() / dpr, 1 / dpr), flat,
                         QRectF(0, row, flat.width(), 1));
        }
    }
    m_front = QPixmap(size() * dpr);
    m_front.setDevicePixelRatio(dpr);
    m_front.fill(Qt::transparent);
    {
        QPainter fp(&m_front);
        fp.setRenderHint(QPainter::Antialiasing);
        paintTopRoll(fp, l.topRoll.translated(curve(l.sheet.top()), 0));
        paintBottomRoll(fp, l.bottomRoll.translated(curve(l.sheet.bottom()), 0));
    }
}

void LegendScroll::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (m_back.isNull() || m_back.size() != size() * devicePixelRatioF())
        buildLayers();
    p.drawPixmap(0, 0, m_back);

    // The text: drawn straight into an image (from `bend` rows above the
    // text area, for the part bending away), then row by row along the
    // curve. Near the top roll the rows are squeezed and fade, as the paper
    // turns away; at the bottom the roll covers them.
    const Layout l = geometry();
    const QRect tr = l.text;
    const qreal dpr = devicePixelRatioF();
    const int bend = l.bend;
    QImage text((QSizeF(tr.width(), tr.height() + bend) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    text.setDevicePixelRatio(dpr);
    text.fill(Qt::transparent);
    {
        QPainter tp(&text);
        tp.setRenderHint(QPainter::TextAntialiasing);
        tp.translate(0, -(m_offset - bend));
        QAbstractTextDocumentLayout::PaintContext ctx;
        ctx.palette.setColor(QPalette::Text, m_ink);
        ctx.clip = QRectF(0, m_offset - bend, tr.width(), tr.height() + bend);
        m_doc.documentLayout()->draw(&tp, ctx);
    }
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const int rows = int(tr.height() * dpr);
    for (int row = 0; row < rows; ++row) {
        const qreal y = tr.top() + row / dpr;   // screen row
        // Source row in the text image (row 0 = `bend` rows above the text
        // area): 1:1 below the bend, squeezed up to 3:1 at the top roll
        // (s = 2B - B(d + d^2), d = 1 at the roll).
        qreal source = y - tr.top() + bend;
        qreal step = 1;
        qreal opacity = 1;
        if (y < tr.top() + bend) {
            const qreal d = 1 - (y - tr.top()) / bend;
            source = 2 * bend - bend * (d + d * d);
            step = 1 + 2 * d;
            opacity = std::pow(1 - d, 1.4);
        }
        p.setOpacity(opacity);
        // Image rows in device pixels; `step` source pixels per screen pixel.
        p.drawImage(QRectF(tr.left() + curve(y), y, tr.width(), 1 / dpr), text,
                    QRectF(0, source * dpr, text.width(), step));
    }
    p.setOpacity(1);
    p.drawPixmap(0, 0, m_front);
}

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent), m_scroll(new LegendScroll(this))
{
    setWindowTitle(tr("About Cute Programmer's Notepad"));
    QFile f(QStringLiteral(":/about/the-legend-of-mdi.md"));
    if (f.open(QIODevice::ReadOnly))
        m_scroll->setMarkdown(QString::fromUtf8(f.readAll()));
    auto *info = new QLabel(
        tr("<h3>Cute Programmer's Notepad (PN-Qt) %1</h3>"
           "<p>by ldornbusch, based on Simon Steele's Programmer's Notepad 2.4</p>"
           "<p>Built with Qt %2, Scintilla and Lexilla. BSD-3-Clause License.</p>")
            .arg(QStringLiteral(PNQT_VERSION), QString::fromLatin1(qVersion())),
        this);
    info->setObjectName(QStringLiteral("about.info"));
    info->setAlignment(Qt::AlignHCenter);
    info->setWordWrap(true);
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_scroll, 1);
    layout->addWidget(info);
    layout->addWidget(buttons);
    resize(560, 800);
}
