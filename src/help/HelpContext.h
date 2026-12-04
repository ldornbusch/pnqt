#pragma once

#include <QObject>

class QDockWidget;
class QWidget;

// Context help, application wide: F1 opens the help for what has the focus
// (the highlighted menu item, the control, its dialog / options page /
// pane), every dialog with a help page gets a Help button, every pane with
// one a "?" in its title bar. Installed once on the application.
namespace Help {

class Context : public QObject {
    Q_OBJECT
public:
    static void install();

    // The help for `w` (and its parents) or the open menu: page + entry id.
    // False: nothing specific (the overview is shown).
    static bool lookup(QWidget *w, QString *page, QString *id);
    // F1: shows the help for the focus / open menu.
    static void showFor(QWidget *w);
    // The pane's title bar with the "?" (done automatically when shown).
    static void addPaneButton(QDockWidget *dock);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};

} // namespace Help
