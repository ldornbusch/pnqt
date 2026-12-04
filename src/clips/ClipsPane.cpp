#include "clips/ClipsPane.h"
#include "prefs/Registry.h"

#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"

#include <QAction>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include "schemes/StyleApplier.h"
#include "schemes/ThemeManager.h"
#include <ScintillaEditBase.h>
#include <QPushButton>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

using TextClips::Clip;
using TextClips::Library;
using TextClips::Set;

namespace {
constexpr int kSetRole = Qt::UserRole;        // set file name
constexpr int kClipRole = Qt::UserRole + 1;   // clip index, -1 for a set row

QString preview(const QString &text)
{
    QString t = text.left(400);
    if (text.size() > 400)
        t += QStringLiteral("…");
    return t.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}
} // namespace

// ------------------------------------------------------------ editor dialog

ClipEditorDialog::ClipEditorDialog(const Clip &clip, const QString &scheme, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Text Clip Editor"));
    setObjectName(QStringLiteral("dialog.textClip"));
    m_shortcut = new QLineEdit(clip.shortcut);
    m_shortcut->setObjectName(QStringLiteral("clip.shortcut"));
    m_shortcut->setToolTip(tr("Type this word and press Tab (or Ctrl+Alt+Space) to insert the clip"));
    m_hint = new QLineEdit(clip.name);
    m_hint->setObjectName(QStringLiteral("clip.hint"));
    m_hint->setToolTip(tr("The name shown in the Text Clips pane and the clip list"));
    m_text = new ScintillaEditBase(this);
    m_text->setObjectName(QStringLiteral("clip.text"));
    m_text->send(SCI_SETCODEPAGE, SC_CP_UTF8);
    const SchemeRegistry &reg = SchemeRegistry::instance();
    const Scheme *s = reg.scheme(scheme);
    if (const Theme *theme = ThemeManager::instance().currentTheme())
        StyleApplier::apply(m_text, s ? *s : *reg.plainText(), *theme);
    for (int m = 0; m < int(m_text->send(SCI_GETMARGINS)); ++m)
        m_text->send(SCI_SETMARGINWIDTHN, m, 0);
    m_text->send(SCI_SETMARGINLEFT, 0, 4);
    const QByteArray utf8 = clip.text.toUtf8();
    m_text->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(utf8.constData()));
    m_text->send(SCI_EMPTYUNDOBUFFER);
    auto *help = new QLabel(tr("$1, ${1:default}: fields (Tab moves on; repeating a number mirrors it) · "
                               "$0: caret at the end · ${PN_FileName}, ${PN_SelectedText}, ${PN_Date}…: "
                               "variables · \\$: a dollar sign"));
    help->setWordWrap(true);
    help->setEnabled(false);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *form = new QFormLayout;
    form->addRow(tr("&Shortcut:"), m_shortcut);
    form->addRow(tr("&Hint:"), m_hint);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_text, 1);
    layout->addWidget(help);
    layout->addWidget(buttons);
    connect(m_shortcut, &QLineEdit::textChanged, this, &ClipEditorDialog::validate);
    connect(m_hint, &QLineEdit::textChanged, this, &ClipEditorDialog::validate);
    validate();
    resize(560, 380);
}

void ClipEditorDialog::validate()
{
    const bool spaces = m_shortcut->text().contains(QLatin1Char(' '));
    const bool ok = !m_hint->text().trimmed().isEmpty() && !spaces;
    m_ok->setEnabled(ok);
    m_ok->setToolTip(ok ? QString()
                        : spaces ? tr("The shortcut must be a single word")
                                 : tr("Give the clip a hint (its name)"));
}

Clip ClipEditorDialog::clip() const
{
    const sptr_t n = m_text->send(SCI_GETLENGTH);
    QByteArray text(int(n) + 1, '\0');
    m_text->send(SCI_GETTEXT, n + 1, reinterpret_cast<sptr_t>(text.data()));
    text.truncate(int(n));
    return {m_hint->text().trimmed(), m_shortcut->text().trimmed(), QString::fromUtf8(text)};
}

