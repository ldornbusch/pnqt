#include "projects/ProjectsPane.h"

#include "help/HelpContext.h"

#include "settings/Settings.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QTimer>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QTreeWidget>
#include <QTabBar>
#include <QListWidget>
#include <QMenu>
#include <QTabWidget>
#include <QSpinBox>
#include <QGroupBox>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QSet>
#include <QStyle>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

using namespace Projects;

namespace {
constexpr int kNodeRole = Qt::UserRole;
constexpr int kKeyRole = Qt::UserRole + 1;   // the node's key: read without touching the node
// QTreeWidget's own drag data: an internal move.
constexpr char kInternalMime[] = "application/x-qabstractitemmodeldatalist";
const QString kDefaultExcludeFolders = QStringLiteral("CVS;.svn;.hg;.git");

bool isDirectory(const Node *n)
{
    return n->kind == Node::MagicFolderNode || (n->generated && n->kind == Node::FolderNode);
}
} // namespace

// ------------------------------------------------------------ dialogs

NewProjectDialog::NewProjectDialog(const QString &folder, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("New Project..."));
    setObjectName(QStringLiteral("dialog.newProject"));
    m_name = new QLineEdit;
    m_name->setObjectName(QStringLiteral("newProject.name"));
    m_folder = new QComboBox;
    m_folder->setObjectName(QStringLiteral("newProject.folder"));
    m_folder->setEditable(true);
    m_folder->setEditText(QDir::toNativeSeparators(folder));
    m_folder->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *browse = new QToolButton;
    browse->setText(QStringLiteral("..."));
    browse->setToolTip(tr("Choose the folder for the project file"));
    connect(browse, &QToolButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Project Folder"), m_folder->currentText());
        if (!dir.isEmpty())
            m_folder->setEditText(QDir::toNativeSeparators(dir));
    });
    m_magic = new QCheckBox(tr("Show the folder's files (as a &Magic Folder)"));
    m_magic->setObjectName(QStringLiteral("newProject.magic"));
    m_magic->setChecked(true);
    m_magic->setToolTip(tr("The project starts with a Magic Folder that always shows the files in its folder"));
    // PN: the templates as big icons above the name.
    m_template = new QListWidget;
    m_template->setObjectName(QStringLiteral("newProject.template"));
    m_template->setViewMode(QListView::IconMode);
    m_template->setIconSize(QSize(32, 32));
    m_template->setGridSize(QSize(110, 70));
    m_template->setMovement(QListView::Static);
    m_template->setResizeMode(QListView::Adjust);
    m_template->setWordWrap(true);
    m_template->setMinimumHeight(150);
    const QIcon projectIcon = QIcon::fromTheme(QStringLiteral("folder-new"), style()->standardIcon(QStyle::SP_DirIcon));
    auto *empty = new QListWidgetItem(projectIcon, tr("Empty Project"), m_template);
    empty->setData(Qt::UserRole, QString());
    empty->setToolTip(tr("A project without template settings"));
    for (const ProjectTemplate &t : templates()) {
        auto *item = new QListWidgetItem(projectIcon, t.name, m_template);
        item->setData(Qt::UserRole, t.id);
        item->setToolTip(tr("Template %1").arg(t.id));
    }
    m_template->setCurrentRow(0);
    m_template->setToolTip(tr("Settings the project and its files get (Properties), for tools as $(ProjectProp:...). "
                              "Add your own .pnpt files to %1")
                               .arg(QDir::toNativeSeparators(Settings::configDir() + QStringLiteral("/projects"))));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *folderRow = new QHBoxLayout;
    folderRow->addWidget(m_folder, 1);
    folderRow->addWidget(browse);
    auto *form = new QFormLayout;
    form->addRow(tr("&Name:"), m_name);
    auto *folderLabel = new QLabel(tr("&Folder:"));
    folderLabel->setBuddy(m_folder);
    form->addRow(folderLabel, folderRow);
    form->addRow(QString(), m_magic);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_template, 1);
    layout->addLayout(form);
    layout->addWidget(buttons);
    connect(m_name, &QLineEdit::textChanged, this, &NewProjectDialog::validate);
    connect(m_folder, &QComboBox::editTextChanged, this, &NewProjectDialog::validate);
    validate();
    resize(460, sizeHint().height());
}

QString NewProjectDialog::name() const { return m_name->text().trimmed(); }
QString NewProjectDialog::templateId() const
{
    return m_template->currentItem() ? m_template->currentItem()->data(Qt::UserRole).toString() : QString();
}
QString NewProjectDialog::folder() const { return QDir::fromNativeSeparators(m_folder->currentText().trimmed()); }
QString NewProjectDialog::fileName() const { return QDir(folder()).absoluteFilePath(name() + QStringLiteral(".pnproj")); }
bool NewProjectDialog::magicFolder() const { return m_magic->isChecked(); }

void NewProjectDialog::validate()
{
    QString why;
    static const QString bad = QStringLiteral("/\\:*?\"<>|");
    if (name().isEmpty())
        why = tr("Type a name for the project");
    else if (std::any_of(name().begin(), name().end(), [](QChar c) { return bad.contains(c); }))
        why = tr("The name cannot contain any of %1").arg(bad);
    else if (folder().isEmpty())
        why = tr("Choose a folder");
    else if (QFileInfo::exists(fileName()))
        why = tr("%1 already exists: use File > Open Project(s) to open it").arg(QDir::toNativeSeparators(fileName()));
    m_ok->setEnabled(why.isEmpty());
    m_ok->setToolTip(why);
}

