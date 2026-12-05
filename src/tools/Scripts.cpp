#include "tools/Scripts.h"

#include "settings/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#include <Scintilla.h>

#include <algorithm>

namespace Scripts {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("Scripts", s); }

} // namespace

QString directory()
{
    const QString dir = Settings::configDir() + QStringLiteral("/scripts");
    QDir().mkpath(dir);
    return dir;
}

QString safeFileName(QString name)
{
    static const QRegularExpression bad(QStringLiteral("[\\\\/:*?\"<>|]"));
    return name.replace(bad, QStringLiteral("_"));
}

Script read(const QString &path, const QString &group)
{
    Script s;
    s.path = path;
    s.group = group;
    const QFileInfo fi(path);
    s.name = fi.completeBaseName();
    if (fi.suffix().compare(QLatin1String("pnmacro"), Qt::CaseInsensitive) == 0) {
        s.kind = Script::Kind::Macro;
        QFile f(path);
        Macro m;
        if (f.open(QIODevice::ReadOnly) && fromJson(f.readAll(), &m) && !m.name.isEmpty())
            s.name = m.name;
        return s;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return s;
    static const QRegularExpression header(QStringLiteral("pnqt-(name|input|output)\\s*:\\s*(.+?)\\s*$"));
    for (int i = 0; i < 20 && !f.atEnd(); ++i) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        const QRegularExpressionMatch m = header.match(line);
        if (!m.hasMatch())
            continue;
        const QString key = m.captured(1);
        const QString value = m.captured(2);
        if (key == QLatin1String("name"))
            s.name = value;
        else if (key == QLatin1String("input"))
            s.input = value.toLower();
        else
            s.output = value.toLower();
    }
    return s;
}

