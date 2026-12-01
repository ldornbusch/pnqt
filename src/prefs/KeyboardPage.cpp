#include "prefs/KeyboardPage.h"

#include <QAction>
#include <QCoreApplication>
#include <QDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace Prefs {

namespace {

constexpr int kIdRole = Qt::UserRole;

// Command ids start with their menu: "edit.line.duplicate" is in Edit.
QString categoryOf(const QString &id)
{
    static const QList<std::pair<const char *, const char *>> menus{
        {"file", QT_TRANSLATE_NOOP("Prefs", "File")},     {"edit", QT_TRANSLATE_NOOP("Prefs", "Edit")},
        {"search", QT_TRANSLATE_NOOP("Prefs", "Search")}, {"view", QT_TRANSLATE_NOOP("Prefs", "View")},
        {"tools", QT_TRANSLATE_NOOP("Prefs", "Tools")},   {"window", QT_TRANSLATE_NOOP("Prefs", "Window")},
        {"help", QT_TRANSLATE_NOOP("Prefs", "Help")}};
    const QString first = id.section(QLatin1Char('.'), 0, 0);
    for (const auto &[key, title] : menus)
        if (first == QLatin1String(key))
            return QCoreApplication::translate("Prefs", title);
    return QCoreApplication::translate("Prefs", "Other");
}

QString keysText(const Keymap::Keys &keys)
{
    QStringList list;
    for (const QKeySequence &k : keys)
        list << k.toString(QKeySequence::NativeText);
    return list.join(QStringLiteral(", "));
}

QString describe(const QAction *a)
{
    const QString d = a->property("pnqtDescription").toString();
    return d.isEmpty() ? Keymap::displayName(a) : d;
}

} // namespace

KeyboardPage::KeyboardPage(Keymap *keymap, QWidget *parent) : QWidget(parent), m_keymap(keymap)
{
    setObjectName(QStringLiteral("prefs.keyboard"));
    m_list = new QTreeWidget(this);
    m_list->setObjectName(QStringLiteral("keyboard.commands"));
    m_list->setColumnCount(2);
    m_list->setHeaderLabels({tr("Command"), tr("Shortcuts")});
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->setToolTip(tr("Commands by menu; changed shortcuts are bold"));
    m_list->setMinimumHeight(220);

    m_current = new QListWidget(this);
    m_current->setObjectName(QStringLiteral("keyboard.current"));
    m_current->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_current->setToolTip(tr("Shortcuts of the selected command"));
    m_current->setMaximumHeight(90);
    m_remove = new QPushButton(tr("&Remove"), this);
    m_remove->setObjectName(QStringLiteral("keyboard.remove"));
    m_reset = new QPushButton(tr("Reset Co&mmand"), this);
    m_reset->setObjectName(QStringLiteral("keyboard.reset"));

    m_key = new QKeySequenceEdit(this);
    m_key->setObjectName(QStringLiteral("keyboard.key"));
    m_key->setToolTip(tr("Press the new shortcut here"));
    m_add = new QPushButton(tr("&Add"), this);
    m_add->setObjectName(QStringLiteral("keyboard.add"));
    m_inUse = new QLabel(this);
    m_inUse->setObjectName(QStringLiteral("keyboard.inUse"));
    m_inUse->setWordWrap(true);

    auto *resetAll = new QPushButton(tr("Reset A&ll Shortcuts"), this);
    resetAll->setObjectName(QStringLiteral("keyboard.resetAll"));
    resetAll->setToolTip(tr("Give every command its default shortcuts again"));
    for (QPushButton *b : {m_remove, m_reset, m_add, resetAll})
        b->setAutoDefault(false);

    auto *grid = new QGridLayout;
    auto *currentLabel = new QLabel(tr("Current Shortcuts:"), this);
    currentLabel->setBuddy(m_current);
    auto *assignLabel = new QLabel(tr("Assign Shortcut:"), this);
    assignLabel->setBuddy(m_key);
    grid->addWidget(currentLabel, 0, 0);
    grid->addWidget(assignLabel, 0, 2);
    grid->addWidget(m_current, 1, 0, 2, 1);
    auto *currentButtons = new QVBoxLayout;
    currentButtons->addWidget(m_remove);
    currentButtons->addWidget(m_reset);
    currentButtons->addStretch();
    grid->addLayout(currentButtons, 1, 1, 2, 1);
    auto *keyRow = new QHBoxLayout;
    keyRow->addWidget(m_key, 1);
    keyRow->addWidget(m_add);
    grid->addLayout(keyRow, 1, 2);
    grid->addWidget(m_inUse, 2, 2, Qt::AlignTop);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(2, 1);

    auto *bottom = new QHBoxLayout;
    bottom->addStretch();
    bottom->addWidget(resetAll);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_list, 1);
    layout->addLayout(grid);
    layout->addLayout(bottom);

    fill();
    connect(m_list, &QTreeWidget::currentItemChanged, this, &KeyboardPage::updateDetails);
    connect(m_current, &QListWidget::itemSelectionChanged, this, &KeyboardPage::updateDetails);
    connect(m_key, &QKeySequenceEdit::keySequenceChanged, this, &KeyboardPage::keyEdited);
    connect(m_add, &QPushButton::clicked, this, [this] { addKey(m_key->keySequence()); });
    connect(m_remove, &QPushButton::clicked, this, &KeyboardPage::removeSelectedKeys);
    connect(m_reset, &QPushButton::clicked, this, [this] { m_keymap->reset(selectedCommand()); });
    connect(resetAll, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Keyboard"), tr("Give every command its default shortcuts again?"))
            == QMessageBox::Yes)
            m_keymap->resetAll();
    });
    connect(m_keymap, &Keymap::changed, this, [this](const QString &id) {
        updateItem(id);
        if (id == selectedCommand())
            updateDetails();
        keyEdited();
    });
    updateDetails();
}

