#include "guidance/Guidance.h"

#include "app/MainWindow.h"
#include "features/JumpToDialog.h"
#include "prefs/PreferencesDialog.h"
#include "prefs/Registry.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace Guidance {

namespace {

QString plain(QString s)
{
    s.remove(QLatin1Char('&'));
    if (s.endsWith(QLatin1String("...")))
        s.chop(3);
    return s.trimmed();
}

// The toggle command of a pane (docks are created on first use).
const QList<QPair<QString, QString>> &paneCommands()
{
    static const QList<QPair<QString, QString>> list{
        {QStringLiteral("dock.projects"), QStringLiteral("view.windows.project")},
        {QStringLiteral("dock.textClips"), QStringLiteral("view.windows.textClips")},
        {QStringLiteral("dock.findResults"), QStringLiteral("view.windows.findResults")},
        {QStringLiteral("dock.tags"), QStringLiteral("view.windows.tags")},
        {QStringLiteral("dock.scripts"), QStringLiteral("view.windows.scripts")},
        {QStringLiteral("dock.fileBrowser"), QStringLiteral("view.windows.fileBrowser")},
        {QStringLiteral("dock.openFiles"), QStringLiteral("view.windows.openFiles")},
        {QStringLiteral("dock.output"), QStringLiteral("view.output")}};
    return list;
}

QWidget *findWidget(const QString &name)
{
    for (QWidget *top : QApplication::topLevelWidgets()) {
        if (!top->isVisible())
            continue;
        if (top->objectName() == name)
            return top;
        if (auto *w = top->findChild<QWidget *>(name); w && w->isVisible())
            return w;
    }
    return nullptr;
}

Prefs::PreferencesDialog *openOptions()
{
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *d = qobject_cast<Prefs::PreferencesDialog *>(top); d && d->isVisible())
            return d;
    return nullptr;
}

QString pagePath(const QString &pageId)
{
    QStringList titles;
    for (const Prefs::Page *p = Prefs::Registry::instance().page(pageId); p;
         p = p->parent.isEmpty() ? nullptr : Prefs::Registry::instance().page(p->parent))
        titles.prepend(p->title);
    return titles.join(QStringLiteral(" > "));
}

} // namespace

// ------------------------------------------------------------ Ring

