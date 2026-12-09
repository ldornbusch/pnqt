#pragma once

#include <QApplication>
#include <QIcon>
#include <QStyle>

// Icons from the desktop's icon theme (freedesktop names), with the style's
// own icon where the theme has none (Windows, minimal desktops).
namespace Icons {

inline QIcon themed(const char *name, QStyle::StandardPixmap fallback)
{
    return QIcon::fromTheme(QString::fromLatin1(name), QApplication::style()->standardIcon(fallback));
}

// Without a fallback: an empty icon where the theme has none.
inline QIcon themed(const char *name)
{
    return QIcon::fromTheme(QString::fromLatin1(name));
}

} // namespace Icons