NodePropertiesDialog::NodePropertiesDialog(Node *node, QWidget *parent) : QDialog(parent), m_node(node)
{
    setObjectName(QStringLiteral("dialog.projectProperties"));
    setWindowTitle(tr("%1 Properties").arg(node->displayName()));
    auto *form = new QFormLayout;
    auto readOnly = [](const QString &text) {
        auto *l = new QLabel(text);
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->setWordWrap(true);
        return l;
    };
    const char *kinds[] = {QT_TR_NOOP("Project"), QT_TR_NOOP("Folder"), QT_TR_NOOP("Magic Folder"), QT_TR_NOOP("File")};
    form->addRow(tr("Type:"), readOnly(tr(kinds[node->kind])));
    if (node->kind == Node::FileNode || node->generated) {
        form->addRow(tr("Name:"), readOnly(node->displayName()));
    } else {
        m_name = new QLineEdit(node->name);
        m_name->setObjectName(QStringLiteral("props.name"));
        form->addRow(tr("&Name:"), m_name);
    }
    if (node->kind == Node::ProjectNode) {
        auto *p = static_cast<Project *>(node);
        form->addRow(tr("File:"), readOnly(QDir::toNativeSeparators(p->fileName)));
        if (p->missing)
            form->addRow(tr("Error:"), readOnly(p->loadError));
    } else if (node->kind != Node::FolderNode || node->generated) {
        form->addRow(tr("Path:"), readOnly(QDir::toNativeSeparators(node->path)));
    }
    if (node->kind == Node::FileNode && node->waitsForUser()) {
        form->addRow(tr("Size:"), readOnly(tr("(on a network computer: not looked at until you open it)")));
    } else if (node->kind == Node::FileNode) {
        const QFileInfo fi(node->path);
        form->addRow(tr("Size:"), readOnly(fi.exists() ? QLocale().formattedDataSize(fi.size()) : tr("(file not found)")));
        if (fi.exists())
            form->addRow(tr("Modified:"), readOnly(QLocale().toString(fi.lastModified(), QLocale::ShortFormat)));
    } else {
        form->addRow(tr("Files:"), readOnly(QString::number(allFiles(node).size())));
    }
    if (node->kind == Node::MagicFolderNode) {
        // PN's magic folder wizard, page 2.
        m_filter = new QLineEdit(node->filter);
        m_filter->setObjectName(QStringLiteral("props.filter"));
        m_filter->setPlaceholderText(tr("all files"));
        m_excludeFiles = new QLineEdit(node->excludeFiles);
        m_excludeFiles->setObjectName(QStringLiteral("props.excludeFiles"));
        m_excludeFolders = new QLineEdit(node->excludeFolders);
        m_excludeFolders->setObjectName(QStringLiteral("props.excludeFolders"));
        form->addRow(new QLabel(tr("Semicolon-separated lists, e.g. *.cpp;*.h")));
        form->addRow(tr("&Include files:"), m_filter);
        form->addRow(tr("&Exclude files:"), m_excludeFiles);
        form->addRow(tr("Exclude fol&ders:"), m_excludeFolders);
    }
    // Project templates (PN's project/file properties).
    Project *project = node->project();
    if (node->kind == Node::ProjectNode) {
        m_template = new QComboBox;
        m_template->setObjectName(QStringLiteral("props.template"));
        m_template->addItem(tr("(none)"), QString());
        for (const ProjectTemplate &t : templates())
            m_template->addItem(t.name, t.id);
        const int at = m_template->findData(project->typeId, Qt::UserRole, Qt::MatchFixedString);
        if (at >= 0) {
            m_template->setCurrentIndex(at);
        } else if (!project->typeId.isEmpty()) {
            m_template->addItem(tr("Unknown template %1").arg(project->typeId), project->typeId);
            m_template->setCurrentIndex(m_template->count() - 1);
        }
        m_template->setToolTip(tr("Which settings the project and its files have (tabs); "
                                  "templates are .pnpt files in %1")
                                   .arg(QDir::toNativeSeparators(Settings::configDir() + QStringLiteral("/projects"))));
        form->addRow(tr("&Template:"), m_template);
    } else if (node->kind == Node::FileNode && project && templateById(project->typeId) && node->generated) {
        form->addRow(tr("Settings:"), readOnly(tr("Files in a Magic Folder have no template settings: "
                                                   "add the file to the project to give it some")));
    }
    auto *general = new QWidget;
    general->setLayout(form);
    m_tabs = new QTabWidget;
    m_tabs->setObjectName(QStringLiteral("props.tabs"));
    m_tabs->addTab(general, tr("General"));
    if (m_template) {
        buildTemplateTabs(templateById(project->typeId));
        connect(m_template, &QComboBox::currentIndexChanged, this,
                [this] { buildTemplateTabs(templateById(m_template->currentData().toString())); });
    } else if (node->kind == Node::FileNode && !node->generated && project) {
        buildTemplateTabs(templateById(project->typeId));
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Help);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::helpRequested, this, [this] { Help::Context::showFor(this); });
    buttons->button(QDialogButtonBox::Help)->setToolTip(tr("Help for this dialog (F1)"));
    // PN: page tree on the left, the page on the right.
    m_tabs->tabBar()->hide();
    m_tabs->setDocumentMode(true);
    m_pages = new QTreeWidget;
    m_pages->setObjectName(QStringLiteral("props.pages"));
    m_pages->setHeaderHidden(true);
    m_pages->setMaximumWidth(170);
    connect(m_pages, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (!item)
            return;
        QTreeWidgetItem *top = item->parent() ? item->parent() : item;
        m_tabs->setCurrentIndex(m_pages->indexOfTopLevelItem(top));
        if (auto *box = item->data(0, Qt::UserRole).value<QWidget *>())
            box->setFocus();
    });
    syncPageTree();
    auto *body = new QHBoxLayout;
    body->addWidget(m_pages);
    body->addWidget(m_tabs, 1);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(body, 1);
    layout->addWidget(buttons);
    resize(620, qMax(360, sizeHint().height()));
}

