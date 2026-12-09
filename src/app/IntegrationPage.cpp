#include "app/IntegrationPage.h"
#include "schemes/StyleApplier.h"

#include "app/FileAssociations.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <memory>

namespace IntegrationPage {

using FileAssociations::Entry;
using FileAssociations::Method;

namespace {

QString tr(const char *s)
{
    return QCoreApplication::translate("Prefs", s);
}

QString cleanExtension(QString e)
{
    e = e.trimmed().toLower();
    while (e.startsWith(QLatin1Char('*')) || e.startsWith(QLatin1Char('.')))
        e.remove(0, 1);
    return e;
}

} // namespace

Prefs::CustomPage customPage()
{
    Prefs::CustomPage page;
    page.create = [](QWidget *parent) -> QWidget * {
        auto *box = new QGroupBox(QCoreApplication::translate("Prefs", "Extensions", "file name extensions"), parent);
        box->setObjectName(QStringLiteral("integration.box"));
        auto *v = new QVBoxLayout(box);
        auto state = std::make_shared<QList<Entry>>(FileAssociations::load());
        auto changed = std::make_shared<bool>(false);

        auto *row = new QHBoxLayout;
        auto *extLabel = new QLabel(tr("Ex&tension:"), box);
        auto *ext = new QLineEdit(box);
        ext->setObjectName(QStringLiteral("integration.extension"));
        ext->setPlaceholderText(QStringLiteral("txt"));
        ext->setMaximumWidth(90);
        extLabel->setBuddy(ext);
        auto *methodLabel = new QLabel(tr("&Method:"), box);
        auto *method = new QComboBox(box);
        method->setObjectName(QStringLiteral("integration.method"));
        for (const auto &[label, m] : FileAssociations::methodChoices())
            method->addItem(label, int(m));
        methodLabel->setBuddy(method);
        auto *add = new QPushButton(tr("&Edit"), box);
        add->setObjectName(QStringLiteral("integration.add"));
        auto *remove = new QPushButton(tr("&Remove"), box);
        remove->setObjectName(QStringLiteral("integration.remove"));
        row->addWidget(extLabel);
        row->addWidget(ext);
        row->addWidget(methodLabel);
        row->addWidget(method, 1);
        row->addWidget(add);
        row->addWidget(remove);
        v->addLayout(row);

        auto *list = new QTreeWidget(box);
        list->setObjectName(QStringLiteral("integration.list"));
        list->setRootIsDecorated(false);
        list->setHeaderLabels({tr("Extension"), tr("Method"), tr("Handled by PN-Qt")});
        list->header()->setSectionResizeMode(1, QHeaderView::Stretch);
        list->setMinimumHeight(150);
        v->addWidget(list, 1);

        auto *buttons = new QHBoxLayout;
        auto *checkNow = new QPushButton(tr("Check &Now"), box);
        checkNow->setObjectName(QStringLiteral("integration.checkNow"));
        checkNow->setToolTip(tr("Look up which extensions open in PN-Qt at the moment"));
#ifdef Q_OS_WIN
        auto *editWith = new QPushButton(tr("Add \"Edit With...\" to Explorer"), box);
        editWith->setToolTip(tr("\"Edit with PN-Qt\" in the context menu of every file"));
#else
        auto *editWith = new QPushButton(tr("Add PN-Qt to \"Open With\""), box);
        editWith->setToolTip(tr("Install the desktop entry so the file manager offers PN-Qt for text files"));
#endif
        editWith->setObjectName(QStringLiteral("integration.editWith"));
        buttons->addWidget(editWith);
        buttons->addStretch();
        buttons->addWidget(checkNow);
        v->addLayout(buttons);
        auto *note = new QLabel(tr("The extensions are registered when you close Options with OK."), box);
        note->setWordWrap(true);
        v->addWidget(note);

        auto fill = [=](bool check) {
            list->clear();
            for (const Entry &e : *state) {
                auto *item = new QTreeWidgetItem(list, {e.extension, FileAssociations::methodName(e.method), QString()});
                if (check) {
                    const bool ours = FileAssociations::isOurs(e);
                    item->setText(2, ours ? tr("yes") : tr("no (another program)"));
                    if (!ours)
                        item->setForeground(2, StyleApplier::messageColour(StyleApplier::Message::Error));
                }
            }
        };
        auto updateButtons = [=] {
            const QString e = cleanExtension(ext->text());
            add->setEnabled(!e.isEmpty());
            add->setToolTip(e.isEmpty() ? tr("Type an extension first") : tr("Add or change the extension in the list"));
            const bool sel = list->currentItem() != nullptr;
            remove->setEnabled(sel);
            remove->setToolTip(sel ? tr("Remove the selected extension") : tr("Select an extension in the list first"));
        };
        fill(false);
        updateButtons();
        QObject::connect(ext, &QLineEdit::textChanged, box, updateButtons);
        QObject::connect(list, &QTreeWidget::currentItemChanged, box, [=](QTreeWidgetItem *item) {
            updateButtons();
            if (!item)
                return;
            const Entry &e = (*state)[list->indexOfTopLevelItem(item)];
            ext->setText(e.extension);
            method->setCurrentIndex(std::max(0, method->findData(int(e.method))));
        });
        QObject::connect(add, &QPushButton::clicked, box, [=] {
            const QString e = cleanExtension(ext->text());
            if (e.isEmpty())
                return;
            const Entry entry{e, Method(method->currentData().toInt())};
            bool found = false;
            for (Entry &x : *state)
                if (x.extension == e) {
                    x = entry;
                    found = true;
                }
            if (!found)
                state->append(entry);
            *changed = true;
            fill(false);
            ext->clear();
        });
        QObject::connect(remove, &QPushButton::clicked, box, [=] {
            const int i = list->indexOfTopLevelItem(list->currentItem());
            if (i < 0)
                return;
            state->removeAt(i);
            *changed = true;
            fill(false);
            updateButtons();
        });
        QObject::connect(checkNow, &QPushButton::clicked, box, [=] { fill(true); });
        QObject::connect(editWith, &QPushButton::clicked, box, [=] {
#ifdef Q_OS_WIN
            QList<Entry> one{{QStringLiteral("*"), Method::EditWith}};
#else
            QList<Entry> one = *state;
#endif
            QString error;
            if (FileAssociations::apply(one, &error))
                QMessageBox::information(box, tr("Integration"), tr("Done."));
            else
                QMessageBox::warning(box, tr("Integration"), error);
        });
        if (auto *dlg = qobject_cast<QDialog *>(parent->window()))
            QObject::connect(dlg, &QDialog::accepted, box, [=] {
                if (!*changed)
                    return;
                FileAssociations::save(*state);
                QString error;
                if (!FileAssociations::apply(*state, &error))
                    QMessageBox::warning(dlg->parentWidget(), tr("File Associations"), error);
            });
        return box;
    };
    page.entries = [] {
        return QList<Prefs::SearchEntry>{
            {{}, QStringLiteral("integration.list"), tr("File associations"),
             tr("file associations extension default editor open with explorer edit with xdg-mime registry")}};
    };
    return page;
}

} // namespace IntegrationPage
