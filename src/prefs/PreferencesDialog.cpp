#include "prefs/PreferencesDialog.h"

#include "prefs/Registry.h"
#include "prefs/ColourPair.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QToolButton>
#include <QFileDialog>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGuiApplication>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace Prefs {

namespace {

constexpr int kPageRole = Qt::UserRole;
constexpr int kTitleRole = Qt::UserRole + 1;

QHash<QString, CustomPage> &customPages()
{
    static QHash<QString, CustomPage> pages;
    return pages;
}

QString searchText(const Option &o)
{
    QStringList parts{o.plainLabel(), o.help, o.group, o.suffix, o.unavailable, o.id};
    parts << o.keywords;
    for (const Choice &c : o.allChoices())
        parts << c.label;
    if (const Page *p = Registry::instance().page(o.page))
        parts << p->title;
    return parts.join(QLatin1Char(' '));
}

QString titleOf(const Option &o)
{
    if (!o.plainLabel().isEmpty())
        return o.plainLabel();
    QStringList labels;
    for (const Choice &c : o.allChoices())
        labels << QString(c.label).remove(QLatin1Char('&'));
    return o.group.isEmpty() ? labels.join(QStringLiteral(" / ")) : o.group;
}

// Highlight of matching controls: bold text in the highlight colour (a
// background would tint check boxes and make them look checked). Widgets
// with a label get the label highlighted.
void setHit(QWidget *w, bool on)
{
    if (!w)
        return;
    QWidget *shown = w;
    if (QWidget *parent = w->parentWidget())
        if (auto *label = parent->findChild<QLabel *>(w->objectName() + QStringLiteral(".label")))
            shown = label;
    if (w->property("pnqtHit").toBool() == on)
        return;
    w->setProperty("pnqtHit", on);
    if (on) {
        const QColor c = shown->palette().color(QPalette::Link);
        const QString css = QStringLiteral("font-weight: bold; color: %1;").arg(c.name());
        shown->setStyleSheet(qobject_cast<QLabel *>(shown) || qobject_cast<QAbstractButton *>(shown)
                                 ? css
                                 : QStringLiteral("QAbstractButton, QLabel { %1 }").arg(css));
    } else {
        shown->setStyleSheet(QString());
    }
}

} // namespace

void PreferencesDialog::setCustomPage(const QString &pageId, CustomPage page)
{
    customPages().insert(pageId, std::move(page));
}

CustomPage PreferencesDialog::customPage(const QString &pageId)
{
    return customPages().value(pageId);
}

