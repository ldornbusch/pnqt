#include "app/SaveModifiedDialog.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

SaveModifiedDialog::SaveModifiedDialog(const QList<Item> &items, QWidget *parent)
    : QDialog(parent), m_list(new QTreeWidget(this))
{
    setObjectName(QStringLiteral("dialog.saveModified"));
    setWindowTitle(tr("Save Modified Items"));
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Do you want to save changes to these modified items?"), this));
    m_list->setObjectName(QStringLiteral("saveModified.list"));
    m_list->setRootIsDecorated(false);
    m_list->setHeaderLabels({tr("Name"), tr("Description"), tr("Last Modified")});
    m_list->setToolTip(tr("Ticked items are saved with Yes"));
    for (const Item &it : items) {
        auto *row = new QTreeWidgetItem(m_list);
        row->setText(0, it.name);
        row->setIcon(0, it.icon);
        row->setText(1, it.description);
        row->setToolTip(1, it.description);
        if (it.modified.isValid())
            row->setText(2, QLocale().toString(it.modified, QLocale::ShortFormat));
        row->setCheckState(0, Qt::Checked);
    }
    m_list->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    layout->addWidget(m_list, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Yes | QDialogButtonBox::No | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Yes)->setDefault(true);
    buttons->button(QDialogButtonBox::Yes)->setToolTip(tr("Save the ticked items, then close"));
    buttons->button(QDialogButtonBox::No)->setToolTip(tr("Close without saving anything"));
    buttons->button(QDialogButtonBox::Cancel)->setToolTip(tr("Close nothing"));
    connect(buttons, &QDialogButtonBox::clicked, this, [this, buttons](QAbstractButton *b) {
        switch (buttons->standardButton(b)) {
        case QDialogButtonBox::Yes: m_answer = Yes; accept(); break;
        case QDialogButtonBox::No:  m_answer = No; accept(); break;
        default:                    m_answer = Cancel; reject(); break;
        }
    });
    layout->addWidget(buttons);
    resize(560, 300);
}

SaveModifiedDialog::Answer SaveModifiedDialog::ask()
{
    m_answer = Cancel;
    exec();
    return m_answer;
}

QList<int> SaveModifiedDialog::ticked() const
{
    QList<int> out;
    for (int i = 0; i < m_list->topLevelItemCount(); ++i)
        if (m_list->topLevelItem(i)->checkState(0) == Qt::Checked)
            out << i;
    return out;
}
