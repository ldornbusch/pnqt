#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>

// Text Clips (PN's Text Clips pane, Edit > Insert Text Clip, Tab expansion).
//
// Clip sets are PN's .clips files, one or more per scheme:
//   <clips name="Set" scheme="cpp">
//     <clip name="Hint" shortcut="fh">text <char value="9"/> ...</clip>
//   </clips>
// Built-in sets (from PN 2.4) are compiled in as :/clips/<scheme>/*.clips;
// user sets live in <config>/clips/<scheme>/ and override a built-in set of
// the same file name. Every change is saved at once, into the user folder.
//
// Clip text is a snippet (PN's TextMate-like syntax):
//   $1 ${1} ${1:default}  fields, Tab/Shift+Tab move between them; later
//                          uses of a number mirror the first one
//   $0                    the caret at the end
//   ${PN_FileName} ${VAR:default}  variables (PN_* and TM_*)
//   \x                    the character x
// (PN's `script` evaluation is not supported: no embedded Python.)
namespace TextClips {

struct Clip {
    QString name;       // PN's "Hint"
    QString shortcut;   // typed word + Tab expands it
    QString text;
    bool operator==(const Clip &o) const { return name == o.name && shortcut == o.shortcut && text == o.text; }
};

struct Set {
    QString name;       // empty: the clips appear at the top level
    QString scheme;
    QString fileName;   // e.g. cpp.clips
    bool builtin = false;   // only in the resources (no user copy yet)
    QList<Clip> clips;
};

// The XML of a set (PN format) and back.
bool parse(const QByteArray &xml, Set *set, QString *error = nullptr);
QByteArray toXml(const Set &set);

class Library : public QObject {
    Q_OBJECT
public:
    static Library &instance();

    // Loads on first use; reload() rereads everything (invalidates pointers).
    void ensureLoaded();
    void reload();

    QStringList schemes() const;                  // schemes with clips
    QList<Set *> sets(const QString &scheme);     // in file-name order
    // All clips of a scheme, the exact shortcut match first.
    const Clip *findShortcut(const QString &scheme, const QString &shortcut);
    QList<const Clip *> clips(const QString &scheme);

    // Changes (saved at once). Return false with an error message on failure.
    Set *addSet(const QString &scheme, const QString &name, QString *error);
    // Only user sets. Reloads: every Set/Clip pointer is invalid afterwards.
    bool removeSet(Set *set, QString *error);
    bool save(Set *set, QString *error);

    static QString userDir();                     // <config>/clips

signals:
    void changed();

private:
    Library() = default;
    bool m_loaded = false;
    std::vector<std::unique_ptr<Set>> m_sets;
};

// ---- snippets

struct Field {
    int number = 0;
    int start = 0;      // in the expanded text (UTF-16)
    int length = 0;
    bool mirror = false;
};

struct Expansion {
    QString text;
    QList<Field> fields;    // fields 1..n and mirrors, in text order
    int caret = -1;         // $0, or -1 (end of the text)
};

// Variable lookup: name (PN_* or TM_*, any case) to value; false if unknown.
using Variables = std::function<bool(const QString &name, QString *value)>;

// Expands clip text: fields, variables, escapes; lines after the first get
// `indent`; line breaks become `eol`.
Expansion expand(const QString &text, const Variables &vars, const QString &indent = QString(),
                 const QString &eol = QStringLiteral("\n"));

// True if the clip uses the selection (PN_SelectedText / TM_SELECTED_TEXT).
bool usesSelection(const QString &text);

} // namespace TextClips
