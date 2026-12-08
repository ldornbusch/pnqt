#include "prefs/PairListPage.h"

#include "schemes/SchemeRegistry.h"

#include <optional>
#include <memory>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace Prefs {

namespace {

QString schemeTitle(const QString &name)
{
    const Scheme *s = SchemeRegistry::instance().scheme(name);
    return s ? s->title : name;
}

// The editor dialog: one line edit and a line edit or scheme combo.
bool editPair(QWidget *parent, const PairListSpec &spec, FileAssoc::Pair *pair, bool adding)
{
    QDialog dlg(parent);
    dlg.setObjectName(spec.name + QStringLiteral(".editor"));
    dlg.setWindowTitle(adding ? QObject::tr("Add") : QObject::tr("Edit"));
    auto *form = new QFormLayout;
    auto *first = new QLineEdit(pair->first, &dlg);
    first->setObjectName(spec.name + QStringLiteral(".editor.first"));
    form->addRow(spec.firstLabel, first);
    QLineEdit *secondEdit = nullptr;
    QComboBox *secondCombo = nullptr;
    if (spec.secondIsScheme) {
        secondCombo = new QComboBox(&dlg);
        secondCombo->setObjectName(spec.name + QStringLiteral(".editor.second"));
        std::vector<const Scheme *> schemes;
        for (const Scheme *s : SchemeRegistry::instance().schemes())
            schemes.push_back(s);
        std::sort(schemes.begin(), schemes.end(),
                  [](const Scheme *a, const Scheme *b) { return a->title.compare(b->title, Qt::CaseInsensitive) < 0; });
        for (const Scheme *s : schemes)
            secondCombo->addItem(s->title, s->name);
        secondCombo->setCurrentIndex(qMax(0, secondCombo->findData(pair->second)));
        form->addRow(spec.secondLabel, secondCombo);
    } else {
        secondEdit = new QLineEdit(pair->second, &dlg);
        secondEdit->setObjectName(spec.name + QStringLiteral(".editor.second"));
        form->addRow(spec.secondLabel, secondEdit);
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    auto validate = [=] {
        const bool filled = !first->text().trimmed().isEmpty() && (!secondEdit || !secondEdit->text().trimmed().isEmpty());
        ok->setEnabled(filled);
        ok->setToolTip(filled ? QString() : QObject::tr("Fill in both fields first"));
    };
    QObject::connect(first, &QLineEdit::textChanged, &dlg, validate);
    if (secondEdit)
        QObject::connect(secondEdit, &QLineEdit::textChanged, &dlg, validate);
    validate();
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto *layout = new QVBoxLayout(&dlg);
    layout->addLayout(form);
    layout->addWidget(buttons);
    dlg.resize(380, dlg.sizeHint().height());
    if (dlg.exec() != QDialog::Accepted)
        return false;
    pair->first = first->text().trimmed();
    pair->second = secondCombo ? secondCombo->currentData().toString() : secondEdit->text().trimmed();
    return true;
}

} // namespace

CustomPage pairListPage(const PairListSpec &spec)
{
    CustomPage page;
    // The list as it was when the page was made, for Cancel.
    auto before = std::make_shared<std::optional<QList<FileAssoc::Pair>>>();
    page.cancel = [spec, before] {
        if (*before && spec.load() != **before)
            spec.save(**before);
        before->reset();
    };
    page.create = [spec, before](QWidget *parent) -> QWidget * {
        *before = spec.load();
        auto *box = new QGroupBox(spec.groupTitle, parent);
        box->setObjectName(spec.name);
        auto *v = new QVBoxLayout(box);
        if (!spec.intro.isEmpty()) {
            auto *intro = new QLabel(spec.intro, box);
            intro->setWordWrap(true);
            v->addWidget(intro);
        }
        auto *h = new QHBoxLayout;
        auto *list = new QTreeWidget(box);
        list->setObjectName(spec.name + QStringLiteral(".list"));
        list->setRootIsDecorated(false);
        list->setHeaderLabels({spec.firstHeader, spec.secondHeader});
        list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        list->setMinimumHeight(160);
        h->addWidget(list, 1);
        auto *col = new QVBoxLayout;
        auto button = [&](const QString &text, const QString &id, const QString &tip) {
            auto *b = new QPushButton(text, box);
            b->setObjectName(spec.name + QLatin1Char('.') + id);
            b->setToolTip(tip);
            col->addWidget(b);
            return b;
        };
        QPushButton *add = button(QObject::tr("&Add..."), QStringLiteral("add"), QObject::tr("Add an entry"));
        QPushButton *edit = button(QObject::tr("&Edit..."), QStringLiteral("edit"), QObject::tr("Edit the selected entry"));
        QPushButton *remove = button(QObject::tr("&Remove"), QStringLiteral("remove"), QObject::tr("Remove the selected entry"));
        QPushButton *reset = nullptr;
        if (spec.defaults)
            reset = button(QObject::tr("Re&set"), QStringLiteral("reset"), QObject::tr("Back to the default list"));
        col->addStretch();
        h->addLayout(col);
        v->addLayout(h);

        auto fill = [list, spec](const QList<FileAssoc::Pair> &pairs) {
            list->clear();
            for (const FileAssoc::Pair &p : pairs) {
                auto *item = new QTreeWidgetItem(list, {p.first, spec.secondIsScheme ? schemeTitle(p.second) : p.second});
                item->setData(0, Qt::UserRole, p.first);
                item->setData(1, Qt::UserRole, p.second);
            }
        };
        auto current = [list] {
            QList<FileAssoc::Pair> out;
            for (int i = 0; i < list->topLevelItemCount(); ++i) {
                const QTreeWidgetItem *it = list->topLevelItem(i);
                out.append({it->data(0, Qt::UserRole).toString(), it->data(1, Qt::UserRole).toString()});
            }
            return out;
        };
        auto updateButtons = [list, edit, remove] {
            const bool sel = list->currentItem() != nullptr;
            for (QPushButton *b : {edit, remove}) {
                b->setEnabled(sel);
                if (!sel)
                    b->setToolTip(QObject::tr("Select an entry in the list first"));
            }
            if (sel) {
                edit->setToolTip(QObject::tr("Edit the selected entry"));
                remove->setToolTip(QObject::tr("Remove the selected entry"));
            }
        };
        fill(spec.load());
        updateButtons();
        QObject::connect(list, &QTreeWidget::currentItemChanged, box, updateButtons);
        QObject::connect(add, &QPushButton::clicked, box, [=] {
            FileAssoc::Pair p;
            if (!editPair(box, spec, &p, true))
                return;
            QList<FileAssoc::Pair> all = current();
            all.append(p);
            spec.save(all);
            fill(all);
            list->setCurrentItem(list->topLevelItem(list->topLevelItemCount() - 1));
        });
        auto editCurrent = [=] {
            const int row = list->indexOfTopLevelItem(list->currentItem());
            if (row < 0)
                return;
            QList<FileAssoc::Pair> all = current();
            if (!editPair(box, spec, &all[row], false))
                return;
            spec.save(all);
            fill(all);
            list->setCurrentItem(list->topLevelItem(row));
        };
        QObject::connect(edit, &QPushButton::clicked, box, editCurrent);
        QObject::connect(list, &QTreeWidget::itemDoubleClicked, box, editCurrent);
        QObject::connect(remove, &QPushButton::clicked, box, [=] {
            const int row = list->indexOfTopLevelItem(list->currentItem());
            if (row < 0)
                return;
            QList<FileAssoc::Pair> all = current();
            all.removeAt(row);
            spec.save(all);
            fill(all);
            list->setCurrentItem(list->topLevelItem(qMin(row, list->topLevelItemCount() - 1)));
            updateButtons();
        });
        if (reset)
            QObject::connect(reset, &QPushButton::clicked, box, [=] {
                spec.save(spec.defaults());
                fill(spec.defaults());
                updateButtons();
            });
        return box;
    };
    page.entries = [spec] {
        return QList<SearchEntry>{{{}, spec.name + QStringLiteral(".list"), spec.groupTitle,
                                   spec.groupTitle + QLatin1Char(' ') + spec.keywords.join(QLatin1Char(' '))}};
    };
    return page;
}

} // namespace Prefs
