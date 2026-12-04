#pragma once

#include <QKeySequence>
#include <QList>
#include <QMap>
#include <QString>

#include <functional>

// User tools (PN's Tools menu): external programs run with the current
// file, line, word, project... substituted into their command line, output
// captured in the Output pane.
//
// Stored like PN's UserTools.xml (<config>/UserTools.xml), so PN files can
// be copied over:
//   <schemetools>
//     <global><tool .../></global>
//     <allProjects><tool .../></allProjects>
//     <scheme name="cpp"><tool .../></scheme>
//   </schemetools>
//   <tool name command folder params parsepattern shortcut flags index/>
namespace Tools {

// PN's TOOL_* flags (pntypes.h), same values so files stay compatible.
enum Flag : unsigned {
    Capture = 0x001,            // capture output
    IsFilter = 0x002,           // "This tool will modify the current file" (reload afterwards)
    SaveAll = 0x004,
    GlobalOutput = 0x008,       // main Output pane (else the window's individual output)
    CustomParser = 0x010,       // parse output with parsePattern
    ClearOutput = 0x020,
    SaveOne = 0x040,            // save the current file
    ReverseSlashes = 0x080,     // forward slashes in %d %p %g $(ProjectPath) ...
    IsProjectTool = 0x100,
    IsTextFilter = 0x200,       // output replaces the selection (the script hook)
    WantStdin = 0x400,          // selection (or document) on standard input
    SaveProjectGroup = 0x800,
};

struct Tool {
    QString name;
    QString command;
    QString folder;
    QString params;
    QString parsePattern;       // custom output pattern: %f %l %c
    QKeySequence shortcut;
    unsigned flags = Capture | GlobalOutput | ClearOutput;
    bool has(Flag f) const { return flags & f; }
    void set(Flag f, bool on) { flags = on ? (flags | f) : (flags & ~unsigned(f)); }
    bool operator==(const Tool &o) const;
};

// Tool lists by group: "" = global, "*projects" = all projects,
// "*project:<template id>" = projects of one template (PN: Tools > Project
// Tools), else a scheme name.
inline const QString kGlobal;
inline const QString kAllProjects = QStringLiteral("*projects");
inline QString projectGroup(const QString &templateId) { return QStringLiteral("*project:") + templateId; }

class Store {
public:
    QMap<QString, QList<Tool>> groups;

    QList<Tool> tools(const QString &group) const { return groups.value(group); }
    // The Tools menu for a scheme: global, then the scheme's, then (with a
    // project open) the all-projects tools and those of its template.
    QList<Tool> menuTools(const QString &scheme, bool projectOpen, const QString &projectTemplate = {}) const;

    // Default location: <config>/UserTools.xml.
    static QString defaultPath();
    bool load(const QString &path, QString *error = nullptr);
    bool save(const QString &path, QString *error = nullptr) const;
    // The XML text (for tests and saving).
    QByteArray toXml() const;
    bool fromXml(const QByteArray &xml, QString *error = nullptr);
};

// What a command line may refer to.
struct Context {
    QString filePath;           // current file (absolute), empty for untitled
    int line = 0;               // 1-based
    int column = 0;             // 1-based
    QString word;               // word at the caret
    QString projectFile;        // active project (.pnproj)
    QString projectName;
    QString groupFile;          // project group (.ppg), if saved
    QString groupName;
    // %? : asks for parameters; false = cancelled (the tool is not run).
    std::function<bool(QString *)> askParameters;
    // $(ProjectProp:g.c.n) / $(FileProp:g.c.n): project template settings
    // of the active project / of the current file in it. `known` false:
    // no such setting (reported like an unknown variable).
    std::function<QString(bool file, const QString &key, bool *known)> templateProperty;
};

// Expands PN's tool variables in a command, parameter or folder string:
//   %f file name  %d directory (with trailing separator)  %n name without
//   extension  %l line  %c column  %w word  %p project file  %g project group
//   file  %? ask  %% percent  %(ENV) environment variable
//   $(ProjectPath) $(ProjectGroupPath) $(ProjectName) $(ProjectGroupName)
//   $(PNPath) $(ProjectProp:group.category.name) $(FileProp:group.category.name)
//   $$ dollar
// Returns false if the user cancelled %?. Unknown $(...) names are left out
// and listed in `unknown`.
bool expand(const QString &text, const Context &ctx, bool reverseSlashes, QString *out,
            QStringList *unknown = nullptr);

// Splits a parameter string into arguments like a shell: whitespace
// separates, '...' and "..." group (quotes removed). On Unix a backslash
// escapes the next character (inside "..." only \" \\ \$ \`); on Windows it is
// a path separator and only escapes a double quote.
QStringList splitArguments(const QString &params);

// The "Special Symbols" table of the tool editor: symbol, meaning.
QList<QPair<QString, QString>> symbols();

} // namespace Tools
