#include "prefs/ColourPair.h"

#include <QCoreApplication>
#include <QToolButton>

#include <cmath>

namespace ColourPair {

namespace {

double luminance(const QColor &c)
{
    auto channel = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}

} // namespace

double contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a), lb = luminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

QColor adapt(const QColor &c, bool text, const QColor &fromBg, const QColor &toBg)
{
    if (!c.isValid())
        return c;
    const bool fromDark = fromBg.lightnessF() < 0.5, toDark = toBg.lightnessF() < 0.5;
    if (fromDark == toDark)
        return c;
    const QColor hsl = c.toHsl();
    float hue = hsl.hslHueF();
    const float sat = hsl.hslSaturationF();
    float l = 1.0f - hsl.lightnessF();
    QColor out = QColor::fromHslF(hue, sat, l, hsl.alphaF());
    if (text) {
        // Lighter on a dark background, darker on a light one.
        const float step = toDark ? 0.04f : -0.04f;
        for (int i = 0; i < 25 && contrast(out, toBg) < 4.5; ++i) {
            l = qBound(0.0f, l + step, 1.0f);
            out = QColor::fromHslF(hue, sat, l, hsl.alphaF());
        }
    }
    return out.toRgb();
}

QToolButton *copyButton(bool toNight, const QString &what, QWidget *parent)
{
    auto *b = new QToolButton(parent);
    b->setText(toNight ? QStringLiteral("→") : QStringLiteral("←"));
    b->setAutoRaise(true);
    b->setToolTip(toNight ? QCoreApplication::translate("ColourPair",
                                                        "Copy the light %1 to night mode, adjusted for the dark "
                                                        "background (Shift+click: copy it exactly)")
                                .arg(what)
                          : QCoreApplication::translate("ColourPair",
                                                        "Copy the night %1 to light mode, adjusted for the light "
                                                        "background (Shift+click: copy it exactly)")
                                .arg(what));
    return b;
}

} // namespace ColourPair
