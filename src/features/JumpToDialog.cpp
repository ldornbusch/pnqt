#include "features/JumpToDialog.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QHeaderView>
#include <QLabel>
#include <QTreeWidget>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kTagRole = Qt::UserRole;

// Arrow keys in the filter move through the list.
class ListKeys : public QObject {
public:
    ListKeys(QTreeWidget *list, QObject *parent) : QObject(parent), m_list(list) {}
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() != QEvent::KeyPress)
            return false;
        const int key = static_cast<QKeyEvent *>(e)->key();
        if (key == Qt::Key_Down || key == Qt::Key_Up || key == Qt::Key_PageDown || key == Qt::Key_PageUp) {
            QKeyEvent copy(QEvent::KeyPress, key, Qt::NoModifier);
            QCoreApplication::sendEvent(m_list, &copy);
            return true;
        }
        return false;
    }

private:
    QTreeWidget *m_list;
};

} // namespace

int JumpToDialog::fuzzyScore(const QString &pattern, const QString &text)
{
    if (pattern.isEmpty())
        return 0;
    if (text.compare(pattern, Qt::CaseInsensitive) == 0)
        return 1000;
    if (text.startsWith(pattern, Qt::CaseInsensitive))
        return 800 - int(text.size());
    if (const int at = int(text.indexOf(pattern, 0, Qt::CaseInsensitive)); at >= 0)
        return 600 - at;
    // Letters in order; bonus for word starts (camelCase, after _ or ::).
    int score = 300;
    int ti = 0;
    for (const QChar pc : pattern) {
        const QChar want = pc.toLower();
        bool found = false;
        for (; ti < text.size(); ++ti) {
            if (text.at(ti).toLower() != want) {
                --score;
                continue;
            }
            const bool wordStart = ti == 0 || text.at(ti).isUpper() || !text.at(ti - 1).isLetterOrNumber();
            score += wordStart ? 10 : 0;
            ++ti;
            found = true;
            break;
        }
        if (!found)
            return -1;
    }
    return std::max(score, 1);
}

JumpToDialog::JumpToDialog(const QVector<Tags::Tag> &tags, QWidget *parent)
    : QDialog(parent), m_tags(tags), m_filter(new QLineEdit(this)), m_list(new QTreeWidget(this))
{
    setObjectName(QStringLiteral("dialog.jumpTo"));
    setWindowTitle(tr("Jump To..."));
    auto *layout = new QVBoxLayout(this);
    auto *row = new QHBoxLayout;
    auto *label = new QLabel(tr("&Jump to:"), this);
    label->setBuddy(m_filter);
    row->addWidget(label);
    row->addWidget(m_filter, 1);
    m_filter->setObjectName(QStringLiteral("jumpTo.filter"));
    m_filter->setPlaceholderText(tr("Type part of a name"));
    m_filter->setToolTip(tr("Letters in order are enough: \"gtd\" finds gotoDefinition"));
    m_filter->installEventFilter(new ListKeys(m_list, this));
    m_list->setObjectName(QStringLiteral("jumpTo.list"));
    m_list->setUniformRowHeights(true);
    m_list->setRootIsDecorated(false);
    m_list->setAllColumnsShowFocus(true);
    m_list->setColumnCount(3);
    m_list->setHeaderLabels({tr("Parent"), tr("Tag"), tr("Line")});
    m_list->header()->setSectionsClickable(false);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_list->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_list->setColumnWidth(0, 140);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addLayout(row);
    layout->addWidget(m_list, 1);
    layout->addWidget(buttons);
    resize(520, 420);

    connect(m_filter, &QLineEdit::textChanged, this, &JumpToDialog::refill);
    connect(m_list, &QTreeWidget::itemActivated, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    refill();
}

void JumpToDialog::refill()
{
    const QString f = m_filter->text().trimmed();
    QVector<std::pair<int, int>> hits;   // score, index
    for (int i = 0; i < m_tags.size(); ++i) {
        const int s = fuzzyScore(f, m_tags.at(i).name);
        if (s >= 0)
            hits.append({s, i});
    }
    std::stable_sort(hits.begin(), hits.end(), [this, &f](const auto &a, const auto &b) {
        if (!f.isEmpty() && a.first != b.first)
            return a.first > b.first;
        // PN: by name (case-insensitive), then by line.
        const int c = m_tags.at(a.second).name.compare(m_tags.at(b.second).name, Qt::CaseInsensitive);
        return c != 0 ? c < 0 : m_tags.at(a.second).line < m_tags.at(b.second).line;
    });
    m_list->clear();
    QList<QTreeWidgetItem *> items;
    for (const auto &[score, i] : std::as_const(hits)) {
        const Tags::Tag &t = m_tags.at(i);
        auto *item = new QTreeWidgetItem({t.scope, t.name, QString::number(t.line)});
        item->setIcon(1, Tags::kindIcon(t.kind));
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
        const QString tip = Tags::qualifiedName(t) + t.signature + QStringLiteral("  (") + t.kind + QLatin1Char(')');
        for (int col = 0; col < 3; ++col)
            item->setToolTip(col, tip);
        item->setData(0, kTagRole, i);
        items << item;
    }
    m_list->addTopLevelItems(items);
    if (!items.isEmpty())
        m_list->setCurrentItem(items.first());
}

Tags::Tag JumpToDialog::selected() const
{
    const QTreeWidgetItem *item = m_list->currentItem();
    const int i = item ? item->data(0, kTagRole).toInt() : -1;
    return i >= 0 && i < m_tags.size() ? m_tags.at(i) : Tags::Tag{};
}