Ring::Ring(QWidget *host) : QWidget(host)
{
    setObjectName(QStringLiteral("guidance.ring"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setGeometry(host->rect());
    m_pulse = new QVariantAnimation(this);
    m_pulse->setStartValue(0.0);
    m_pulse->setEndValue(1.0);
    m_pulse->setDuration(1100);
    m_pulse->setLoopCount(-1);
    connect(m_pulse, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_phase = v.toReal();
        update();
    });
    m_pulse->start();
}

void Ring::setTarget(const QRect &rect)
{
    if (parentWidget() && geometry() != parentWidget()->rect())
        setGeometry(parentWidget()->rect());
    m_target = rect;
    raise();
    update();
}

void Ring::paintEvent(QPaintEvent *)
{
    if (m_target.isNull())
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(m_target).adjusted(-3, -3, 3, 3);
    // A faint veil elsewhere (not inside menus, which are small anyway).
    if (!qobject_cast<QMenu *>(parentWidget())) {
        QPainterPath veil;
        veil.addRect(QRectF(rect()));
        QPainterPath hole;
        hole.addRoundedRect(r, 5, 5);
        p.fillPath(veil.subtracted(hole), QColor(0, 0, 0, 45));
    }
    QColor c = palette().color(QPalette::Highlight);
    if (c.lightnessF() < 0.35)
        c = c.lighter(160);
    // Pulsing glow outside, solid ring.
    const qreal wave = 0.5 - 0.5 * std::cos(m_phase * 2 * M_PI);
    QColor glow = c;
    glow.setAlphaF(float(0.45 * (1.0 - wave)));
    p.setPen(QPen(glow, 3 + 6 * wave));
    p.drawRoundedRect(r.adjusted(-2 * wave, -2 * wave, 2 * wave, 2 * wave), 6, 6);
    p.setPen(QPen(c, 3));
    p.drawRoundedRect(r, 5, 5);
}

// ------------------------------------------------------------ Callout

Callout::Callout(QWidget *host) : QFrame(host)
{
    setObjectName(QStringLiteral("guidance.callout"));
    setFrameShape(QFrame::StyledPanel);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, pal.color(QPalette::ToolTipBase));
    pal.setColor(QPalette::WindowText, pal.color(QPalette::ToolTipText));
    setPalette(pal);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(10, 8, 8, 8);
    // Whose words these are, when they are not ours.
    m_from = new QLabel(tr("Shown by the AI assistant:"), this);
    m_from->setObjectName(QStringLiteral("guidance.from"));
    QFont small = m_from->font();
    small.setItalic(true);
    m_from->setFont(small);
    m_from->hide();
    v->addWidget(m_from);
    auto *top = new QHBoxLayout;
    m_badge = new QLabel(this);
    m_badge->setObjectName(QStringLiteral("guidance.badge"));
    m_badge->setAlignment(Qt::AlignCenter);
    m_badge->setMinimumSize(24, 24);
    const QColor hl = palette().color(QPalette::Highlight);
    m_badge->setStyleSheet(QStringLiteral("QLabel { background: %1; color: %2; border-radius: 12px; font-weight: bold; padding: 0 6px; }")
                               .arg(hl.name(), palette().color(QPalette::HighlightedText).name()));
    top->addWidget(m_badge, 0, Qt::AlignTop);
    m_text = new QLabel(this);
    m_text->setObjectName(QStringLiteral("guidance.text"));
    m_text->setWordWrap(true);
    m_text->setTextFormat(Qt::PlainText);
    m_text->setMinimumWidth(220);
    m_text->setMaximumWidth(360);
    top->addWidget(m_text, 1);
    auto *close = new QToolButton(this);
    close->setObjectName(QStringLiteral("guidance.close"));
    close->setAutoRaise(true);
    close->setText(QStringLiteral("✕"));
    close->setToolTip(tr("Stop showing (Esc)"));
    connect(close, &QToolButton::clicked, this, &Callout::close);
    top->addWidget(close, 0, Qt::AlignTop);
    v->addLayout(top);
    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    m_back = new QToolButton(this);
    m_back->setObjectName(QStringLiteral("guidance.back"));
    m_back->setText(tr("Back"));
    m_back->setToolTip(tr("Previous step"));
    connect(m_back, &QToolButton::clicked, this, &Callout::back);
    buttons->addWidget(m_back);
    m_next = new QPushButton(tr("Next"), this);
    m_next->setObjectName(QStringLiteral("guidance.next"));
    m_next->setToolTip(tr("Next step"));
    connect(m_next, &QPushButton::clicked, this, &Callout::next);
    buttons->addWidget(m_next);
    v->addLayout(buttons);
}

void Callout::setStep(int index, int count, const QString &text, bool canGoBack, bool needsNext)
{
    m_badge->setText(count > 1 ? QStringLiteral("%1/%2").arg(index + 1).arg(count) : QString::number(index + 1));
    m_text->setText(text);
    m_back->setVisible(canGoBack);
    m_next->setText(index + 1 >= count ? tr("Done") : tr("Next"));
    m_next->setToolTip(needsNext ? (index + 1 >= count ? tr("Finish") : tr("Next step"))
                                 : tr("Skip: the guide also moves on when you do this step"));
    adjustSize();
}

void Callout::setFromAssistant(bool on)
{
    m_from->setVisible(on);
    adjustSize();
}

bool Callout::isFromAssistant() const
{
    return !m_from->isHidden();
}

QString Callout::text() const
{
    return m_text->text();
}

