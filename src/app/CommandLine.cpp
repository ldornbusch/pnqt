#include "app/CommandLine.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace CommandLine {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("CommandLine", s); }

// "-x", "--x" or "/x" -> "x" (lower case); "" if not a switch.
QString switchName(const QString &arg)
{
    if (arg.size() < 2)
        return {};
    if (arg.startsWith(QLatin1String("--")))
        return arg.mid(2).toLower();
    if (arg[0] == QLatin1Char('-'))
        return arg.mid(1).toLower();
#ifdef Q_OS_WIN
    if (arg[0] == QLatin1Char('/') && !arg.contains(QLatin1Char('\\')) && arg.indexOf(QLatin1Char('/'), 1) < 0)
        return arg.mid(1).toLower();
#endif
    return {};
}

} // namespace

Args parse(const QStringList &args, const QString &cwd)
{
    Args out;
    Open next;   // options for the next file
    const QDir base(cwd);
    for (int i = 0; i < args.size(); ++i) {
        const QString &arg = args.at(i);
        if (arg.isEmpty())
            continue;
        QString name = switchName(arg);
        QString inlineValue;
        if (const int eq = int(name.indexOf(QLatin1Char('='))); eq > 0) {   // --line=12
            name = name.left(eq);
            inlineValue = arg.mid(arg.indexOf(QLatin1Char('=')) + 1);   // the value keeps its case
        }
        if (name.isEmpty()) {
            // A file (or "file:line[:col]" when that is not a file itself).
            QString file = arg;
            static const QRegularExpression pos(QStringLiteral("^(.+?):(\\d+)(?::(\\d+))?$"));
            if (!QFileInfo::exists(base.absoluteFilePath(file))) {
                const QRegularExpressionMatch m = pos.match(arg);
                if (m.hasMatch() && QFileInfo::exists(base.absoluteFilePath(m.captured(1)))) {
                    file = m.captured(1);
                    next.line = m.captured(2).toInt();
                    if (!m.captured(3).isEmpty())
                        next.column = m.captured(3).toInt();
                }
            }
            next.file = QDir::cleanPath(base.absoluteFilePath(file));
            out.files << next;
            next = Open{};
            continue;
        }
        auto value = [&]() -> QString {
            if (!inlineValue.isEmpty())
                return inlineValue;
            if (i + 1 < args.size())
                return args.at(++i);
            out.errors << tr("%1 needs a value").arg(arg);
            return {};
        };
        if (name == QLatin1String("allowmulti"))
            out.allowMulti = true;
        else if (name == QLatin1String("reset"))
            out.reset = true;
        else if (name == QLatin1String("exit"))
            out.exit = true;
        else if (name == QLatin1String("no-session"))
            out.noSession = true;
        else if (name == QLatin1String("new-session"))
            out.newSession = true;
        else if (name == QLatin1String("session")) {
            out.session = value();
            out.allowMulti = true;   // its own window, even if PN-Qt is running
        }
        else if (name == QLatin1String("checkassoc"))
            out.checkAssoc = true;
        else if (name == QLatin1String("startup-time")) {
            out.startupTime = true;
            out.allowMulti = true;
        } else if (name == QLatin1String("h") || name == QLatin1String("help") || name == QLatin1String("?"))
            out.help = true;
        else if (name == QLatin1String("v") || name == QLatin1String("version"))
            out.version = true;
        else if (name == QLatin1String("z"))
            value();   // skipped with its argument
        else if (name == QLatin1String("l") || name == QLatin1String("line"))
            next.line = value().toInt();
        else if (name == QLatin1String("c") || name == QLatin1String("col") || name == QLatin1String("column"))
            next.column = value().toInt();
        else if (name == QLatin1String("s") || name == QLatin1String("scheme"))
            next.scheme = value();
        else if (name == QLatin1String("readonly"))
            next.readOnly = true;
        else if (name == QLatin1String("follow"))
            next.follow = true;
        else if (name == QLatin1String("mcp"))
            out.mcp = true;
        else if (name == QLatin1String("mcp-port"))
            out.mcpPort = value().toInt();
        else if (name == QLatin1String("import-scheme")) {
            out.importScheme = true;
            if (const QString f = value(); !f.isEmpty())
                out.importSchemes << f;
        } else if (name == QLatin1String("output-dir"))
            out.outputDir = value();
        else if (name == QLatin1String("force"))
            out.force = true;
        else
            out.errors << tr("unknown option %1").arg(arg);
    }
    return out;
}

bool mayNeedNoWindow(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        const QString name = switchName(QString::fromLocal8Bit(argv[i])).section(QLatin1Char('='), 0, 0);
        for (const char *s : {"h", "?", "help", "v", "version", "mcp", "import-scheme"})
            if (name == QLatin1String(s))
                return true;
    }
    return false;
}

QString usage()
{
    return tr("Usage: pnqt [options] [file options] file ...\n"
              "\n"
              "Options:\n"
              "  --allowmulti        start a new window even if PN-Qt is running\n"
              "  --reset             move the settings aside (they are kept as <config>.bak-<time>) and quit\n"
              "  --exit              quit after handling the options\n"
              "  --session NAME      open the named session (File > Sessions) in a new window\n"
              "  --no-session        start without a session: nothing restored, nothing saved\n"
              "  --new-session       start empty; the session is saved over on quit\n"
              "  --startup-time      print the time to first paint and quit\n"
              "  --checkassoc        check the file associations (Options > Integration) now\n"
              "  --mcp               MCP server on stdio for AI clients (connects to the running editor, starts it if needed)\n"
              "  --mcp-port N        with --mcp: the editor's MCP port, if not the one in Options > MCP Server\n"
              "  --import-scheme F   convert a Programmer's Notepad .scheme file; more files may follow\n"
              "  --output-dir DIR    with --import-scheme: where the .toml files go (default: <config>/schemes)\n"
              "  --force             with --import-scheme: overwrite existing files\n"
              "  -h, --help          this text\n"
              "  -v, --version       the version\n"
              "\n"
              "File options (for the file after them):\n"
              "  -l, --line N        go to line N\n"
              "  -c, --col N         go to column N\n"
              "  -s, --scheme NAME   use the scheme NAME (e.g. cpp, python)\n"
              "  --readonly          open write-protected\n"
              "  --follow            show new lines as the file grows (like tail -f)\n"
              "  file:line[:col]     the same as -l/-c\n"
              "\n"
              "With single-instance mode (Options > General) the files open in the running window.\n"
              "A file named \"portable\" next to the program keeps the settings in a \"settings\" folder there.\n");
}

} // namespace CommandLine