void NodePropertiesDialog::syncPageTree()
{
    if (!m_pages)
        return;
    const QSignalBlocker block(m_pages);
    m_pages->clear();
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *top = new QTreeWidgetItem(m_pages, {m_tabs->tabText(i)});
        for (QGroupBox *box : m_tabs->widget(i)->findChildren<QGroupBox *>()) {
            auto *child = new QTreeWidgetItem(top, {box->title()});
            child->setData(0, Qt::UserRole, QVariant::fromValue(static_cast<QWidget *>(box)));
        }
    }
    m_pages->expandAll();
    m_pages->setCurrentItem(m_pages->topLevelItem(qMax(0, m_tabs->currentIndex())));
}

void NodePropertiesDialog::buildTemplateTabs(const ProjectTemplate *t)
{
    while (m_tabs->count() > 1) {
        QWidget *w = m_tabs->widget(1);
        m_tabs->removeTab(1);
        w->deleteLater();
    }
    m_fields.clear();
    m_ns.clear();
    if (!t) {
        syncPageTree();
        return;
    }
    m_ns = t->ns;
    const bool fileSet = m_node->kind != Node::ProjectNode;
    using Type = TemplateProperty::Type;
    for (const TemplateGroup &g : fileSet ? t->fileSet : t->projectSet) {
        auto *page = new QWidget;
        auto *v = new QVBoxLayout(page);
        for (const TemplateCategory &c : g.categories) {
            auto *box = new QGroupBox(c.description.isEmpty() ? c.name : c.description);
            auto *f = new QFormLayout(box);
            for (const TemplateProperty &p : c.properties) {
                bool found = false;
                const QString stored = userData(*m_node, t->ns, g.name, c.name, p.name, &found);
                const QString value = found ? stored : p.defaultValue;
                const QString label = p.description.isEmpty() ? p.name : p.description;
                const QString objectName = QStringLiteral("prop.%1.%2.%3").arg(g.name, c.name, p.name);
                const QString tip = tr("$(%1:%2.%3.%4)").arg(fileSet ? QStringLiteral("FileProp") : QStringLiteral("ProjectProp"),
                                                              g.name, c.name, p.name);
                QWidget *w = nullptr;
                switch (p.type) {
                case Type::Bool: {
                    auto *cb = new QCheckBox(label);
                    cb->setChecked(value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0);
                    w = cb;
                    break;
                }
                case Type::Int: {
                    auto *sb = new QSpinBox;
                    sb->setRange(-1000000000, 1000000000);
                    sb->setValue(value.toInt());
                    w = sb;
                    break;
                }
                case Type::Choice: {
                    auto *combo = new QComboBox;
                    for (const auto &[desc, val] : p.choices)
                        combo->addItem(desc, val);
                    combo->setCurrentIndex(std::max(0, combo->findData(value)));
                    w = combo;
                    break;
                }
                case Type::Text:
                case Type::File:
                case Type::Folder: {
                    auto *edit = new QLineEdit(value);
                    w = edit;
                    if (p.type != Type::Text) {
                        auto *row = new QWidget;
                        auto *h = new QHBoxLayout(row);
                        h->setContentsMargins(0, 0, 0, 0);
                        auto *browse = new QToolButton;
                        browse->setText(QStringLiteral("..."));
                        browse->setToolTip(p.type == Type::File ? tr("Choose a file") : tr("Choose a folder"));
                        const QString base = m_node->project() ? m_node->project()->baseDir() : QString();
                        const bool folder = p.type == Type::Folder;
                        connect(browse, &QToolButton::clicked, this, [this, edit, base, folder] {
                            const QString start = edit->text().isEmpty() ? base : QDir(base).absoluteFilePath(edit->text());
                            const QString chosen = folder ? QFileDialog::getExistingDirectory(this, tr("Choose a Folder"), start)
                                                          : QFileDialog::getOpenFileName(this, tr("Choose a File"), start);
                            if (!chosen.isEmpty())
                                edit->setText(QDir::toNativeSeparators(chosen));
                        });
                        h->addWidget(edit, 1);
                        h->addWidget(browse);
                        edit->setObjectName(objectName);
                        edit->setToolTip(tip);
                        f->addRow(label + QLatin1Char(':'), row);
                        m_fields.append({g.name, c.name, p.name, p.type, edit, QString()});
                        m_fields.last().initial = fieldValue(m_fields.last());
                        continue;
                    }
                    break;
                }
                }
                w->setObjectName(objectName);
                w->setToolTip(tip);
                if (p.type == Type::Bool)
                    f->addRow(w);
                else
                    f->addRow(label + QLatin1Char(':'), w);
                m_fields.append({g.name, c.name, p.name, p.type, w, QString()});
                m_fields.last().initial = fieldValue(m_fields.last());
            }
            v->addWidget(box);
        }
        v->addStretch(1);
        m_tabs->addTab(page, g.description.isEmpty() ? g.name : g.description);
    }
    syncPageTree();
}

QString NodePropertiesDialog::fieldValue(const Field &f)
{
    using Type = TemplateProperty::Type;
    switch (f.type) {
    case Type::Bool: return static_cast<QCheckBox *>(f.widget)->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
    case Type::Int: return QString::number(static_cast<QSpinBox *>(f.widget)->value());
    case Type::Choice: return static_cast<QComboBox *>(f.widget)->currentData().toString();
    default: return static_cast<QLineEdit *>(f.widget)->text();
    }
}

