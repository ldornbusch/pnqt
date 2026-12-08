#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

// PN's File Associations (Options > Integration): which file extensions
// open in PN-Qt.
//
// Linux: a desktop entry <data>/applications/pn-qt.desktop (with the
// extensions' MIME types) and `xdg-mime default pn-qt.desktop <type>` for
// the default application. <data> = $XDG_DATA_HOME or ~/.local/share.
// Windows: HKEY_CURRENT_USER\Software\Classes (per user, no admin rights).
namespace FileAssociations {

enum class Method {
    Open,       // PN-Qt is the default application (double-click opens it)
    Edit,       // Windows: the "Edit" verb; Linux: same as Open
    EditWith    // only offered: "Edit with PN-Qt" (Windows) / Open With (Linux)
};

struct Entry {
    QString extension;   // without the dot, lower case
    Method method = Method::Open;
    bool operator==(const Entry &o) const { return extension == o.extension && method == o.method; }
};

QList<Entry> load();
void save(const QList<Entry> &list);

QString methodName(Method m);   // for the list
QList<QPair<QString, Method>> methodChoices();   // (label, method), platform labels

// Runs a program (for xdg-mime); replaced by tests. Returns stdout, or a
// null string if it could not run.
using Runner = std::function<QString(const QString &program, const QStringList &args)>;
void setRunner(Runner runner);   // nullptr: the real QProcess runner

QString mimeType(const QString &extension);
// Is PN-Qt the handler (Open / Edit) or offered (EditWith) for the entry?
bool isOurs(const Entry &e);
// Entries where it is not (PN's conflict marker / startup question).
QList<Entry> conflicts(const QList<Entry> &list);
// Registers all entries; false + *error on failure.
bool apply(const QList<Entry> &list, QString *error = nullptr);

// Linux: the desktop entry we write (name, path and text, for tests).
QString desktopName();   // "pn-qt.desktop"
QString desktopFilePath();
QString desktopFileText(const QList<Entry> &list);
// A program path as an Exec argument of a desktop entry: in quotes, with
// what means something there (" ` $ \ and %) taken literally.
QString desktopExecArgument(const QString &path);

// Linux (Options > Integration > Applications menu): our icon in the user's
// icon theme and our desktop entry (pn-qt.desktop, StartupWMClass=pnqt), so
// the task bar and the menu show PN-Qt's icon. Without it a desktop may match
// the window class "pnqt" to another entry, e.g. the one distrobox writes
// for a box called pnqt. Writes only what is missing or outdated, never an
// entry someone else wrote, nothing when PN-Qt is installed system-wide.
// Returns true when something was written.
bool installDesktopEntry(QString *error = nullptr);
// The program the desktop entry starts: the AppImage, distrobox's exported
// wrapper (~/.local/bin/pnqt) inside a box, else this executable.
QString launcher();

} // namespace FileAssociations
