#pragma once

#include "schemes/Scheme.h"
#include "schemes/Theme.h"

#include <QObject>
#include <QStringList>

#include <memory>
#include <vector>

class QFileSystemWatcher;
class QTimer;

// Holds all schemes and themes: built-ins from the resources (:/schemes,
// :/themes) plus user files from the config dir, which override built-ins with
// the same name. User files are reloaded when they change on disk.
class SchemeRegistry : public QObject {
    Q_OBJECT
public:
    static SchemeRegistry &instance();

    // (Re)loads everything. Errors are kept in errors() and also logged.
    void load(const QString &builtinSchemes = QStringLiteral(":/schemes"),
              const QString &builtinThemes = QStringLiteral(":/themes"));
    // Loads again from the same places and tells everyone (reloaded()).
    // Call it after writing a scheme or theme file: the file watcher does
    // not see changes made just before load() renews its watches.
    void reload();

    // Scheme for a file name: exact file name first, then extension,
    // then plain text. Never returns null.
    const Scheme *schemeForFile(const QString &path) const;
    const Scheme *scheme(const QString &name) const;   // null if unknown
    const Scheme *plainText() const;
    // Sorted by title, for menus.
    std::vector<const Scheme *> schemes() const;

    const Theme *theme(const QString &name) const;     // null if unknown
    QStringList themeNames() const;

    const QStringList &errors() const { return m_errors; }

    void setWatchUserFiles(bool on);

signals:
    // Schemes or themes were reloaded. Pointers handed out earlier are
    // invalid now: look them up again by name.
    void reloaded();

private:
    SchemeRegistry();
    void loadDir(const QString &dir, bool isTheme);
    void updateWatches();

    std::vector<std::unique_ptr<Scheme>> m_schemes;
    std::vector<std::unique_ptr<Theme>> m_themes;
    Scheme m_plainText;
    QStringList m_errors;
    QString m_builtinSchemes;
    QString m_builtinThemes;
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_reloadTimer = nullptr;
};