bool NodePropertiesDialog::apply(Node *node) const
{
    bool changed = false;
    auto set = [&changed](QString &field, QLineEdit *edit) {
        if (edit && edit->text().trimmed() != field) {
            field = edit->text().trimmed();
            changed = true;
        }
    };
    if (m_name && !m_name->text().trimmed().isEmpty())
        set(node->name, m_name);
    set(node->filter, m_filter);
    set(node->excludeFiles, m_excludeFiles);
    set(node->excludeFolders, m_excludeFolders);
    if (m_template && node->kind == Node::ProjectNode) {
        auto *p = static_cast<Project *>(node);
        const QString id = m_template->currentData().toString();
        if (id != p->typeId) {
            p->typeId = id;
            changed = true;
        }
    }
    // Template values: only what the user changed is stored (defaults stay
    // defaults, so a newer template's defaults apply).
    for (const Field &f : m_fields) {
        const QString v = fieldValue(f);
        if (v != f.initial) {
            setUserData(*node, m_ns, f.group, f.category, f.name, v);
            changed = true;
        }
    }
    return changed;
}

// ------------------------------------------------------------ tree

void ProjectTree::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls() || event->mimeData()->hasFormat(QLatin1String(kInternalMime)))
        event->acceptProposedAction();
    else
        QTreeWidget::dragEnterEvent(event);
}

void ProjectTree::dragMoveEvent(QDragMoveEvent *event)
{
    QTreeWidget::dragMoveEvent(event);   // auto scroll / expand
    if (dragHandler && dragHandler(event))
        event->acceptProposedAction();
    else
        event->ignore();
}

void ProjectTree::dropEvent(QDropEvent *event)
{
    if (dropHandler && dropHandler(event))
        event->acceptProposedAction();
    else
        event->ignore();
}

// ------------------------------------------------------------ pane

ProjectsPane::ProjectsPane(Workspace *workspace, QWidget *parent)
    : QDockWidget(tr("Projects"), parent), m_ws(workspace)
{
    setObjectName(QStringLiteral("dock.projects"));
    m_tree = new ProjectTree;
    m_tree->setObjectName(QStringLiteral("projects.tree"));
    m_tree->setHeaderHidden(true);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setEditTriggers(QAbstractItemView::EditKeyPressed);
    m_tree->setDragEnabled(true);
    m_tree->setAcceptDrops(true);
    m_tree->setDropIndicatorShown(true);
    m_tree->setDragDropMode(QAbstractItemView::DragDrop);
    m_tree->setUniformRowHeights(true);
    setWidget(m_tree);

    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) {
        Node *n = nodeOf(item);
        if (n && n->kind == Node::FileNode) {
            const QString path = n->path;
            reached(n);
            emit openFiles({path});
        }
    });
    connect(m_tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) {
        // Magic folders read their sub folders on first expand.
        Node *n = nodeOf(item);
        if (n && n->inMagicFolder() && n->isFolder() && !n->scanned) {
            // Expanded by hand: also a folder on a network computer is read now.
            if (!m_building)
                reached(n);
            scan(n);
            addChildren(item, n);
        }
    });
    connect(m_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int) {
        if (m_building)
            return;
        Node *n = nodeOf(item);
        const QString text = item->text(0).trimmed();
        QString current;
        if (n)
            current = n->displayName();
        else if (item == m_root && m_ws)
            current = m_ws->name;
        if (text == current || text.isEmpty()) {
            m_building = true;
            item->setText(0, current);
            m_building = false;
            return;
        }
        if (!n && m_ws) {   // the project group
            m_ws->name = text;
            m_ws->modified = true;
            m_ws->notifyChanged();
            return;
        }
        QString error;
        if (!renameNode(n, text, &error)) {
            m_building = true;
            item->setText(0, current);
            m_building = false;
            QMessageBox::warning(this, tr("Rename"), error);
        }
    });
    connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTreeWidgetItem *item = m_tree->itemAt(pos);
        if (item && !item->isSelected())
            m_tree->setCurrentItem(item);
        if (QMenu *menu = contextMenu(item, this)) {
            menu->exec(m_tree->viewport()->mapToGlobal(pos));
            menu->deleteLater();
        }
    });

    m_tree->dragHandler = [this](QDragMoveEvent *e) {
        Node *target = nodeOf(m_tree->itemAt(e->position().toPoint()));
        if (e->mimeData()->hasUrls() && !e->mimeData()->hasFormat(QLatin1String(kInternalMime)))
            return target != nullptr && !target->inMagicFolder();
        if (!target || target->inMagicFolder())
            return false;
        if (!target->isFolder())
            target = target->parent;
        for (Node *n : selectedNodes())
            if (n->kind == Node::ProjectNode || n->generated || n == target || n->project() != target->project())
                return false;
        return true;
    };
    m_tree->dropHandler = [this](QDropEvent *e) {
        Node *target = nodeOf(m_tree->itemAt(e->position().toPoint()));
        if (!target)
            return false;
        if (!target->isFolder())
            target = target->parent;
        if (e->mimeData()->hasFormat(QLatin1String(kInternalMime))) {
            bool any = false;
            for (Node *n : selectedNodes())
                any = moveNode(n, target) || any;
            return any;
        }
        QStringList files;
        for (const QUrl &u : e->mimeData()->urls())
            if (u.isLocalFile())
                files << u.toLocalFile();
        if (files.isEmpty() || target->inMagicFolder())
            return false;
        // Dropped folders become magic folders; files are added.
        QStringList plain;
        for (const QString &f : files) {
            if (QFileInfo(f).isDir())
                addMagicFolder(target, f);
            else
                plain << f;
        }
        addFiles(target, plain);
        return true;
    };
    m_tree->setDefaultDropAction(Qt::MoveAction);

    if (m_ws) {
        connect(m_ws, &Workspace::changed, this, &ProjectsPane::rebuild);
        connect(m_ws, &Workspace::activeProjectChanged, this, &ProjectsPane::rebuild);
    }
    rebuild();
}