PreferencesDialog::PreferencesDialog(QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("dialog.preferences"));
    setWindowTitle(tr("Options"));

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("prefs.search"));
    m_search->setPlaceholderText(tr("Search options (Ctrl+F)"));
    m_search->setClearButtonEnabled(true);
    m_search->setToolTip(tr("Type to filter the pages: matches labels, help texts, synonyms, shortcuts and "
                            "schemes.\nUp/Down: previous/next result, Enter: go to it, Esc: clear (Ctrl+F)"));
    m_search->installEventFilter(this);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("prefs.tree"));
    m_tree->setHeaderHidden(true);
    m_tree->setRootIsDecorated(true);
    m_tree->setToolTip(tr("Option pages"));

    m_resultLabel = new QLabel(this);
    m_resultLabel->setObjectName(QStringLiteral("prefs.results"));
    m_resultLabel->setWordWrap(true);
    m_resultLabel->setVisible(false);

    auto *left = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(m_search);
    leftLayout->addWidget(m_tree, 1);
    leftLayout->addWidget(m_resultLabel);

    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("prefs.title"));
    QFont tf = m_title->font();
    tf.setBold(true);
    tf.setPointSizeF(tf.pointSizeF() * 1.25);
    m_title->setFont(tf);
    m_stack = new QStackedWidget(this);

    auto *right = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->addWidget(m_title);
    rightLayout->addWidget(m_stack, 1);

    auto *splitter = new QSplitter(this);
    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({220, 520});
    splitter->setChildrenCollapsible(false);

    m_resetPage = new QPushButton(tr("Reset &Page"), this);
    m_resetPage->setObjectName(QStringLiteral("prefs.resetPage"));
    m_resetPage->setToolTip(tr("Set the options on this page back to their defaults"));
    m_resetPage->setAutoDefault(false);
    connect(m_resetPage, &QPushButton::clicked, this, &PreferencesDialog::resetPage);
    auto *resetAll = new QPushButton(tr("Reset All Pa&ges"), this);
    resetAll->setObjectName(QStringLiteral("prefs.resetAll"));
    resetAll->setToolTip(tr("Set all options back to their defaults"));
    resetAll->setAutoDefault(false);
    connect(resetAll, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Options"), tr("Set all options back to their defaults?"))
            == QMessageBox::Yes)
            this->resetAll();
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setToolTip(tr("Keep the changes (they are already applied)"));
    buttons->button(QDialogButtonBox::Cancel)->setToolTip(tr("Undo the changes made since the dialog opened"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *bottom = new QHBoxLayout;
    bottom->addWidget(m_resetPage);
    bottom->addWidget(resetAll);
    bottom->addStretch();
    bottom->addWidget(buttons);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(splitter, 1);
    layout->addLayout(bottom);

    // The tree, in declaration order (PN's order).
    QHash<QString, QTreeWidgetItem *> items;
    for (const Page &p : Registry::instance().pages()) {
        QTreeWidgetItem *parentItem = items.value(p.parent);
        auto *item = parentItem ? new QTreeWidgetItem(parentItem) : new QTreeWidgetItem(m_tree);
        item->setText(0, p.title);
        item->setData(0, kPageRole, p.id);
        item->setData(0, kTitleRole, p.title);
        items.insert(p.id, item);
    }
    m_tree->expandAll();
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (item)
            showPage(item->data(0, kPageRole).toString());
    });
    connect(m_search, &QLineEdit::textChanged, this, &PreferencesDialog::search);

    auto *find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });

    connect(&Registry::instance(), &Registry::changed, this, [this](const QString &id) {
        if (!m_updating) {
            updateControl(id);
            updateEnabled();
        }
    });

    if (m_tree->topLevelItemCount() > 0)
        m_tree->setCurrentItem(m_tree->topLevelItem(0));
    resize(820, 560);
    m_search->setFocus();
}

QTreeWidgetItem *PreferencesDialog::itemFor(const QString &pageId) const
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, kPageRole).toString() == pageId)
            return *it;
    return nullptr;
}

QString PreferencesDialog::currentPage() const
{
    QTreeWidgetItem *item = m_tree->currentItem();
    return item ? item->data(0, kPageRole).toString() : QString();
}

void PreferencesDialog::showPage(const QString &pageId)
{
    QWidget *page = pageWidget(pageId);
    if (!page)
        return;
    if (QTreeWidgetItem *item = itemFor(pageId); item && m_tree->currentItem() != item) {
        QSignalBlocker block(m_tree);
        m_tree->setCurrentItem(item);
    }
    m_stack->setCurrentWidget(page);
    if (const Page *p = Registry::instance().page(pageId))
        m_title->setText(p->title);
    const bool custom = customPages().contains(pageId);
    bool resettable = false;
    for (const Option *o : Registry::instance().pageOptions(pageId))
        resettable = resettable || o->unavailable.isEmpty();
    m_resetPage->setEnabled(resettable);
    m_resetPage->setToolTip(resettable ? tr("Set the options on this page back to their defaults")
                            : custom   ? tr("This page has no options to reset (it may have its own reset button)")
                                       : tr("This page has no options to reset"));
    highlight();
}

QWidget *PreferencesDialog::pageWidget(const QString &pageId)
{
    if (QWidget *w = m_pages.value(pageId))
        return w;
    if (!Registry::instance().page(pageId))
        return nullptr;
    QWidget *content = buildPage(pageId);
    auto *scroll = new QScrollArea(m_stack);
    scroll->setObjectName(QStringLiteral("prefs.page.") + pageId);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    m_stack->addWidget(scroll);
    m_pages.insert(pageId, scroll);
    updateEnabled();
    return scroll;
}