// ------------------------------------------------------------ pane

ClipsPane::ClipsPane(QWidget *parent) : QDockWidget(tr("Text Clips"), parent)
{
    setObjectName(QStringLiteral("dock.textClips"));
    auto *body = new QWidget;
    m_scheme = new QComboBox;
    m_scheme->setObjectName(QStringLiteral("clips.scheme"));
    m_scheme->setToolTip(tr("The scheme whose clips are shown (follows the active window)"));
    std::vector<const Scheme *> schemes = SchemeRegistry::instance().schemes();
    std::sort(schemes.begin(), schemes.end(), [](auto *a, auto *b) { return a->title.localeAwareCompare(b->title) < 0; });
    for (const Scheme *s : schemes)
        m_scheme->addItem(s->title, s->name);
    // Clip folders without a scheme of that name are still reachable.
    for (const QString &name : Library::instance().schemes())
        if (m_scheme->findData(name) < 0)
            m_scheme->addItem(name, name);

    auto *bar = new QToolBar;
    bar->setObjectName(QStringLiteral("clips.toolbar"));
    bar->setIconSize(QSize(16, 16));
    auto icon = [](const char *name, QStyle::StandardPixmap fallback, QWidget *w) {
        return QIcon::fromTheme(QString::fromLatin1(name), w->style()->standardIcon(fallback));
    };
    m_add = bar->addAction(icon("list-add", QStyle::SP_FileIcon, this), tr("Add Clip"), this, &ClipsPane::addClip);
    m_edit = bar->addAction(icon("document-edit", QStyle::SP_FileDialogDetailedView, this), tr("Edit Clip"), this,
                            &ClipsPane::editClip);
    m_remove = bar->addAction(icon("list-remove", QStyle::SP_TrashIcon, this), tr("Remove Clip"), this,
                              &ClipsPane::removeClip);
    bar->addSeparator();
    m_addSet = bar->addAction(icon("folder-new", QStyle::SP_FileDialogNewFolder, this), tr("Add Clip Set"), this,
                              &ClipsPane::addClipSet);
    m_removeSet = bar->addAction(icon("edit-delete", QStyle::SP_DialogDiscardButton, this), tr("Remove Clip Set"),
                                 this, &ClipsPane::removeClipSet);
    m_add->setObjectName(QStringLiteral("clips.add"));
    m_edit->setObjectName(QStringLiteral("clips.edit"));
    m_remove->setObjectName(QStringLiteral("clips.remove"));
    m_addSet->setObjectName(QStringLiteral("clips.addSet"));
    m_removeSet->setObjectName(QStringLiteral("clips.removeSet"));

    m_tree = new QTreeWidget;
    m_tree->setObjectName(QStringLiteral("clips.tree"));
    m_tree->setHeaderLabels({tr("Hint"), tr("Shortcut")});
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) {
        int index = -1;
        if (Set *set = setOf(item, &index); set && index >= 0)
            emit clipActivated(set->clips.at(index));
    });
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &ClipsPane::updateActions);
    connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTreeWidgetItem *item = m_tree->itemAt(pos);
        if (!item)
            return;
        m_tree->setCurrentItem(item);
        int index = -1;
        setOf(item, &index);
        QMenu menu;
        if (index >= 0) {
            menu.addAction(tr("&Edit"), this, &ClipsPane::editClip);
            menu.addAction(tr("&Remove"), this, &ClipsPane::removeClip);
        } else {
            menu.addAction(m_add);
            menu.addAction(m_removeSet);
        }
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
    });
    connect(m_scheme, &QComboBox::currentIndexChanged, this, &ClipsPane::fill);
    connect(&Library::instance(), &Library::changed, this, &ClipsPane::fill);

    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->setSpacing(2);
    auto *top = new QHBoxLayout;
    top->addWidget(m_scheme, 1);
    layout->addLayout(top);
    layout->addWidget(m_tree, 1);
    // PN has the buttons below the list (Classic or Modern); PN-Qt beside the combo.
    auto placeBar = [top, layout, bar] {
        const bool bottom = Prefs::flag(QStringLiteral("classic.clipsToolbarBottom"));
        top->removeWidget(bar);
        layout->removeWidget(bar);
        if (bottom)
            layout->addWidget(bar);
        else
            top->addWidget(bar);
    };
    placeBar();
    connect(&Prefs::Registry::instance(), &Prefs::Registry::changed, this, [placeBar](const QString &id) {
        if (id == QLatin1String("classic.clipsToolbarBottom"))
            placeBar();
    });
    setWidget(body);
    fill();
}

