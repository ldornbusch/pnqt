#include "help/HelpContext.h"

#include "app/Translation.h"
#include "help/HelpIndex.h"
#include "help/HelpWindow.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>

namespace Help {

namespace {

Index &index()
{
    Index &i = Index::instance();
    if (i.pages().isEmpty() || i.language() != Translation::language())
        i.load();
    return i;
}

bool lookupName(const QString &name, QString *page, QString *id, const QStringList &context = {})
{
    if (name.isEmpty())
        return false;
    const Index &i = index();
    if (const Entry *e = i.entry(name, context)) {
        *page = e->page;
        *id = e->id;
        return true;
    }
    if (const Page *p = i.pageForUi(name)) {
        *page = p->path;
        id->clear();
        return true;
    }
    return false;
}

// The help page of a window (dialog, pane, help-less → "").
QString pageOf(QWidget *w)
{
    QString page, id;
    if (w && lookupName(w->objectName(), &page, &id) && id.isEmpty())
        return page;
    if (w) {
        // A dialog may also be explained by an entry ("dialog.find" in a menu page).
        const Entry *e = index().entry(w->objectName());
        if (e)
            return e->page;
    }
    return QString();
}

class PaneTitleBar : public QWidget {
public:
    PaneTitleBar(QDockWidget *dock, const QString &page) : QWidget(dock), m_dock(dock)
    {
        setObjectName(dock->objectName() + QStringLiteral(".titleBar"));
        auto *l = new QHBoxLayout(this);
        l->setContentsMargins(4, 1, 1, 1);
        l->setSpacing(0);
        auto *title = new QLabel(dock->windowTitle(), this);
        title->setObjectName(dock->objectName() + QStringLiteral(".title"));
        l->addWidget(title, 1);
        auto button = [this, l](const QString &name, const QString &tip) {
            auto *b = new QToolButton(this);
            b->setObjectName(m_dock->objectName() + name);
            b->setAutoRaise(true);
            b->setToolTip(tip);
            b->setIconSize(QSize(12, 12));
            b->setFocusPolicy(Qt::NoFocus);
            l->addWidget(b);
            return b;
        };
        QToolButton *help = button(QStringLiteral(".help"), QObject::tr("Help for the %1 pane (F1)").arg(dock->windowTitle()));
        help->setText(QStringLiteral("?"));
        QObject::connect(help, &QToolButton::clicked, help, [page] { HelpWindow::open(page); });
        QToolButton *fl = button(QStringLiteral(".float"), QObject::tr("Float or dock the pane (or double-click the title)"));
        fl->setIcon(style()->standardIcon(QStyle::SP_TitleBarNormalButton));
        QObject::connect(fl, &QToolButton::clicked, dock, [dock] { dock->setFloating(!dock->isFloating()); });
        QToolButton *close = button(QStringLiteral(".close"), QObject::tr("Close the pane (View > Windows shows it again)"));
        close->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
        QObject::connect(close, &QToolButton::clicked, dock, &QDockWidget::close);
        auto features = [dock, fl, close] {
            fl->setVisible(dock->features() & QDockWidget::DockWidgetFloatable);
            close->setVisible(dock->features() & QDockWidget::DockWidgetClosable);
        };
        features();
        QObject::connect(dock, &QDockWidget::featuresChanged, this, features);
        QObject::connect(dock, &QDockWidget::windowTitleChanged, title, &QLabel::setText);
    }

private:
    QDockWidget *m_dock;
};

} // namespace

void Context::install()
{
    static Context *context = nullptr;
    if (context)
        return;
    context = new Context;
    context->setParent(qApp);
    qApp->installEventFilter(context);
}

bool Context::lookup(QWidget *w, QString *page, QString *id)
{
    page->clear();
    id->clear();
    // An open menu: its highlighted item, else the menu.
    if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
        QStringList menus;
        for (QWidget *m = menu; m; m = qobject_cast<QMenu *>(m->parentWidget()))
            menus << m->objectName();
        if (QAction *a = menu->activeAction()) {
            if (a->menu() && lookupName(a->menu()->objectName(), page, id))
                return true;
            if (lookupName(a->objectName(), page, id, menus))
                return true;
        }
        for (QWidget *m = menu; m; m = qobject_cast<QMenu *>(m->parentWidget()))
            if (lookupName(m->objectName(), page, id))
                return true;
    }
    // The control, then its parents up to the window (option pages, panes,
    // dialogs), then the window's owner.
    QStringList parents;
    for (QWidget *p = w; p; p = p->parentWidget())
        if (!p->objectName().isEmpty())
            parents << p->objectName();
    for (QWidget *p = w; p; p = p->parentWidget())
        if (lookupName(p->objectName(), page, id, parents))
            return true;
    return false;
}

void Context::showFor(QWidget *w)
{
    QString page, id;
    if (lookup(w, &page, &id))
        HelpWindow::open(page, id);
    else
        HelpWindow::open();
}

void Context::addPaneButton(QDockWidget *dock)
{
    if (dock->property("pnqtHelpTitle").toBool())
        return;
    const QString page = pageOf(dock);
    if (page.isEmpty())
        return;
    dock->setProperty("pnqtHelpTitle", true);
    dock->setTitleBarWidget(new PaneTitleBar(dock, page));
}

bool Context::eventFilter(QObject *watched, QEvent *event)
{
    // F1 is a key for us, not the Help > Contents shortcut.
    if (event->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(event)->key() == Qt::Key_F1
        && static_cast<QKeyEvent *>(event)->modifiers() == Qt::NoModifier) {
        event->accept();
        return true;
    }
    if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_F1
        && static_cast<QKeyEvent *>(event)->modifiers() == Qt::NoModifier && watched->isWidgetType()) {
        // The receiver is the focus widget (or the open menu); taking the
        // event stops it from going on to the parents.
        showFor(static_cast<QWidget *>(watched));
        return true;
    }
    if (event->type() == QEvent::Show && watched->isWidgetType()) {
        if (auto *dock = qobject_cast<QDockWidget *>(watched)) {
            addPaneButton(dock);
        } else if (auto *dlg = qobject_cast<QDialog *>(watched); dlg && !qobject_cast<QMessageBox *>(dlg)
                                                                   && !dlg->property("pnqtHelpButton").toBool()) {
            dlg->setProperty("pnqtHelpButton", true);
            const QString page = pageOf(dlg);
            QDialogButtonBox *box = page.isEmpty() ? nullptr : dlg->findChild<QDialogButtonBox *>();
            if (box) {
                bool has = false;
                for (QAbstractButton *b : box->buttons())
                    has = has || box->buttonRole(b) == QDialogButtonBox::HelpRole;
                if (!has) {
                    QPushButton *help = box->addButton(QDialogButtonBox::Help);
                    help->setObjectName(QStringLiteral("dialog.help"));
                    help->setToolTip(tr("Help for this dialog (F1)"));
                    help->setAutoDefault(false);
                    connect(help, &QPushButton::clicked, dlg, [dlg] { showFor(dlg); });
                }
            }
        }
    }
    return QObject::eventFilter(watched, event);
}

} // namespace Help
