#include "app/DocumentTabBar.h"

#include <QStyle>

#include <QMdiSubWindow>

#include <QContextMenuEvent>
#include <QMouseEvent>

DocumentTabBar::DocumentTabBar(QWidget *parent) : QTabBar(parent)
{
    setObjectName(QStringLiteral("documentTabs"));
    setTabsClosable(true);
    setMovable(true);
    setExpanding(false);
    setDocumentMode(true);
    setElideMode(Qt::ElideMiddle);
    setUsesScrollButtons(true);
    setFocusPolicy(Qt::NoFocus);
    connect(this, &QTabBar::currentChanged, this, [this](int index) {
        if (QMdiSubWindow *e = editorAt(index))
            emit editorActivated(e);
    });
    connect(this, &QTabBar::tabCloseRequested, this, [this](int index) {
        if (QMdiSubWindow *e = editorAt(index))
            emit editorCloseRequested(e);
    });
}

void DocumentTabBar::addEditor(QMdiSubWindow *e)
{
    const QSignalBlocker block(this);
    const int i = addTab(e->windowTitle());
    setTabData(i, QVariant::fromValue(static_cast<QObject *>(e)));
    setTabToolTip(i, e->toolTip());
}

void DocumentTabBar::removeEditor(QMdiSubWindow *e)
{
    const int i = indexOf(e);
    if (i >= 0) {
        const QSignalBlocker block(this);
        removeTab(i);
    }
}

void DocumentTabBar::updateEditor(QMdiSubWindow *e)
{
    const int i = indexOf(e);
    if (i < 0)
        return;
    if (tabText(i) != e->windowTitle())
        setTabText(i, e->windowTitle());
    setTabToolTip(i, e->toolTip());
    // Session restore: a warning icon when the file changed on disk since
    // the unsaved edits; greyed when the file is missing.
    const bool warning = e->property("pnqtDiskWarning").toBool();
    setTabIcon(i, warning ? style()->standardIcon(QStyle::SP_MessageBoxWarning) : QIcon());
    setTabTextColor(i, e->property("pnqtMissing").toBool() ? palette().color(QPalette::Disabled, QPalette::WindowText)
                                                           : QColor());
}

void DocumentTabBar::setCurrentEditor(QMdiSubWindow *e)
{
    const int i = indexOf(e);
    if (i >= 0 && i != currentIndex()) {
        const QSignalBlocker block(this);
        setCurrentIndex(i);
    }
}

QMdiSubWindow *DocumentTabBar::editorAt(int index) const
{
    if (index < 0 || index >= count())
        return nullptr;
    return qobject_cast<QMdiSubWindow *>(tabData(index).value<QObject *>());
}

int DocumentTabBar::indexOf(QMdiSubWindow *e) const
{
    // Raw pointer comparison: also called from QObject::destroyed, when the
    // QMdiSubWindow part of the object is already gone (qobject_cast fails).
    const QObject *target = e;
    for (int i = 0; i < count(); ++i)
        if (tabData(i).value<QObject *>() == target)
            return i;
    return -1;
}

void DocumentTabBar::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        if (QMdiSubWindow *e = editorAt(tabAt(event->position().toPoint()))) {
            emit editorCloseRequested(e);
            return;
        }
    }
    QTabBar::mouseReleaseEvent(event);
}

void DocumentTabBar::contextMenuEvent(QContextMenuEvent *event)
{
    if (QMdiSubWindow *e = editorAt(tabAt(event->pos()))) {
        emit editorActivated(e);
        emit editorContextMenu(e, event->globalPos());
    }
}