void KeyboardPage::fill()
{
    QHash<QString, QTreeWidgetItem *> groups;
    for (QAction *a : m_keymap->commands()) {
        const QString id = a->objectName();
        const QString cat = categoryOf(id);
        QTreeWidgetItem *group = groups.value(cat);
        if (!group) {
            group = new QTreeWidgetItem(m_list, {cat});
            group->setFlags(Qt::ItemIsEnabled);
            group->setFirstColumnSpanned(true);
            groups.insert(cat, group);
        }
        auto *item = new QTreeWidgetItem(group);
        item->setData(0, kIdRole, id);
        m_items.insert(id, item);
        updateItem(id);
    }
    m_list->expandAll();
}

void KeyboardPage::updateItem(const QString &id)
{
    QTreeWidgetItem *item = m_items.value(id);
    QAction *a = m_keymap->command(id);
    if (!item || !a)
        return;
    item->setText(0, Keymap::displayName(a));
    item->setText(1, keysText(a->shortcuts()));
    const QString tip = QStringLiteral("%1\n%2").arg(describe(a), id);
    item->setToolTip(0, tip);
    item->setToolTip(1, m_keymap->isCustomised(id)
                            ? tr("Changed; default: %1").arg(keysText(m_keymap->defaults(id)).isEmpty()
                                                                 ? tr("none")
                                                                 : keysText(m_keymap->defaults(id)))
                            : tip);
    QFont f = item->font(0);
    f.setBold(m_keymap->isCustomised(id));
    item->setFont(0, f);
    item->setFont(1, f);
}

QString KeyboardPage::selectedCommand() const
{
    QTreeWidgetItem *item = m_list->currentItem();
    return item ? item->data(0, kIdRole).toString() : QString();
}

bool KeyboardPage::select(const QString &commandId)
{
    QTreeWidgetItem *item = m_items.value(commandId);
    if (!item)
        return false;
    m_list->setCurrentItem(item);
    m_list->scrollToItem(item, QAbstractItemView::PositionAtCenter);
    return true;
}

void KeyboardPage::updateDetails()
{
    const QString id = selectedCommand();
    const QStringList selected = [this] {
        QStringList s;
        for (QListWidgetItem *i : m_current->selectedItems())
            s << i->text();
        return s;
    }();
    {
        const QSignalBlocker block(m_current);   // refilling must not call us again
        m_current->clear();
        for (const QKeySequence &k : m_keymap->shortcuts(id)) {
            auto *i = new QListWidgetItem(k.toString(QKeySequence::NativeText), m_current);
            i->setData(Qt::UserRole, k.toString(QKeySequence::PortableText));
            i->setSelected(selected.contains(i->text()));
        }
    }
    const bool have = !id.isEmpty();
    m_remove->setEnabled(have && !m_current->selectedItems().isEmpty());
    m_remove->setToolTip(!have                          ? tr("Select a command first")
                         : m_current->count() == 0      ? tr("The command has no shortcuts")
                         : m_remove->isEnabled()        ? tr("Remove the selected shortcuts from the command")
                                                        : tr("Select a shortcut in the list first"));
    m_reset->setEnabled(have && m_keymap->isCustomised(id));
    m_reset->setToolTip(!have ? tr("Select a command first")
                        : m_reset->isEnabled() ? tr("Give the command its default shortcuts: %1")
                                                     .arg(keysText(m_keymap->defaults(id)).isEmpty()
                                                              ? tr("none")
                                                              : keysText(m_keymap->defaults(id)))
                                               : tr("The command has its default shortcuts"));
    keyEdited();
}