void Callout::placeNear(const QRect &target)
{
    QWidget *host = parentWidget();
    if (!host)
        return;
    adjustSize();
    const QSize s = size();
    const QRect area = host->rect().adjusted(6, 6, -6, -6);
    QPoint p;
    if (target.isNull()) {
        p = QPoint(area.center().x() - s.width() / 2, area.top() + 40);
    } else if (target.bottom() + 14 + s.height() <= area.bottom()) {
        p = QPoint(target.left(), target.bottom() + 14);                 // below
    } else if (target.top() - 14 - s.height() >= area.top()) {
        p = QPoint(target.left(), target.top() - 14 - s.height());       // above
    } else if (target.right() + 14 + s.width() <= area.right()) {
        p = QPoint(target.right() + 14, target.top());                    // right
    } else {
        p = QPoint(target.left() - 14 - s.width(), target.top());         // left
    }
    p.setX(std::clamp(p.x(), area.left(), std::max(area.left(), area.right() - s.width())));
    p.setY(std::clamp(p.y(), area.top(), std::max(area.top(), area.bottom() - s.height())));
    move(p);
    show();
    raise();
}

// ------------------------------------------------------------ Guide

Guide::Guide(MainWindow *window) : QObject(window), m_window(window)
{
    m_timer = new QTimer(this);
    m_timer->setInterval(120);
    connect(m_timer, &QTimer::timeout, this, &Guide::refresh);
    m_performTimer = new QTimer(this);
    m_performTimer->setSingleShot(true);
    m_performTimer->setInterval(1100);
    connect(m_performTimer, &QTimer::timeout, this, &Guide::performStep);
}

Guide::~Guide()
{
    disconnectStep();
    delete m_ring;
    delete m_callout;
}

QList<QMenu *> Guide::menuChain(QAction *action) const
{
    std::function<bool(QMenu *, QList<QMenu *> &)> walk = [&](QMenu *menu, QList<QMenu *> &chain) {
        chain.append(menu);
        for (QAction *a : menu->actions()) {
            if (a == action)
                return true;
            if (a->menu() && walk(a->menu(), chain))
                return true;
        }
        chain.removeLast();
        return false;
    };
    for (QAction *top : m_window->menuBar()->actions()) {
        QList<QMenu *> chain;
        if (top->menu() && walk(top->menu(), chain))
            return chain;
    }
    return {};
}

QString Guide::menuPath(QAction *action) const
{
    const QList<QMenu *> chain = menuChain(action);
    if (chain.isEmpty())
        return QString();
    QStringList titles;
    for (QMenu *m : chain)
        titles << plain(m->title());
    titles << plain(action->text());
    return titles.join(QStringLiteral(" > "));
}

QString Guide::defaultText(const QString &target) const
{
    const int colon = int(target.indexOf(QLatin1Char(':')));
    const QString kind = target.left(colon), id = target.mid(colon + 1);
    if (kind == QLatin1String("command")) {
        QAction *a = m_window->command(id);
        if (!a)
            return QString();
        QString t = tr("Choose \"%1\"").arg(plain(a->text()));
        const QString desc = a->property("pnqtDescription").toString();
        if (!desc.isEmpty())
            t += QStringLiteral(": ") + desc;
        if (!a->shortcut().isEmpty())
            t += QLatin1Char('\n') + tr("Shortcut: %1").arg(a->shortcut().toString(QKeySequence::NativeText));
        if (!a->isEnabled() && !a->property("pnqtReason").toString().isEmpty())
            t += QLatin1Char('\n') + tr("Not available right now: %1").arg(a->property("pnqtReason").toString());
        return t;
    }
    if (kind == QLatin1String("menu")) {
        const QStringList path = id.split(QLatin1Char('/'));
        return path.size() == 1 ? tr("Open the %1 menu").arg(path.last()) : tr("Point to %1").arg(path.last());
    }
    if (kind == QLatin1String("option") || kind == QLatin1String("setting")) {
        const Prefs::Option *o = Prefs::Registry::instance().option(id);
        if (!o)
            return QString();
        QString t = tr("Here is \"%1\" (%2)").arg(o->plainLabel(), pagePath(o->page));
        if (!o->help.isEmpty())
            t += QStringLiteral(".\n") + o->help;
        return t;
    }
    if (kind == QLatin1String("pane")) {
        for (const auto &pc : paneCommands())
            if (pc.first == id || pc.first == QStringLiteral("dock.") + id)
                if (QAction *a = m_window->command(pc.second))
                    return tr("This is the %1 pane").arg(plain(a->text()));
        return tr("This is the %1 pane").arg(id);
    }
    return QString();
}

