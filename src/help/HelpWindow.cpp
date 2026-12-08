#include "help/HelpWindow.h"

#include "app/Translation.h"
#include "help/HelpIndex.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QScrollBar>
#include <QSplitter>
#include <QStyle>
#include <QTextBlock>
#include <QTextBrowser>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {

constexpr int kPageRole = Qt::UserRole;
constexpr int kIdRole = Qt::UserRole + 1;
QPointer<HelpWindow> s_window;

const char *kWikiBase = "https://github.com/ldornbusch/pnqt/wiki/";

} // namespace

HelpWindow *HelpWindow::instance()
{
    return s_window;
}

HelpWindow *HelpWindow::open(const QString &page, const QString &id, const QString &anchor)
{
    Help::Index &index = Help::Index::instance();
    if (index.pages().isEmpty() || index.language() != Translation::language())
        index.load();
    // Above a modal dialog the help must belong to it, else it is blocked.
    QWidget *owner = QApplication::activeModalWidget();
    if (!owner)
        owner = QApplication::activeWindow() && QApplication::activeWindow() != s_window
                    ? QApplication::activeWindow()->window()
                    : (s_window ? s_window->parentWidget() : nullptr);
    if (!s_window) {
        s_window = new HelpWindow(owner);
    } else if (s_window->parentWidget() != owner && owner) {
        const QRect g = s_window->geometry();
        s_window->setParent(owner, Qt::Window);
        s_window->setGeometry(g);
    }
    s_window->fillContents();
    s_window->showPage(page.isEmpty() ? QStringLiteral("index") : page, id, anchor);
    s_window->show();
    s_window->raise();
    s_window->activateWindow();
    return s_window;
}

QString HelpWindow::wikiUrl(const QString &page, const QString &language)
{
    // As .github/help-wiki.py names them: "menus/edit" -> "menus-edit",
    // "index" -> "Home"; other languages with a "de-" prefix.
    QString name = page == QLatin1String("index")
                       ? QStringLiteral("Home")
                       : QString(page).replace(QLatin1Char('/'), QLatin1Char('-')).replace(QLatin1Char('.'), QLatin1Char('-'));
    if (language != QLatin1String("en"))
        name = language + QLatin1Char('-') + name;
    return QString::fromLatin1(kWikiBase) + name;
}

