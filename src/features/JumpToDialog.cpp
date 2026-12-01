#include "features/JumpToDialog.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kTagRole = Qt::UserRole;

// Arrow keys in the filter move through the list.
class ListKeys : public QObject {
public:
    ListKeys(QListWidget *list, QObject *parent) : QObject(parent), m_list(list) {}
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
    QListWidget *m_list;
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
    : QDialog(parent), m_tags(tags), m_filter(new QLineEdit(this)), m_list(new QListWidget(this))
{
    setObjectName(QStringLiteral("dialog.jumpTo"));
    setWindowTitle(tr("Jump To"));
    auto *layout = new QVBoxLayout(this);
    m_filter->setObjectName(QStringLiteral("jumpTo.filter"));
    m_filter->setPlaceholderText(tr("Type part of a name"));
    m_filter->setToolTip(tr("Letters in order are enough: \"gtd\" finds gotoDefinition"));
    m_filter->installEventFilter(new ListKeys(m_list, this));
    m_list->setObjectName(QStringLiteral("jumpTo.list"));
    m_list->setUniformItemSizes(true);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Jump"));
    layout->addWidget(m_filter);
    layout->addWidget(m_list, 1);
    layout->addWidget(buttons);
    resize(520, 420);

    connect(m_filter, &QLineEdit::textChanged, this, &JumpToDialog::refill);
    connect(m_list, &QListWidget::itemActivated, this, &QDialog::accept);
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
        return m_tags.at(a.second).line < m_tags.at(b.second).line;
    });
    m_list->clear();
    for (const auto &[score, i] : std::as_const(hits)) {
        const Tags::Tag &t = m_tags.at(i);
        auto *item = new QListWidgetItem(tr("%1    %2 · line %3").arg(Tags::qualifiedName(t) + t.signature, t.kind).arg(t.line));
        item->setData(kTagRole, i);
        m_list->addItem(item);
    }
    m_list->setCurrentRow(m_list->count() > 0 ? 0 : -1);
}

Tags::Tag JumpToDialog::selected() const
{
    const QListWidgetItem *item = m_list->currentItem();
    const int i = item ? item->data(kTagRole).toInt() : -1;
    return i >= 0 && i < m_tags.size() ? m_tags.at(i) : Tags::Tag{};
}
