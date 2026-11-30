#include "app/WindowFrame.h"

#include <QGuiApplication>
#include <QWidget>

#if defined(PNQT_HAVE_XCB)
#include <xcb/xcb.h>
#include <cstring>
#endif

#if defined(Q_OS_WIN)
#include <windows.h>
#include <dwmapi.h>
#endif

namespace WindowFrame {

#if defined(PNQT_HAVE_XCB)
namespace {

xcb_atom_t atom(xcb_connection_t *c, const char *name)
{
    xcb_intern_atom_reply_t *r =
        xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, uint16_t(std::strlen(name)), name), nullptr);
    const xcb_atom_t a = r ? r->atom : xcb_atom_t(XCB_ATOM_NONE);
    free(r);
    return a;
}

} // namespace
#endif

void setDark(QWidget *window, bool dark)
{
    if (!window || !window->isWindow() || !window->testAttribute(Qt::WA_WState_Created))
        return;

#if defined(PNQT_HAVE_XCB)
    // Only the real xcb platform: "offscreen" also offers the X11 interface,
    // but without a usable connection.
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        return;   // e.g. Wayland, offscreen
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    xcb_connection_t *c = x11 ? x11->connection() : nullptr;
    if (!c)
        return;
    static const xcb_atom_t variant = atom(c, "_GTK_THEME_VARIANT");
    static const xcb_atom_t utf8 = atom(c, "UTF8_STRING");
    if (variant == XCB_ATOM_NONE || utf8 == XCB_ATOM_NONE)
        return;
    const char *value = dark ? "dark" : "light";
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, xcb_window_t(window->winId()), variant, utf8, 8,
                        uint32_t(std::strlen(value)), value);
    xcb_flush(c);
#elif defined(Q_OS_WIN)
    const BOOL on = dark ? TRUE : FALSE;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE (Windows 10 20H1+); 19 on older builds.
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &on, sizeof(on))))
        DwmSetWindowAttribute(hwnd, 19, &on, sizeof(on));
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#else
    Q_UNUSED(dark);
#endif
}

} // namespace WindowFrame
