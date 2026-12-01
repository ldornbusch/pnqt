#include "features/FindResultsPane.h"

#include <QAction>
#include <QColor>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QJsonArray>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QToolTip>
#include <QHelpEvent>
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

// ------------------------------------------------------------ preview model

namespace {
constexpr quintptr kFileRow = 0;   // internalId of file rows; change rows: file index + 1
}

QModelIndex ReplacePreviewModel::index(int row, int column, const QModelIndex &parent) const
{
    if (column < 0 || column >= ColumnCount || row < 0)
        return {};
    if (!parent.isValid())
        return row < m_files.size() ? createIndex(row, column, kFileRow) : QModelIndex();
    if (parent.internalId() != kFileRow || parent.row() >= m_files.size()
        || row >= m_files.at(parent.row()).data.changes.size())
        return {};
    return createIndex(row, column, quintptr(parent.row() + 1));
}

QModelIndex ReplacePreviewModel::parent(const QModelIndex &child) const
{
    if (!child.isValid() || child.internalId() == kFileRow)
        return {};
    return createIndex(int(child.internalId() - 1), 0, kFileRow);
}

int ReplacePreviewModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid())
        return int(m_files.size());
    if (parent.internalId() == kFileRow && parent.column() == 0)
        return int(m_files.at(parent.row()).data.changes.size());
    return 0;
}

int ReplacePreviewModel::columnCount(const QModelIndex &) const
{
    return ColumnCount;
}

QPair<int, int> ReplacePreviewModel::position(const QModelIndex &index) const
{
    if (!index.isValid())
        return {-1, -1};
    if (index.internalId() == kFileRow)
        return {index.row(), -1};
    return {int(index.internalId() - 1), index.row()};
}

QString ReplacePreviewModel::displayPath(const QString &path) const
{
    const QString prefix = m_base.endsWith(QLatin1Char('/')) ? m_base : m_base + QLatin1Char('/');
    return QDir::toNativeSeparators(!m_base.isEmpty() && path.startsWith(prefix) ? path.mid(prefix.size()) : path);
}

int ReplacePreviewModel::indent(const FileSearch::Change &c)
{
    // Leading whitespace shared by before and after, never into the match.
    int n = 0;
    while (n < c.column && n < c.before.size() && c.before.at(n).isSpace())
        ++n;
    return n;
}

QVariant ReplacePreviewModel::data(const QModelIndex &index, int role) const
{
    const auto [fi, ci] = position(index);
    if (fi < 0)
        return {};
    const File &f = m_files.at(fi);
    if (ci < 0) {   // file row
        const int n = int(f.ticked.count(true));
        switch (role) {
        case Qt::DisplayRole:
            if (index.column() == WhereColumn)
                return tr("%1  (%2 of %n)", nullptr, int(f.ticked.size())).arg(displayPath(f.data.file)).arg(n);
            break;
        case Qt::ToolTipRole:
            return QDir::toNativeSeparators(f.data.file);
        case Qt::CheckStateRole:
            if (index.column() == WhereColumn)
                return n == 0 ? Qt::Unchecked : n == f.ticked.size() ? Qt::Checked : Qt::PartiallyChecked;
            break;
        case FindResultsModel::PathRole:
            return f.data.file;
        }
        return {};
    }
    const FileSearch::Change &c = f.data.changes.at(ci);
    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case WhereColumn: {
            const int last = c.endColumn == 0 && c.endLine > c.line ? c.endLine - 1 : c.endLine;
            return last > c.line ? QStringLiteral("%1–%2").arg(c.line).arg(last) : QString::number(c.line);
        }
        case BeforeColumn: return c.before.mid(indent(c));
        case AfterColumn: return c.after.mid(indent(c));
        }
        break;
    case Qt::ToolTipRole:
        if (index.column() == WhereColumn)
            return tr("Untick to leave this match unchanged");
        return tr("Before: %1\nAfter: %2").arg(c.before.trimmed(), c.after.trimmed());
    case Qt::CheckStateRole:
        if (index.column() == WhereColumn)
            return f.ticked.at(ci) ? Qt::Checked : Qt::Unchecked;
        break;
    case FindResultsModel::RangesRole:
        if (index.column() == BeforeColumn)
            return QVariantList{QPoint(c.beforeRange.first - indent(c), c.beforeRange.second)};
        if (index.column() == AfterColumn)
            return QVariantList{QPoint(c.afterRange.first - indent(c), c.afterRange.second)};
        break;
    case FindResultsModel::MarkColourRole:
        // Like the window overlay: red = goes away, green = comes in.
        if (index.column() == BeforeColumn)
            return QColor(235, 90, 90, 110);
        if (index.column() == AfterColumn)
            return QColor(90, 200, 90, 120);
        break;
    case FindResultsModel::PathRole:
        return f.data.file;
    }
    return {};
}

