#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// The help (Help > Contents, F1, the Help buttons, MCP help_* tools): one
// Markdown page per menu, dialog, pane and options page, plus guides, in
// docs/help/<language>/ (compiled in as :/help). The same files become the
// GitHub wiki (.github/workflows/help-wiki.yml).
//
// Page format:
//   <!-- ui: dialog.find, menu.search -->     UI object names the page explains
//   # Find and Replace                          the page title
//   intro text ...
//   <!-- id: search.find -->                    one entry: a command, option or
//   ### Find...                                 control id, then its heading
//   At most about three sentences.
//
// Links between pages are relative .md links ("../dialogs/find.md#find-what").
namespace Help {

struct Entry {
    QString id;       // command / option / control id
    QString title;    // its heading
    QString text;     // Markdown below the heading
    QString page;     // page path ("menus/edit")
};

struct Page {
    QString path;       // "menus/edit" (no language, no .md)
    QString category;   // "menus", "dialogs", "panes", "options", "guides", "" (top)
    QString title;
    QString language;   // the language the text is in (falls back to English)
    QStringList ui;
    QString markdown;   // as written (with the <!-- --> markers)
    QList<Entry> entries;
    int order = 0;      // <!-- order: n --> sorts pages within a category
};

struct Hit {
    QString page;
    QString id;       // entry id, "" for a page title hit
    QString title;
    QString snippet;
    int score = 0;
};

// The categories in contents order, with their titles.
QList<QPair<QString, QString>> categories();

class Index {
public:
    static Index &instance();

    // Loads every page of `language` under `root` (":/help"); pages that
    // are missing in that language come from English. "" = interface.language.
    void load(const QString &language = QString(), const QString &root = QStringLiteral(":/help"));
    QString language() const { return m_language; }

    QList<const Page *> pages() const;   // contents order
    const Page *page(const QString &path) const;
    // The entry for `id`. An id can have entries on several pages (a command
    // and the option of the same name); then the page whose ui markers name
    // one of `context` (the menus or windows around the control) wins.
    const Entry *entry(const QString &id, const QStringList &context = {}) const;
    const Page *pageForUi(const QString &uiId) const;
    // Entries and pages matching all words of `query` (title, id, text).
    QList<Hit> search(const QString &query, int max = 30) const;

    // Parses one page (for tests and the wiki tool).
    static Page parse(const QString &path, const QString &markdown);
    // The Markdown without the <!-- --> markers (what is shown).
    static QString displayMarkdown(const QString &markdown);
    // GitHub's heading anchor: "Find What:" -> "find-what".
    static QString anchor(const QString &heading);
    // The language interface.language stands for ("auto": the system's, if there is help in it).
    static QString resolvedLanguage(const QString &root = QStringLiteral(":/help"));

private:
    QString m_language;
    QHash<QString, Page> m_pages;
    QMultiHash<QString, QString> m_entryPage;   // id -> page paths
    QHash<QString, QString> m_uiPage;      // ui id -> page path
};

} // namespace Help