QString ClipsPane::scheme() const
{
    return m_scheme->currentData().toString();
}

void ClipsPane::setScheme(const QString &scheme)
{
    const int i = m_scheme->findData(scheme);
    if (i >= 0)
        m_scheme->setCurrentIndex(i);
}

void ClipsPane::fill()
{
    // Keep the selection across a refill.
    QString selSet;
    int selClip = -2;
    if (QTreeWidgetItem *cur = m_tree->currentItem()) {
        selSet = cur->data(0, kSetRole).toString();
        selClip = cur->data(0, kClipRole).toInt();
    }
    m_tree->clear();
    const QList<Set *> sets = Library::instance().sets(scheme());
    for (Set *set : sets) {
        QTreeWidgetItem *parent = nullptr;
        if (!set->name.isEmpty() || sets.size() > 1) {
            parent = new QTreeWidgetItem(m_tree, {set->name.isEmpty() ? set->fileName : set->name});
            parent->setData(0, kSetRole, set->fileName);
            parent->setData(0, kClipRole, -1);
            parent->setToolTip(0, set->builtin ? tr("Clip set %1 (built in)").arg(set->fileName)
                                               : tr("Clip set %1").arg(set->fileName));
            QFont f = parent->font(0);
            f.setBold(true);
            parent->setFont(0, f);
        }
        for (int i = 0; i < set->clips.size(); ++i) {
            const Clip &c = set->clips.at(i);
            auto *item = parent ? new QTreeWidgetItem(parent, {c.name, c.shortcut})
                                : new QTreeWidgetItem(m_tree, {c.name, c.shortcut});
            item->setData(0, kSetRole, set->fileName);
            item->setData(0, kClipRole, i);
            const QString tip = (c.shortcut.isEmpty() ? QString()
                                                      : tr("<b>%1</b> + Tab<br>").arg(c.shortcut.toHtmlEscaped()))
                                + QStringLiteral("<pre>") + preview(c.text) + QStringLiteral("</pre>");
            item->setToolTip(0, tip);
            item->setToolTip(1, tip);
        }
    }
    m_tree->expandAll();
    if (!selSet.isEmpty())
        select(selSet, selClip);
    updateActions();
}

void ClipsPane::select(const QString &setFile, int clip)
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, kSetRole).toString() == setFile && (*it)->data(0, kClipRole).toInt() == clip) {
            m_tree->setCurrentItem(*it);
            return;
        }
}

Set *ClipsPane::setOf(QTreeWidgetItem *item, int *clip) const
{
    if (clip)
        *clip = -1;
    if (!item)
        return nullptr;
    const QString file = item->data(0, kSetRole).toString();
    for (Set *s : Library::instance().sets(scheme()))
        if (s->fileName == file) {
            const int i = item->data(0, kClipRole).toInt();
            if (clip)
                *clip = i >= 0 && i < s->clips.size() ? i : -1;
            return s;
        }
    return nullptr;
}

Set *ClipsPane::targetSet()
{
    if (Set *s = setOf(m_tree->currentItem()))
        return s;
    const QList<Set *> sets = Library::instance().sets(scheme());
    return sets.isEmpty() ? nullptr : sets.first();
}