bool ReplacePreviewModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (role != Qt::CheckStateRole || index.column() != WhereColumn)
        return false;
    const auto [fi, ci] = position(index);
    if (fi < 0)
        return false;
    File &f = m_files[fi];
    const bool on = Qt::CheckState(value.toInt()) != Qt::Unchecked;
    const QModelIndex fileIndex = this->index(fi, 0);
    if (ci < 0) {
        f.ticked.fill(on);
        if (!f.ticked.isEmpty())
            emit dataChanged(this->index(0, 0, fileIndex), this->index(int(f.ticked.size()) - 1, 0, fileIndex),
                             {Qt::CheckStateRole});
    } else {
        f.ticked[ci] = on;
        emit dataChanged(index, index, {Qt::CheckStateRole});
    }
    emit dataChanged(fileIndex, fileIndex, {Qt::CheckStateRole, Qt::DisplayRole});
    emit tickedChanged();
    return true;
}

Qt::ItemFlags ReplacePreviewModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags f = QAbstractItemModel::flags(index);
    if (index.isValid() && index.column() == WhereColumn)
        f |= Qt::ItemIsUserCheckable;
    return f;
}

QVariant ReplacePreviewModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section) {
    case WhereColumn: return tr("File / Line");
    case BeforeColumn: return tr("Before");
    case AfterColumn: return tr("After (preview)");
    }
    return {};
}

void ReplacePreviewModel::clear()
{
    beginResetModel();
    m_files.clear();
    endResetModel();
    emit tickedChanged();
}

void ReplacePreviewModel::append(const FileSearch::FileChanges &changes)
{
    if (changes.changes.isEmpty())
        return;
    beginInsertRows({}, int(m_files.size()), int(m_files.size()));
    m_files.append({changes, QVector<bool>(changes.changes.size(), true)});
    endInsertRows();
    emit tickedChanged();
}

int ReplacePreviewModel::total() const
{
    int n = 0;
    for (const File &f : m_files)
        n += int(f.ticked.size());
    return n;
}

Qt::CheckState ReplacePreviewModel::allState() const
{
    const int n = ticked();
    return n == 0 ? Qt::Unchecked : n == total() ? Qt::Checked : Qt::PartiallyChecked;
}

void ReplacePreviewModel::setAllTicked(bool on)
{
    for (int i = 0; i < m_files.size(); ++i) {
        m_files[i].ticked.fill(on);
        const QModelIndex file = index(i, 0);
        if (!m_files[i].ticked.isEmpty())
            emit dataChanged(index(0, 0, file), index(int(m_files[i].ticked.size()) - 1, 0, file), {Qt::CheckStateRole});
    }
    if (!m_files.isEmpty())
        emit dataChanged(index(0, 0), index(int(m_files.size()) - 1, 0), {Qt::CheckStateRole, Qt::DisplayRole});
    emit tickedChanged();
}

int ReplacePreviewModel::ticked() const
{
    int n = 0;
    for (const File &f : m_files)
        n += int(f.ticked.count(true));
    return n;
}

QVector<FileReplace::Selection> ReplacePreviewModel::selections() const
{
    QVector<FileReplace::Selection> out;
    for (const File &f : m_files) {
        FileReplace::Selection s{f.data.file, f.data.fingerprint, {}};
        for (int i = 0; i < f.ticked.size(); ++i)
            if (f.ticked.at(i))
                s.changes << i;
        if (!s.changes.isEmpty())
            out << s;
    }
    return out;
}