Node *ProjectsPane::nodeOf(QTreeWidgetItem *item) const
{
    return item ? reinterpret_cast<Node *>(item->data(0, kNodeRole).value<quintptr>()) : nullptr;
}

QTreeWidgetItem *ProjectsPane::itemOf(const Node *node) const
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if (nodeOf(*it) == node)
            return *it;
    return nullptr;
}

QList<Node *> ProjectsPane::selectedNodes() const
{
    QList<Node *> out;
    for (QTreeWidgetItem *i : m_tree->selectedItems())
        if (Node *n = nodeOf(i))
            out << n;
    return out;
}

QIcon ProjectsPane::iconFor(const Node *n) const
{
    QStyle *s = style();
    switch (n->kind) {
    case Node::ProjectNode:
        return static_cast<const Project *>(n)->missing
                   ? s->standardIcon(QStyle::SP_MessageBoxWarning)
                   : QIcon::fromTheme(QStringLiteral("folder-development"), s->standardIcon(QStyle::SP_DirHomeIcon));
    case Node::MagicFolderNode:
        return QIcon::fromTheme(QStringLiteral("folder-remote"), s->standardIcon(QStyle::SP_DirLinkIcon));
    case Node::FolderNode:
        return s->standardIcon(QStyle::SP_DirIcon);
    case Node::FileNode:
        // Asking for the file's own icon looks at the file.
        return n->waitsForUser() ? m_icons.icon(QFileIconProvider::File) : m_icons.icon(QFileInfo(n->path));
    }
    return {};
}

void ProjectsPane::fillItem(QTreeWidgetItem *item, Node *n)
{
    QString text = n->displayName();
    QString tip;
    QFont f = m_tree->font();
    switch (n->kind) {
    case Node::ProjectNode: {
        auto *p = static_cast<Project *>(n);
        if (p->modified)
            text += QStringLiteral(" *");
        f.setBold(m_ws && m_ws->activeProject() == p);
        tip = QDir::toNativeSeparators(p->fileName);
        if (p->missing)
            tip += QLatin1Char('\n') + tr("Could not be loaded: %1").arg(p->loadError);
        else if (m_ws && m_ws->activeProject() == p)
            tip += QLatin1Char('\n') + tr("The active project (used by tools and \"Current Project Files\")");
        break;
    }
    case Node::MagicFolderNode:
        tip = tr("Magic Folder: always shows the files in %1").arg(QDir::toNativeSeparators(n->path));
        if (!n->filter.isEmpty())
            tip += QLatin1Char('\n') + tr("Files: %1").arg(n->filter);
        if (n->waitsForUser())
            tip += QLatin1Char('\n') + tr("On the network computer \"%1\": not read until you expand it").arg(n->netHost);
        break;
    case Node::FileNode:
        tip = QDir::toNativeSeparators(n->path);
        if (n->waitsForUser()) {
            tip += QLatin1Char('\n') + tr("On a network computer: not looked at until you open it");
        } else if (!QFileInfo::exists(n->path)) {
            tip += QLatin1Char('\n') + tr("The file does not exist");
            item->setForeground(0, m_tree->palette().brush(QPalette::Disabled, QPalette::Text));
        }
        break;
    case Node::FolderNode:
        tip = n->generated ? QDir::toNativeSeparators(n->path) : QString();
        break;
    }
    item->setText(0, text);
    item->setToolTip(0, tip);
    item->setFont(0, f);
    item->setIcon(0, iconFor(n));
    item->setData(0, kNodeRole, QVariant::fromValue(quintptr(n)));
    item->setData(0, kKeyRole, n->key());
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsDragEnabled;
    if (n->isFolder())
        flags |= Qt::ItemIsDropEnabled;
    if (n->kind == Node::ProjectNode && static_cast<Project *>(n)->missing)
        item->setForeground(0, m_tree->palette().brush(QPalette::Disabled, QPalette::Text));
    item->setFlags(flags);
}

QTreeWidgetItem *ProjectsPane::makeItem(Node *n)
{
    auto *item = new QTreeWidgetItem;
    fillItem(item, n);
    if (n->isFolder() && n->inMagicFolder() && !n->scanned)
        item->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
    else
        addChildren(item, n);
    return item;
}

void ProjectsPane::addChildren(QTreeWidgetItem *item, Node *n)
{
    const bool was = m_building;
    m_building = true;
    qDeleteAll(item->takeChildren());
    item->setChildIndicatorPolicy(QTreeWidgetItem::DontShowIndicatorWhenChildless);
    for (const auto &c : n->children)
        item->addChild(makeItem(c.get()));
    m_building = was;
}

void ProjectsPane::rebuild()
{
    m_building = true;
    // Keep expansion and selection by node key.
    QSet<QString> expanded;
    QSet<QString> known;
    QSet<QString> selected;
    QString current;
    bool rootExpanded = !m_root || m_root->isExpanded();
    // Old items may point at nodes that are gone already: only their keys are read.
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it) {
        const QString k = (*it)->data(0, kKeyRole).toString();
        if (k.isEmpty())
            continue;
        known << k;
        if ((*it)->isExpanded())
            expanded << k;
        if ((*it)->isSelected())
            selected << k;
        if (*it == m_tree->currentItem())
            current = k;
    }
    m_tree->clear();
    m_root = nullptr;
    if (m_ws && !m_ws->isEmpty()) {
        m_root = new QTreeWidgetItem(m_tree);
        m_root->setText(0, m_ws->name.isEmpty() ? tr("Project Group") : m_ws->name);
        m_root->setIcon(0, QIcon::fromTheme(QStringLiteral("folder-documents"), style()->standardIcon(QStyle::SP_DirOpenIcon)));
        m_root->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        m_root->setToolTip(0, m_ws->fileName.isEmpty() ? tr("Project group (not saved: File > Save Workspace As)")
                                                        : QDir::toNativeSeparators(m_ws->fileName));
        for (const auto &p : m_ws->projects())
            m_root->addChild(makeItem(p.get()));
        m_root->setExpanded(rootExpanded);
    }
    // Restore (new projects: expanded, like PN's default).
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it) {
        Node *n = nodeOf(*it);
        if (!n)
            continue;
        const QString k = n->key();
        // Projects that were not shown before start expanded.
        // What waits for the user stays closed: only their own click opens it.
        if ((expanded.contains(k) && !(n->inMagicFolder() && n->waitsForUser()))
            || (n->kind == Node::ProjectNode && !known.contains(k)))
            (*it)->setExpanded(true);
        if (selected.contains(k))
            (*it)->setSelected(true);
        if (k == current)
            m_tree->setCurrentItem(*it, 0, QItemSelectionModel::NoUpdate);
    }
    m_building = false;
}