void KeyboardPage::keyEdited()
{
    const QString id = selectedCommand();
    const QKeySequence key = m_key->keySequence();
    QString reason;
    if (id.isEmpty())
        reason = tr("Select a command first");
    else if (key.isEmpty())
        reason = tr("Press a shortcut in the field first");
    else if (m_keymap->shortcuts(id).contains(key))
        reason = tr("The command already has this shortcut");
    m_add->setEnabled(reason.isEmpty());
    m_add->setToolTip(reason.isEmpty() ? tr("Give the selected command this shortcut") : reason);
    const QString other = m_keymap->commandFor(key, id);
    if (!other.isEmpty()) {
        QAction *a = m_keymap->command(other);
        m_inUse->setText(tr("%1 is used by \"%2\"; Add moves it here.")
                             .arg(key.toString(QKeySequence::NativeText), a ? Keymap::displayName(a) : other));
    } else {
        m_inUse->clear();
    }
}

void KeyboardPage::addKey(const QKeySequence &key)
{
    const QString id = selectedCommand();
    if (id.isEmpty() || key.isEmpty())
        return;
    const QString other = m_keymap->commandFor(key, id);
    if (!other.isEmpty()) {
        Keymap::Keys keys = m_keymap->shortcuts(other);
        keys.removeAll(key);
        m_keymap->setShortcuts(other, keys);
    }
    Keymap::Keys keys = m_keymap->shortcuts(id);
    if (!keys.contains(key))
        keys << key;
    m_keymap->setShortcuts(id, keys);
    m_key->clear();
}

void KeyboardPage::removeSelectedKeys()
{
    const QString id = selectedCommand();
    Keymap::Keys keys = m_keymap->shortcuts(id);
    for (QListWidgetItem *i : m_current->selectedItems())
        keys.removeAll(QKeySequence::fromString(i->data(Qt::UserRole).toString(), QKeySequence::PortableText));
    m_keymap->setShortcuts(id, keys);
}

CustomPage KeyboardPage::customPage(Keymap *keymap)
{
    CustomPage page;
    page.create = [keymap](QWidget *parent) {
        auto *p = new KeyboardPage(keymap, parent);
        // Cancel in the Options dialog takes the shortcut changes back too.
        if (auto *dlg = qobject_cast<QDialog *>(parent->window())) {
            const QHash<QString, Keymap::Keys> before = keymap->snapshot();
            QObject::connect(dlg, &QDialog::rejected, keymap, [keymap, before] { keymap->restore(before); });
        }
        return p;
    };
    page.entries = [keymap] {
        QList<SearchEntry> list;
        for (QAction *a : keymap->commands()) {
            const QString id = a->objectName();
            QStringList keys;
            for (const QKeySequence &k : a->shortcuts())
                keys << k.toString(QKeySequence::PortableText) << k.toString(QKeySequence::NativeText);
            const QString name = Keymap::displayName(a);
            const QString shown = a->shortcuts().isEmpty()
                                      ? name
                                      : QStringLiteral("%1 (%2)").arg(name, keysText(a->shortcuts()));
            list << SearchEntry{QString(), QStringLiteral("keyboard:") + id, shown,
                                QStringList{name, describe(a), id, categoryOf(id), keys.join(QLatin1Char(' '))}
                                    .join(QLatin1Char(' '))};
        }
        return list;
    };
    page.reveal = [](QWidget *pageWidget, const QString &target) {
        if (auto *p = pageWidget->findChild<KeyboardPage *>(); p || (p = qobject_cast<KeyboardPage *>(pageWidget)))
            p->select(target.mid(int(qstrlen("keyboard:"))));
    };
    return page;
}

} // namespace Prefs