QList<Step> Guide::expand(const QString &rawTarget, const QString &text, QString *error) const
{
    QString target = rawTarget.trimmed();
    auto &reg = Prefs::Registry::instance();
    if (!target.contains(QLatin1Char(':'))) {
        if (m_window->command(target))
            target = QStringLiteral("command:") + target;
        else if (reg.option(target))
            target = QStringLiteral("setting:") + target;
        else
            target = QStringLiteral("pane:") + target;
    }
    const int colon = int(target.indexOf(QLatin1Char(':')));
    const QString kind = target.left(colon), id = target.mid(colon + 1);
    QList<Step> out;
    auto fail = [&](const QString &why) {
        if (error)
            *error = why;
        return QList<Step>();
    };

    if (kind == QLatin1String("command")) {
        QAction *a = m_window->command(id);
        if (!a)
            return fail(tr("Unknown command %1.").arg(id));
        // A visible toolbar button: one step.
        for (QToolBar *tb : m_window->findChildren<QToolBar *>())
            if (QWidget *b = tb->widgetForAction(a); b && b->isVisible() && tb->isVisible())
                return {{target, text.isEmpty() ? defaultText(target) : text}};
        const QList<QMenu *> chain = menuChain(a);
        QStringList path;
        for (QMenu *m : chain) {
            path << plain(m->title());
            out.append({QStringLiteral("menu:") + path.join(QLatin1Char('/')), {}});
        }
        out.append({target, text});
    } else if (kind == QLatin1String("setting")) {
        if (!reg.option(id))
            return fail(tr("Unknown setting %1.").arg(id));
        out = expand(QStringLiteral("command:tools.options"), tr("Open Tools > Options"), error);
        out.append({QStringLiteral("option:") + id, text});
    } else if (kind == QLatin1String("pane")) {
        QString dockName, command;
        for (const auto &pc : paneCommands()) {
            QAction *a = m_window->command(pc.second);
            if (pc.first == id || pc.first == QStringLiteral("dock.") + id
                || (a && plain(a->text()).compare(id, Qt::CaseInsensitive) == 0)) {
                dockName = pc.first;
                command = pc.second;
            }
        }
        if (dockName.isEmpty())
            return fail(tr("Unknown pane %1 (panes: %2).").arg(id, [] {
                QStringList n;
                for (const auto &pc : paneCommands())
                    n << pc.first;
                return n.join(QStringLiteral(", "));
            }()));
        auto *dock = m_window->findChild<QDockWidget *>(dockName);
        if (!dock || !dock->isVisible())
            out = expand(QStringLiteral("command:") + command, QString(), error);
        out.append({QStringLiteral("pane:") + dockName, text});
    } else if (kind == QLatin1String("menu") || kind == QLatin1String("widget") || kind == QLatin1String("option")) {
        out.append({target, text});
    } else {
        return fail(tr("Unknown target %1 (use command:, setting:, pane:, menu: or widget:).").arg(rawTarget));
    }
    for (Step &s : out)
        if (s.text.isEmpty())
            s.text = defaultText(s.target);
    return out;
}