QString ReplacePreviewModel::rowText(const QModelIndex &index) const
{
    const auto [fi, ci] = position(index);
    if (fi < 0)
        return {};
    const File &f = m_files.at(fi);
    if (ci < 0)
        return QDir::toNativeSeparators(f.data.file);
    const FileSearch::Change &c = f.data.changes.at(ci);
    return QStringLiteral("%1(%2): %3  →  %4")
        .arg(QDir::toNativeSeparators(f.data.file))
        .arg(c.line)
        .arg(c.before.trimmed(), c.after.trimmed());
}

// ------------------------------------------------------------ header

TickAllHeader::TickAllHeader(QWidget *parent) : QHeaderView(Qt::Horizontal, parent)
{
    setObjectName(QStringLiteral("findResults.header"));
    setSectionsClickable(true);
    setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);   // like QTreeView's own header
}

void TickAllHeader::setPreview(ReplacePreviewModel *model)
{
    if (m_preview)
        disconnect(m_preview, nullptr, this, nullptr);
    m_preview = model;
    if (model)
        connect(model, &ReplacePreviewModel::tickedChanged, viewport(), qOverload<>(&QWidget::update));
    viewport()->update();
}

QRect TickAllHeader::checkBoxRect(const QRect &section) const
{
    QStyleOptionButton opt;
    const QRect box = style()->subElementRect(QStyle::SE_CheckBoxIndicator, &opt, this);
    return QRect(section.left() + 6, section.center().y() - box.height() / 2, box.width(), box.height());
}

QRect TickAllHeader::checkBoxRect() const
{
    const int x = sectionViewportPosition(0);
    return checkBoxRect(QRect(x, 0, sectionSize(0), height()));
}

void TickAllHeader::paintSection(QPainter *painter, const QRect &rect, int logicalIndex) const
{
    if (logicalIndex != 0 || !m_preview) {
        QHeaderView::paintSection(painter, rect, logicalIndex);
        return;
    }
    QStyleOptionHeader opt;
    initStyleOption(&opt);
    initStyleOptionForIndex(&opt, logicalIndex);
    opt.rect = rect;
    painter->save();
    style()->drawControl(QStyle::CE_HeaderSection, &opt, painter, this);
    QStyleOptionButton box;
    box.rect = checkBoxRect(rect);
    box.state = QStyle::State_Enabled;
    switch (m_preview->allState()) {
    case Qt::Checked: box.state |= QStyle::State_On; break;
    case Qt::PartiallyChecked: box.state |= QStyle::State_NoChange; break;
    case Qt::Unchecked: box.state |= QStyle::State_Off; break;
    }
    if (m_preview->total() == 0)
        box.state &= ~QStyle::State_Enabled;
    style()->drawPrimitive(QStyle::PE_IndicatorCheckBox, &box, painter, this);
    opt.rect = rect.adjusted(box.rect.right() - rect.left() + 6, 0, 0, 0);
    style()->drawControl(QStyle::CE_HeaderLabel, &opt, painter, this);
    painter->restore();
}

void TickAllHeader::mousePressEvent(QMouseEvent *event)
{
    if (m_preview && m_preview->total() > 0 && checkBoxRect().contains(event->position().toPoint())) {
        m_preview->setAllTicked(m_preview->allState() != Qt::Checked);
        return;
    }
    QHeaderView::mousePressEvent(event);
}