HelpWindow::HelpWindow(QWidget *parent) : QWidget(parent, Qt::Window)
{
    setObjectName(QStringLiteral("window.help"));
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("PN-Qt Help"));
    resize(900, 620);

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("help.search"));
    m_search->setPlaceholderText(tr("Search the help"));
    m_search->setClearButtonEnabled(true);
    m_search->setToolTip(tr("Words to find in the help (all of them must match)"));
    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("help.contents"));
    m_tree->setHeaderHidden(true);
    m_tree->setToolTip(tr("Contents; with a search: the matches"));
    m_browser = new QTextBrowser(this);
    m_browser->setObjectName(QStringLiteral("help.page"));
    m_browser->setOpenLinks(false);

    auto tool = [this](const QString &name, const QString &tip, QStyle::StandardPixmap icon) {
        auto *b = new QToolButton(this);
        b->setObjectName(name);
        b->setIcon(style()->standardIcon(icon));
        b->setToolTip(tip);
        b->setAutoRaise(true);
        return b;
    };
    m_back = tool(QStringLiteral("help.back"), tr("Back (Alt+Left)"), QStyle::SP_ArrowBack);
    m_back->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Left));
    m_forward = tool(QStringLiteral("help.forward"), tr("Forward (Alt+Right)"), QStyle::SP_ArrowForward);
    m_forward->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Right));
    auto *home = tool(QStringLiteral("help.home"), tr("Overview"), QStyle::SP_DirHomeIcon);
    m_wiki = tool(QStringLiteral("help.wiki"), tr("Open this page in the online wiki"), QStyle::SP_DriveNetIcon);

    auto *left = new QWidget(this);
    auto *lv = new QVBoxLayout(left);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->addWidget(m_search);
    lv->addWidget(m_tree, 1);
    auto *right = new QWidget(this);
    auto *rv = new QVBoxLayout(right);
    rv->setContentsMargins(0, 0, 0, 0);
    auto *bar = new QHBoxLayout;
    bar->addWidget(m_back);
    bar->addWidget(m_forward);
    bar->addWidget(home);
    bar->addStretch();
    bar->addWidget(m_wiki);
    rv->addLayout(bar);
    rv->addWidget(m_browser, 1);
    auto *split = new QSplitter(this);
    split->addWidget(left);
    split->addWidget(right);
    split->setStretchFactor(1, 1);
    split->setSizes({250, 650});
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addWidget(split);

    connect(m_search, &QLineEdit::textChanged, this, &HelpWindow::search);
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        const QString page = item->data(0, kPageRole).toString();
        if (!page.isEmpty())
            showPage(page, item->data(0, kIdRole).toString());
    });
    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) {
        const QString page = item->data(0, kPageRole).toString();
        if (!page.isEmpty())
            showPage(page, item->data(0, kIdRole).toString());
    });
    connect(m_browser, &QTextBrowser::anchorClicked, this, &HelpWindow::linkClicked);
    connect(m_back, &QToolButton::clicked, this, [this] {
        if (m_historyPos > 0) {
            --m_historyPos;
            const Place p = m_history.at(m_historyPos);
            showPage(p.page, p.id, p.anchor, false);
        }
    });
    connect(m_forward, &QToolButton::clicked, this, [this] {
        if (m_historyPos + 1 < m_history.size()) {
            ++m_historyPos;
            const Place p = m_history.at(m_historyPos);
            showPage(p.page, p.id, p.anchor, false);
        }
    });
    connect(home, &QToolButton::clicked, this, [this] { showPage(QStringLiteral("index")); });
    connect(m_wiki, &QToolButton::clicked, this, [this] {
        const Help::Page *p = Help::Index::instance().page(m_page);
        QDesktopServices::openUrl(QUrl(wikiUrl(m_page, p ? p->language : QStringLiteral("en"))));
    });
    fillContents();
}

void HelpWindow::fillContents()
{
    if (!m_search->text().trimmed().isEmpty()) {
        search(m_search->text());
        return;
    }
    m_tree->clear();
    QHash<QString, QTreeWidgetItem *> groups;
    for (const auto &[category, title] : Help::categories()) {
        if (category.isEmpty())
            continue;
        auto *g = new QTreeWidgetItem(m_tree, {title});
        QFont f = g->font(0);
        f.setBold(true);
        g->setFont(0, f);
        g->setFlags(Qt::ItemIsEnabled);
        groups.insert(category, g);
    }
    for (const Help::Page *p : Help::Index::instance().pages()) {
        QTreeWidgetItem *parent = groups.value(p->category);
        auto *item = parent ? new QTreeWidgetItem(parent, {p->title}) : new QTreeWidgetItem({p->title});
        if (!parent)
            m_tree->insertTopLevelItem(0, item);
        item->setData(0, kPageRole, p->path);
    }
    for (QTreeWidgetItem *g : std::as_const(groups))
        if (g->childCount() == 0)
            delete g;
    m_tree->expandAll();
}

void HelpWindow::search(const QString &text)
{
    if (text.trimmed().isEmpty()) {
        fillContents();
        return;
    }
    m_tree->clear();
    const Help::Index &index = Help::Index::instance();
    const QList<Help::Hit> hits = index.search(text);
    for (const Help::Hit &h : hits) {
        const Help::Page *p = index.page(h.page);
        auto *item = new QTreeWidgetItem(m_tree, {h.id.isEmpty() || !p ? h.title : QStringLiteral("%1 — %2").arg(h.title, p->title)});
        item->setData(0, kPageRole, h.page);
        item->setData(0, kIdRole, h.id);
        item->setToolTip(0, h.snippet);
    }
    if (hits.isEmpty()) {
        auto *none = new QTreeWidgetItem(m_tree, {tr("Nothing found")});
        none->setFlags(Qt::NoItemFlags);
    }
}