Guide::Resolved Guide::resolve(const QString &target) const
{
    Resolved r;
    const int colon = int(target.indexOf(QLatin1Char(':')));
    const QString kind = target.left(colon), id = target.mid(colon + 1);
    QMenuBar *bar = m_window->menuBar();
    auto menuByPath = [&](const QStringList &path, QAction **itemOut, QMenu **parentOut) -> QMenu * {
        QMenu *menu = nullptr, *parent = nullptr;
        QAction *item = nullptr;
        QList<QAction *> actions = bar->actions();
        for (const QString &title : path) {
            item = nullptr;
            for (QAction *a : actions)
                if (a->menu() && plain(a->text()) == title)
                    item = a;
            if (!item)
                return nullptr;
            parent = menu;
            menu = item->menu();
            actions = menu->actions();
        }
        *itemOut = item;
        *parentOut = parent;
        return menu;
    };

    if (kind == QLatin1String("command")) {
        QAction *a = m_window->command(id);
        if (!a)
            return r;
        r.action = a;
        for (QToolBar *tb : m_window->findChildren<QToolBar *>())
            if (QWidget *b = tb->widgetForAction(a); b && b->isVisible() && tb->isVisible()) {
                r.widget = b;
                return r;
            }
        const QList<QMenu *> chain = menuChain(a);
        if (!chain.isEmpty() && chain.last()->isVisible()) {
            r.widget = chain.last();
            r.rect = chain.last()->actionGeometry(a);
            r.menu = chain.last();
            chain.last()->setActiveAction(a);
        } else if (!chain.isEmpty() && bar->isVisible()) {
            r.widget = bar;   // the menus are closed: point at the first menu title
            r.rect = bar->actionGeometry(chain.first()->menuAction());
        }
    } else if (kind == QLatin1String("menu")) {
        QAction *item = nullptr;
        QMenu *parent = nullptr;
        QMenu *menu = menuByPath(id.split(QLatin1Char('/')), &item, &parent);
        if (!menu)
            return r;
        r.menu = menu;
        r.menuTitle = true;
        if (parent && parent->isVisible()) {
            r.widget = parent;
            r.rect = parent->actionGeometry(item);
            parent->setActiveAction(item);
        } else if (bar->isVisible()) {
            QAction *top = item;
            if (parent) {   // closed: point at the outermost title
                const QString first = id.section(QLatin1Char('/'), 0, 0);
                for (QAction *a : bar->actions())
                    if (a->menu() && plain(a->text()) == first)
                        top = a;
            }
            r.widget = bar;
            r.rect = bar->actionGeometry(top);
        }
    } else if (kind == QLatin1String("pane")) {
        if (auto *dock = m_window->findChild<QDockWidget *>(id); dock && dock->isVisible())
            r.widget = dock;
    } else if (kind == QLatin1String("widget")) {
        r.widget = findWidget(id);
    } else if (kind == QLatin1String("option")) {
        r.optionId = id;
        if (Prefs::PreferencesDialog *d = openOptions()) {
            QWidget *c = d->control(id);
            if (c && c->isVisible())
                r.widget = c;
        }
    }
    return r;
}

void Guide::setHost(QWidget *host)
{
    if (host == m_host && m_ring && m_callout)
        return;
    delete m_ring;
    delete m_callout;
    m_host = host;
    if (!host)
        return;
    m_ring = new Ring(host);
    m_ring->show();
    // Inside a menu there is no room for the bubble: it goes into the main window.
    QWidget *calloutHost = qobject_cast<QMenu *>(host) ? static_cast<QWidget *>(m_window) : host;
    m_callout = new Callout(calloutHost);
    m_callout->setFromAssistant(m_source == Source::Assistant);
    connect(m_callout, &Callout::next, this, &Guide::next);
    connect(m_callout, &Callout::back, this, &Guide::back);
    connect(m_callout, &Callout::close, this, &Guide::stop);
}

void Guide::disconnectStep()
{
    for (const QMetaObject::Connection &c : std::as_const(m_stepConnections))
        disconnect(c);
    m_stepConnections.clear();
}

bool Guide::offLimits(const QString &target)
{
    const int colon = int(target.indexOf(QLatin1Char(':')));
    const QString kind = target.left(colon), id = target.mid(colon + 1).trimmed();
    // The options of the MCP Server page, by option id or by the object
    // names of their controls ("mcp.access.full") and of the page.
    if (kind == QLatin1String("setting") || kind == QLatin1String("option") || kind == QLatin1String("widget"))
        return id == QLatin1String("mcp") || id.startsWith(QLatin1String("mcp."))
               || id.startsWith(QLatin1String("prefs.page.mcp"));
    return false;
}

