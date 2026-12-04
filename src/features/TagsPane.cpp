#include "features/TagsPane.h"

#include "settings/Settings.h"

#include <QHash>
#include <QMap>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QSet>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <functional>
#include <tuple>

namespace {

constexpr int kTagRole = Qt::UserRole;   // index into m_tags, -1 for groups

// Kinds whose tags hold members (nested in the tree).
bool isContainer(const QString &kind)
{
    static const QSet<QString> kinds = {QStringLiteral("class"),     QStringLiteral("struct"),
                                        QStringLiteral("union"),     QStringLiteral("enum"),
                                        QStringLiteral("interface"), QStringLiteral("trait"),
                                        QStringLiteral("implementation"), QStringLiteral("record")};
    return kinds.contains(kind);
}

// Order of the groups: types first, then functions, then the rest.
int groupRank(const QString &kind)
{
    static const QStringList order = {QStringLiteral("namespace"), QStringLiteral("package"), QStringLiteral("module"),
                                      QStringLiteral("class"), QStringLiteral("struct"), QStringLiteral("interface"),
                                      QStringLiteral("union"), QStringLiteral("enum"), QStringLiteral("typedef"),
                                      QStringLiteral("function"), QStringLiteral("method"), QStringLiteral("prototype"),
                                      QStringLiteral("macro"), QStringLiteral("variable"), QStringLiteral("constant")};
    const int i = int(order.indexOf(kind));
    return i < 0 ? int(order.size()) : i;
}

} // namespace

QString TagsPane::groupTitle(const QString &kind)
{
    static const QHash<QString, QString> special = {
        {QStringLiteral("class"), tr("Classes")},     {QStringLiteral("namespace"), tr("Namespaces")},
        {QStringLiteral("macro"), tr("Macros")},      {QStringLiteral("property"), tr("Properties")},
        {QStringLiteral("alias"), tr("Aliases")},     {QStringLiteral("anchor"), tr("Anchors")},
        {QStringLiteral("variable"), tr("Variables")}, {QStringLiteral("function"), tr("Functions")},
        {QStringLiteral("prototype"), tr("Prototypes")}, {QStringLiteral("member"), tr("Members")},
        {QStringLiteral("struct"), tr("Structs")},    {QStringLiteral("enum"), tr("Enums")},
        {QStringLiteral("enumerator"), tr("Enumerators")}, {QStringLiteral("typedef"), tr("Typedefs")},
        {QStringLiteral("method"), tr("Methods")},    {QStringLiteral("union"), tr("Unions")},
        {QStringLiteral("chapter"), tr("Chapters")},  {QStringLiteral("section"), tr("Sections")},
        {QStringLiteral("subsection"), tr("Subsections")}, {QStringLiteral("heading1"), tr("Headings")},
    };
    if (const auto it = special.constFind(kind); it != special.cend())
        return *it;
    if (kind.isEmpty())
        return tr("Other");
    QString t = kind;
    t[0] = t[0].toUpper();
    return t.endsWith(QLatin1Char('s')) ? t : t + QLatin1Char('s');
}