QWidget *PreferencesDialog::buildPage(const QString &pageId)
{
    const QList<const Option *> options = Registry::instance().pageOptions(pageId);
    const bool custom = customPages().contains(pageId);
    if (custom && options.isEmpty()) {
        QWidget *w = customPages().value(pageId).create(m_stack);
        m_customCreated << pageId;
        return w;
    }
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    if (options.isEmpty()) {
        auto *empty = new QLabel(tr("There are no options on this page."), content);
        layout->addWidget(empty);
    }
    QGroupBox *box = nullptr;
    QFormLayout *form = nullptr;
    QGridLayout *grid = nullptr;   // groups with light/night pairs: label | light | arrows | night
    QString group;
    QSet<QString> twins;
    QSet<QString> groupsWithTwins;
    for (const Option *o : options)
        if (!o->twin.isEmpty()) {
            twins.insert(o->twin);
            groupsWithTwins.insert(o->group);
        }
    for (const Option *o : options) {
        if (twins.contains(o->id))
            continue;   // shown in its light twin's row
        if (!box || o->group != group) {
            group = o->group;
            box = new QGroupBox(group, content);
            form = nullptr;
            grid = nullptr;
            if (groupsWithTwins.contains(group)) {
                grid = new QGridLayout(box);
                grid->setColumnStretch(1, 1);
                grid->setColumnStretch(3, 1);
                for (int c : {1, 3}) {
                    auto *h = new QLabel(QStringLiteral("<b>%1</b>").arg(c == 1 ? tr("Light") : tr("Night")), box);
                    grid->addWidget(h, 0, c);
                }
            } else {
                form = new QFormLayout(box);
                form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
            }
            layout->addWidget(box);
        }
        QLabel *label = nullptr;
        QWidget *control = createControl(*o, box, &label);
        m_controls.insert(o->id, control);
        const int indent = o->enabledBy.isEmpty() ? 0 : 20;
        if (grid) {
            const int row = grid->rowCount();
            if (label) {
                label->setBuddy(control->focusProxy() ? control->focusProxy() : control);
                label->setObjectName(o->id + QStringLiteral(".label"));
                label->setToolTip(control->toolTip());
                if (indent)
                    label->setContentsMargins(indent, 0, 0, 0);
                grid->addWidget(label, row, 0);
            }
            const Option *twin = o->twin.isEmpty() ? nullptr : Registry::instance().option(o->twin);
            if (!twin) {
                if (label)
                    grid->addWidget(control, row, 1, 1, 3);
                else
                    grid->addWidget(control, row, 0, 1, 4);
                updateControl(o->id);
                continue;
            }
            grid->addWidget(control, row, 1);
            QLabel *unused = nullptr;
            QWidget *night = createControl(*twin, box, &unused);
            delete unused;   // the light row's label names both
            m_controls.insert(twin->id, night);
            grid->addWidget(night, row, 3);
            if (o->editor == QLatin1String("color")) {
                auto *arrows = new QHBoxLayout;
                arrows->setSpacing(0);
                const QString what = o->plainLabel().toLower();
                for (bool toNight : {true, false}) {
                    QToolButton *b = ColourPair::copyButton(toNight, what, box);
                    b->setObjectName(o->id + (toNight ? QStringLiteral(".toNight") : QStringLiteral(".toLight")));
                    connect(b, &QToolButton::clicked, this,
                            [this, lightId = o->id, nightId = twin->id, text = o->twinText, toNight] {
                        copyTwin(toNight ? lightId : nightId, toNight ? nightId : lightId, text, toNight,
                                 QGuiApplication::keyboardModifiers() & Qt::ShiftModifier);
                    });
                    b->setProperty("pnqtFrom", toNight ? o->id : twin->id);
                    b->setProperty("pnqtTo", toNight ? twin->id : o->id);
                    b->setProperty("pnqtTip", b->toolTip());
                    m_twinArrows.append(b);
                    arrows->addWidget(b);
                }
                grid->addLayout(arrows, row, 2);
            }
            updateControl(o->id);
            updateControl(twin->id);
            continue;
        }
        if (label) {
            label->setBuddy(control->focusProxy() ? control->focusProxy() : control);
            label->setObjectName(o->id + QStringLiteral(".label"));
            label->setToolTip(control->toolTip());
            if (indent)
                label->setContentsMargins(indent, 0, 0, 0);
            form->addRow(label, control);
        } else {
            if (indent)
                control->setContentsMargins(indent, 0, 0, 0);
            form->addRow(control);
        }
        updateControl(o->id);
    }
    // A page with options and a custom part (PN's Files page: options, then
    // the File Types list): the custom part below the options.
    if (custom) {
        layout->addWidget(customPages().value(pageId).create(content), 1);
        m_customCreated << pageId;
        return content;
    }
    layout->addStretch();
    return content;
}

