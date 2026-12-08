#pragma once

// Helpers shared by the MainWindow*.cpp files only.

#include <Qt>

class QDockWidget;
class QMainWindow;

namespace MainWindowParts {

// Adds a pane to the main window the first time it is shown: at its place
// in the saved layout if that names it, else as a tab with a visible pane
// of that area, else alone with `size` pixels (width or height).
void placeDock(QMainWindow *mw, QDockWidget *dock, Qt::DockWidgetArea area, int size);

}   // namespace MainWindowParts
