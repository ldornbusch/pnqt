#include "features/FindResultsPane.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

// ------------------------------------------------------------ model

int FindResultsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

int FindResultsModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant FindResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case FileColumn: {
            const QString prefix = m_base.endsWith(QLatin1Char('/')) ? m_base : m_base + QLatin1Char('/');
            if (!m_base.isEmpty() && r.file.startsWith(prefix))
                return QDir::toNativeSeparators(r.file.mid(prefix.size()));
            return QDir::toNativeSeparators(r.file);
        }
        case LineColumn: {
            // A match ending with a line break ends at column 0 of the next line.
            const int last = r.endColumn == 0 ? r.endLine - 1 : r.endLine;
            if (last > r.line)
                return QStringLiteral("%1\u2013%2").arg(r.line).arg(last);
            return r.line;
        }
        case TextColumn: return r.text.mid(r.trimmed);
        }
        break;
    case Qt::ToolTipRole:
        if (index.column() == TextColumn)
            return r.text.trimmed();
        return QDir::toNativeSeparators(r.file);
    case Qt::TextAlignmentRole:
        if (index.column() == LineColumn)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        break;
    case RangesRole: {
        QVariantList out;
        for (const auto &[start, length] : r.ranges)
            out << QPoint(start - r.trimmed, length);
        return out;
    }
    case PathRole: return r.file;
    case LineRole: return r.line;
    }
    return {};
}

QVariant FindResultsModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section) {
    case FileColumn: return tr("File");
    case LineColumn: return tr("Line");
    case TextColumn: return tr("Text");
    }
    return {};
}

void FindResultsModel::clear()
{
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

void FindResultsModel::append(const QVector<FileSearch::Match> &matches)
{
    if (matches.isEmpty())
        return;
    beginInsertRows({}, int(m_rows.size()), int(m_rows.size() + matches.size() - 1));
    for (const FileSearch::Match &m : matches) {
        Row r;
        static_cast<FileSearch::Match &>(r) = m;
        while (r.trimmed < r.text.size() && r.text.at(r.trimmed).isSpace())
            ++r.trimmed;
        // Never hide a match (e.g. a search for leading spaces).
        for (const auto &range : std::as_const(r.ranges))
            r.trimmed = std::min(r.trimmed, range.first);
        m_rows.append(std::move(r));
    }
    endInsertRows();
}

QString FindResultsModel::lineText(int row) const
{
    const Row &r = m_rows.at(row);
    return QStringLiteral("%1(%2): %3").arg(QDir::toNativeSeparators(r.file)).arg(r.line).arg(r.text.mid(r.trimmed));
}

// ------------------------------------------------------------ delegate

namespace {

// Text column: the matched parts get a highlight background.
class MatchDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString text = opt.text;
        opt.text.clear();
        QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

        const QRect rect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, opt.widget).adjusted(2, 0, -2, 0);
        const QFontMetrics fm(opt.font);
        painter->save();
        painter->setClipRect(rect);
        const QColor mark(255, 190, 0, 110);
        for (const QVariant &v : index.data(FindResultsModel::RangesRole).toList()) {
            const QPoint r = v.toPoint();
            if (r.x() < 0 || r.y() <= 0)
                continue;
            const int x = rect.left() + fm.horizontalAdvance(text.left(r.x()));
            const int w = fm.horizontalAdvance(text.mid(r.x(), r.y()));
            painter->fillRect(QRect(x, rect.top() + 1, w, rect.height() - 2), mark);
        }
        const bool selected = opt.state & QStyle::State_Selected;
        painter->setPen(opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
        painter->setFont(opt.font);
        painter->drawText(rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
        painter->restore();
    }
};

} // namespace

// ------------------------------------------------------------ pane