void PreferencesDialog::copyTwin(const QString &from, const QString &to, bool text, bool toNight, bool exact)
{
    // Empty (the theme's colour) stays empty.
    const QColor c(Registry::instance().value(from).toString().trimmed());
    QString value;
    if (c.isValid()) {
        QColor out = c;
        if (!exact) {
            const SchemeRegistry &reg = SchemeRegistry::instance();
            const Theme *light = reg.theme(ThemeManager::instance().lightThemeName());
            const Theme *night = reg.theme(ThemeManager::instance().nightThemeName());
            const QColor lightBg = light ? *light->resolve(QStringLiteral("default")).bg : QColor(Qt::white);
            const QColor nightBg = night ? *night->resolve(QStringLiteral("default")).bg : QColor(30, 30, 30);
            out = ColourPair::adapt(c, text, toNight ? lightBg : nightBg, toNight ? nightBg : lightBg);
        }
        value = out.name();
    }
    remember(to);
    m_updating = true;
    Registry::instance().setValue(to, value);
    m_updating = false;
    updateControl(to);
    updateEnabled();
}

QWidget *PreferencesDialog::createControl(const Option &o, QWidget *parent, QLabel **label)
{
    const QString tip = !o.unavailable.isEmpty() ? o.unavailable : o.help;
    QWidget *w = nullptr;
    const QString id = o.id;
    auto changed = [this, id](const QVariant &v) {
        if (m_updating)
            return;
        remember(id);
        m_updating = true;
        Registry::instance().setValue(id, v);
        m_updating = false;
        updateEnabled();
    };
    switch (o.type) {
    case Type::Bool: {
        auto *c = new QCheckBox(o.label, parent);
        connect(c, &QCheckBox::toggled, this, [changed](bool on) { changed(on); });
        w = c;
        break;
    }
    case Type::Int: {
        auto *s = new QSpinBox(parent);
        s->setRange(o.min, o.max > o.min ? o.max : 1000000);
        connect(s, &QSpinBox::valueChanged, this, [changed](int v) { changed(v); });
        w = s;
        *label = new QLabel(o.label, parent);
        if (o.suffix.trimmed().isEmpty())
            break;
        // The unit / rest of the sentence is a label after the box (as in PN), not text
        // inside the spin box, where it looked editable.
        auto *box = new QWidget(parent);
        auto *h = new QHBoxLayout(box);
        h->setContentsMargins(0, 0, 0, 0);
        s->setParent(box);
        s->setObjectName(id + QStringLiteral(".spin"));
        auto *unit = new QLabel(o.suffix.trimmed(), box);
        unit->setObjectName(id + QStringLiteral(".suffix"));
        h->addWidget(s);
        h->addWidget(unit);
        box->setFocusProxy(s);
        w = box;
        break;
    }
    case Type::String: {
        auto *e = new QLineEdit(parent);
        connect(e, &QLineEdit::editingFinished, this, [changed, e] { changed(e->text()); });
        w = e;
        *label = new QLabel(o.label, parent);
        if (o.editor.isEmpty())
            break;
        // A picker next to the text: colour or image file.
        auto *box = new QWidget(parent);
        auto *h = new QHBoxLayout(box);
        h->setContentsMargins(0, 0, 0, 0);
        e->setParent(box);
        auto *pick = new QToolButton(box);
        pick->setObjectName(id + QStringLiteral(".pick"));
        h->addWidget(e, 1);
        h->addWidget(pick);
        box->setFocusProxy(e);
        if (o.editor == QLatin1String("color")) {
            e->setPlaceholderText(tr("from the theme"));
            pick->setToolTip(tr("Choose a colour"));
            auto swatch = [pick, e] {
                const QColor c(e->text().trimmed());
                QPixmap px(16, 16);
                px.fill(c.isValid() ? c : Qt::transparent);
                pick->setIcon(QIcon(px));
                pick->setText(c.isValid() ? QString() : QStringLiteral("..."));
            };
            swatch();
            connect(e, &QLineEdit::textChanged, pick, swatch);
            connect(pick, &QToolButton::clicked, this, [this, e, changed] {
                const QColor start(e->text().trimmed());
                const QColor c = QColorDialog::getColor(start.isValid() ? start : Qt::gray, this, tr("Choose a Colour"));
                if (!c.isValid())
                    return;
                e->setText(c.name());
                changed(c.name());
            });
        } else {
            e->setPlaceholderText(tr("no image"));
            pick->setText(QStringLiteral("..."));
            pick->setToolTip(tr("Choose an image file"));
            connect(pick, &QToolButton::clicked, this, [this, e, changed] {
                const QString f = QFileDialog::getOpenFileName(this, tr("Choose an Image"), e->text(),
                                                               tr("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.svg);;All Files (*)"));
                if (f.isEmpty())
                    return;
                e->setText(QDir::toNativeSeparators(f));
                changed(e->text());
            });
        }
        w = box;
        break;
    }
    case Type::Choice: {
        const QList<Choice> choices = o.allChoices();
        if (o.radio) {
            auto *box = new QWidget(parent);
            bool horizontal = choices.size() <= 3;
            for (const Choice &c : choices)
                horizontal = horizontal && c.label.size() <= 14;
            QBoxLayout *l = horizontal ? static_cast<QBoxLayout *>(new QHBoxLayout(box))
                                       : static_cast<QBoxLayout *>(new QVBoxLayout(box));
            l->setContentsMargins(0, 0, 0, 0);
            auto *group = new QButtonGroup(box);
            for (const Choice &c : choices) {
                auto *r = new QRadioButton(c.label, box);
                r->setObjectName(id + QLatin1Char('.') + c.value.toString());
                r->setProperty("pnqtValue", c.value);
                r->setToolTip(tip);
                group->addButton(r);
                l->addWidget(r);
            }
            if (horizontal)
                l->addStretch();
            connect(group, &QButtonGroup::buttonToggled, this, [changed](QAbstractButton *b, bool on) {
                if (on)
                    changed(b->property("pnqtValue"));
            });
            w = box;
            if (!o.label.isEmpty())
                *label = new QLabel(o.label, parent);
        } else {
            auto *combo = new QComboBox(parent);
            for (const Choice &c : choices)
                combo->addItem(c.label, c.value);
            connect(combo, &QComboBox::activated, this, [changed, combo](int i) { changed(combo->itemData(i)); });
            w = combo;
            *label = new QLabel(o.label, parent);
        }
        break;
    }
    }
    w->setObjectName(id);
    w->setToolTip(tip);
    return w;
}

