#pragma once

#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QPointer>

class QAction;

// Keyboard mapping (Options > General > Keyboard): the commands' default
// shortcuts, and the user's changes stored as overrides in pnqt.ini
// ([keys] <command id> = portable key texts, "none" for no shortcut).
namespace Prefs {

class Keymap : public QObject {
    Q_OBJECT
public:
    using Keys = QList<QKeySequence>;

    explicit Keymap(QObject *parent = nullptr) : QObject(parent) {}

    // Remembers the commands and their current shortcuts as the defaults,
    // then applies the saved overrides.
    void setCommands(const QList<QAction *> &commands);
    QList<QAction *> commands() const;
    QAction *command(const QString &id) const;

    Keys defaults(const QString &id) const { return m_defaults.value(id); }
    Keys shortcuts(const QString &id) const;
    bool isCustomised(const QString &id) const;
    // Sets and saves (an override, or none if it equals the default).
    void setShortcuts(const QString &id, const Keys &keys);
    void reset(const QString &id) { setShortcuts(id, defaults(id)); }
    void resetAll();
    // The command using `key`, other than `except` (empty: none).
    QString commandFor(const QKeySequence &key, const QString &except = QString()) const;

    // All current shortcuts by id (to undo a cancelled Options dialog).
    QHash<QString, Keys> snapshot() const;
    void restore(const QHash<QString, Keys> &snapshot);

    static QString displayName(const QAction *a);   // menu text without & and "..."
    static QString plainText(QString menuText);      // the same for any menu text

signals:
    void changed(const QString &id);

private:
    void apply(const QString &id, const Keys &keys);

    QHash<QString, QPointer<QAction>> m_commands;
    QStringList m_order;
    QHash<QString, Keys> m_defaults;
};

} // namespace Prefs