void HelpWindow::showPage(const QString &page, const QString &id, const QString &anchor, bool addToHistory)
{
    const Help::Index &index = Help::Index::instance();
    const Help::Page *p = index.page(page);
    if (!p)
        p = index.page(QStringLiteral("index"));
    if (!p) {
        m_browser->setPlainText(tr("The help is not available."));
        return;
    }
    if (addToHistory) {
        m_history.erase(m_history.begin() + (m_historyPos + 1), m_history.end());
        m_history.append({p->path, id, anchor});
        m_historyPos = int(m_history.size()) - 1;
    }
    m_page = p->path;
    // Images next to the page (":/help/en/dialogs/images/x.png").
    const QString dir = QStringLiteral(":/help/%1/%2").arg(p->language, QFileInfo(p->path).path());
    m_browser->document()->setBaseUrl(QUrl(QStringLiteral("qrc") + QDir::cleanPath(dir) + QLatin1Char('/')));
    m_browser->setSearchPaths({QDir::cleanPath(dir)});
    m_browser->setMarkdown(Help::Index::displayMarkdown(p->markdown));
    setWindowTitle(tr("%1 - PN-Qt Help").arg(p->title));
    QString title;
    for (const Help::Entry &e : p->entries)
        if (e.id == id)
            title = e.title;
    if (!title.isEmpty() || !anchor.isEmpty())
        scrollToHeading(title, anchor);
    else
        m_browser->verticalScrollBar()->setValue(0);
    // Select it in the contents (without a search).
    if (m_search->text().trimmed().isEmpty())
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            if ((*it)->data(0, kPageRole).toString() == m_page) {
                const QSignalBlocker block(m_tree);
                m_tree->setCurrentItem(*it);
                break;
            }
    updateButtons();
}

void HelpWindow::scrollToHeading(const QString &title, const QString &anchor)
{
    QTextDocument *doc = m_browser->document();
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        if (b.blockFormat().headingLevel() == 0)
            continue;
        const QString text = b.text().trimmed();
        if ((!title.isEmpty() && text == title) || (!anchor.isEmpty() && Help::Index::anchor(text) == anchor)) {
            QTextCursor c(b);
            m_browser->setTextCursor(c);
            // The heading at the top.
            m_browser->verticalScrollBar()->setValue(m_browser->verticalScrollBar()->maximum());
            m_browser->ensureCursorVisible();
            return;
        }
    }
}

void HelpWindow::linkClicked(const QUrl &url)
{
    if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https") || url.scheme() == QLatin1String("mailto")) {
        QDesktopServices::openUrl(url);
        return;
    }
    QString path = url.path();
    const QString fragment = url.fragment();
    if (path.isEmpty()) {   // "#anchor" on this page
        scrollToHeading(QString(), fragment);
        return;
    }
    // Relative to this page: "../dialogs/find.md".
    if (path.startsWith(QLatin1String("qrc")) || path.startsWith(QLatin1String(":/help/"))) {
        path = path.section(QLatin1Char('/'), 3);   // ":/help/<lang>/x" -> "x"
    } else {
        const QString base = QFileInfo(m_page).path();
        path = QDir::cleanPath((base == QLatin1String(".") ? QString() : base + QLatin1Char('/')) + path);
    }
    if (path.endsWith(QLatin1String(".md")))
        path.chop(3);
    showPage(path, QString(), fragment);
}

void HelpWindow::updateButtons()
{
    m_back->setEnabled(m_historyPos > 0);
    m_back->setToolTip(m_back->isEnabled() ? tr("Back (Alt+Left)") : tr("Back (Alt+Left): no earlier page"));
    m_forward->setEnabled(m_historyPos + 1 < m_history.size());
    m_forward->setToolTip(m_forward->isEnabled() ? tr("Forward (Alt+Right)") : tr("Forward (Alt+Right): no later page"));
}
