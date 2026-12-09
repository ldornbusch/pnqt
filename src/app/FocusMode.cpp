#include "app/FocusMode.h"
#include "app/CommandText.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QApplication>
#include <QDockWidget>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSizeGrip>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

// ------------------------------------------------------------ FocusPanel

FocusPanel::FocusPanel(const QString &title, QWidget *content, bool resizable, QWidget *parent)
    : QFrame(parent), m_content(content)
{
    setObjectName(QStringLiteral("focusPanel"));
    setFrameShape(QFrame::StyledPanel);
    setAutoFillBackground(true);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(2, 2, 2, 2);
    v->setSpacing(1);
    m_title = new QWidget(this);
    m_title->setObjectName(QStringLiteral("focusPanel.title"));
    m_title->setCursor(Qt::SizeAllCursor);
    m_title->setToolTip(tr("Drag to move"));
    auto *h = new QHBoxLayout(m_title);
    h->setContentsMargins(4, 0, 0, 0);
    auto *label = new QLabel(title, m_title);
    QFont f = label->font();
    f.setPointSizeF(f.pointSizeF() * 0.9);
    label->setFont(f);
    h->addWidget(label, 1);
    auto *close = new QToolButton(m_title);
    close->setObjectName(QStringLiteral("focusPanel.close"));
    close->setAutoRaise(true);
    close->setText(QStringLiteral("✕"));
    close->setToolTip(tr("Hide this panel (it comes back when you leave focus mode)"));
    connect(close, &QToolButton::clicked, this, &QWidget::hide);
    h->addWidget(close);
    m_title->installEventFilter(this);
    v->addWidget(m_title);
    content->setParent(this);
    v->addWidget(content, 1);
    content->show();
    if (resizable) {
        auto *grip = new QSizeGrip(this);
        grip->setToolTip(tr("Drag to resize"));
        v->addWidget(grip, 0, Qt::AlignRight | Qt::AlignBottom);
    }
}

QWidget *FocusPanel::takeContent()
{
    QWidget *c = m_content;
    m_content = nullptr;
    if (c) {
        layout()->removeWidget(c);
        c->setParent(nullptr);
    }
    return c;
}

bool FocusPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_title) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton) {
                m_dragging = true;
                m_dragOffset = me->globalPosition().toPoint() - pos();
                raise();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove && m_dragging) {
            auto *me = static_cast<QMouseEvent *>(event);
            QPoint p = me->globalPosition().toPoint() - m_dragOffset;
            // Stay inside the window.
            if (QWidget *pw = parentWidget()) {
                p.setX(std::clamp(p.x(), 0, std::max(0, pw->width() - width())));
                p.setY(std::clamp(p.y(), 0, std::max(0, pw->height() - height())));
            }
            move(p);
            return true;
        } else if (event->type() == QEvent::MouseButtonRelease && m_dragging) {
            m_dragging = false;
            return true;
        }
    }
    return QFrame::eventFilter(watched, event);
}

// ------------------------------------------------------------ FocusMode

FocusMode::FocusMode(QMainWindow *window) : QObject(window), m_window(window)
{
    m_exit = new QToolButton(window);
    m_exit->setObjectName(QStringLiteral("focus.exit"));
    m_exit->setText(QStringLiteral("✕"));
    CommandText::keepToolTip(m_exit, [] {
        const QString key = CommandText::shortcut(QStringLiteral("view.focusMode"));
        return tr("Leave focus mode (%1)").arg(key.isEmpty() ? QStringLiteral("Esc") : QStringLiteral("Esc, ") + key);
    });
    m_exit->setAutoRaise(true);
    m_exit->setFixedSize(32, 32);
    QFont f = m_exit->font();
    f.setPointSizeF(f.pointSizeF() * 1.3);
    m_exit->setFont(f);
    m_exit->hide();
    m_exitOpacity = new QGraphicsOpacityEffect(m_exit);
    m_exitOpacity->setOpacity(0.0);
    m_exit->setGraphicsEffect(m_exitOpacity);
    m_exitFade = new QPropertyAnimation(m_exitOpacity, "opacity", this);
    m_exitFade->setDuration(180);
    connect(m_exit, &QToolButton::clicked, this, &FocusMode::leave);

    m_tracker = new QTimer(this);
    m_tracker->setInterval(120);
    connect(m_tracker, &QTimer::timeout, this, [this] {
        track(m_window->mapFromGlobal(QCursor::pos()));
        adoptNewDocks();
    });
}

FocusMode::~FocusMode()
{
    // The owner leaves focus mode before tearing the window down; here the
    // window may already be half destroyed, so only stop listening.
    if (m_active)
        qApp->removeEventFilter(this);
}

QList<FocusPanel *> FocusMode::panels() const
{
    QList<FocusPanel *> out;
    for (const Moved &m : m_moved)
        if (m.panel)
            out << m.panel;
    return out;
}

