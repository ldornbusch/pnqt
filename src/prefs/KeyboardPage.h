#pragma once

#include "prefs/Keymap.h"
#include "prefs/PreferencesDialog.h"

#include <QWidget>

class QKeySequenceEdit;
class QLabel;
class QListWidget;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace Prefs {

// Options > General > Keyboard, as PN: the command list, the selected
// command's shortcuts (Remove), a key field (Add). A key that another command
// uses is named below the field; Add moves it to the selected command.
class KeyboardPage : public QWidget {
    Q_OBJECT
public:
    KeyboardPage(Keymap *keymap, QWidget *parent = nullptr);

    QTreeWidget *commandList() const { return m_list; }
    bool select(const QString &commandId);
    QString selectedCommand() const;

    // The page for PreferencesDialog::setCustomPage (search entries: every
    // command with its shortcuts, so "Ctrl+D" or "duplicate" finds it).
    static CustomPage customPage(Keymap *keymap);

    // Actions of the buttons (public for tests).
    void addKey(const QKeySequence &key);
    void removeSelectedKeys();

private:
    void fill();
    void updateItem(const QString &id);
    void updateDetails();
    void keyEdited();

    Keymap *m_keymap;
    QTreeWidget *m_list;
    QListWidget *m_current;
    QPushButton *m_remove;
    QPushButton *m_reset;
    QKeySequenceEdit *m_key;
    QPushButton *m_add;
    QLabel *m_inUse;
    QHash<QString, QTreeWidgetItem *> m_items;
};

} // namespace Prefs