void PreferencesDialog::updateControl(const QString &id)
{
    QWidget *w = m_controls.value(id);
    const Option *o = Registry::instance().option(id);
    if (!w || !o)
        return;
    const QVariant v = Registry::instance().value(id);
    const bool old = m_updating;
    m_updating = true;
    if (auto *c = qobject_cast<QCheckBox *>(w)) {
        c->setChecked(v.toBool());
    } else if (auto *s = qobject_cast<QSpinBox *>(w)) {
        s->setValue(v.toInt());
    } else if (auto *e = qobject_cast<QLineEdit *>(w)) {
        e->setText(v.toString());
    } else if (auto *combo = qobject_cast<QComboBox *>(w)) {
        combo->setCurrentIndex(combo->findData(v));
    } else if (auto *sb = w->findChild<QSpinBox *>()) {   // number with a unit label
        sb->setValue(v.toInt());
    } else if (auto *le = w->findChild<QLineEdit *>()) {   // text with a picker
        le->setText(v.toString());
    } else {
        for (QRadioButton *r : w->findChildren<QRadioButton *>())
            r->setChecked(r->property("pnqtValue") == v);
    }
    m_updating = old;
}

QString PreferencesDialog::disabledReason(const Option *o, int depth) const
{
    QString reason = o->unavailable;
    if (reason.isEmpty() && !o->enabledBy.isEmpty()) {
        const int eq = int(o->enabledBy.indexOf(QLatin1Char('=')));
        if (eq > 0) {
            // "id=value|value": enabled while that choice has one of the values.
            const QString byId = o->enabledBy.left(eq);
            const QStringList values = o->enabledBy.mid(eq + 1).split(QLatin1Char('|'));
            if (!values.contains(Registry::instance().text(byId))) {
                const Option *by = Registry::instance().option(byId);
                QStringList labels;
                for (const Choice &c : by ? by->allChoices() : QList<Choice>())
                    if (values.contains(c.value.toString()))
                        labels << c.label.section(QLatin1Char(':'), 0, 0).remove(QLatin1Char('&')).trimmed();   // "Full control: also ..." -> "Full control"
                reason = tr("Used when \"%1\" is %2").arg(by ? by->plainLabel() : byId,
                                                           labels.isEmpty() ? values.join(QLatin1Char('/')) : labels.join(tr(" or ")));
            }
        } else if (!Registry::instance().flag(o->enabledBy)) {
            const Option *by = Registry::instance().option(o->enabledBy);
            reason = tr("Turn on \"%1\" first").arg(by ? by->plainLabel() : o->enabledBy);
        }
        // The option it depends on may itself be off (chains such as
        // "Enable Autocomplete" > "Autocomplete After" > characters).
        if (reason.isEmpty() && depth < 8) {
            const QString byId = o->enabledBy.section(QLatin1Char('='), 0, 0);
            if (const Option *by = Registry::instance().option(byId))
                reason = disabledReason(by, depth + 1);
        }
    }
    return reason;
}

