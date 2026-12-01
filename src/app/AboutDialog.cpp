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

namespace {

constexpr int kRod = 24;        // height of the wooden rods
constexpr int kPaperInset = 16; // paper is narrower than the rods
constexpr int kMargin = 34;     // text margin inside the paper
constexpr int kFade = 36;       // text fades out near the rods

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
        m_paperLight = QColor(0x4a, 0x3d, 0x2c);
        m_paperDark = QColor(0x2a, 0x21, 0x17);
        m_ink = QColor(0xe8, 0xd8, 0xb0);
        m_heading = QColor(0xe9, 0xa8, 0x5c);
        m_wood = QColor(0x6b, 0x45, 0x22);
        m_woodDark = QColor(0x2b, 0x1a, 0x0b);
    } else {
        m_paperLight = QColor(0xf6, 0xea, 0xc8);
        m_paperDark = QColor(0xd8, 0xbb, 0x84);
        m_ink = QColor(0x46, 0x32, 0x1e);
        m_heading = QColor(0x7e, 0x2a, 0x10);
        m_wood = QColor(0x9a, 0x63, 0x2e);
        m_woodDark = QColor(0x4a, 0x2a, 0x10);
    }
    m_paper = QPixmap();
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

QRect LegendScroll::textRect() const
{
    return rect().adjusted(kPaperInset + kMargin, kRod + 14, -(kPaperInset + kMargin), -(kRod + 14));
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
    m_paper = QPixmap();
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

void LegendScroll::paintRod(QPainter &p, const QRect &r) const
{
    // A turned wooden rod with round knobs at both ends.
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, m_woodDark);
    g.setColorAt(0.35, m_wood.lighter(135));
    g.setColorAt(0.6, m_wood);
    g.setColorAt(1, m_woodDark);
    const int knob = r.height() / 2 + 2;
    const QRect body = r.adjusted(knob, 3, -knob, -3);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(body, body.height() / 2.0, body.height() / 2.0);
    for (const QPoint centre : {QPoint(r.left() + knob, r.center().y()), QPoint(r.right() - knob, r.center().y())}) {
        QRadialGradient k(centre - QPoint(3, 4), knob + 2);
        k.setColorAt(0, m_wood.lighter(150));
        k.setColorAt(0.6, m_wood);
        k.setColorAt(1, m_woodDark);
        p.setBrush(k);
        p.drawEllipse(centre, knob, knob);
    }
}

void LegendScroll::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRect paperRect = rect().adjusted(kPaperInset, kRod / 2, -kPaperInset, -kRod / 2);

    if (m_paper.size() != paperRect.size() * devicePixelRatioF()) {
        // Parchment: lighter in the middle, darker and wavy at the edges,
        // with faint fibres. Cached until the size or theme changes.
        m_paper = QPixmap(paperRect.size() * devicePixelRatioF());
        m_paper.setDevicePixelRatio(devicePixelRatioF());
        m_paper.fill(Qt::transparent);
        QPainter pp(&m_paper);
        pp.setRenderHint(QPainter::Antialiasing);
        const QRectF r(QPointF(0, 0), QSizeF(paperRect.size()));
        QPainterPath edge;
        const int waves = 14;
        edge.moveTo(r.topLeft());
        edge.lineTo(r.topRight());
        for (int i = 1; i <= waves; ++i)   // right edge: gently uneven
            edge.lineTo(r.right() - ((i % 3) ? 1.5 : 3.5), r.top() + r.height() * i / waves);
        edge.lineTo(r.bottomLeft());
        for (int i = waves - 1; i >= 1; --i)
            edge.lineTo(r.left() + ((i % 4) ? 1.5 : 3.0), r.top() + r.height() * i / waves);
        edge.closeSubpath();
        QLinearGradient across(r.topLeft(), r.topRight());
        across.setColorAt(0, m_paperDark);
        across.setColorAt(0.12, m_paperLight.darker(104));
        across.setColorAt(0.5, m_paperLight);
        across.setColorAt(0.88, m_paperLight.darker(104));
        across.setColorAt(1, m_paperDark);
        pp.setPen(Qt::NoPen);
        pp.setBrush(across);
        pp.drawPath(edge);
        QLinearGradient along(r.topLeft(), r.bottomLeft());   // shade near the rods
        QColor shade = m_paperDark;
        shade.setAlpha(150);
        QColor none = shade;
        none.setAlpha(0);
        along.setColorAt(0, shade);
        along.setColorAt(0.07, none);
        along.setColorAt(0.93, none);
        along.setColorAt(1, shade);
        pp.setBrush(along);
        pp.drawPath(edge);
        QRandomGenerator rng(1817);   // same fibres every time
        QColor fibre = m_paperDark;
        for (int i = 0; i < int(r.width() * r.height() / 900); ++i) {
            fibre.setAlpha(18 + rng.bounded(30));
            pp.setPen(QPen(fibre, 0.8));
            const QPointF a(rng.bounded(r.width()), rng.bounded(r.height()));
            pp.drawLine(a, a + QPointF(rng.bounded(9) - 4, rng.bounded(3) - 1));
        }
    }
    p.drawPixmap(paperRect.topLeft(), m_paper);

    // The text, faded out towards the rods.
    const QRect tr = textRect();
    QImage text(tr.size() * devicePixelRatioF(), QImage::Format_ARGB32_Premultiplied);
    text.setDevicePixelRatio(devicePixelRatioF());
    text.fill(Qt::transparent);
    {
        QPainter tp(&text);
        tp.setRenderHint(QPainter::TextAntialiasing);
        tp.translate(0, -m_offset);
        QAbstractTextDocumentLayout::PaintContext ctx;
        ctx.palette.setColor(QPalette::Text, m_ink);
        ctx.clip = QRectF(0, m_offset, tr.width(), tr.height());
        m_doc.documentLayout()->draw(&tp, ctx);
        tp.resetTransform();
        tp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        QLinearGradient fade(0, 0, 0, tr.height());
        const qreal f = qMin(0.45, qreal(kFade) / qMax(1, tr.height()));
        fade.setColorAt(0, QColor(0, 0, 0, 0));
        fade.setColorAt(f, QColor(0, 0, 0, 255));
        fade.setColorAt(1 - f, QColor(0, 0, 0, 255));
        fade.setColorAt(1, QColor(0, 0, 0, 0));
        tp.fillRect(QRect(QPoint(0, 0), tr.size()), fade);
    }
    p.drawImage(tr.topLeft(), text);

    // Rods on top of the paper ends.
    paintRod(p, QRect(0, 0, width(), kRod));
    paintRod(p, QRect(0, height() - kRod, width(), kRod));
}

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent), m_scroll(new LegendScroll(this))
{
    setWindowTitle(tr("About Programmer's Notepad"));
    QFile f(QStringLiteral(":/about/the-legend-of-mdi.md"));
    if (f.open(QIODevice::ReadOnly))
        m_scroll->setMarkdown(QString::fromUtf8(f.readAll()));
    auto *info = new QLabel(
        tr("<h3>Programmer's Notepad (PN-Qt) %1</h3>"
           "<p>A cross-platform rewrite of Programmer's Notepad 2.4 by Simon Steele.</p>"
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
    resize(600, 620);
}