QVector<Script> scan(const QString &dir)
{
    QVector<Script> out;
    const QDir root(dir);
    QDirIterator it(dir, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QFileInfo fi(path);
        if (fi.fileName().startsWith(QLatin1Char('.')) || fi.fileName().endsWith(QLatin1Char('~')))
            continue;
        const QString rel = root.relativeFilePath(fi.absolutePath());
        out << read(path, rel == QLatin1String(".") ? QString() : rel);
    }
    std::sort(out.begin(), out.end(), [](const Script &a, const Script &b) {
        if (a.group != b.group)
            return a.group.compare(b.group, Qt::CaseInsensitive) < 0;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return out;
}

QString program(const QString &path, QStringList *args, QString *why)
{
    const QFileInfo fi(path);
    const QString ext = fi.suffix().toLower();
    struct Interp {
        const char *ext;
        const char *program;
        const char *arg;
    };
    static const Interp interps[] = {
        {"py", "python3", nullptr}, {"sh", "sh", nullptr},   {"bash", "bash", nullptr}, {"pl", "perl", nullptr},
        {"rb", "ruby", nullptr},    {"js", "node", nullptr}, {"lua", "lua", nullptr},   {"php", "php", nullptr},
#ifdef Q_OS_WIN
        {"ps1", "powershell", "-File"}, {"bat", "cmd", "/c"}, {"cmd", "cmd", "/c"},
#endif
    };
    args->clear();
#ifndef Q_OS_WIN
    if (fi.isExecutable())
        return fi.absoluteFilePath();
#else
    if (ext == QLatin1String("exe") || ext == QLatin1String("com"))
        return fi.absoluteFilePath();
#endif
    for (const Interp &i : interps) {
        if (ext != QLatin1String(i.ext))
            continue;
        QString prog = QStandardPaths::findExecutable(QString::fromLatin1(i.program));
#ifdef Q_OS_WIN
        if (prog.isEmpty() && ext == QLatin1String("py"))
            prog = QStandardPaths::findExecutable(QStringLiteral("python"));
#endif
        if (prog.isEmpty()) {
            if (why)
                *why = tr("%1 is needed to run %2 scripts and was not found").arg(QString::fromLatin1(i.program), ext);
            return {};
        }
        if (i.arg)
            *args << QString::fromLatin1(i.arg);
        *args << fi.absoluteFilePath();
        return prog;
    }
    // No known extension: the program its "#!" line names (the only way on
    // Windows; elsewhere for a script that was not made executable).
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray first = f.readLine(1024).trimmed();
        if (first.startsWith("#!")) {
            QStringList words = QString::fromUtf8(first.mid(2)).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (!words.isEmpty() && QFileInfo(words.first()).fileName() == QLatin1String("env")) {
                words.removeFirst();
                if (!words.isEmpty() && words.first() == QLatin1String("-S"))
                    words.removeFirst();
            }
            if (!words.isEmpty()) {
                const QString named = words.takeFirst();
                const QString name = QFileInfo(named).fileName();
                QString prog;
#ifndef Q_OS_WIN
                if (QFileInfo(named).isAbsolute() && QFileInfo(named).isExecutable())
                    prog = named;
#endif
                if (prog.isEmpty())
                    prog = QStandardPaths::findExecutable(name);
#ifdef Q_OS_WIN
                if (prog.isEmpty() && name == QLatin1String("python3"))
                    prog = QStandardPaths::findExecutable(QStringLiteral("python"));
#endif
                if (prog.isEmpty()) {
                    if (why)
                        *why = tr("%1 is needed to run %2 and was not found").arg(name, fi.fileName());
                    return {};
                }
                *args = words;
                *args << fi.absoluteFilePath();
                return prog;
            }
        }
    }
    if (why)
        *why = tr("%1 is not executable and has no known script extension "
                  "(make it executable or use .py, .sh, .pl, .rb, .js, .lua, .php)")
                   .arg(fi.fileName());
    return {};
}

// ---- Macros

bool messageHasText(int message)
{
    switch (message) {
    case SCI_REPLACESEL:
    case SCI_ADDTEXT:
    case SCI_INSERTTEXT:
    case SCI_APPENDTEXT:
    case SCI_SEARCHNEXT:
    case SCI_SEARCHPREV:
        return true;
    default:
        return false;
    }
}

// The messages Scintilla reports while recording (Editor::NotifyMacroRecord):
// caret moves, selections, typing, clipboard and line commands. Their
// parameters are numbers, or a text we pass ourselves.
bool replayable(int message)
{
    switch (message) {
    case SCI_CUT:
    case SCI_COPY:
    case SCI_PASTE:
    case SCI_CLEAR:
    case SCI_REPLACESEL:
    case SCI_ADDTEXT:
    case SCI_INSERTTEXT:
    case SCI_APPENDTEXT:
    case SCI_CLEARALL:
    case SCI_SELECTALL:
    case SCI_GOTOLINE:
    case SCI_GOTOPOS:
    case SCI_SEARCHANCHOR:
    case SCI_SEARCHNEXT:
    case SCI_SEARCHPREV:
    case SCI_LINEDOWN:
    case SCI_LINEDOWNEXTEND:
    case SCI_PARADOWN:
    case SCI_PARADOWNEXTEND:
    case SCI_LINEUP:
    case SCI_LINEUPEXTEND:
    case SCI_PARAUP:
    case SCI_PARAUPEXTEND:
    case SCI_CHARLEFT:
    case SCI_CHARLEFTEXTEND:
    case SCI_CHARRIGHT:
    case SCI_CHARRIGHTEXTEND:
    case SCI_WORDLEFT:
    case SCI_WORDLEFTEXTEND:
    case SCI_WORDRIGHT:
    case SCI_WORDRIGHTEXTEND:
    case SCI_WORDPARTLEFT:
    case SCI_WORDPARTLEFTEXTEND:
    case SCI_WORDPARTRIGHT:
    case SCI_WORDPARTRIGHTEXTEND:
    case SCI_WORDLEFTEND:
    case SCI_WORDLEFTENDEXTEND:
    case SCI_WORDRIGHTEND:
    case SCI_WORDRIGHTENDEXTEND:
    case SCI_HOME:
    case SCI_HOMEEXTEND:
    case SCI_LINEEND:
    case SCI_LINEENDEXTEND:
    case SCI_HOMEWRAP:
    case SCI_HOMEWRAPEXTEND:
    case SCI_LINEENDWRAP:
    case SCI_LINEENDWRAPEXTEND:
    case SCI_DOCUMENTSTART:
    case SCI_DOCUMENTSTARTEXTEND:
    case SCI_DOCUMENTEND:
    case SCI_DOCUMENTENDEXTEND:
    case SCI_STUTTEREDPAGEUP:
    case SCI_STUTTEREDPAGEUPEXTEND:
    case SCI_STUTTEREDPAGEDOWN:
    case SCI_STUTTEREDPAGEDOWNEXTEND:
    case SCI_PAGEUP:
    case SCI_PAGEUPEXTEND:
    case SCI_PAGEDOWN:
    case SCI_PAGEDOWNEXTEND:
    case SCI_EDITTOGGLEOVERTYPE:
    case SCI_CANCEL:
    case SCI_DELETEBACK:
    case SCI_TAB:
    case SCI_LINEINDENT:
    case SCI_BACKTAB:
    case SCI_LINEDEDENT:
    case SCI_FORMFEED:
    case SCI_VCHOME:
    case SCI_VCHOMEEXTEND:
    case SCI_VCHOMEWRAP:
    case SCI_VCHOMEWRAPEXTEND:
    case SCI_VCHOMEDISPLAY:
    case SCI_VCHOMEDISPLAYEXTEND:
    case SCI_DELWORDLEFT:
    case SCI_DELWORDRIGHT:
    case SCI_DELWORDRIGHTEND:
    case SCI_DELLINELEFT:
    case SCI_DELLINERIGHT:
    case SCI_LINECOPY:
    case SCI_LINECUT:
    case SCI_LINEDELETE:
    case SCI_LINETRANSPOSE:
    case SCI_LINEREVERSE:
    case SCI_LINEDUPLICATE:
    case SCI_LOWERCASE:
    case SCI_UPPERCASE:
    case SCI_LINESCROLLDOWN:
    case SCI_LINESCROLLUP:
    case SCI_DELETEBACKNOTLINE:
    case SCI_HOMEDISPLAY:
    case SCI_HOMEDISPLAYEXTEND:
    case SCI_LINEENDDISPLAY:
    case SCI_LINEENDDISPLAYEXTEND:
    case SCI_SETSELECTIONMODE:
    case SCI_LINEDOWNRECTEXTEND:
    case SCI_LINEUPRECTEXTEND:
    case SCI_CHARLEFTRECTEXTEND:
    case SCI_CHARRIGHTRECTEXTEND:
    case SCI_HOMERECTEXTEND:
    case SCI_VCHOMERECTEXTEND:
    case SCI_LINEENDRECTEXTEND:
    case SCI_PAGEUPRECTEXTEND:
    case SCI_PAGEDOWNRECTEXTEND:
    case SCI_SELECTIONDUPLICATE:
    case SCI_COPYALLOWLINE:
    case SCI_CUTALLOWLINE:
    case SCI_VERTICALCENTRECARET:
    case SCI_MOVESELECTEDLINESUP:
    case SCI_MOVESELECTEDLINESDOWN:
    case SCI_SCROLLTOSTART:
    case SCI_SCROLLTOEND:
    case SCI_NEWLINE:
        return true;
    default:
        return false;
    }
}

void appendMessage(Macro &m, int message, qint64 wParam, qint64 lParam, const char *text)
{
    Step s;
    s.message = message;
    s.wParam = wParam;
    s.lParam = lParam;
    if (messageHasText(message)) {
        s.hasText = true;
        s.text = text ? QByteArray(text, message == SCI_ADDTEXT || message == SCI_APPENDTEXT ? int(wParam) : int(qstrlen(text)))
                      : QByteArray();
        s.lParam = 0;
        // Typing: one step per run of characters.
        if (message == SCI_REPLACESEL && !m.steps.isEmpty() && m.steps.last().message == SCI_REPLACESEL
            && m.steps.last().command.isEmpty()) {
            m.steps.last().text += s.text;
            return;
        }
    }
    m.steps << s;
}

QByteArray toJson(const Macro &m)
{
    QJsonArray steps;
    for (const Step &s : m.steps) {
        QJsonObject o;
        if (!s.command.isEmpty()) {
            o.insert(QStringLiteral("command"), s.command);
        } else {
            o.insert(QStringLiteral("sci"), s.message);
            if (s.hasText)
                o.insert(QStringLiteral("text"), QString::fromUtf8(s.text));
            else {
                if (s.wParam)
                    o.insert(QStringLiteral("w"), double(s.wParam));
                if (s.lParam)
                    o.insert(QStringLiteral("l"), double(s.lParam));
            }
        }
        steps.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("pnqt-macro"), 1);
    root.insert(QStringLiteral("name"), m.name);
    root.insert(QStringLiteral("steps"), steps);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool fromJson(const QByteArray &json, Macro *out, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (!doc.isObject() || !doc.object().contains(QLatin1String("pnqt-macro"))) {
        if (error)
            *error = pe.error != QJsonParseError::NoError ? pe.errorString() : tr("not a PN-Qt macro");
        return false;
    }
    const QJsonObject root = doc.object();
    Macro m;
    m.name = root.value(QLatin1String("name")).toString();
    for (const QJsonValue &v : root.value(QLatin1String("steps")).toArray()) {
        const QJsonObject o = v.toObject();
        Step s;
        s.command = o.value(QLatin1String("command")).toString();
        if (s.command.isEmpty()) {
            s.message = o.value(QLatin1String("sci")).toInt();
            if (s.message == 0)
                continue;
            s.hasText = messageHasText(s.message);
            s.text = o.value(QLatin1String("text")).toString().toUtf8();
            s.wParam = qint64(o.value(QLatin1String("w")).toDouble());
            s.lParam = qint64(o.value(QLatin1String("l")).toDouble());
        }
        m.steps << s;
    }
    *out = m;
    return true;
}

// ---- Runner

Runner::Runner(QObject *parent) : QObject(parent) {}

Runner::~Runner()
{
    cancel();
}

bool Runner::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

void Runner::cancel()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(1000);
        m_process->deleteLater();
        m_process = nullptr;
    }
}

bool Runner::start(const Script &script, const QByteArray &input, const QString &workDir, QString *error)
{
    if (isRunning()) {
        if (error)
            *error = tr("another script is still running");
        return false;
    }
    QStringList args;
    QString why;
    const QString prog = program(script.path, &args, &why);
    if (prog.isEmpty()) {
        if (error)
            *error = why;
        return false;
    }
    auto *p = new QProcess(this);
    m_process = p;
    p->setProgram(prog);
    p->setArguments(args);
    if (!workDir.isEmpty() && QFileInfo(workDir).isDir())
        p->setWorkingDirectory(workDir);
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus status) {
        const QByteArray out = p->readAllStandardOutput();
        const QByteArray err = p->readAllStandardError();
        p->deleteLater();
        if (m_process == p)
            m_process = nullptr;
        emit finished(status == QProcess::NormalExit ? code : -1, out, err);
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        if (m_process == p)
            m_process = nullptr;
        emit finished(-1, {}, p->errorString().toUtf8());
    });
    p->start();
    if (script.input != QLatin1String("none"))
        p->write(input);
    p->closeWriteChannel();
    return true;
}

} // namespace Scripts
