#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// PN's command line (pn.cpp, CMainFrame::handleCommandLine):
//
//   pnqt [switches] [file options] file [file options] file ...
//
//   --allowmulti        start a new instance even in single-instance mode
//   --reset             move the settings aside (config dir -> *.bak-<time>), quit
//   --exit              quit after the switches (with --reset)
//   --startup-time      print the time to first paint and quit (implies --allowmulti)
//   --checkassoc        check the file associations (Options > Integration) now
//   -h, --help / -v, --version
//   --mcp [--mcp-port N]                 MCP stdio bridge (no window)
//   --import-scheme F... [--output-dir D] [--force]
//                       convert PN .scheme files (no window); further
//                       files on the line are .scheme files too
//   -z X                ignored with its argument (Windows "replace Notepad")
//   per file, before it (PN):
//   -l, --line N        go to line N
//   -c, --col N         and column N
//   -s, --scheme NAME   use this scheme
//   --readonly          open write-protected
//   --follow            follow the file as it grows (View > Follow File)
//
// Switches may start with "-", "--" or "/" (Windows style) like in PN.
// "file:line[:col]" also works (compiler style), when the file exists.
namespace CommandLine {

struct Open {
    QString file;          // absolute
    int line = 0;          // 1-based, 0 = none
    int column = 0;        // 1-based, 0 = none
    QString scheme;
    bool readOnly = false;
    bool follow = false;   // --follow: View > Follow File (tail -f)
};

struct Args {
    bool allowMulti = false;
    bool reset = false;
    bool exit = false;
    bool startupTime = false;
    bool checkAssoc = false;  // --checkassoc: check the file associations now (PN)
    bool noSession = false;   // --no-session: neither restore nor save a session
    bool newSession = false;  // --new-session: start empty, save to the session on quit
    QString session;          // --session <name>
    bool help = false;
    bool version = false;
    bool mcp = false;         // --mcp: stdio bridge to the running editor
    int mcpPort = 0;          // --mcp-port N; 0: the MCP Server page's port
    bool importScheme = false;   // --import-scheme given (then no window)
    QStringList importSchemes;   // its files (repeatable)
    QString outputDir;        // --output-dir D (import)
    bool force = false;       // --force (import: overwrite)
    QVector<Open> files;
    QStringList errors;    // unknown switches, missing values
};

// `args` without the program name; relative files are resolved against `cwd`.
Args parse(const QStringList &args, const QString &cwd);

// Whether the command line may ask for something that needs no window
// (--help, --version, --mcp, --import-scheme): main() then parses it with
// a QCoreApplication first, which works without a display. Only a look at
// the switch names, before any application object exists; parse() decides.
bool mayNeedNoWindow(int argc, char *argv[]);

// Text for --help.
QString usage();

} // namespace CommandLine