void ClipsPane::updateActions()
{
    int clip = -1;
    Set *set = setOf(m_tree->currentItem(), &clip);
    const bool onClip = clip >= 0;
    m_edit->setEnabled(onClip);
    m_remove->setEnabled(onClip);
    m_removeSet->setEnabled(set && !set->builtin);
    auto tip = [](QAction *a, const QString &what, const QString &why) {
        a->setToolTip(a->isEnabled() ? what : what + QLatin1Char('\n') + why);
    };
    tip(m_add, tr("Add Clip: a new clip in the selected set (one is created if the scheme has none)"), QString());
    tip(m_edit, tr("Edit Clip"), tr("Select a clip first"));
    tip(m_remove, tr("Remove Clip"), tr("Select a clip first"));
    tip(m_addSet, tr("Add Clip Set: a new, named group of clips for this scheme"), QString());
    tip(m_removeSet, tr("Remove Clip Set"),
        !set ? tr("Select a clip set first")
             : tr("Built-in clip sets cannot be removed (edited copies can; the built-in set comes back)"));
}

void ClipsPane::fail(const QString &error)
{
    QMessageBox::warning(this, tr("Text Clips"), tr("The clips could not be saved: %1").arg(error));
}

void ClipsPane::addClip()
{
    Set *set = targetSet();
    QString error;
    if (!set) {
        set = Library::instance().addSet(scheme(), QString(), &error);
        if (!set)
            return fail(error);
    }
    const QString file = set->fileName;
    ClipEditorDialog dlg(Clip{}, scheme(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    // Look the set up again: the dialog may have outlived a reload.
    for (Set *s : Library::instance().sets(scheme()))
        if (s->fileName == file) {
            s->clips.append(dlg.clip());
            const int index = int(s->clips.size()) - 1;
            if (!Library::instance().save(s, &error))
                return fail(error);
            select(file, index);
            return;
        }
}

void ClipsPane::editClip()
{
    int index = -1;
    Set *set = setOf(m_tree->currentItem(), &index);
    if (!set || index < 0)
        return;
    const QString file = set->fileName;
    ClipEditorDialog dlg(set->clips.at(index), scheme(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    for (Set *s : Library::instance().sets(scheme()))
        if (s->fileName == file && index < s->clips.size()) {
            s->clips[index] = dlg.clip();
            QString error;
            if (!Library::instance().save(s, &error))
                fail(error);
            return;
        }
}

void ClipsPane::removeClip()
{
    int index = -1;
    Set *set = setOf(m_tree->currentItem(), &index);
    if (!set || index < 0)
        return;
    if (QMessageBox::question(this, tr("Text Clips"), tr("Remove the clip \"%1\"?").arg(set->clips.at(index).name))
        != QMessageBox::Yes)
        return;
    set->clips.removeAt(index);
    QString error;
    if (!Library::instance().save(set, &error))
        fail(error);
}

void ClipsPane::addClipSet()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New Clip Set"), tr("Type the name of the new Clip set..."),
                                               QLineEdit::Normal, QString(), &ok)
                             .trimmed();
    if (!ok || name.isEmpty())
        return;
    QString error;
    Set *set = Library::instance().addSet(scheme(), name, &error);
    if (!set)
        return fail(error);
    select(set->fileName, -1);
}

void ClipsPane::removeClipSet()
{
    Set *set = setOf(m_tree->currentItem());
    if (!set || set->builtin)
        return;
    if (QMessageBox::question(this, tr("Text Clips"),
                              tr("Remove the clip set \"%1\" and all its clips?")
                                  .arg(set->name.isEmpty() ? set->fileName : set->name))
        != QMessageBox::Yes)
        return;
    QString error;
    if (!Library::instance().removeSet(set, &error))
        QMessageBox::warning(this, tr("Text Clips"), error);
}
