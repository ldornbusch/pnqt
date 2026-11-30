#pragma once

class QWidget;

// Asks the platform to draw a top-level window's title bar and frame dark or
// light. The frame belongs to the window manager, so Qt's palette can't
// change it.
//   X11:     _GTK_THEME_VARIANT property (Muffin/Cinnamon, Mutter, Xfwm, ...)
//   Windows: DWMWA_USE_IMMERSIVE_DARK_MODE
//   Wayland/others: no-op (decorations follow the compositor's theme)
namespace WindowFrame {

void setDark(QWidget *window, bool dark);

} // namespace WindowFrame