bool Guide::start(const QList<Step> &steps, bool perform, QString *error, Source source)
{
    QList<Step> all;
    for (const Step &s : steps) {
        QString err;
        const QList<Step> ex = expand(s.target, s.text, &err);
        if (ex.isEmpty()) {
            if (error)
                *error = err;
            return false;
        }
        all += ex;
    }
    if (all.isEmpty()) {
        if (error)
            *error = tr("No steps.");
        return false;
    }
    if (source == Source::Assistant)
        for (const Step &s : std::as_const(all))
            if (offLimits(s.target)) {
                if (error)
                    *error = tr("The options under Tools > Options > MCP Server decide what an assistant may do: "
                                "they are not pointed at on an assistant's request.");
                return false;
            }
    stop();
    m_steps = all;
    m_perform = perform;
    m_source = source;
    m_index = 0;
    qApp->installEventFilter(this);
    m_timer->start();
    showStep();
    return true;
}

void Guide::stop()
{
    if (m_index < 0)
        return;
    const bool completed = m_index >= int(m_steps.size());
    m_index = -1;
    m_timer->stop();
    m_performTimer->stop();
    disconnectStep();
    qApp->removeEventFilter(this);
    delete m_ring;
    delete m_callout;
    m_host = nullptr;
    emit finished(completed);
}

void Guide::next()
{
    if (m_index < 0)
        return;
    ++m_index;
    if (m_index >= int(m_steps.size())) {
        stop();
        return;
    }
    showStep();
}

void Guide::back()
{
    if (m_index <= 0)
        return;
    --m_index;
    // Going back past a menu: close open menus so the step makes sense again.
    while (QWidget *p = QApplication::activePopupWidget())
        p->close();
    showStep();
}

void Guide::showStep()
{
    disconnectStep();
    const Step &s = m_steps[m_index];
    // Advance when the user does the step.
    const Resolved r = resolve(s.target);
    bool needsNext = true;
    if (s.target.startsWith(QLatin1String("menu:")) && r.menu) {
        needsNext = false;
        m_stepConnections << connect(r.menu, &QMenu::aboutToShow, this, [this] { QTimer::singleShot(0, this, &Guide::next); });
    } else if (s.target.startsWith(QLatin1String("command:")) && r.action) {
        needsNext = false;
        m_stepConnections << connect(r.action, &QAction::triggered, this, [this] { QTimer::singleShot(0, this, &Guide::next); });
    } else if (s.target.startsWith(QLatin1String("option:"))) {
        if (Prefs::PreferencesDialog *d = openOptions())
            d->showOption(s.target.mid(7));
    }
    m_steps[m_index].text = s.text;
    emit stepChanged(m_index);
    refresh();
    if (m_callout)
        m_callout->setStep(m_index, int(m_steps.size()), s.text, m_index > 0 && !m_perform, needsNext);
    refresh();
    if (m_perform)
        m_performTimer->start();
}

void Guide::refresh()
{
    if (m_index < 0 || m_index >= int(m_steps.size()))
        return;
    const Step &s = m_steps[m_index];
    // Options opened (by any route; exec gives no triggered signal until it
    // closes) while a later step points into it: go there.
    if (!s.target.startsWith(QLatin1String("option:")) && openOptions()) {
        for (int i = m_index + 1; i < int(m_steps.size()); ++i) {
            if (m_steps[i].target.startsWith(QLatin1String("option:"))) {
                m_index = i - 1;
                next();
                return;
            }
        }
    }
    // The option step: the dialog appeared now (the user opened it).
    if (s.target.startsWith(QLatin1String("option:"))) {
        Prefs::PreferencesDialog *d = openOptions();
        if (d && !d->property("pnqtGuided").toBool()) {
            d->setProperty("pnqtGuided", true);
            d->showOption(s.target.mid(7));
        }
    }
    const Resolved r = resolve(s.target);
    QWidget *host = r.widget ? r.widget->window() : m_window;
    if (qobject_cast<QMenu *>(r.widget))
        host = r.widget;
    setHost(host);
    if (!m_ring || !m_callout)
        return;
    QRect target;
    if (r.widget) {
        const QRect local = r.rect.isNull() ? r.widget->rect() : r.rect;
        target = QRect(r.widget->mapTo(host, local.topLeft()), local.size());
    }
    m_ring->setTarget(target);
    m_ring->setVisible(!target.isNull());
    QWidget *ch = m_callout->parentWidget();
    QRect near = target;
    if (!target.isNull() && ch != host)
        near = QRect(ch->mapFromGlobal(host->mapToGlobal(target.topLeft())), target.size());
    if (m_callout->text() != s.text)
        m_callout->setStep(m_index, int(m_steps.size()), s.text, m_index > 0 && !m_perform, true);
    m_callout->placeNear(near);
}