FindResultsPane::FindResultsPane(QWidget *parent) : QDockWidget(tr("Find Results"), parent)
{
    setObjectName(QStringLiteral("dock.findResults"));
    m_searcher = new FileSearch::Searcher(this);
    m_model = new FindResultsModel(this);

    auto *body = new QWidget(this);
    m_status = new QLabel(body);
    m_status->setObjectName(QStringLiteral("findResults.status"));
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_stop = new QToolButton(body);
    m_stop->setObjectName(QStringLiteral("findResults.stop"));
    m_stop->setIcon(QIcon::fromTheme(QStringLiteral("process-stop"), style()->standardIcon(QStyle::SP_BrowserStop)));
    m_stop->setAutoRaise(true);
    m_stop->setEnabled(false);
    m_stop->setToolTip(tr("Stop the search\nNo search is running"));
    m_clear = new QToolButton(body);
    m_clear->setObjectName(QStringLiteral("findResults.clear"));
    m_clear->setIcon(QIcon::fromTheme(QStringLiteral("edit-clear"), style()->standardIcon(QStyle::SP_DialogResetButton)));
    m_clear->setAutoRaise(true);
    m_clear->setEnabled(false);
    m_clear->setToolTip(tr("Clear the results\nThere are no results"));
    connect(m_stop, &QToolButton::clicked, m_searcher, &FileSearch::Searcher::cancel);
    connect(m_clear, &QToolButton::clicked, this, [this] {
        m_model->clear();
        setStatus(QString());
        m_clear->setEnabled(false);
        m_clear->setToolTip(tr("Clear the results\nThere are no results"));
    });

    m_view = new QTreeView(body);
    m_view->setObjectName(QStringLiteral("findResults.list"));
    m_view->setModel(m_model);
    m_view->setRootIsDecorated(false);
    m_view->setUniformRowHeights(true);
    m_view->setTextElideMode(Qt::ElideMiddle);
    m_view->setAllColumnsShowFocus(true);
    m_view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_view->setItemDelegateForColumn(FindResultsModel::TextColumn, new MatchDelegate(m_view));
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->header()->setStretchLastSection(true);
    m_view->setColumnWidth(FindResultsModel::FileColumn, 260);
    m_view->setColumnWidth(FindResultsModel::LineColumn, 60);
    connect(m_view, &QTreeView::activated, this, &FindResultsPane::activate);   // double-click, Enter
    connect(m_view, &QTreeView::customContextMenuRequested, this, &FindResultsPane::showContextMenu);
    auto *copyAct = new QAction(tr("&Copy"), m_view);
    copyAct->setShortcut(QKeySequence::Copy);
    copyAct->setShortcutContext(Qt::WidgetShortcut);
    connect(copyAct, &QAction::triggered, this, [this] { copy(false); });
    m_view->addAction(copyAct);

    auto *top = new QHBoxLayout;
    top->setContentsMargins(4, 2, 2, 0);
    top->addWidget(m_status, 1);
    top->addWidget(m_stop);
    top->addWidget(m_clear);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addLayout(top);
    layout->addWidget(m_view);
    setWidget(body);

    connect(m_searcher, &FileSearch::Searcher::matchesFound, m_model, &FindResultsModel::append);
    connect(m_searcher, &FileSearch::Searcher::progress, this, [this](const QString &file) {
        setStatus(tr("Searching for \"%1\": %2").arg(m_findText, QDir::toNativeSeparators(file)));
    });
    connect(m_searcher, &FileSearch::Searcher::finished, this, [this](const FileSearch::Summary &s) {
        m_stop->setEnabled(false);
        m_stop->setToolTip(tr("Stop the search\nNo search is running"));
        const bool any = m_model->rowCount() > 0;
        m_clear->setEnabled(any);
        m_clear->setToolTip(any ? tr("Clear the results") : tr("Clear the results\nThere are no results"));
        QString text;
        if (s.lines == 0)
            text = tr("Could not locate \"%1\" (%n file(s) searched).", nullptr, s.searched).arg(m_findText);
        else
            text = tr("Search complete: %1 matching lines found in %2 files, taking %3 milliseconds.")
                       .arg(s.lines).arg(s.files).arg(s.milliseconds);
        if (s.cancelled)
            text = tr("Stopped. ") + text;
        if (!s.skipped.isEmpty())
            text += QLatin1Char(' ') + tr("%n file(s) skipped (binary, too large or unreadable).", nullptr,
                                          int(s.skipped.size()));
        setStatus(text);
        m_status->setToolTip(s.skipped.isEmpty() ? QString()
                                                 : tr("Skipped:\n") + QDir::toNativeSeparators(s.skipped.mid(0, 30).join(QLatin1Char('\n'))));
        emit message(text);
    });
    setStatus(QString());
}

QString FindResultsPane::statusText() const
{
    return m_status->text();
}

void FindResultsPane::setStatus(const QString &text)
{
    m_status->setText(text.isEmpty() ? tr("Search > Find in Files (Ctrl+Shift+F) lists its results here.") : text);
}

void FindResultsPane::start(const FileSearch::Request &request)
{
    m_model->clear();
    m_model->setBaseFolder(request.folders.size() == 1 && request.files.isEmpty()
                               ? QDir::cleanPath(QDir(request.folders.first()).absolutePath())
                               : QString());
    m_findText = request.findText;
    m_stop->setEnabled(true);
    m_stop->setToolTip(tr("Stop the search"));
    m_clear->setEnabled(false);
    m_status->setToolTip(QString());
    setStatus(tr("Searching for \"%1\"...").arg(request.findText));
    show();
    raise();
    m_searcher->start(request);
}

void FindResultsPane::activate(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    const FileSearch::Match &m = m_model->match(index.row());
    const int column = m.ranges.isEmpty() ? 0 : m.ranges.first().first;
    emit openRequested(m.file, m.line, column, std::max(m.endLine, m.line), m.endLine ? m.endColumn : column);
}

void FindResultsPane::copy(bool all)
{
    QStringList lines;
    if (all) {
        for (int row = 0; row < m_model->rowCount(); ++row)
            lines << m_model->lineText(row);
    } else {
        QModelIndexList rows = m_view->selectionModel()->selectedRows();
        std::sort(rows.begin(), rows.end(), [](const QModelIndex &a, const QModelIndex &b) { return a.row() < b.row(); });
        for (const QModelIndex &i : std::as_const(rows))
            lines << m_model->lineText(i.row());
    }
    if (!lines.isEmpty())
        QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')) + QLatin1Char('\n'));
}

void FindResultsPane::showContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    menu.setToolTipsVisible(true);
    const QModelIndex index = m_view->indexAt(pos);
    QAction *open = menu.addAction(tr("&Open"), this, [this, index] { activate(index); });
    open->setEnabled(index.isValid());
    menu.addSeparator();
    QAction *copySel = menu.addAction(tr("&Copy"), this, [this] { copy(false); });
    copySel->setShortcut(QKeySequence::Copy);
    copySel->setEnabled(m_view->selectionModel()->hasSelection());
    QAction *copyAll = menu.addAction(tr("Copy &All"), this, [this] { copy(true); });
    copyAll->setEnabled(m_model->rowCount() > 0);
    menu.addSeparator();
    QAction *clear = menu.addAction(tr("C&lear"), m_clear, &QToolButton::click);
    clear->setEnabled(m_clear->isEnabled());
    for (QAction *a : menu.actions())
        if (!a->isEnabled() && !a->isSeparator())
            a->setToolTip(a == open ? tr("Right-click on a result") : tr("There are no results"));
    if (copySel->isEnabled() == false && m_model->rowCount() > 0)
        copySel->setToolTip(tr("Select some results first"));
    menu.exec(m_view->viewport()->mapToGlobal(pos));
}
