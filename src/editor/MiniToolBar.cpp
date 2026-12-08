#include "editor/MiniToolBar.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>
#include <QProxyStyle>
#include <QStyleOption>

namespace {

struct Button {
    const char *id;
    const char *tip;   // PN's tooltips (pn.rc)
};

const Button kButtons[] = {
    {"view.syntaxHighlighting", QT_TRANSLATE_NOOP("MiniToolBar", "Toggle syntax highlighting")},
    {"view.wordWrap", QT_TRANSLATE_NOOP("MiniToolBar", "Toggle word wrap")},
    {"view.lineNumbers", QT_TRANSLATE_NOOP("MiniToolBar", "Toggle line numbers display")},
    {"view.whitespace", QT_TRANSLATE_NOOP("MiniToolBar", "Toggle visible whitespace characters")},
    {"view.eolMarkers", QT_TRANSLATE_NOOP("MiniToolBar", "Toggle visible line-end characters")},
    {"view.minimap", QT_TRANSLATE_NOOP("MiniToolBar", "Toggle the minimap")},   // PN-Qt addition
    {"file.writeProtect", QT_TRANSLATE_NOOP("MiniToolBar", "Toggle Write Protect")},
};

// PN's strip is 17 px high: no frame or margins, buttons just around the icon.
class CompactStyle : public QProxyStyle {
public:
    using QProxyStyle::QProxyStyle;
    int pixelMetric(PixelMetric m, const QStyleOption *opt, const QWidget *w) const override
    {
        switch (m) {
        case PM_ToolBarFrameWidth:
        case PM_ToolBarItemMargin:
            return 0;
        case PM_ToolBarItemSpacing:
            return 1;
        default:
            return QProxyStyle::pixelMetric(m, opt, w);
        }
    }
    QSize sizeFromContents(ContentsType t, const QStyleOption *opt, const QSize &size, const QWidget *w) const override
    {
        if (t == CT_ToolButton)
            return size + QSize(4, 3);
        return QProxyStyle::sizeFromContents(t, opt, size, w);
    }
};

// Small glyphs drawn in the palette's text colour, so they suit night mode.
// Drawn on a 16-unit grid, scaled to `size` pixels.
QIcon glyph(const QString &id, const QColor &fg, bool night, qreal dpr, int size = 14)
{
    const int s = 16;
    QPixmap px(int(size * dpr), int(size * dpr));
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 16.0, size / 16.0);
    QPen pen(fg, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    QFont f = p.font();
    if (id == QLatin1String("view.syntaxHighlighting")) {
        f.setPixelSize(11);
        f.setBold(true);
        p.setFont(f);
        p.setPen(night ? QColor(0x6c, 0xb6, 0xff) : QColor(0x00, 0x40, 0xc0));
        p.drawText(QRectF(0, 0, 8.5, s), Qt::AlignCenter, QStringLiteral("a"));
        p.setPen(night ? QColor(0xff, 0x8c, 0x5a) : QColor(0xc0, 0x30, 0x00));
        p.drawText(QRectF(7.5, 0, 8.5, s), Qt::AlignCenter, QStringLiteral("b"));
    } else if (id == QLatin1String("view.wordWrap")) {
        p.drawLine(QPointF(2, 4), QPointF(14, 4));
        QPainterPath path(QPointF(2, 8.5));
        path.lineTo(11.5, 8.5);
        path.arcTo(QRectF(9.5, 8.5, 4.5, 4.5), 90, -180);
        path.lineTo(6, 13);
        p.drawPath(path);
        p.drawLine(QPointF(6, 13), QPointF(8, 11));
        p.drawLine(QPointF(6, 13), QPointF(8, 15));
    } else if (id == QLatin1String("view.lineNumbers")) {
        f.setPixelSize(8);
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(0, 0, 6.5, 8), Qt::AlignCenter, QStringLiteral("1"));
        p.drawText(QRectF(0, 8, 6.5, 8), Qt::AlignCenter, QStringLiteral("2"));
        p.drawLine(QPointF(7.5, 1), QPointF(7.5, 15));
        p.drawLine(QPointF(10, 4.5), QPointF(15, 4.5));
        p.drawLine(QPointF(10, 11.5), QPointF(13.5, 11.5));
    } else if (id == QLatin1String("view.whitespace")) {
        p.setBrush(fg);
        p.drawEllipse(QPointF(3, 8), 1.2, 1.2);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(7, 8), QPointF(14, 8));
        p.drawLine(QPointF(14, 8), QPointF(11.5, 5.5));
        p.drawLine(QPointF(14, 8), QPointF(11.5, 10.5));
    } else if (id == QLatin1String("view.eolMarkers")) {
        f.setPixelSize(13);
        p.setFont(f);
        p.drawText(QRectF(0, 0, s, s), Qt::AlignCenter, QString(QChar(0x00B6)));   // pilcrow
    } else if (id == QLatin1String("view.minimap")) {
        // A page of text with the shaded viewport strip on its right.
        p.drawRect(QRectF(2, 1.5, 12, 13));
        for (double y : {4.0, 6.5, 9.0, 11.5})
            p.drawLine(QPointF(4, y), QPointF(y < 8 ? 8.5 : 7.5, y));
        QColor shade = fg;
        shade.setAlphaF(0.45);
        p.fillRect(QRectF(10, 3, 3, 5), shade);
        p.drawLine(QPointF(10, 1.5), QPointF(10, 14.5));
    } else if (id == QLatin1String("file.writeProtect")) {
        p.drawArc(QRectF(5, 2, 6, 7), 0, 180 * 16);
        p.drawLine(QPointF(5, 5.5), QPointF(5, 7.5));
        p.drawLine(QPointF(11, 5.5), QPointF(11, 7.5));
        p.setBrush(fg);
        p.drawRoundedRect(QRectF(3.5, 7.5, 9, 7), 1, 1);
    }
    return QIcon(px);
}

} // namespace

