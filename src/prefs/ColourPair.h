#pragma once

#include <QColor>
#include <QIcon>
#include <QSize>
#include <QString>

struct Theme;
class QToolButton;
class QWidget;

// Light and night colours side by side (Options > Fonts and Colours): the
// small copy buttons between them and the colour adaptation they use.
namespace ColourPair {

// `c` from a theme with background `fromBg` for one with background `toBg`.
// Same kind of background (both light or both dark): unchanged. Otherwise
// the lightness is mirrored and keeps the hue; text colours (`text`) are
// then pushed until they are readable on `toBg` (contrast 4.5:1).
QColor adapt(const QColor &c, bool text, const QColor &fromBg, const QColor &toBg);

// The light or night theme in use.
const Theme *modeTheme(bool night);

// `c` copied from one mode to the other (a copy button): adapted between
// the default backgrounds of `from` and `to` (nullptr: the themes in use),
// or unchanged when `exact` (Shift+click).
QColor copyAcross(const QColor &c, bool text, bool toNight, bool exact, const Theme *from = nullptr,
                  const Theme *to = nullptr);

// A colour sample for a button; an invalid colour gives an empty one.
QIcon swatch(const QColor &c, const QSize &size = QSize(28, 14));

// WCAG contrast ratio of two colours (1 .. 21).
double contrast(const QColor &a, const QColor &b);

// A small "→" (toNight) or "←" button with a tooltip naming what it copies.
// Shift+click = exact copy: read QGuiApplication::keyboardModifiers() in the
// click handler.
QToolButton *copyButton(bool toNight, const QString &what, QWidget *parent);

} // namespace ColourPair
