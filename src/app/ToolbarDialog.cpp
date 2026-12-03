#include "app/ToolbarDialog.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
const QString kSeparator = QStringLiteral("-");
}

ToolbarDialog::ToolbarDialog(const QList<Item> &all, const QStringList &current, const QStringList &defaults,
                             QWidget *parent)
    : QDialog(parent), m_all(all), m_defaults(defaults), m_filter(new QLineEdit(this)),
      m_available(new QListWidget(this)), m_current(new QListWidget(this)), m_add(new QPushButton(tr("&Add ->"), this)),
      m_remove(new QPushButton(tr("<- &Remove"), this)), m_up(new QPushButton(tr("Move &Up"), this)),
      m_down(new QPushButton(tr("Move &Down"), this))
{
    setObjectName(QStringLiteral("dialog.customizeToolbar"));
    setWindowTitle(tr("Customize Toolbar"));
    m_filter->setObjectName(QStringLiteral("customizeToolbar.filter"));
    m_available->setObjectName(QStringLiteral("customizeToolbar.available"));
    m_current->setObjectName(QStringLiteral("customizeToolbar.current"));
    m_filter->setPlaceholderText(tr("Filter commands"));
    m_filter->setClearButtonEnabled(true);
    m_filter->setToolTip(tr("Show only the commands whose name contains this text"));
    m_available->setToolTip(tr("Buttons that can go on the toolbar; double-click adds one"));
    m_current->setToolTip(tr("The toolbar from left to right; double-click removes one"));
    for (QListWidget *l : {m_available, m_current}) {
        l->setIconSize(QSize(16, 16));
        l->setSelectionMode(QAbstractItemView::SingleSelection);
    }
    auto *reset = new QPushButton(tr("R&eset"), this);
    reset->setObjectName(QStringLiteral("customizeToolbar.reset"));
    reset->setToolTip(tr("Back to PN's standard toolbar"));
    m_add->setObjectName(QStringLiteral("customizeToolbar.add"));
    m_remove->setObjectName(QStringLiteral("customizeToolbar.remove"));
    m_up->setObjectName(QStringLiteral("customizeToolbar.up"));
    m_down->setObjectName(QStringLiteral("customizeToolbar.down"));

    auto *grid = new QGridLayout;
    grid->addWidget(new QLabel(tr("A&vailable toolbar buttons:"), this), 0, 0);
    grid->addWidget(new QLabel(tr("&Current toolbar buttons:"), this), 0, 2);
    static_cast<QLabel *>(grid->itemAtPosition(0, 0)->widget())->setBuddy(m_available);
    static_cast<QLabel *>(grid->itemAtPosition(0, 2)->widget())->setBuddy(m_current);
    auto *left = new QVBoxLayout;
    left->addWidget(m_filter);
    left->addWidget(m_available, 1);
    grid->addLayout(left, 1, 0);
    auto *middle = new QVBoxLayout;
    middle->addStretch();
    middle->addWidget(m_add);
    middle->addWidget(m_remove);
    middle->addStretch();
    grid->addLayout(middle, 1, 1);
    grid->addWidget(m_current, 1, 2);
    auto *right = new QVBoxLayout;
    right->addWidget(reset);
    right->addSpacing(12);
    right->addWidget(m_up);
    right->addWidget(m_down);
    right->addStretch();
    grid->addLayout(right, 1, 3);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(2, 1);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(grid, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    layout->addWidget(buttons);

    for (const QString &id : current)
        if (QListWidgetItem *it = makeItem(id))
            m_current->addItem(it);
    fillAvailable();

    connect(m_filter, &QLineEdit::textChanged, this, &ToolbarDialog::fillAvailable);
    connect(m_add, &QPushButton::clicked, this, &ToolbarDialog::add);
    connect(m_remove, &QPushButton::clicked, this, &ToolbarDialog::remove);
    connect(m_up, &QPushButton::clicked, this, [this] { move(-1); });
    connect(m_down, &QPushButton::clicked, this, [this] { move(1); });
    connect(reset, &QPushButton::clicked, this, &ToolbarDialog::reset);
    connect(m_available, &QListWidget::itemDoubleClicked, this, &ToolbarDialog::add);
    connect(m_current, &QListWidget::itemDoubleClicked, this, &ToolbarDialog::remove);
    connect(m_available, &QListWidget::currentRowChanged, this, &ToolbarDialog::updateButtons);
    connect(m_current, &QListWidget::currentRowChanged, this, &ToolbarDialog::updateButtons);
    updateButtons();
    resize(640, 440);
}

QListWidgetItem *ToolbarDialog::makeItem(const QString &id) const
{
    if (id == kSeparator) {
        auto *it = new QListWidgetItem(tr("Separator"));
        it->setData(Qt::UserRole, kSeparator);
        return it;
    }
    for (const Item &a : m_all)
        if (a.id == id) {
            auto *it = new QListWidgetItem(a.icon, a.text);
            it->setData(Qt::UserRole, a.id);
            it->setToolTip(a.id);
            return it;
        }
    return nullptr;   // a command that no longer exists
}

void ToolbarDialog::fillAvailable()
{
    const QStringList used = items();
    m_available->clear();
    m_available->addItem(makeItem(kSeparator));   // always available
    const QString filter = m_filter->text().trimmed();
    for (const Item &a : std::as_const(m_all)) {
        if (used.contains(a.id))
            continue;
        if (!filter.isEmpty() && !a.text.contains(filter, Qt::CaseInsensitive) && !a.id.contains(filter, Qt::CaseInsensitive))
            continue;
        m_available->addItem(makeItem(a.id));
    }
    m_available->setCurrentRow(0);
    updateButtons();
}

QStringList ToolbarDialog::items() const
{
    QStringList out;
    for (int i = 0; i < m_current->count(); ++i)
        out << m_current->item(i)->data(Qt::UserRole).toString();
    return out;
}

void ToolbarDialog::add()
{
    QListWidgetItem *from = m_available->currentItem();
    if (!from)
        return;
    const int at = m_current->currentRow() >= 0 ? m_current->currentRow() + 1 : m_current->count();
    m_current->insertItem(at, makeItem(from->data(Qt::UserRole).toString()));
    m_current->setCurrentRow(at);
    const int row = m_available->currentRow();
    fillAvailable();
    m_available->setCurrentRow(std::min(row, m_available->count() - 1));
    emitChanged();
}

void ToolbarDialog::remove()
{
    const int row = m_current->currentRow();
    if (row < 0)
        return;
    delete m_current->takeItem(row);
    m_current->setCurrentRow(std::min(row, m_current->count() - 1));
    fillAvailable();
    emitChanged();
}

void ToolbarDialog::move(int step)
{
    const int row = m_current->currentRow();
    const int to = row + step;
    if (row < 0 || to < 0 || to >= m_current->count())
        return;
    QListWidgetItem *it = m_current->takeItem(row);
    m_current->insertItem(to, it);
    m_current->setCurrentRow(to);
    emitChanged();
}

void ToolbarDialog::reset()
{
    m_current->clear();
    for (const QString &id : std::as_const(m_defaults))
        if (QListWidgetItem *it = makeItem(id))
            m_current->addItem(it);
    fillAvailable();
    emitChanged();
}

void ToolbarDialog::updateButtons()
{
    const int row = m_current->currentRow();
    m_add->setEnabled(m_available->currentItem() != nullptr);
    m_remove->setEnabled(row >= 0);
    m_up->setEnabled(row > 0);
    m_down->setEnabled(row >= 0 && row < m_current->count() - 1);
    // UI rule: disabled controls say why.
    m_add->setToolTip(m_add->isEnabled() ? tr("Put the selected button on the toolbar (after the selected one)")
                                         : tr("Select a button on the left first"));
    m_remove->setToolTip(m_remove->isEnabled() ? tr("Take the selected button off the toolbar")
                                               : tr("Select a button on the right first"));
    m_up->setToolTip(m_up->isEnabled() ? tr("Move the selected button to the left")
                                       : tr("Select a button on the right that is not the first"));
    m_down->setToolTip(m_down->isEnabled() ? tr("Move the selected button to the right")
                                           : tr("Select a button on the right that is not the last"));
}

void ToolbarDialog::emitChanged()
{
    updateButtons();
    emit changed(items());
}
