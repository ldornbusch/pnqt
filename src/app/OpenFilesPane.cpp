#include "app/OpenFilesPane.h"

#include "editor/EditorChild.h"

#include <QDir>
#include <QListWidget>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QStyle>

namespace {

constexpr int kWindowRole = Qt::UserRole;

QIcon stateIcon(QStyle *style, const char *name, QStyle::StandardPixmap fallback)
{
    return QIcon::fromTheme(QString::fromLatin1(name), style->standardIcon(fallback));
}

} // namespace

OpenFilesPane::OpenFilesPane(QMdiArea *mdi, QWidget *parent)
    : QDockWidget(tr("Open Files"), parent), m_mdi(mdi), m_list(new QListWidget(this))
{
    setObjectName(QStringLiteral("dock.openFiles"));
    m_list->setObjectName(QStringLiteral("openFiles.list"));
    m_list->setUniformItemSizes(true);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setToolTip(tr("Open documents, newest first. Click to switch; right-click for the tab menu"));
    setWidget(m_list);

    // Newest at the top, like PN.
    QList<QMdiSubWindow *> windows = mdi->subWindowList(QMdiArea::CreationOrder);
    for (QMdiSubWindow *w : std::as_const(windows))
        addWindow(w);

    connect(m_list, &QListWidget::itemClicked, this, &OpenFilesPane::activate);
    connect(m_list, &QListWidget::itemActivated, this, &OpenFilesPane::activate);   // Enter, double-click
    connect(m_list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QListWidgetItem *item = m_list->itemAt(pos);
        if (!item)
            return;
        activate(item);
        if (QMdiSubWindow *w = windowAt(m_list->row(item)))
            emit contextMenuRequested(w, m_list->viewport()->mapToGlobal(pos));
    });
    connect(mdi, &QMdiArea::subWindowActivated, this, &OpenFilesPane::follow);
    follow(mdi->activeSubWindow());
}

QMdiSubWindow *OpenFilesPane::windowAt(int row) const
{
    QListWidgetItem *item = m_list->item(row);
    return item ? qobject_cast<QMdiSubWindow *>(item->data(kWindowRole).value<QObject *>()) : nullptr;
}

QListWidgetItem *OpenFilesPane::itemFor(const QMdiSubWindow *w) const
{
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(kWindowRole).value<QObject *>() == w)
            return m_list->item(i);
    return nullptr;
}

void OpenFilesPane::addWindow(QMdiSubWindow *w)
{
    if (!w || itemFor(w))
        return;
    auto *item = new QListWidgetItem;
    item->setData(kWindowRole, QVariant::fromValue<QObject *>(w));
    m_list->insertItem(0, item);
    update(w);
    if (auto *e = qobject_cast<EditorChild *>(w))
        connect(e, &EditorChild::stateChanged, this, [this, w] { update(w); });
    connect(w, &QWidget::windowTitleChanged, this, [this, w] { update(w); });
    connect(w, &QObject::destroyed, this, [this, w] { delete itemFor(w); });
}

void OpenFilesPane::update(QMdiSubWindow *w)
{
    QListWidgetItem *item = itemFor(w);
    if (!item)
        return;
    QString title = w->windowTitle();
    title.remove(QStringLiteral("[*]"));
    QString tip = title;
    QIcon icon = stateIcon(style(), "text-x-generic", QStyle::SP_FileIcon);
    if (auto *e = qobject_cast<EditorChild *>(w)) {
        title = e->filePath().isEmpty() ? title : QFileInfo(e->filePath()).fileName();
        if (!e->filePath().isEmpty())
            tip = QDir::toNativeSeparators(e->filePath());
        if (e->isReadOnly()) {
            icon = stateIcon(style(), "object-locked", QStyle::SP_MessageBoxWarning);
            tip += tr("\nRead-only");
        } else if (e->isModified()) {
            icon = stateIcon(style(), "document-save", QStyle::SP_DialogSaveButton);
            title += QLatin1Char('*');
            tip += tr("\nModified");
        }
    }
    item->setText(title);
    item->setToolTip(tip);
    item->setIcon(icon);
}

void OpenFilesPane::activate(QListWidgetItem *item)
{
    QMdiSubWindow *w = item ? windowAt(m_list->row(item)) : nullptr;
    if (!w)
        return;
    if (w->isMinimized())
        w->showNormal();
    m_mdi->setActiveSubWindow(w);
    if (auto *e = qobject_cast<EditorChild *>(w))
        e->editor()->setFocus();
}

void OpenFilesPane::follow(QMdiSubWindow *w)
{
    QListWidgetItem *item = itemFor(w);
    const QSignalBlocker block(m_list);
    m_list->setCurrentItem(item);
    if (item)
        m_list->scrollToItem(item);
}