// The user reached for a node: if it was waiting on a network computer,
// everything on that computer is shown as usual from now on. The tree is
// built again a moment later: this is called from its own signals.
void ProjectsPane::reached(Node *node)
{
    if (!userReached(node))
        return;
    QTimer::singleShot(0, this, [this] {
        if (m_ws)
            m_ws->notifyChanged();
        else
            rebuild();
    });
}

void ProjectsPane::changed(Node *node)
{
    if (Project *p = node ? node->project() : nullptr)
        p->modified = true;
    if (m_ws)
        m_ws->notifyChanged(node);
    else
        rebuild();
}

// ------------------------------------------------------------ commands

void ProjectsPane::openAll(Node *node)
{
    reached(node);
    emit openFiles(allFiles(node));
}

void ProjectsPane::addFiles(Node *folder, const QStringList &files)
{
    if (!folder || folder->inMagicFolder() || files.isEmpty())
        return;
    for (const QString &f : files) {
        const QString abs = QFileInfo(f).absoluteFilePath();
        // Not twice in the same folder.
        if (std::any_of(folder->children.begin(), folder->children.end(),
                        [&](const auto &c) { return c->kind == Node::FileNode && c->path == abs; }))
            continue;
        auto n = std::make_unique<Node>();
        n->kind = Node::FileNode;
        n->path = abs;
        folder->add(std::move(n));
    }
    changed(folder);
}

Node *ProjectsPane::addFolder(Node *parent, const QString &name)
{
    if (!parent || parent->inMagicFolder() || name.trimmed().isEmpty())
        return nullptr;
    auto n = std::make_unique<Node>();
    n->kind = Node::FolderNode;
    n->name = name.trimmed();
    Node *raw = parent->add(std::move(n));
    changed(parent);
    return raw;
}

Node *ProjectsPane::addMagicFolder(Node *parent, const QString &dir)
{
    if (!parent || parent->inMagicFolder() || dir.isEmpty())
        return nullptr;
    auto n = std::make_unique<Node>();
    n->kind = Node::MagicFolderNode;
    n->path = QDir::cleanPath(QFileInfo(dir).absoluteFilePath());
    n->name = QFileInfo(n->path).fileName();
    n->excludeFolders = kDefaultExcludeFolders;
    Node *raw = parent->add(std::move(n));
    changed(parent);
    return raw;
}

bool ProjectsPane::renameNode(Node *node, const QString &newName, QString *error)
{
    const QString name = newName.trimmed();
    if (name.isEmpty())
        return false;
    if (node->kind == Node::FileNode || (isDirectory(node) && node->generated)) {
        // Files (and folders inside magic folders) are renamed on disk.
        if (name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))) {
            *error = tr("A file name cannot contain a slash");
            return false;
        }
        const QString to = QFileInfo(node->path).absolutePath() + QLatin1Char('/') + name;
        if (QFileInfo::exists(to)) {
            *error = tr("%1 already exists").arg(QDir::toNativeSeparators(to));
            return false;
        }
        if (QFileInfo::exists(node->path) && !QDir().rename(node->path, to)) {
            *error = tr("%1 could not be renamed").arg(QDir::toNativeSeparators(node->path));
            return false;
        }
        const QString from = node->path;
        node->path = to;
        if (node->kind != Node::FileNode) {
            node->name = name;
            node->children.clear();   // their paths changed: read again
            node->scanned = false;
        }
        emit fileRenamed(from, to);
        if (node->generated) {   // nothing to save, just show it
            if (m_ws)
                m_ws->notifyChanged(node);
            return true;
        }
        changed(node);
        return true;
    }
    if (node->kind == Node::ProjectNode && static_cast<Project *>(node)->missing) {
        *error = tr("A project that could not be loaded cannot be renamed");
        return false;
    }
    node->name = name;
    changed(node);
    return true;
}

void ProjectsPane::removeNode(Node *node)
{
    if (!node || node->generated)
        return;
    if (node->kind == Node::ProjectNode) {
        if (m_ws)
            m_ws->removeProject(static_cast<Project *>(node));
        return;
    }
    Node *parent = node->parent;
    parent->take(node);   // destroyed here
    changed(parent);
}

