#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <functional>
#include <vector>

// The settings registry: every option is declared once (id, ini key, type,
// default, page, label, help, search keywords). The Preferences dialog builds
// its pages from it, the quick search indexes it, and the MCP server
// reads and changes options by the same ids.
//
// Ids are dotted ("editor.tabWidth"); values live in pnqt.ini under `key`
// (the key can differ from the id, so settings written by older versions
// carry over).
namespace Prefs {

enum class Type { Bool, Int, String, Choice };

struct Choice {
    QString label;
    QVariant value;
};

struct Option {
    QString id;
    QString key;              // ini key
    Type type = Type::Bool;
    QVariant def;
    QString page;             // page id
    QString group;            // group title on the page ("" = first group)
    QString label;            // with & mnemonic
    QString help;             // tooltip
    QStringList keywords;     // synonyms for the quick search
    int min = 0, max = 0;     // Int
    QString suffix;           // Int: " pixels"
    QList<Choice> choices;    // Choice (radio buttons when `radio`, else a combo)
    bool radio = false;
    // Choices that depend on what is installed (schemes, themes); called
    // when a page is built and when a value is checked.
    std::function<QList<Choice>()> dynamicChoices;
    QList<Choice> allChoices() const { return dynamicChoices ? dynamicChoices() : choices; }
    QString enabledBy;        // id of a Bool option that enables this one, or
                              // "id=value|value" (enabled while a choice has one of the values)
    QString editor;           // String: "color" (colour picker) or "image" (image file picker)
    QString unavailable;      // non-empty: shown disabled, this is why
    // Light/night pairs: the light option names its night twin; the page
    // shows both in one row (Light | → ← | Night) and hides the twin's own
    // row. twinText: colours are text (kept readable when copied across).
    QString twin;
    bool twinText = false;

    QString plainLabel() const;   // without '&' and trailing ':'
};

struct Page {
    QString id;               // "editor.visualHelp"
    QString parent;           // parent page id, "" for top level
    QString title;
    QStringList keywords;     // extra search words for custom pages
};

class Registry : public QObject {
    Q_OBJECT
public:
    static Registry &instance();

    const std::vector<Page> &pages() const { return m_pages; }
    const std::vector<Option> &options() const { return m_options; }
    const Page *page(const QString &id) const;
    const Option *option(const QString &id) const;
    QList<const Option *> pageOptions(const QString &pageId) const;

    QVariant value(const QString &id) const;
    bool flag(const QString &id) const { return value(id).toBool(); }
    int number(const QString &id) const { return value(id).toInt(); }
    QString text(const QString &id) const { return value(id).toString(); }
    bool isDefault(const QString &id) const;

    // Writes the value (clamped / checked) and emits changed() if it differs.
    void setValue(const QString &id, const QVariant &value);
    void reset(const QString &id);

    // For declarations (Options.cpp) and tests.
    void addPage(Page page);
    Option &addOption(Option option);

signals:
    void changed(const QString &id);

private:
    Registry();
    QVariant normalise(const Option &o, const QVariant &v) const;

    std::vector<Page> m_pages;
    std::vector<Option> m_options;
};

// Short forms.
inline QVariant value(const QString &id) { return Registry::instance().value(id); }
inline bool flag(const QString &id) { return Registry::instance().flag(id); }
inline int number(const QString &id) { return Registry::instance().number(id); }
inline QString text(const QString &id) { return Registry::instance().text(id); }

// Declares PN's options (Options.cpp); called once by the registry.
void declareOptions(Registry &r);

} // namespace Prefs