bool FocusMode::menuBarShown() const
{
    return m_window->menuBar()->isVisible();
}

QRect FocusMode::placed(const QRect &before, const QSize &oldSize, const QSize &panelSize) const
{
    // Keep the distance to the nearest window edge; scale along the edge.
    QWidget *area = m_window->centralWidget();
    const QSize now = area->size();
    const double sx = oldSize.width() > 0 ? double(now.width()) / oldSize.width() : 1.0;
    const double sy = oldSize.height() > 0 ? double(now.height()) / oldSize.height() : 1.0;
    const int left = before.left(), right = oldSize.width() - before.right();
    const int top = before.top(), bottom = oldSize.height() - before.bottom();
    QSize size = panelSize.boundedTo(now);
    int x = left <= right ? left : now.width() - right - size.width();
    int y = top <= bottom ? top : now.height() - bottom - size.height();
    // Along the edge: scaled position.
    if (std::min(left, right) <= std::min(top, bottom))
        y = int(before.top() * sy);
    else
        x = int(before.left() * sx);
    x = std::clamp(x, 0, std::max(0, now.width() - size.width()));
    y = std::clamp(y, 0, std::max(0, now.height() - size.height()));
    return QRect(QPoint(x, y), size);
}

void FocusMode::adopt(QDockWidget *dock, const QRect &before, const QSize &oldSize)
{
    QWidget *content = dock->widget();
    if (!content)
        return;
    Moved m;
    m.dock = dock;
    m.content = content;
    dock->setWidget(nullptr);   // the dock keeps nothing; the panel gets it
    auto *panel = new FocusPanel(dock->windowTitle(), content, true, m_window->centralWidget());
    panel->setObjectName(QStringLiteral("focusPanel.") + dock->objectName());
    dock->hide();
    const QSize size(std::max(before.width(), 180), std::max(before.height(), 120));
    panel->setGeometry(placed(before, oldSize, size));
    panel->show();
    panel->raise();
    m.panel = panel;
    m_moved << m;
}

void FocusMode::adopt(QToolBar *tb, const QRect &before, const QSize &oldSize)
{
    Moved m;
    m.toolBar = tb;
    m.toolBarArea = m_window->toolBarArea(tb);
    m_window->removeToolBar(tb);
    auto *panel = new FocusPanel(tb->windowTitle(), tb, false, m_window->centralWidget());
    panel->setObjectName(QStringLiteral("focusPanel.") + tb->objectName());
    tb->show();
    panel->adjustSize();
    panel->setGeometry(placed(before, oldSize, panel->sizeHint()));
    panel->show();
    panel->raise();
    m.panel = panel;
    m_moved << m;
}

void FocusMode::enter()
{
    if (m_active)
        return;
    m_active = true;
    m_windowState = m_window->windowState();
    m_geometry = m_window->saveGeometry();
    m_state = m_window->saveState();
    m_menuVisible = m_window->menuBar()->isVisible();
    m_statusVisible = m_window->statusBar()->isVisible();

    // Where things are now, relative to the central area's future (0,0).
    const QSize oldSize = m_window->size();
    struct Item {
        QDockWidget *dock = nullptr;
        QToolBar *tb = nullptr;
        QRect rect;
    };
    QList<Item> items;
    for (QDockWidget *d : m_window->findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly))
        if (d->isVisible() && !d->isFloating())
            items.append({d, nullptr, d->geometry()});
    for (QToolBar *t : m_window->findChildren<QToolBar *>(Qt::FindDirectChildrenOnly))
        if (t->isVisible() && !t->isFloating())
            items.append({nullptr, t, t->geometry()});
    // Floating docks are top-level windows already: they stay as they are.

    m_window->menuBar()->hide();
    m_window->statusBar()->hide();
    for (const Item &i : items) {
        if (i.dock)
            i.dock->hide();
        if (i.tb)
            i.tb->hide();
    }
    m_window->showFullScreen();
    // The panels are placed once the window has its full-screen size.
    QApplication::processEvents();
    if (QScreen *s = m_window->screen(); s && m_window->size() != s->size() && !m_window->isFullScreen())
        m_window->resize(s->size());
    for (const Item &i : items) {
        if (i.dock)
            adopt(i.dock, i.rect, oldSize);
        else
            adopt(i.tb, i.rect, oldSize);
    }
    m_exit->move(m_window->width() - m_exit->width() - 6, 6);
    m_exit->show();
    m_exit->raise();
    m_exitOpacity->setOpacity(0.0);
    m_exitShown = false;
    qApp->installEventFilter(this);
    m_window->installEventFilter(this);
    m_tracker->start();
    emit activeChanged(true);
}