QRect Guide::highlightedRect() const
{
    if (!m_ring || !m_ring->isVisible() || m_ring->target().isNull())
        return QRect();
    return QRect(m_ring->mapToGlobal(m_ring->target().topLeft()), m_ring->target().size());
}

void Guide::performStep()
{
    if (m_index < 0 || !m_perform)
        return;
    const Step s = m_steps[m_index];
    const Resolved r = resolve(s.target);
    if (s.target.startsWith(QLatin1String("command:")) && r.action) {
        // Close the menus, then run the command after this step's highlight.
        QPointer<QAction> a = r.action;
        while (QWidget *p = QApplication::activePopupWidget())
            p->close();
        disconnectStep();
        next();
        QTimer::singleShot(0, this, [a] {
            if (a && a->isEnabled())
                a->trigger();
        });
        return;
    }
    if (s.target.startsWith(QLatin1String("menu:")) && r.menu) {
        // Open the menu like the user would.
        const QStringList path = s.target.mid(5).split(QLatin1Char('/'));
        disconnectStep();
        if (path.size() == 1) {
            m_window->menuBar()->setActiveAction(r.menu->menuAction());
        } else if (r.widget) {
            if (auto *parent = qobject_cast<QMenu *>(r.widget))
                r.menu->popup(parent->mapToGlobal(r.rect.topRight()));
        }
        QTimer::singleShot(150, this, &Guide::next);
        return;
    }
    if (s.target.startsWith(QLatin1String("option:")) && !openOptions()) {
        const QString id = s.target.mid(7);
        QPointer<MainWindow> w = m_window;
        QTimer::singleShot(0, m_window, [w, id] {
            if (w)
                w->optionsDialog(id);
        });
        m_performTimer->start();   // then show the control and finish
        return;
    }
    next();
}