void PreferencesDialog::updateEnabled()
{
    for (auto it = m_controls.cbegin(); it != m_controls.cend(); ++it) {
        QWidget *w = it.value();
        const Option *o = Registry::instance().option(it.key());
        if (!w || !o)
            continue;
        const QString reason = disabledReason(o);
        w->setEnabled(reason.isEmpty());
        const QString tip = reason.isEmpty() ? o->help : reason;
        w->setToolTip(tip);
        for (QRadioButton *r : w->findChildren<QRadioButton *>())
            r->setToolTip(tip);
        if (auto *label = w->parentWidget()->findChild<QLabel *>(o->id + QStringLiteral(".label"))) {
            label->setEnabled(reason.isEmpty());
            label->setToolTip(tip);
        }
    }
    // Copy arrows: only while both colours can be changed; else why not.
    for (QToolButton *b : std::as_const(m_twinArrows)) {
        const Option *from = Registry::instance().option(b->property("pnqtFrom").toString());
        const Option *to = Registry::instance().option(b->property("pnqtTo").toString());
        const QString reason = from && to ? (disabledReason(to).isEmpty() ? disabledReason(from) : disabledReason(to))
                                          : QString();
        b->setEnabled(reason.isEmpty());
        b->setToolTip(reason.isEmpty() ? b->property("pnqtTip").toString() : reason);
    }
}

QWidget *PreferencesDialog::control(const QString &optionId)
{
    if (const Option *o = Registry::instance().option(optionId))
        pageWidget(o->page);
    return m_controls.value(optionId);
}

bool PreferencesDialog::showOption(const QString &optionId)
{
    const Option *o = Registry::instance().option(optionId);
    if (!o)
        return false;
    showPage(o->page);
    QWidget *w = control(optionId);
    if (!w)
        return false;
    if (auto *scroll = qobject_cast<QScrollArea *>(m_pages.value(o->page)))
        scroll->ensureWidgetVisible(w);
    w->setFocus();
    if (!isVisible())
        m_pendingFocus = w;
    return true;
}

void PreferencesDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    if (m_pendingFocus)
        QTimer::singleShot(0, this, [this] {
            if (!m_pendingFocus)
                return;
            QWidget *w = m_pendingFocus;
            if (auto *r = w->findChild<QRadioButton *>(); r && !w->findChildren<QRadioButton *>().isEmpty()) {
                for (QRadioButton *b : w->findChildren<QRadioButton *>())
                    if (b->isChecked())
                        r = b;
                w = r;   // a radio group: its checked button
            }
            w->setFocus();
            m_pendingFocus = nullptr;
        });
}

void PreferencesDialog::remember(const QString &id)
{
    if (m_original.contains(id))
        return;
    const Option *o = Registry::instance().option(id);
    if (!o)
        return;
    m_original.insert(id, Settings::ini().contains(o->key) ? Registry::instance().value(id) : QVariant());
}

void PreferencesDialog::resetPage()
{
    const QString page = currentPage();
    for (const Option *o : Registry::instance().pageOptions(page)) {
        if (!o->unavailable.isEmpty())
            continue;
        remember(o->id);
        Registry::instance().reset(o->id);
        updateControl(o->id);
    }
    updateEnabled();
}

void PreferencesDialog::resetAll()
{
    for (const Option &o : Registry::instance().options()) {
        if (!o.unavailable.isEmpty())
            continue;
        remember(o.id);
        Registry::instance().reset(o.id);
        updateControl(o.id);
    }
    updateEnabled();
}

void PreferencesDialog::done(int result)
{
    if (result == QDialog::Rejected) {
        // Cancel: the values from before the dialog.
        for (auto it = m_original.cbegin(); it != m_original.cend(); ++it) {
            if (it.value().isValid())
                Registry::instance().setValue(it.key(), it.value());
            else
                Registry::instance().reset(it.key());
        }
        // Pages that are not option lists and store at once undo themselves.
        for (const QString &id : std::as_const(m_customCreated))
            if (const CustomPage page = customPages().value(id); page.cancel)
                page.cancel();
    }
    m_customCreated.clear();
    m_original.clear();
    QDialog::done(result);
}

// ------------------------------------------------------------ search

QList<SearchEntry> PreferencesDialog::allEntries() const
{
    QList<SearchEntry> list;
    for (const Page &p : Registry::instance().pages()) {
        // The page itself (its title and keywords), then its options.
        list << SearchEntry{p.id, QString(), p.title, p.title + QLatin1Char(' ') + p.keywords.join(QLatin1Char(' '))};
        for (const Option *o : Registry::instance().pageOptions(p.id))
            list << SearchEntry{p.id, o->id, titleOf(*o), searchText(*o)};
        const CustomPage custom = customPages().value(p.id);
        if (custom.entries)
            for (SearchEntry e : custom.entries()) {
                e.page = p.id;
                list << e;
            }
    }
    return list;
}

void PreferencesDialog::setSearchText(const QString &text)
{
    m_search->setText(text);   // search() runs from textChanged
}

