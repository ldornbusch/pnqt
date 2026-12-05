#include "app/DocumentTabBar.h"

#include "editor/MiniToolBar.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QMdiSubWindow>
#include <QMouseEvent>
#include <QProxyStyle>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

namespace {

// Qt's scroll arrows get no width (DocumentTabStrip shows PN's fixed ones),
// and the tabs are as thin as PN's: little space above and below the text.
class NoScrollerStyle : public QProxyStyle {
public:
    using QProxyStyle::QProxyStyle;
    int pixelMetric(PixelMetric m, const QStyleOption *opt, const QWidget *w) const override
    {
        if (m == PM_TabBarScrollButtonWidth)
            return 0;
        if (m == PM_TabBarTabVSpace)
            return 4;
        return QProxyStyle::pixelMetric(m, opt, w);
    }
};

} // namespace

DocumentTabBar::DocumentTabBar(QWidget *parent) : QTabBar(parent)
{
    setObjectName(QStringLiteral("documentTabs"));
    setTabsClosable(false);   // PN: one close button at the end of the strip
    setMovable(true);
    setExpanding(false);
    setDocumentMode(true);
    setElideMode(Qt::ElideNone);   // PN: full names, the strip scrolls
    setUsesScrollButtons(true);
    setFocusPolicy(Qt::NoFocus);
    // PN: the selected tab in bold (QTabBar has no per-tab font; this sheet
    // touches nothing else, the style still draws the tabs).
    setStyleSheet(QStringLiteral("QTabBar::tab:selected { font-weight: bold; }"));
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
    // PN shows write protection as a lock on the tab, not as text.
    const bool readOnly = e->property("pnqtReadOnly").toBool();
    QString text = e->windowTitle();
    if (readOnly)
        text.remove(e->property("pnqtReadOnlySuffix").toString());
    if (tabText(i) != text)
        setTabText(i, text);
    setTabToolTip(i, e->toolTip());
    // Session restore: a warning icon when the file changed on disk since
    // the unsaved edits; greyed when the file is missing.
    const bool warning = e->property("pnqtDiskWarning").toBool();
    setTabIcon(i, warning    ? style()->standardIcon(QStyle::SP_MessageBoxWarning)
                  : readOnly ? MiniToolBar::lockIcon(palette())
                             : QIcon());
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

void DocumentTabBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (QMdiSubWindow *e = editorAt(tabAt(event->position().toPoint())))
            emit editorCloseRequested(e);
        else
            emit newDocumentRequested();
        return;
    }
    QTabBar::mouseDoubleClickEvent(event);
}

void DocumentTabBar::contextMenuEvent(QContextMenuEvent *event)
{
    if (QMdiSubWindow *e = editorAt(tabAt(event->pos()))) {
        emit editorActivated(e);
        emit editorContextMenu(e, event->globalPos());
    }
}

// ------------------------------------------------------------ DocumentTabStrip

DocumentTabStrip::DocumentTabStrip(QWidget *parent)
    : QWidget(parent), m_tabs(new DocumentTabBar(this)), m_left(new QToolButton(this)), m_right(new QToolButton(this)),
      m_close(new QToolButton(this))
{
    setObjectName(QStringLiteral("documentTabStrip"));
    auto *noScroller = new NoScrollerStyle;
    noScroller->setParent(m_tabs);
    m_tabs->setStyle(noScroller);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 2, 0);
    layout->setSpacing(0);
    layout->addWidget(m_tabs, 1);
    m_left->setObjectName(QStringLiteral("documentTabs.scrollLeft"));
    m_right->setObjectName(QStringLiteral("documentTabs.scrollRight"));
    m_close->setObjectName(QStringLiteral("documentTabs.close"));
    m_left->setArrowType(Qt::LeftArrow);
    m_right->setArrowType(Qt::RightArrow);
    m_left->setToolTip(tr("Scroll Left"));
    m_right->setToolTip(tr("Scroll Right"));
    for (QToolButton *b : {m_left, m_right, m_close}) {
        b->setAutoRaise(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setIconSize(QSize(10, 10));
        b->setFixedSize(16, 16);
        layout->addWidget(b, 0, Qt::AlignVCenter);
    }
    connect(m_left, &QToolButton::clicked, this, [this] {
        if (m_qtLeft)
            m_qtLeft->click();
    });
    connect(m_right, &QToolButton::clicked, this, [this] {
        if (m_qtRight)
            m_qtRight->click();
    });
    findQtArrows();
    m_tabs->installEventFilter(this);
    updateArrows();
}

void DocumentTabStrip::setCloseAction(QAction *close)
{
    m_close->setDefaultAction(close);
}

void DocumentTabStrip::findQtArrows()
{
    // Qt names them; the arrow type is only set once they are laid out.
    m_qtLeft = m_tabs->findChild<QToolButton *>(QStringLiteral("ScrollLeftButton"), Qt::FindDirectChildrenOnly);
    m_qtRight = m_tabs->findChild<QToolButton *>(QStringLiteral("ScrollRightButton"), Qt::FindDirectChildrenOnly);
    for (QToolButton *b : {m_qtLeft, m_qtRight})
        if (b)
            b->installEventFilter(this);
}

bool DocumentTabStrip::eventFilter(QObject *watched, QEvent *event)
{
    // QTabBar shows its arrows when the tabs overflow and enables each one
    // when it can scroll that way; ours follow.
    // The tab bar repaints after every scroll and relayout: cheap to follow.
    if (watched == m_tabs && event->type() == QEvent::Paint)
        updateArrows();
    if (watched == m_qtLeft || watched == m_qtRight) {
        switch (event->type()) {
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::EnabledChange:
            QTimer::singleShot(0, this, &DocumentTabStrip::updateArrows);
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void DocumentTabStrip::updateArrows()
{
    const bool overflow = m_qtLeft && !m_qtLeft->isHidden();
    const bool left = overflow && m_qtLeft->isEnabled();
    const bool right = overflow && m_qtRight && m_qtRight->isEnabled();
    if (left == m_left->isEnabled() && right == m_right->isEnabled() && !m_left->toolTip().isEmpty())
        return;
    m_left->setEnabled(left);
    m_right->setEnabled(right);
    // UI rule: a disabled control says why.
    m_left->setToolTip(m_left->isEnabled() ? tr("Scroll Left")
                                           : tr("Scroll Left\nAll tabs are visible or the first one is shown"));
    m_right->setToolTip(m_right->isEnabled() ? tr("Scroll Right")
                                             : tr("Scroll Right\nAll tabs are visible or the last one is shown"));
    // Qt's own arrows have no width, but some styles still count them as
    // shown: they say the same.
    if (m_qtLeft)
        m_qtLeft->setToolTip(m_left->toolTip());
    if (m_qtRight)
        m_qtRight->setToolTip(m_right->toolTip());
}