MiniToolBar::MiniToolBar(QWidget *parent) : QToolBar(parent)
{
    setObjectName(QStringLiteral("editor.miniToolbar"));
    setMovable(false);
    setFloatable(false);
    setIconSize(QSize(14, 14));
    setToolButtonStyle(Qt::ToolButtonIconOnly);
    auto *compact = new CompactStyle;
    compact->setParent(this);
    setStyle(compact);
    setContentsMargins(0, 0, 0, 0);
    for (const Button &b : kButtons) {
        const QString id = QString::fromLatin1(b.id);
        QAction *a = addAction(QString());
        a->setObjectName(QStringLiteral("editor.mini.") + id);
        a->setCheckable(true);
        if (QWidget *button = widgetForAction(a))   // a widget's style does not reach its children
            button->setStyle(style());
        m_texts.insert(id, tr(b.tip));
        m_actions.insert(id, a);
        // The command decides the state; undo Qt's own toggle until it says so.
        connect(a, &QAction::triggered, this, [this, a, id] {
            a->setChecked(!a->isChecked());
            emit commandRequested(id);
        });
        updateToolTip(id);
    }
    updateIcons();
}

QIcon MiniToolBar::lockIcon(const QPalette &palette)
{
    return glyph(QStringLiteral("file.writeProtect"), palette.color(QPalette::WindowText),
                 palette.color(QPalette::Window).lightness() < 128, qApp->devicePixelRatio(), 12);
}

QStringList MiniToolBar::commandIds()
{
    QStringList ids;
    for (const Button &b : kButtons)
        ids << QString::fromLatin1(b.id);
    return ids;
}

void MiniToolBar::setChecked(const QString &id, bool on)
{
    if (QAction *a = m_actions.value(id))
        a->setChecked(on);
}

void MiniToolBar::setShortcut(const QString &id, const QKeySequence &keys)
{
    m_keys.insert(id, keys);
    updateToolTip(id);
}

void MiniToolBar::updateToolTip(const QString &id)
{
    QAction *a = m_actions.value(id);
    if (!a)
        return;
    // UI rule: function plus shortcut, if it has one.
    QString tip = m_texts.value(id);
    const QKeySequence keys = m_keys.value(id);
    if (!keys.isEmpty())
        tip += QStringLiteral(" (%1)").arg(keys.toString(QKeySequence::NativeText));
    a->setToolTip(tip);
    a->setText(m_texts.value(id));
}

void MiniToolBar::changeEvent(QEvent *event)
{
    QToolBar::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
        updateIcons();
}

void MiniToolBar::updateIcons()
{
    const QColor fg = palette().color(QPalette::WindowText);
    const bool night = palette().color(QPalette::Window).lightness() < 128;
    const qreal dpr = devicePixelRatioF();
    for (auto it = m_actions.cbegin(); it != m_actions.cend(); ++it)
        it.value()->setIcon(glyph(it.key(), fg, night, dpr));
}