void PreferencesDialog::search()
{
    const QStringList words = m_search->text().simplified().toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    m_results.clear();
    m_current = -1;
    QHash<QString, int> hits;
    if (!words.isEmpty()) {
        // Words that look like shortcuts ("ctrl+d") must match whole, so they
        // do not find "Ctrl+drag".
        QList<QRegularExpression> keys;
        for (const QString &w : words)
            keys << (w.size() > 2 && w.contains(QLatin1Char('+'))
                         ? QRegularExpression(QStringLiteral("(^|[\\s,(])") + QRegularExpression::escape(w)
                                              + QStringLiteral("($|[\\s,)])"))
                         : QRegularExpression());
        for (const SearchEntry &e : allEntries()) {
            const QString text = e.text.toLower();
            bool all = true;
            for (int i = 0; i < words.size() && all; ++i)
                all = keys[i].pattern().isEmpty() ? text.contains(words[i]) : keys[i].match(text).hasMatch();
            if (!all)
                continue;
            // A page title hit counts only when nothing on the page matches.
            m_results << e;
        }
        // Drop page-title entries for pages that also have real hits.
        QSet<QString> withItems;
        for (const SearchEntry &e : std::as_const(m_results))
            if (!e.target.isEmpty())
                withItems.insert(e.page);
        m_results.erase(std::remove_if(m_results.begin(), m_results.end(),
                                       [&](const SearchEntry &e) { return e.target.isEmpty() && withItems.contains(e.page); }),
                        m_results.end());
        for (const SearchEntry &e : std::as_const(m_results))
            ++hits[e.page];
    }

    // Tree: hide pages without hits (parents stay for their children), show counts.
    std::function<bool(QTreeWidgetItem *)> filter = [&](QTreeWidgetItem *item) {
        bool childVisible = false;
        for (int i = 0; i < item->childCount(); ++i)
            childVisible = filter(item->child(i)) || childVisible;
        const QString id = item->data(0, kPageRole).toString();
        const int n = hits.value(id);
        const QString title = item->data(0, kTitleRole).toString();
        item->setText(0, words.isEmpty() || n == 0 ? title : QStringLiteral("%1 (%2)").arg(title).arg(n));
        const bool visible = words.isEmpty() || n > 0 || childVisible;
        item->setHidden(!visible);
        QFont f = item->font(0);
        f.setBold(!words.isEmpty() && n > 0);
        item->setFont(0, f);
        return visible;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        filter(m_tree->topLevelItem(i));

    m_resultLabel->setVisible(!words.isEmpty());
    if (m_results.isEmpty()) {
        m_resultLabel->setText(words.isEmpty() ? QString() : tr("No matches"));
        highlight();
        return;
    }
    // Stay on the current page if it has hits, else go to the first hit.
    int first = 0;
    for (int i = 0; i < m_results.size(); ++i)
        if (m_results[i].page == currentPage()) {
            first = i;
            break;
        }
    showResult(first, false);
}

void PreferencesDialog::highlight()
{
    const QString page = currentPage();
    QWidget *pageWidget = m_pages.value(page);
    QSet<QString> targets;
    for (const SearchEntry &e : std::as_const(m_results))
        if (e.page == page && !e.target.isEmpty())
            targets.insert(e.target);
    for (QWidget *w : m_stack->findChildren<QWidget *>()) {
        if (!w->property("pnqtHit").toBool() && !targets.contains(w->objectName()))
            continue;
        const bool onPage = pageWidget && pageWidget->isAncestorOf(w);
        setHit(w, onPage && targets.contains(w->objectName()));
    }
}

void PreferencesDialog::showResult(int index, bool focus)
{
    if (index < 0 || index >= m_results.size())
        return;
    m_current = index;
    const SearchEntry e = m_results[index];
    showPage(e.page);
    m_resultLabel->setText(tr("%1 of %2: %3").arg(index + 1).arg(m_results.size()).arg(e.title)
                           + (focus ? QString() : tr("\n(Enter: go there, Up/Down: other results)")));
    QWidget *page = m_pages.value(e.page);
    if (e.target.isEmpty() || !page)
        return;
    const CustomPage custom = customPages().value(e.page);
    if (custom.reveal)
        custom.reveal(qobject_cast<QScrollArea *>(page)->widget(), e.target);
    QWidget *w = page->findChild<QWidget *>(e.target);
    if (!w)
        return;
    if (auto *scroll = qobject_cast<QScrollArea *>(page))
        scroll->ensureWidgetVisible(w);
    if (focus)
        w->setFocus();
}

void PreferencesDialog::nextResult(int step)
{
    if (m_results.isEmpty())
        return;
    const int n = int(m_results.size());
    showResult(((m_current < 0 ? 0 : m_current + step) % n + n) % n, false);
}

void PreferencesDialog::jumpToResult()
{
    if (m_current >= 0)
        showResult(m_current, true);
}

bool PreferencesDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        switch (ke->key()) {
        case Qt::Key_Down:
            nextResult(1);
            return true;
        case Qt::Key_Up:
            nextResult(-1);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            jumpToResult();
            return true;   // not the OK button
        case Qt::Key_Escape:
            if (!m_search->text().isEmpty()) {
                m_search->clear();
                return true;
            }
            break;
        default:
            break;
        }
    }
    return QDialog::eventFilter(watched, event);
}

} // namespace Prefs
