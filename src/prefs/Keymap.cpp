#include "prefs/Keymap.h"

#include "settings/Settings.h"

#include <QAction>
#include <QRegularExpression>
#include <QSettings>

namespace Prefs {

namespace {

const QString kGroup = QStringLiteral("keys/");
const QString kNone = QStringLiteral("none");

QStringList toStrings(const Keymap::Keys &keys)
{
    QStringList list;
    for (const QKeySequence &k : keys)
        list << k.toString(QKeySequence::PortableText);
    return list;
}

} // namespace

void Keymap::setCommands(const QList<QAction *> &commands)
{
    m_commands.clear();
    m_order.clear();
    m_defaults.clear();
    for (QAction *a : commands) {
        const QString id = a->objectName();
        if (id.isEmpty() || m_commands.contains(id))
            continue;
        m_commands.insert(id, a);
        m_order << id;
        m_defaults.insert(id, a->shortcuts());
    }
    // Saved overrides.
    QSettings &ini = Settings::ini();
    for (const QString &id : std::as_const(m_order)) {
        const QVariant v = ini.value(kGroup + id);
        if (!v.isValid())
            continue;
        Keys keys;
        const QStringList list = v.toStringList();
        if (!(list.size() == 1 && list.first() == kNone))
            for (const QString &s : list) {
                const QKeySequence k = QKeySequence::fromString(s, QKeySequence::PortableText);
                if (!k.isEmpty())
                    keys << k;
            }
        apply(id, keys);
    }
}

QList<QAction *> Keymap::commands() const
{
    QList<QAction *> list;
    for (const QString &id : m_order)
        if (QAction *a = m_commands.value(id))
            list << a;
    return list;
}

QAction *Keymap::command(const QString &id) const
{
    return m_commands.value(id);
}

Keymap::Keys Keymap::shortcuts(const QString &id) const
{
    QAction *a = m_commands.value(id);
    return a ? a->shortcuts() : Keys();
}

bool Keymap::isCustomised(const QString &id) const
{
    return shortcuts(id) != defaults(id);
}

void Keymap::apply(const QString &id, const Keys &keys)
{
    if (QAction *a = m_commands.value(id); a && a->shortcuts() != keys) {
        a->setShortcuts(keys);
        emit changed(id);
    }
}

void Keymap::setShortcuts(const QString &id, const Keys &keys)
{
    if (!m_commands.contains(id))
        return;
    QSettings &ini = Settings::ini();
    if (keys == defaults(id))
        ini.remove(kGroup + id);
    else
        ini.setValue(kGroup + id, keys.isEmpty() ? QStringList{kNone} : toStrings(keys));
    apply(id, keys);
}

void Keymap::resetAll()
{
    for (const QString &id : std::as_const(m_order))
        reset(id);
}

QString Keymap::commandFor(const QKeySequence &key, const QString &except) const
{
    if (key.isEmpty())
        return {};
    for (const QString &id : m_order)
        if (id != except)
            if (QAction *a = m_commands.value(id); a && a->shortcuts().contains(key))
                return id;
    return {};
}

QHash<QString, Keymap::Keys> Keymap::snapshot() const
{
    QHash<QString, Keys> s;
    for (const QString &id : m_order)
        s.insert(id, shortcuts(id));
    return s;
}

void Keymap::restore(const QHash<QString, Keys> &snapshot)
{
    for (auto it = snapshot.cbegin(); it != snapshot.cend(); ++it)
        if (shortcuts(it.key()) != it.value())
            setShortcuts(it.key(), it.value());
}

QString Keymap::displayName(const QAction *a)
{
    return plainText(a->text());
}

QString Keymap::plainText(QString t)
{
    static const QRegularExpression mnemonic(QStringLiteral("&(?!&)"));
    static const QRegularExpression dots(QStringLiteral("(\\.\\.\\.|…)$"));
    t.remove(mnemonic);
    t.remove(dots);
    return t.trimmed();
}

} // namespace Prefs