bool ProjectsPane::deleteNode(Node *node, QString *error)
{
    if (!node->inMagicFolder() && node->kind != Node::FileNode) {
        *error = tr("Only files and magic-folder contents can be deleted");
        return false;
    }
    const QString path = node->path;
    if (QFileInfo::exists(path) && !QFile::moveToTrash(path)) {
        // No trash (e.g. some network drives): deleting for good was not
        // what the user agreed to, so ask again.
        QMessageBox box(QMessageBox::Warning, tr("Delete"),
                        tr("%1 cannot be moved to the trash.\n\nDelete it permanently?").arg(QDir::toNativeSeparators(path)),
                        QMessageBox::Yes | QMessageBox::No, this);
        box.setObjectName(QStringLiteral("dialog.deletePermanently"));
        box.setDefaultButton(QMessageBox::No);
        if (box.exec() != QMessageBox::Yes) {
            error->clear();   // cancelled: nothing to report
            return false;
        }
        // A link is removed itself, never what it points to.
        const QFileInfo info(path);
        const bool ok = info.isDir() && !info.isSymLink() && !info.isJunction() ? QDir(path).removeRecursively()
                                                                               : QFile::remove(path);
        if (!ok) {
            *error = tr("%1 could not be deleted").arg(QDir::toNativeSeparators(path));
            return false;
        }
    }
    emit fileDeleted(path);
    Node *parent = node->parent;
    if (node->kind == Node::MagicFolderNode || !node->generated) {
        parent->take(node);
        changed(parent);
    } else {
        parent->take(node);
        if (m_ws)
            m_ws->notifyChanged(parent);
    }
    return true;
}

void ProjectsPane::sortFolders(Node *folder)
{
    std::stable_sort(folder->children.begin(), folder->children.end(), [](const auto &a, const auto &b) {
        if (a->isFolder() != b->isFolder())
            return a->isFolder();
        return a->displayName().compare(b->displayName(), Qt::CaseInsensitive) < 0;
    });
    if (folder->generated || folder->kind == Node::MagicFolderNode) {
        if (m_ws)
            m_ws->notifyChanged(folder);
        return;
    }
    changed(folder);
}

bool ProjectsPane::moveNode(Node *node, Node *target)
{
    if (!node || !target || node->generated || node->kind == Node::ProjectNode || target->inMagicFolder()
        || !target->isFolder() || node->parent == target || node->project() != target->project())
        return false;
    for (Node *t = target; t; t = t->parent)   // not into itself
        if (t == node)
            return false;
    Node *from = node->parent;
    std::unique_ptr<Node> owned = from->take(node);
    target->add(std::move(owned));
    changed(target);
    return true;
}

// ------------------------------------------------------------ menus

void ProjectsPane::startRename(QTreeWidgetItem *item)
{
    if (item)
        m_tree->editItem(item, 0);
}

void ProjectsPane::showProperties(Node *node)
{
    NodePropertiesDialog dlg(node, this);
    if (dlg.exec() != QDialog::Accepted || !dlg.apply(node))
        return;
    if (node->kind == Node::MagicFolderNode)
        scan(node);
    changed(node);
}

void ProjectsPane::addFilesDialog(Node *folder)
{
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Add Files"), folder->baseDir());
    addFiles(folder, files);
}

void ProjectsPane::addMagicFolderDialog(Node *folder)
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Add Magic Folder"), folder->baseDir());
    if (dir.isEmpty())
        return;
    if (Node *m = addMagicFolder(folder, dir))
        showProperties(m);   // page 2 of PN's wizard: the filters
}

void ProjectsPane::newFolder(Node *folder)
{
    if (isDirectory(folder)) {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Add New Folder"), tr("Folder name:"), QLineEdit::Normal,
                                                   QString(), &ok).trimmed();
        if (!ok || name.isEmpty())
            return;
        if (!QDir(folder->path).mkdir(name)) {
            QMessageBox::warning(this, tr("Add New Folder"), tr("The folder could not be created"));
            return;
        }
        scan(folder);
        if (m_ws)
            m_ws->notifyChanged(folder);
        return;
    }
    if (Node *n = addFolder(folder, tr("New Folder"))) {
        if (QTreeWidgetItem *item = itemOf(n)) {
            m_tree->scrollToItem(item);
            m_tree->setCurrentItem(item);
            startRename(item);
        }
    }
}

void ProjectsPane::newFileInMagicFolder(Node *folder)
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Add New File"), tr("File name:"), QLineEdit::Normal,
                                               QString(), &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    const QString path = QDir(folder->path).absoluteFilePath(name);
    QFile f(path);
    if (QFileInfo::exists(path) || !f.open(QIODevice::NewOnly)) {
        QMessageBox::warning(this, tr("Add New File"),
                             tr("%1 could not be created").arg(QDir::toNativeSeparators(path)));
        return;
    }
    f.close();
    scan(folder);
    if (m_ws)
        m_ws->notifyChanged(folder);
    emit openFiles({path});
}