void FocusMode::leave()
{
    if (!m_active)
        return;
    m_active = false;
    m_tracker->stop();
    qApp->removeEventFilter(this);
    m_window->removeEventFilter(this);
    m_exit->hide();
    m_menuAuto = false;
    // Give everything back, then restore the saved layout exactly.
    for (const Moved &m : std::as_const(m_moved)) {
        if (m.toolBar) {
            if (m.panel)
                m.panel->takeContent();
            m_window->addToolBar(m.toolBarArea, m.toolBar);
        } else if (m.dock && m.panel) {
            QWidget *c = m.panel->takeContent();
            if (c)
                m.dock->setWidget(c);
        }
        if (m.panel)
            m.panel->deleteLater();
    }
    m_moved.clear();
    m_window->menuBar()->setVisible(m_menuVisible);
    m_window->statusBar()->setVisible(m_statusVisible);
    m_window->setWindowState(m_windowState);
    if (!(m_windowState & (Qt::WindowMaximized | Qt::WindowFullScreen)))
        m_window->restoreGeometry(m_geometry);
    m_window->restoreState(m_state);
    m_window->show();
    emit activeChanged(false);
}

void FocusMode::adoptNewDocks()
{
    // A pane opened during focus mode (e.g. Alt+F7) becomes a panel too.
    for (QDockWidget *d : m_window->findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly)) {
        if (!d->isVisible() || d->isFloating())
            continue;
        bool known = false;
        for (const Moved &m : std::as_const(m_moved))
            if (m.dock == d && m.panel) {
                known = true;
                d->hide();
                m.panel->show();
                m.panel->raise();
            }
        if (!known) {
            const QRect r = d->geometry();
            adopt(d, r, m_window->size());
        }
    }
}

void FocusMode::showExit(bool show)
{
    if (show == m_exitShown)
        return;
    m_exitShown = show;
    m_exitFade->stop();
    m_exitFade->setStartValue(m_exitOpacity->opacity());
    m_exitFade->setEndValue(show ? 1.0 : 0.0);
    m_exitFade->start();
    if (show)
        m_exit->raise();
}

void FocusMode::track(const QPoint &pos)
{
    if (!m_active)
        return;
    const QRect corner(m_window->width() - 160, 0, 160, 120);
    showExit(corner.contains(pos) || m_exit->underMouse());
    QMenuBar *mb = m_window->menuBar();
    if (!mb->isVisible() && pos.y() >= 0 && pos.y() <= 2 && pos.x() >= 0 && pos.x() < m_window->width()) {
        m_menuAuto = true;
        mb->show();
    } else if (m_menuAuto && mb->isVisible() && !mb->activeAction() && !QApplication::activePopupWidget()
               && pos.y() > mb->height() + 24) {
        m_menuAuto = false;
        mb->hide();
    }
}

bool FocusMode::escapeIsFree() const
{
    if (QApplication::activePopupWidget() || QApplication::activeModalWidget())
        return false;
    QWidget *f = QApplication::focusWidget();
    if (!f)
        return true;
    if (f->window() != m_window)
        return false;
    if (auto *sci = qobject_cast<ScintillaEditBase *>(f)) {
        // Esc cancels autocomplete, call tips and extra carets first.
        return sci->send(SCI_AUTOCACTIVE) == 0 && sci->send(SCI_CALLTIPACTIVE) == 0 && sci->send(SCI_GETSELECTIONS) == 1;
    }
    // Text boxes (quick find, filters) close or clear themselves with Esc.
    if (qobject_cast<QLineEdit *>(f))
        return false;
    return true;
}

bool FocusMode::eventFilter(QObject *watched, QEvent *event)
{
    if (!m_active)
        return false;
    switch (event->type()) {
    case QEvent::KeyPress: {
        auto *ke = static_cast<QKeyEvent *>(event);
        m_altAlone = ke->key() == Qt::Key_Alt && ke->modifiers() == Qt::AltModifier;
        if (ke->key() == Qt::Key_Escape && ke->modifiers() == Qt::NoModifier && escapeIsFree()) {
            leave();
            return true;
        }
        break;
    }
    case QEvent::KeyRelease: {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Alt && m_altAlone && !ke->isAutoRepeat()) {
            // Alt alone: the menu bar, with keyboard focus on it.
            m_altAlone = false;
            QMenuBar *mb = m_window->menuBar();
            if (!mb->isVisible()) {
                m_menuAuto = true;
                mb->show();
                if (!mb->actions().isEmpty())
                    mb->setActiveAction(mb->actions().first());
            } else if (m_menuAuto) {
                m_menuAuto = false;
                mb->hide();
            }
        }
        break;
    }
    case QEvent::Resize:
        if (watched == m_window)
            m_exit->move(m_window->width() - m_exit->width() - 6, 6);
        break;
    default:
        break;
    }
    return false;
}
