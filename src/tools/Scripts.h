#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVector>

class QProcess;

// PN's scripts without an embedded interpreter (CLAUDE.md: "Scripting").
//
// Scripts live in <config>/scripts; each subfolder is a group (the Scripts
// pane shows groups -> scripts, like PN). Two kinds:
//
// * Filter scripts: any program or script file. The selection (or the whole
//   document if nothing is selected) goes to stdin, stdout replaces it.
//   Optional header lines anywhere in the first 20 lines change that:
//       # pnqt-name: Sort lines            (shown name; default: file name)
//       # pnqt-input: selection | document | none
//       # pnqt-output: replace | insert | new | output | none
//   ("insert" = at the caret, "new" = a new document, "output" = the
//   Output pane). Any comment prefix works (#, //, --, ;, rem).
//   Scripts that are not executable run through an interpreter chosen by
//   extension (.py python3, .sh sh, .pl perl, .rb ruby, .js node, .lua lua,
//   .php php; on Windows also .ps1 PowerShell, .bat/.cmd cmd).
//
// * Macros (*.pnmacro, JSON): recorded with Tools > Record Script: command
//   ids (edit.line.duplicate, ...) and Scintilla's editing messages.
namespace Scripts {

struct Script {
    enum class Kind { Filter, Macro };
    Kind kind = Kind::Filter;
    QString name;     // shown name
    QString group;    // subfolder name, "" for the top folder
    QString path;
    QString input = QStringLiteral("selection");
    QString output = QStringLiteral("replace");
};

// <config>/scripts (created if missing).
QString directory();
// A name as a file name: characters no file system likes become '_'.
QString safeFileName(QString name);
// All scripts, sorted by group and name.
QVector<Script> scan(const QString &dir = directory());
// Reads the header of one file.
Script read(const QString &path, const QString &group = {});

// Program and arguments to run `path` (interpreter by extension if needed).
// Empty program: no way to run it (`why` says so).
QString program(const QString &path, QStringList *args, QString *why = nullptr);

// ---- Macros

struct Step {
    QString command;      // a command id, or empty for a Scintilla message
    int message = 0;
    qint64 wParam = 0;
    qint64 lParam = 0;
    QByteArray text;      // for messages whose lParam is a string
    bool hasText = false;
};

struct Macro {
    QString name;
    QVector<Step> steps;
};

// Scintilla messages that pass a string in lParam (copied when recorded).
bool messageHasText(int message);
// Messages a macro may send: only what recording can produce. A macro file
// is data; any other message (some take pointers) is skipped on replay.
bool replayable(int message);
QByteArray toJson(const Macro &m);
bool fromJson(const QByteArray &json, Macro *out, QString *error = nullptr);
// Appends a Scintilla message, merging typed text into one step.
void appendMessage(Macro &m, int message, qint64 wParam, qint64 lParam, const char *text);

// Runs one filter script in the background.
class Runner : public QObject {
    Q_OBJECT
public:
    explicit Runner(QObject *parent = nullptr);
    ~Runner() override;
    // Starts `script` with `input` on stdin in `workDir`.
    bool start(const Script &script, const QByteArray &input, const QString &workDir, QString *error);
    bool isRunning() const;
    void cancel();

signals:
    // exitCode 0 = success; stdout and stderr as produced.
    void finished(int exitCode, const QByteArray &out, const QByteArray &err);

private:
    QPointer<QProcess> m_process;
};

} // namespace Scripts