bool TickAllHeader::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip && m_preview) {
        auto *he = static_cast<QHelpEvent *>(event);
        if (checkBoxRect().contains(he->pos())) {
            const QString tip = m_preview->total() == 0
                                    ? tr("Tick or untick all changes") + QLatin1Char('\n') + tr("There are no changes")
                                : m_preview->allState() == Qt::Checked ? tr("Untick all changes")
                                                                       : tr("Tick all changes");
            QToolTip::showText(he->globalPos(), tip, this, checkBoxRect());
            return true;
        }
    }
    return QHeaderView::event(event);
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
        const QVariantList ranges = index.data(FindResultsModel::RangesRole).toList();
        // A match beyond the right edge: shift the text left (with "…") so it shows.
        int shift = 0;
        QString shown = text;
        if (!ranges.isEmpty()) {
            const QPoint first = ranges.first().toPoint();
            const int matchEnd = fm.horizontalAdvance(text.left(first.x() + std::max(0, first.y())));
            if (matchEnd > rect.width() && first.x() > 0) {
                const QString ellipsis = QStringLiteral("\u2026");
                int from = first.x();
                // Keep a little context before the match.
                while (from > 0 && fm.horizontalAdvance(text.mid(from - 1, first.x() - from + 1)) < rect.width() / 4)
                    --from;
                shown = ellipsis + text.mid(from);
                shift = fm.horizontalAdvance(text.left(from)) - fm.horizontalAdvance(ellipsis);
            }
        }
        painter->save();
        painter->setClipRect(rect);
        const QVariant colour = index.data(FindResultsModel::MarkColourRole);
        const QColor mark = colour.isValid() ? colour.value<QColor>() : QColor(255, 190, 0, 110);
        for (const QVariant &v : ranges) {
            const QPoint r = v.toPoint();
            if (r.x() < 0 || r.y() <= 0)
                continue;
            const int x = rect.left() - shift + fm.horizontalAdvance(text.left(r.x()));
            const int w = fm.horizontalAdvance(text.mid(r.x(), r.y()));
            painter->fillRect(QRect(x, rect.top() + 1, w, rect.height() - 2), mark);
        }
        const bool selected = opt.state & QStyle::State_Selected;
        painter->setPen(opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
        painter->setFont(opt.font);
        painter->drawText(rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, shown);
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
    m_preview = new ReplacePreviewModel(this);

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
    m_replace = new QToolButton(body);
    m_replace->setObjectName(QStringLiteral("findResults.replaceSelected"));
    m_replace->setText(tr("&Replace Selected"));
    m_replace->setIcon(QIcon::fromTheme(QStringLiteral("edit-find-replace")));
    m_replace->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_replace->setAutoRaise(true);
    m_replace->hide();
    connect(m_replace, &QToolButton::clicked, this, &FindResultsPane::replaceSelectedRequested);
    connect(m_preview, &ReplacePreviewModel::tickedChanged, this, &FindResultsPane::updateReplaceButton);
    connect(m_stop, &QToolButton::clicked, m_searcher, &FileSearch::Searcher::cancel);
    connect(m_clear, &QToolButton::clicked, this, [this] {
        m_model->clear();
        m_preview->clear();
        m_request.preview = false;
        m_replace->hide();
        setStatus(QString());
        m_clear->setEnabled(false);
        m_clear->setToolTip(tr("Clear the results\nThere are no results"));
    });

    m_view = new QTreeView(body);
    m_view->setObjectName(QStringLiteral("findResults.list"));
    m_header = new TickAllHeader(m_view);
    m_view->setHeader(m_header);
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
    top->addWidget(m_replace);
    top->addWidget(m_stop);
    top->addWidget(m_clear);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addLayout(top);
    layout->addWidget(m_view);
    setWidget(body);

    connect(m_searcher, &FileSearch::Searcher::matchesFound, m_model, &FindResultsModel::append);
    connect(m_searcher, &FileSearch::Searcher::changesFound, m_preview, &ReplacePreviewModel::append);
    connect(m_searcher, &FileSearch::Searcher::progress, this, [this](const QString &file) {
        setStatus(tr("Searching for \"%1\": %2").arg(m_findText, QDir::toNativeSeparators(file)));
    });
    connect(m_searcher, &FileSearch::Searcher::finished, this, [this](const FileSearch::Summary &s) {
        m_stop->setEnabled(false);
        m_stop->setToolTip(tr("Stop the search\nNo search is running"));
        const bool any = m_model->rowCount() > 0 || m_preview->rowCount() > 0;
        updateReplaceButton();
        m_clear->setEnabled(any);
        m_clear->setToolTip(any ? tr("Clear the results") : tr("Clear the results\nThere are no results"));
        QString text;
        if (s.lines == 0)
            text = tr("Could not locate \"%1\" (%n file(s) searched).", nullptr, s.searched).arg(m_findText);
        else if (m_request.preview)
            text = tr("%1 changes in %2 files, taking %3 milliseconds. Untick what should stay, then Replace Selected.")
                       .arg(s.lines).arg(s.files).arg(s.milliseconds);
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
    m_preview->clear();
    m_request = request;
    const QString base = request.folders.size() == 1 && request.files.isEmpty()
                             ? QDir::cleanPath(QDir(request.folders.first()).absolutePath())
                             : QString();
    m_model->setBaseFolder(base);
    m_preview->setBaseFolder(base);
    m_header->setPreview(request.preview ? m_preview : nullptr);
    if (request.preview) {
        m_view->setModel(m_preview);
        m_view->setRootIsDecorated(true);
        m_view->setItemDelegateForColumn(ReplacePreviewModel::BeforeColumn, m_view->itemDelegateForColumn(FindResultsModel::TextColumn));
        m_view->setItemDelegateForColumn(ReplacePreviewModel::AfterColumn, m_view->itemDelegateForColumn(FindResultsModel::TextColumn));
        m_view->setColumnWidth(ReplacePreviewModel::WhereColumn, 260);
        // Before and After share the rest of the width.
        m_view->header()->setStretchLastSection(false);
        m_view->header()->setSectionResizeMode(ReplacePreviewModel::BeforeColumn, QHeaderView::Stretch);
        m_view->header()->setSectionResizeMode(ReplacePreviewModel::AfterColumn, QHeaderView::Stretch);
        m_replace->show();
    } else if (m_view->model() != m_model) {
        m_view->setModel(m_model);
        m_view->setRootIsDecorated(false);
        m_view->setItemDelegateForColumn(ReplacePreviewModel::AfterColumn, nullptr);
        m_view->header()->setSectionResizeMode(QHeaderView::Interactive);
        m_view->header()->setStretchLastSection(true);
        m_view->setColumnWidth(FindResultsModel::FileColumn, 260);
        m_view->setColumnWidth(FindResultsModel::LineColumn, 60);
        m_replace->hide();
    }
    updateReplaceButton();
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

void FindResultsPane::updateReplaceButton()
{
    const int ticked = m_preview->ticked();
    const bool running = m_searcher->isRunning();
    m_replace->setEnabled(ticked > 0 && !running);
    QString tip = tr("Replace the ticked changes (%1 of %2)").arg(ticked).arg(m_preview->total());
    if (running)
        tip += QLatin1Char('\n') + tr("Wait until the search has finished");
    else if (m_preview->total() == 0)
        tip = tr("Replace the ticked changes") + QLatin1Char('\n') + tr("There is nothing to replace");
    else if (ticked == 0)
        tip += QLatin1Char('\n') + tr("Tick at least one change");
    m_replace->setToolTip(tip);
}

void FindResultsPane::showReplaceOutcome(const QString &text, const QStringList &skipped)
{
    m_preview->clear();
    m_request.preview = false;
    m_header->setPreview(nullptr);
    m_replace->hide();
    m_clear->setEnabled(false);
    setStatus(text);
    m_status->setToolTip(skipped.isEmpty() ? QString() : tr("Skipped:\n") + skipped.mid(0, 30).join(QLatin1Char('\n')));
}

void FindResultsPane::activate(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    if (m_view->model() == m_preview) {
        const auto [fi, ci] = m_preview->position(index);
        if (fi < 0 || ci < 0)
            return;   // file row: expands/collapses
        const FileSearch::Change &c = m_preview->file(fi).changes.at(ci);
        emit openRequested(m_preview->file(fi).file, c.line, c.column, c.endLine, c.endColumn);
        return;
    }
    const FileSearch::Match &m = m_model->match(index.row());
    const int column = m.ranges.isEmpty() ? 0 : m.ranges.first().first;
    emit openRequested(m.file, m.line, column, std::max(m.endLine, m.line), m.endLine ? m.endColumn : column);
}

void FindResultsPane::copy(bool all)
{
    QStringList lines;
    if (m_view->model() == m_preview) {
        QModelIndexList rows;
        if (all) {
            for (int f = 0; f < m_preview->rowCount(); ++f)
                for (int c = 0; c < m_preview->rowCount(m_preview->index(f, 0)); ++c)
                    rows << m_preview->index(c, 0, m_preview->index(f, 0));
        } else {
            rows = m_view->selectionModel()->selectedRows();
        }
        for (const QModelIndex &i : std::as_const(rows))
            lines << m_preview->rowText(i);
    } else if (all) {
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
    // Two files among the selected results: compare them.
    QStringList files;
    if (m_view->model() == m_model)
        for (const QModelIndex &i : m_view->selectionModel()->selectedRows())
            if (!files.contains(m_model->match(i.row()).file))
                files << m_model->match(i.row()).file;
    QAction *compare = menu.addAction(tr("Co&mpare"), this, [this, files] { emit compareRequested(files.value(0), files.value(1)); });
    compare->setObjectName(QStringLiteral("findResults.compare"));
    compare->setEnabled(files.size() == 2);
    menu.addSeparator();
    QAction *copySel = menu.addAction(tr("&Copy"), this, [this] { copy(false); });
    copySel->setShortcut(QKeySequence::Copy);
    copySel->setEnabled(m_view->selectionModel()->hasSelection());
    QAction *copyAll = menu.addAction(tr("Copy &All"), this, [this] { copy(true); });
    copyAll->setEnabled(m_view->model()->rowCount() > 0);
    menu.addSeparator();
    QAction *clear = menu.addAction(tr("C&lear"), m_clear, &QToolButton::click);
    clear->setEnabled(m_clear->isEnabled());
    for (QAction *a : menu.actions())
        if (!a->isEnabled() && !a->isSeparator())
            a->setToolTip(a == open      ? tr("Right-click on a result")
                          : a == compare ? (m_view->model() == m_model
                                                ? tr("Select results from exactly two files (Ctrl+click) to compare them")
                                                : tr("Not available in the Replace in Files preview"))
                                         : tr("There are no results"));
    if (copySel->isEnabled() == false && m_view->model()->rowCount() > 0)
        copySel->setToolTip(tr("Select some results first"));
    menu.exec(m_view->viewport()->mapToGlobal(pos));
}

QJsonObject FindResultsPane::saveResults(int limit) const
{
    if (m_request.preview || m_searcher->isRunning() || m_model->rowCount() == 0)
        return {};
    QJsonArray rows;
    const int n = std::min(m_model->rowCount(), limit);
    for (int i = 0; i < n; ++i) {
        const FileSearch::Match &m = m_model->match(i);
        QJsonArray ranges;
        for (const auto &r : m.ranges)
            ranges.append(QJsonArray{r.first, r.second});
        rows.append(QJsonObject{{QStringLiteral("file"), m.file},
                                {QStringLiteral("line"), m.line},
                                {QStringLiteral("text"), m.text},
                                {QStringLiteral("ranges"), ranges},
                                {QStringLiteral("endLine"), m.endLine},
                                {QStringLiteral("endColumn"), m.endColumn}});
    }
    return QJsonObject{{QStringLiteral("find"), m_findText},
                       {QStringLiteral("base"), m_model->baseFolder()},
                       {QStringLiteral("status"), m_status->text()},
                       {QStringLiteral("matches"), rows}};
}

void FindResultsPane::restoreResults(const QJsonObject &json)
{
    const QJsonArray rows = json.value(QStringLiteral("matches")).toArray();
    if (rows.isEmpty())
        return;
    FileSearch::Request request;
    request.findText = json.value(QStringLiteral("find")).toString();
    m_request = request;
    m_model->clear();
    m_model->setBaseFolder(json.value(QStringLiteral("base")).toString());
    QVector<FileSearch::Match> matches;
    for (const QJsonValue &v : rows) {
        const QJsonObject o = v.toObject();
        FileSearch::Match m;
        m.file = o.value(QStringLiteral("file")).toString();
        m.line = o.value(QStringLiteral("line")).toInt();
        m.text = o.value(QStringLiteral("text")).toString();
        for (const QJsonValue &r : o.value(QStringLiteral("ranges")).toArray())
            m.ranges.append({r.toArray().at(0).toInt(), r.toArray().at(1).toInt()});
        m.endLine = o.value(QStringLiteral("endLine")).toInt();
        m.endColumn = o.value(QStringLiteral("endColumn")).toInt();
        matches.append(m);
    }
    m_model->append(matches);
    m_findText = request.findText;
    m_clear->setEnabled(true);
    setStatus(json.value(QStringLiteral("status")).toString());
}
