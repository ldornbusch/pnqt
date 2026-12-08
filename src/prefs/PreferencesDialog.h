#pragma once

#include <QDialog>
#include <QHash>
#include <QPointer>
#include <QVariant>

#include <functional>

class QLabel;
class QToolButton;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;

namespace Prefs {

struct Option;

// One searchable thing on a page: an option, or an entry of a custom page
// (a command on the Keyboard page, a scheme, ...). `target` is the
// objectName of the widget to highlight and focus.
struct SearchEntry {
    QString page;
    QString target;
    QString title;   // shown in the result line
    QString text;    // what the search looks at (lower case not needed)
};

// A page that is not built from options (Keyboard, Tools, ...).
struct CustomPage {
    std::function<QWidget *(QWidget *parent)> create;
    std::function<QList<SearchEntry>()> entries;   // may be empty
    // Optional: select the entry `target` once the page exists.
    std::function<void(QWidget *page, const QString &target)> reveal;
    // Optional: the dialog was cancelled after the page had been created;
    // put back what the page changed (pages that store at once).
    std::function<void()> cancel;
};

// Tools > Options: PN's tree of pages on the left, the page on the right, and
// a search box above the tree that filters pages, counts hits, highlights
// matching controls and jumps to them (Up/Down between results, Enter jumps,
// Esc clears). Changes apply at once; Cancel puts the old values back.
class PreferencesDialog : public QDialog {
    Q_OBJECT
public:
    explicit PreferencesDialog(QWidget *parent = nullptr);

    static void setCustomPage(const QString &pageId, CustomPage page);
    static CustomPage customPage(const QString &pageId);   // empty functions: none

    void showPage(const QString &pageId);
    // Opens the page of an option and focuses its control.
    bool showOption(const QString &optionId);
    QString currentPage() const;

    QLineEdit *searchBox() const { return m_search; }
    QTreeWidget *tree() const { return m_tree; }
    QWidget *pageWidget(const QString &pageId);   // built on first use
    QWidget *control(const QString &optionId);    // the option's widget

    void setSearchText(const QString &text);
    const QList<SearchEntry> &results() const { return m_results; }
    int currentResult() const { return m_current; }
    void nextResult(int step);                    // Up/Down
    void jumpToResult();                          // Enter

    void resetPage();
    void resetAll();

    void done(int result) override;

protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QWidget *buildPage(const QString &pageId);
    QWidget *createControl(const Option &o, QWidget *parent, QLabel **label);
    void updateControl(const QString &optionId);
    QList<QToolButton *> m_twinArrows;
    // The arrows between a light and a night colour.
    void copyTwin(const QString &from, const QString &to, bool text, bool toNight, bool exact);
    void updateEnabled();
    QString disabledReason(const Option *o, int depth = 0) const;
    void remember(const QString &optionId);
    void search();
    void highlight();
    void showResult(int index, bool focus);
    QList<SearchEntry> allEntries() const;
    QTreeWidgetItem *itemFor(const QString &pageId) const;

    QLineEdit *m_search;
    QLabel *m_resultLabel;
    QTreeWidget *m_tree;
    QLabel *m_title;
    QStackedWidget *m_stack;
    QPushButton *m_resetPage;
    QHash<QString, QWidget *> m_pages;          // page id -> scroll area
    QHash<QString, QPointer<QWidget>> m_controls;   // option id -> control
    QHash<QString, QVariant> m_original;        // option id -> value when opened (invalid: unset)
    QStringList m_customCreated;                // custom pages made in this dialog
    QList<SearchEntry> m_results;
    int m_current = -1;
    QPointer<QWidget> m_pendingFocus;   // showOption() before the dialog is shown
    bool m_updating = false;
};

} // namespace Prefs
