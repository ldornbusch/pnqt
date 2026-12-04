#pragma once

#include <QWidget>

class QLineEdit;
class QTextBrowser;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

// Help > Contents (and F1, the Help buttons): contents tree by category
// (Overview, Guides, Menus, Dialogs, Panes, Options), a search box over all
// entries, the page on the right. One window; it moves above a modal
// dialog when called from one so that it can be used.
class HelpWindow : public QWidget {
    Q_OBJECT
public:
    // Shows (and creates) the window at `page` ("menus/edit"), scrolled to
    // the entry `id` (or the heading anchor `anchor`).
    static HelpWindow *open(const QString &page = QString(), const QString &id = QString(),
                            const QString &anchor = QString());
    static HelpWindow *instance();   // nullptr if never opened

    void showPage(const QString &page, const QString &id = QString(), const QString &anchor = QString(),
                  bool addToHistory = true);
    QString currentPage() const { return m_page; }
    QTextBrowser *browser() const { return m_browser; }
    QTreeWidget *contents() const { return m_tree; }
    QLineEdit *searchBox() const { return m_search; }
    // The wiki page for a help page (the same name the wiki Action gives it).
    static QString wikiUrl(const QString &page, const QString &language);

private:
    explicit HelpWindow(QWidget *parent = nullptr);
    void fillContents();
    void search(const QString &text);
    void scrollToHeading(const QString &title, const QString &anchor);
    void linkClicked(const QUrl &url);
    void updateButtons();

    QLineEdit *m_search;
    QTreeWidget *m_tree;
    QTextBrowser *m_browser;
    QToolButton *m_back;
    QToolButton *m_forward;
    QToolButton *m_wiki;
    QString m_page;
    struct Place {
        QString page, id, anchor;
    };
    QList<Place> m_history;
    int m_historyPos = -1;
};