TagsPane::TagsPane(QWidget *parent)
    : QDockWidget(tr("Tags"), parent), m_tree(new QTreeWidget(this)), m_filter(new QLineEdit(this)),
      m_message(new QLabel(this))
{
    setObjectName(QStringLiteral("dock.tags"));
    auto *box = new QWidget(this);
    auto *layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    m_filter->setObjectName(QStringLiteral("tags.filter"));
    m_filter->setPlaceholderText(tr("Filter"));
    m_filter->setClearButtonEnabled(true);
    m_filter->setToolTip(tr("Show only tags whose name contains this text"));
    m_tree->setObjectName(QStringLiteral("tags.tree"));
    m_tree->setHeaderHidden(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_message->setObjectName(QStringLiteral("tags.message"));
    m_message->setWordWrap(true);
    m_message->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_message->setMargin(6);
    m_message->hide();
    layout->addWidget(m_filter);
    layout->addWidget(m_tree, 1);
    layout->addWidget(m_message, 1);
    setWidget(box);
    m_sorted = Settings::ini().value(QStringLiteral("tags/sorted"), true).toBool();

    auto activate = [this](QTreeWidgetItem *item) {
        const int i = item ? item->data(0, kTagRole).toInt() : -1;
        if (i >= 0 && i < m_tags.size())
            emit tagActivated(m_tags.at(i));
    };
    connect(m_tree, &QTreeWidget::itemClicked, this, activate);
    connect(m_tree, &QTreeWidget::itemActivated, this, activate);
    connect(m_tree, &QWidget::customContextMenuRequested, this, &TagsPane::showMenu);
    connect(m_filter, &QLineEdit::textChanged, this, &TagsPane::applyFilter);
    connect(m_filter, &QLineEdit::returnPressed, this, [this, activate] {
        // Enter in the filter: the first tag that matches it.
        const QString f = m_filter->text().trimmed();
        QTreeWidgetItemIterator it(m_tree);
        for (; *it; ++it)
            if (!(*it)->isHidden() && (*it)->data(0, kTagRole).toInt() >= 0
                && (*it)->text(0).contains(f, Qt::CaseInsensitive)) {
                activate(*it);
                return;
            }
    });
}

void TagsPane::setFiles(const QList<FileTags> &files)
{
    m_filesMode = true;
    m_tags.clear();
    m_tagFile.clear();
    m_fileTitles.clear();
    for (int f = 0; f < files.size(); ++f) {
        m_fileTitles << files[f].title;
        for (const Tags::Tag &t : files[f].tags) {
            m_tags << t;
            m_tagFile << f;
        }
    }
    m_message->hide();
    m_tree->show();
    rebuild();
}

void TagsPane::setMessage(const QString &message)
{
    m_tags.clear();
    m_tree->clear();
    m_tree->hide();
    m_message->setText(message);
    m_message->show();
}

void TagsPane::setTags(const QVector<Tags::Tag> &tags)
{
    m_filesMode = false;
    m_tagFile.clear();
    m_fileTitles.clear();
    m_tags = tags;
    m_message->hide();
    m_tree->show();
    rebuild();
}

void TagsPane::rebuild()
{
    // Remember which groups/containers were collapsed (by path text).
    QSet<QString> collapsed;
    const bool first = m_tree->topLevelItemCount() == 0;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->childCount() > 0 && !(*it)->isExpanded()) {
            QString path;
            for (QTreeWidgetItem *p = *it; p; p = p->parent())
                path.prepend(p->text(0) + QLatin1Char('/'));
            collapsed.insert(path);
        }

    m_tree->setUpdatesEnabled(false);
    m_tree->clear();
    // Files mode: a bold root per file; groups are per file.
    QVector<QTreeWidgetItem *> fileRoots;
    for (const QString &title : std::as_const(m_fileTitles)) {
        auto *root = new QTreeWidgetItem;
        root->setText(0, title);
        root->setData(0, kTagRole, -1);
        QFont f = root->font(0);
        f.setBold(true);
        root->setFont(0, f);
        fileRoots << root;
    }
    QMap<std::tuple<int, int, QString>, QTreeWidgetItem *> groups;   // (file, rank, title)
    QHash<QString, QTreeWidgetItem *> containers;   // qualified name -> item
    QVector<QTreeWidgetItem *> items(m_tags.size(), nullptr);
    for (int i = 0; i < m_tags.size(); ++i) {
        const Tags::Tag &t = m_tags.at(i);
        auto *item = new QTreeWidgetItem;
        item->setText(0, Tags::displayText(t));
        QString tip = Tags::qualifiedName(t) + t.signature;
        if (t.typeRef.startsWith(QLatin1String("typename:")))
            tip = t.typeRef.mid(9) + QLatin1Char(' ') + tip;
        item->setToolTip(0, tr("%1\n%2, line %3").arg(tip, t.kind).arg(t.line));
        item->setData(0, kTagRole, i);
        items[i] = item;
        if (isContainer(t.kind))
            containers.insert(QString::number(m_filesMode ? m_tagFile.value(i) : 0) + QLatin1Char('|') + Tags::qualifiedName(t), item);
    }
    for (int i = 0; i < m_tags.size(); ++i) {
        const Tags::Tag &t = m_tags.at(i);
        const int file = m_filesMode ? m_tagFile.value(i) : 0;
        QTreeWidgetItem *parent =
            t.scope.isEmpty() ? nullptr : containers.value(QString::number(file) + QLatin1Char('|') + t.scope);
        if (parent && parent != items[i]) {
            parent->addChild(items[i]);
            continue;
        }
        const auto key = std::tuple{file, groupRank(t.kind), groupTitle(t.kind)};
        QTreeWidgetItem *&group = groups[key];
        if (!group) {
            group = new QTreeWidgetItem;
            group->setText(0, std::get<2>(key));
            group->setData(0, kTagRole, -1);
            if (!m_filesMode) {
                QFont f = group->font(0);
                f.setBold(true);
                group->setFont(0, f);
            }
        }
        group->addChild(items[i]);
    }
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        if (m_filesMode)
            fileRoots.value(std::get<0>(it.key()))->addChild(it.value());
        else
            m_tree->addTopLevelItem(it.value());
    }
    for (QTreeWidgetItem *root : std::as_const(fileRoots))
        m_tree->addTopLevelItem(root);
    if (m_sorted)
        for (QTreeWidgetItem *g : std::as_const(groups))
            g->sortChildren(0, Qt::AscendingOrder);
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it) {
        if ((*it)->childCount() == 0)
            continue;
        QString path;
        for (QTreeWidgetItem *p = *it; p; p = p->parent())
            path.prepend(p->text(0) + QLatin1Char('/'));
        (*it)->setExpanded(first || !collapsed.contains(path));
    }
    applyFilter();
    m_tree->setUpdatesEnabled(true);
}

void TagsPane::applyFilter()
{
    const QString f = m_filter->text().trimmed();
    // Bottom-up: an item is shown if it matches or has a shown child.
    std::function<bool(QTreeWidgetItem *)> visit = [&](QTreeWidgetItem *item) {
        bool any = false;
        for (int i = 0; i < item->childCount(); ++i)
            any |= visit(item->child(i));
        const bool isTag = item->data(0, kTagRole).toInt() >= 0;
        const bool self = isTag && (f.isEmpty() || item->text(0).contains(f, Qt::CaseInsensitive));
        const bool show = self || any;
        item->setHidden(!show);
        if (!f.isEmpty() && any)
            item->setExpanded(true);
        return show;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        visit(m_tree->topLevelItem(i));
}

void TagsPane::showMenu(const QPoint &pos)
{
    QMenu menu(this);
    QAction *sorted = menu.addAction(tr("&Sort by Name"));
    sorted->setCheckable(true);
    sorted->setChecked(m_sorted);
    sorted->setToolTip(tr("Off: the order in the file"));
    connect(sorted, &QAction::toggled, this, [this](bool on) {
        m_sorted = on;
        Settings::ini().setValue(QStringLiteral("tags/sorted"), on);
        rebuild();
    });
    menu.addSeparator();
    menu.addAction(tr("&Expand All"), m_tree, &QTreeWidget::expandAll);
    menu.addAction(tr("&Collapse All"), m_tree, &QTreeWidget::collapseAll);
    menu.addSeparator();
    menu.addAction(tr("&Refresh"), this, &TagsPane::refreshRequested);
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}
