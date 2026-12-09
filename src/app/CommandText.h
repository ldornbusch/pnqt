#pragma once

#include <QString>
#include <QStringList>

#include <functional>

class QWidget;

// Shortcuts of commands in interface texts. A tooltip or note that names a
// key takes it from the command (Options > Keyboard may have changed it),
// never writes it out.
namespace CommandText {

// The command's first shortcut as menus show it ("Ctrl+Shift+F"); empty
// if it has none (or there is no main window, as in some tests).
QString shortcut(const QString &id);

// " (Ctrl+Alt+Up / Ctrl+Alt+Down)" for the commands that have a shortcut;
// empty if none has one.
QString suffix(const QStringList &ids);
inline QString suffix(const QString &id) { return suffix(QStringList{id}); }

// Calls `update` now, each time `w` is shown and before its tooltip shows,
// so a text with a shortcut in it follows Options > Keyboard.
void keepUpdated(QWidget *w, std::function<void()> update);
// The same for `w`'s tooltip.
void keepToolTip(QWidget *w, std::function<QString()> make);

} // namespace CommandText