QMenu *ProjectsPane::contextMenu(QTreeWidgetItem *item, QWidget *parent)
{
    auto *menu = new QMenu(parent);
    menu->setToolTipsVisible(true);
    Node *node = nodeOf(item);
    const QList<Node *> selection = selectedNodes();
    auto disabled = [](QAction *a, const QString &why) {
        a->setEnabled(false);
        a->setToolTip(why);
    };
    auto add = [menu](const QString &text, auto fn) { return menu->addAction(text, menu, fn); };

    if (!item || item == m_root) {
        // Project group (PN's workspace menu).
        add(tr("Add &New Project"), [this] { emit newProjectRequested(); });
        add(tr("Add &Existing Project..."), [this] { emit addExistingProjectRequested(); });
        if (item) {
            menu->addSeparator();
            add(tr("Re&name"), [this, item] { startRename(item); });
        }
        return menu;
    }

    // Two files: compare them.
    QStringList files;
    for (Node *n : selection)
        if (n->kind == Node::FileNode)
            files << n->path;
    auto addCompare = [&] {
        QAction *cmp = add(tr("&Compare"), [this, files] { emit compareFiles(files.value(0), files.value(1)); });
        cmp->setObjectName(QStringLiteral("projects.compare"));
        if (files.size() != 2 || selection.size() != 2)
            disabled(cmp, tr("Select two files (Ctrl+click) to compare them"));
    };

    if (node->kind == Node::FileNode) {
        add(tr("&Open"), [this, selection] {
            QStringList paths;
            for (Node *n : selection)
                if (n->kind == Node::FileNode)
                    paths << n->path;
            emit openFiles(paths);
        });
        add(tr("Open and Fo&llow"), [this, selection] {
            QStringList paths;
            for (Node *n : selection)
                if (n->kind == Node::FileNode)
                    paths << n->path;
            emit followFiles(paths);
        })->setObjectName(QStringLiteral("projects.follow"));
        add(tr("Open in De&fault Program"), [node] { QDesktopServices::openUrl(QUrl::fromLocalFile(node->path)); });
        addCompare();
        menu->addSeparator();
        QAction *addF = add(tr("&Add Files..."), [this, node] { addFilesDialog(node->parent); });
        QAction *rem = add(tr("&Remove"), [this, selection] {
            // A folder takes its contents with it: selected nodes inside a
            // selected folder are gone by then and must not be touched.
            QList<Node *> top;
            for (Node *n : selection) {
                bool inside = false;
                for (Node *p = n->parent; p && !inside; p = p->parent)
                    inside = selection.contains(p);
                if (!inside)
                    top << n;
            }
            for (Node *n : top)
                removeNode(n);
        });
        if (node->generated) {
            disabled(addF, tr("Files in a Magic Folder come from the disk: add them there"));
            disabled(rem, tr("Files in a Magic Folder come from the disk: delete or exclude them instead"));
        }
        add(tr("&Delete"), [this, node] {
            if (QMessageBox::question(this, tr("Delete"), tr("Move %1 to the trash?").arg(QDir::toNativeSeparators(node->path)))
                != QMessageBox::Yes)
                return;
            QString error;
            if (!deleteNode(node, &error) && !error.isEmpty())
                QMessageBox::warning(this, tr("Delete"), error);
        });
        add(tr("Re&name"), [this, item] { startRename(item); });
        menu->addSeparator();
        add(tr("&Properties"), [this, node] { showProperties(node); });
        return menu;
    }

    if (node->inMagicFolder()) {
        // PN's magic folder menu (also for its sub folders).
        add(tr("&Add New Folder"), [this, node] { newFolder(node); });
        add(tr("&Add New File..."), [this, node] { newFileInMagicFolder(node); });
        menu->addSeparator();
        add(tr("&Open All Files"), [this, node] { openAll(node); });
        add(tr("&Sort Folders"), [this, node] { sortFolders(node); });
        menu->addSeparator();
        add(tr("Re&fresh"), [this, node] {
            userReached(node);
            scan(node);
            if (m_ws)
                m_ws->notifyChanged(node);
        });
        menu->addSeparator();
        QAction *rem = add(tr("&Remove"), [this, node] { removeNode(node); });
        if (node->generated)
            disabled(rem, tr("This folder comes from the disk: remove the Magic Folder itself, or delete it"));
        add(tr("&Delete"), [this, node] {
            if (QMessageBox::question(this, tr("Delete"),
                                      tr("Move the folder %1 and everything in it to the trash?")
                                          .arg(QDir::toNativeSeparators(node->path)))
                != QMessageBox::Yes)
                return;
            QString error;
            if (!deleteNode(node, &error) && !error.isEmpty())
                QMessageBox::warning(this, tr("Delete"), error);
        });
        add(tr("Re&name"), [this, item] { startRename(item); });
        menu->addSeparator();
        add(tr("Open &Folder"), [node] { QDesktopServices::openUrl(QUrl::fromLocalFile(node->path)); });
        menu->addSeparator();
        add(tr("&Properties"), [this, node] { showProperties(node); });
        return menu;
    }

    if (node->kind == Node::ProjectNode) {
        auto *p = static_cast<Project *>(node);
        QList<QAction *> needLoaded;
        needLoaded << add(tr("&Add Files..."), [this, node] { addFilesDialog(node); });
        needLoaded << add(tr("Add New &Folder"), [this, node] { newFolder(node); });
        needLoaded << add(tr("Add &Magic Folder..."), [this, node] { addMagicFolderDialog(node); });
        menu->addSeparator();
        needLoaded << add(tr("&Open All Files"), [this, node] { openAll(node); });
        menu->addSeparator();
        QAction *active = add(tr("&Set Active Project"), [this, p] {
            if (m_ws)
                m_ws->setActiveProject(p);
        });
        if (m_ws && m_ws->activeProject() == p)
            disabled(active, tr("This is already the active project"));
        menu->addSeparator();
        QAction *save = add(tr("Sa&ve Project"), [this, p] {
            QString error;
            if (!p->save(&error))
                QMessageBox::warning(this, tr("Save Project"), tr("The project could not be saved: %1").arg(error));
            if (m_ws)
                m_ws->notifyChanged(p);
        });
        if (!p->modified)
            disabled(save, tr("The project has no unsaved changes"));
        menu->addSeparator();
        add(tr("&Remove Project"), [this, p] { removeNode(p); });
        menu->addSeparator();
        needLoaded << add(tr("Re&name"), [this, item] { startRename(item); });
        needLoaded << add(tr("&Properties"), [this, node] { showProperties(node); });
        if (p->missing)
            for (QAction *a : needLoaded)
                disabled(a, tr("The project could not be loaded: %1").arg(p->loadError));
        return menu;
    }

    // A plain folder.
    add(tr("&Add Files..."), [this, node] { addFilesDialog(node); });
    add(tr("&Add New Folder"), [this, node] { newFolder(node); });
    menu->addSeparator();
    add(tr("&Open All Files"), [this, node] { openAll(node); });
    add(tr("&Sort Folders"), [this, node] { sortFolders(node); });
    menu->addSeparator();
    add(tr("&Remove"), [this, node] { removeNode(node); });
    menu->addSeparator();
    add(tr("Re&name"), [this, item] { startRename(item); });
    add(tr("&Properties"), [this, node] { showProperties(node); });
    return menu;
}