bool Guide::eventFilter(QObject *watched, QEvent *event)
{
    if (m_index >= 0 && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        auto *w = qobject_cast<QWidget *>(watched);
        if (ke->key() == Qt::Key_Escape && w && w->window() == m_window && !QApplication::activePopupWidget()) {
            stop();
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}

QList<Element> Guide::elements() const
{
    QList<Element> out;
    QList<QAction *> actions = m_window->commands();
    std::sort(actions.begin(), actions.end(), [](QAction *a, QAction *b) { return a->objectName() < b->objectName(); });
    for (QAction *a : actions) {
        const QString title = plain(a->text());
        if (title.isEmpty())
            continue;
        Element e{QStringLiteral("command:") + a->objectName(), title, menuPath(a), QStringLiteral("command"), {}};
        if (e.where.isEmpty())
            e.where = tr("Toolbar or keyboard");
        if (!a->shortcut().isEmpty())
            e.keywords << a->shortcut().toString(QKeySequence::NativeText);
        const QString desc = a->property("pnqtDescription").toString();
        if (!desc.isEmpty())
            e.keywords << desc;
        out << e;
    }
    for (const Prefs::Option &o : Prefs::Registry::instance().options()) {
        Element e{QStringLiteral("setting:") + o.id, o.plainLabel(), tr("Options > %1").arg(pagePath(o.page)),
                  QStringLiteral("setting"), o.keywords};
        if (!o.help.isEmpty())
            e.keywords << o.help;
        out << e;
    }
    for (const auto &pc : paneCommands())
        if (QAction *a = m_window->command(pc.second))
            out << Element{QStringLiteral("pane:") + pc.first, plain(a->text()), tr("Pane"), QStringLiteral("pane"),
                           {tr("window"), tr("dock")}};
    return out;
}

// ------------------------------------------------------------ Show Me How dialog

ShowMeHowDialog::ShowMeHowDialog(Guide *guide, QWidget *parent) : QDialog(parent), m_guide(guide)
{
    setObjectName(QStringLiteral("showMeHow"));
    setWindowTitle(tr("Show Me How"));
    auto *v = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("What do you want to do? Type a few words (\"tile windows\", \"tab width\", "
                                "\"line numbers\") and press Enter: the steps are shown on the real menus, "
                                "buttons and options."),
                             this);
    intro->setWordWrap(true);
    v->addWidget(intro);
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("showMeHow.search"));
    m_search->setPlaceholderText(tr("Search commands, settings and panes"));
    m_search->setClearButtonEnabled(true);
    v->addWidget(m_search);
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("showMeHow.list"));
    v->addWidget(m_list, 1);
    resize(560, 420);
    m_elements = guide->elements();
    connect(m_search, &QLineEdit::textChanged, this, &ShowMeHowDialog::filter);
    connect(m_list, &QListWidget::itemActivated, this, &ShowMeHowDialog::choose);
    m_search->installEventFilter(this);
    // Up/Down in the search box move in the list; Enter chooses.
    connect(m_search, &QLineEdit::returnPressed, this, &ShowMeHowDialog::choose);
    auto *up = new QAction(this), *down = new QAction(this);
    up->setShortcut(Qt::Key_Up);
    down->setShortcut(Qt::Key_Down);
    up->setShortcutContext(Qt::WidgetShortcut);
    down->setShortcutContext(Qt::WidgetShortcut);
    m_search->addAction(up);
    m_search->addAction(down);
    connect(up, &QAction::triggered, this, [this] { m_list->setCurrentRow(std::max(0, m_list->currentRow() - 1)); });
    connect(down, &QAction::triggered, this,
            [this] { m_list->setCurrentRow(std::min(m_list->count() - 1, m_list->currentRow() + 1)); });
    filter(QString());
}

void ShowMeHowDialog::filter(const QString &text)
{
    m_list->clear();
    const QStringList words = text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QList<QPair<int, int>> scored;   // score, element index
    for (int i = 0; i < m_elements.size(); ++i) {
        const Element &e = m_elements[i];
        int total = 0;
        bool all = true;
        for (const QString &w : words) {
            // Title counts most; menu path and keywords (synonyms, help,
            // shortcut) only as whole substrings.
            int best = JumpToDialog::fuzzyScore(w, e.title);
            best = best > 0 ? best * 2 : 0;
            if (e.where.contains(w, Qt::CaseInsensitive))
                best = std::max(best, 500);
            for (const QString &k : e.keywords)
                if (k.contains(w, Qt::CaseInsensitive))
                    best = std::max(best, 400);
            if (best <= 0) {
                all = false;
                break;
            }
            total += best;
        }
        if (all)
            scored.append({total, i});
    }
    std::stable_sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (int k = 0; k < scored.size() && k < 300; ++k) {
        const Element &e = m_elements[scored[k].second];
        auto *item = new QListWidgetItem(e.title + QStringLiteral("    — ") + e.where, m_list);
        item->setData(Qt::UserRole, e.id);
        item->setToolTip(e.id);
    }
    m_list->setCurrentRow(0);
}

void ShowMeHowDialog::choose()
{
    QListWidgetItem *item = m_list->currentItem();
    if (!item)
        return;
    const QString id = item->data(Qt::UserRole).toString();
    accept();
    Guide *guide = m_guide;
    QTimer::singleShot(0, guide, [guide, id] {
        QString err;
        guide->start({{id, QString()}}, false, &err);
    });
}

} // namespace Guidance
