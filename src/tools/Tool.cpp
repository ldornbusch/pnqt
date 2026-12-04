#include "tools/Tool.h"

#include "settings/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>

namespace Tools {

bool Tool::operator==(const Tool &o) const
{
    return name == o.name && command == o.command && folder == o.folder && params == o.params
           && parsePattern == o.parsePattern && shortcut == o.shortcut && flags == o.flags;
}

QList<Tool> Store::menuTools(const QString &scheme, bool projectOpen, const QString &projectTemplate) const
{
    QList<Tool> out = groups.value(kGlobal);
    if (!scheme.isEmpty())
        out += groups.value(scheme);
    if (projectOpen) {
        out += groups.value(kAllProjects);
        if (!projectTemplate.isEmpty())
            out += groups.value(projectGroup(projectTemplate));
    }
    return out;
}

QString Store::defaultPath()
{
    return Settings::configDir() + QStringLiteral("/UserTools.xml");
}

namespace {

// PN stores shortcuts as a Windows hotkey WORD: low byte the virtual key,
// high byte HOTKEYF_SHIFT 1 / CONTROL 2 / ALT 4. We write QKeySequence text
// and read both.
QKeySequence parseShortcut(const QString &text)
{
    bool numeric = false;
    const int word = text.toInt(&numeric);
    if (!numeric)
        return QKeySequence::fromString(text, QKeySequence::PortableText);
    if (word == 0)
        return {};
    const int vk = word & 0xff;
    const int mods = (word >> 8) & 0xff;
    int key = 0;
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z'))
        key = vk;   // same codes as Qt::Key_0.. / Qt::Key_A..
    else if (vk >= 0x70 && vk <= 0x87)
        key = Qt::Key_F1 + (vk - 0x70);
    else
        return {};
    int combined = key;
    if (mods & 1)
        combined |= Qt::SHIFT;
    if (mods & 2)
        combined |= Qt::CTRL;
    if (mods & 4)
        combined |= Qt::ALT;
    return QKeySequence(combined);
}

} // namespace

bool Store::fromXml(const QByteArray &xml, QString *error)
{
    groups.clear();
    QXmlStreamReader r(xml);
    QString group;
    bool inGroup = false;
    QMap<QString, QList<QPair<int, Tool>>> indexed;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const auto name = r.name();
            const QXmlStreamAttributes a = r.attributes();
            if (name == QLatin1String("global")) {
                group = kGlobal;
                inGroup = true;
            } else if (name == QLatin1String("allProjects")) {
                group = kAllProjects;
                inGroup = true;
            } else if (name == QLatin1String("scheme")) {
                group = a.value(QLatin1String("name")).toString();
                inGroup = true;
            } else if (name == QLatin1String("project")) {
                // Tools of one project template (PN: projectid).
                const QString id = a.value(QLatin1String("projectid")).toString();
                group = id.isEmpty() ? kAllProjects : projectGroup(id);
                inGroup = true;
            } else if (name == QLatin1String("tool") && inGroup) {
                Tool t;
                t.name = a.value(QLatin1String("name")).toString();
                t.command = a.value(QLatin1String("command")).toString();
                t.folder = a.value(QLatin1String("folder")).toString();
                t.params = a.value(QLatin1String("params")).toString();
                t.parsePattern = a.value(QLatin1String("parsepattern")).toString();
                t.shortcut = parseShortcut(a.value(QLatin1String("shortcut")).toString());
                if (a.hasAttribute(QLatin1String("flags")))
                    t.flags = a.value(QLatin1String("flags")).toUInt();
                const int index = a.hasAttribute(QLatin1String("index"))
                                      ? a.value(QLatin1String("index")).toInt()
                                      : int(indexed[group].size());
                if (group.startsWith(QLatin1Char('*')))
                    t.flags |= IsProjectTool;
                indexed[group].append({index, t});
            }
        } else if (r.isEndElement()) {
            const auto name = r.name();
            if (name == QLatin1String("global") || name == QLatin1String("allProjects")
                || name == QLatin1String("scheme") || name == QLatin1String("project"))
                inGroup = false;
        }
    }
    if (r.hasError()) {
        if (error)
            *error = QCoreApplication::translate("Tools", "Line %1: %2").arg(r.lineNumber()).arg(r.errorString());
        groups.clear();
        return false;
    }
    for (auto it = indexed.begin(); it != indexed.end(); ++it) {
        auto list = it.value();
        std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        QList<Tool> &tools = groups[it.key()];
        for (const auto &p : std::as_const(list))
            tools.append(p.second);
    }
    return true;
}

QByteArray Store::toXml() const
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(true);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("schemetools"));
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        if (it.value().isEmpty())
            continue;
        if (it.key() == kGlobal) {
            w.writeStartElement(QStringLiteral("global"));
        } else if (it.key() == kAllProjects) {
            w.writeStartElement(QStringLiteral("allProjects"));
        } else if (it.key().startsWith(QLatin1String("*project:"))) {
            w.writeStartElement(QStringLiteral("project"));
            w.writeAttribute(QStringLiteral("projectid"), it.key().mid(9));
        } else {
            w.writeStartElement(QStringLiteral("scheme"));
            w.writeAttribute(QStringLiteral("name"), it.key());
        }
        int index = 0;
        for (const Tool &t : it.value()) {
            w.writeStartElement(QStringLiteral("tool"));
            w.writeAttribute(QStringLiteral("name"), t.name);
            w.writeAttribute(QStringLiteral("command"), t.command);
            w.writeAttribute(QStringLiteral("folder"), t.folder);
            w.writeAttribute(QStringLiteral("params"), t.params);
            w.writeAttribute(QStringLiteral("parsepattern"), t.parsePattern);
            w.writeAttribute(QStringLiteral("shortcut"), t.shortcut.toString(QKeySequence::PortableText));
            w.writeAttribute(QStringLiteral("flags"), QString::number(t.flags & ~unsigned(IsProjectTool)));
            w.writeAttribute(QStringLiteral("index"), QString::number(index++));
            w.writeEndElement();
        }
        w.writeEndElement();
    }
    w.writeEndElement();
    w.writeEndDocument();
    return out;
}

bool Store::load(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.exists()) {
        groups.clear();
        return true;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return fromXml(f.readAll(), error);
}

bool Store::save(const QString &path, QString *error) const
{
    QSaveFile f(path);
    const QByteArray xml = toXml();
    if (!f.open(QIODevice::WriteOnly) || f.write(xml) != xml.size() || !f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}

// ------------------------------------------------------------ variables

bool expand(const QString &text, const Context &ctx, bool reverseSlashes, QString *out, QStringList *unknown)
{
    const QFileInfo file(ctx.filePath);
    auto path = [reverseSlashes](QString p) {
        p = QDir::toNativeSeparators(p);
        if (reverseSlashes)
            p.replace(QLatin1Char('\\'), QLatin1Char('/'));
        return p;
    };
    auto dirOf = [&](const QString &f) {
        if (f.isEmpty())
            return QString();
        QString d = path(QFileInfo(f).absolutePath());
        const QChar sep = reverseSlashes ? QLatin1Char('/') : QDir::separator();
        if (!d.endsWith(sep))
            d += sep;
        return d;
    };
    QString r;
    r.reserve(text.size() + 32);
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        const QChar next = i + 1 < text.size() ? text.at(i + 1) : QChar();
        if (ch == QLatin1Char('%') && !next.isNull()) {
            ++i;
            switch (next.unicode()) {
            case 'f': r += file.fileName(); break;
            case 'd': r += dirOf(ctx.filePath); break;
            case 'n': r += file.completeBaseName(); break;
            case 'l': r += QString::number(ctx.line); break;
            case 'c': r += QString::number(ctx.column); break;
            case 'w': r += ctx.word; break;
            case 'p': r += ctx.projectFile.isEmpty() ? QString() : path(ctx.projectFile); break;
            case 'g': r += ctx.groupFile.isEmpty() ? QString() : path(ctx.groupFile); break;
            case '%': r += QLatin1Char('%'); break;
            case '?': {
                QString answer;
                if (!ctx.askParameters || !ctx.askParameters(&answer))
                    return false;
                r += answer;
                break;
            }
            case '(': {
                const int close = text.indexOf(QLatin1Char(')'), i + 1);
                if (close < 0) {
                    r += QStringLiteral("%(");
                    break;
                }
                r += qEnvironmentVariable(text.mid(i + 1, close - i - 1).toLocal8Bit().constData());
                i = close;
                break;
            }
            default:
                r += ch;
                r += next;
            }
        } else if (ch == QLatin1Char('$') && next == QLatin1Char('$')) {
            r += QLatin1Char('$');
            ++i;
        } else if (ch == QLatin1Char('$') && next == QLatin1Char('(')) {
            const int close = text.indexOf(QLatin1Char(')'), i + 2);
            if (close < 0) {
                r += ch;
                continue;
            }
            const QString key = text.mid(i + 2, close - i - 2);
            if (key == QLatin1String("ProjectPath"))
                r += dirOf(ctx.projectFile);
            else if (key == QLatin1String("ProjectGroupPath"))
                r += dirOf(ctx.groupFile);
            else if (key == QLatin1String("ProjectName"))
                r += ctx.projectName;
            else if (key == QLatin1String("ProjectGroupName"))
                r += ctx.groupName;
            else if (key == QLatin1String("PNPath"))
                r += dirOf(QCoreApplication::applicationFilePath());
            else if (key.startsWith(QLatin1String("ProjectProp:")) || key.startsWith(QLatin1String("FileProp:"))) {
                const bool file = key.startsWith(QLatin1String("FileProp:"));
                bool known = false;
                const QString value = ctx.templateProperty ? ctx.templateProperty(file, key.mid(key.indexOf(QLatin1Char(':')) + 1), &known)
                                                           : QString();
                r += value;
                if (!known && unknown)
                    unknown->append(key);
            }
            else if (unknown)
                unknown->append(key);
            i = close;
        } else {
            r += ch;
        }
    }
    *out = r;
    return true;
}

QStringList splitArguments(const QString &params)
{
#ifdef Q_OS_WIN
    const bool unixEscapes = false;
#else
    const bool unixEscapes = true;
#endif
    QStringList out;
    QString current;
    bool inArg = false;
    QChar quote;   // ' or " while inside quotes
    for (int i = 0; i < params.size(); ++i) {
        const QChar c = params.at(i);
        const QChar next = i + 1 < params.size() ? params.at(i + 1) : QChar();
        if (quote == QLatin1Char('\'')) {
            if (c == quote)
                quote = QChar();
            else
                current += c;
            continue;
        }
        if (c == QLatin1Char('\\') && !next.isNull()) {
            const bool escapes = quote == QLatin1Char('"')
                                     ? (next == QLatin1Char('"') || (unixEscapes && QStringLiteral("\\$`").contains(next)))
                                     : (unixEscapes || next == QLatin1Char('"'));
            if (escapes) {
                current += next;
                inArg = true;
                ++i;
                continue;
            }
        }
        if (quote == QLatin1Char('"')) {
            if (c == quote)
                quote = QChar();
            else
                current += c;
            continue;
        }
        if (c == QLatin1Char('\'') || c == QLatin1Char('"')) {
            quote = c;
            inArg = true;
        } else if (c.isSpace()) {
            if (inArg)
                out << current;
            current.clear();
            inArg = false;
        } else {
            current += c;
            inArg = true;
        }
    }
    if (inArg)
        out << current;
    return out;
}

QList<QPair<QString, QString>> symbols()
{
    auto tr = [](const char *s) { return QCoreApplication::translate("Tools", s); };
    return {
        {QStringLiteral("%f"), tr("File name (main.cpp)")},
        {QStringLiteral("%d"), tr("Folder of the file, with a trailing separator")},
        {QStringLiteral("%n"), tr("File name without extension (main)")},
        {QStringLiteral("%l"), tr("Current line number")},
        {QStringLiteral("%c"), tr("Current column number")},
        {QStringLiteral("%w"), tr("Current word")},
        {QStringLiteral("%p"), tr("Active project file")},
        {QStringLiteral("%g"), tr("Project group file")},
        {QStringLiteral("%?"), tr("Ask for parameters when the tool runs")},
        {QStringLiteral("%(NAME)"), tr("Environment variable NAME")},
        {QStringLiteral("%%"), tr("A % sign")},
        {QStringLiteral("$(ProjectPath)"), tr("Folder of the active project")},
        {QStringLiteral("$(ProjectName)"), tr("Name of the active project")},
        {QStringLiteral("$(ProjectGroupPath)"), tr("Folder of the project group")},
        {QStringLiteral("$(ProjectGroupName)"), tr("Name of the project group")},
        {QStringLiteral("$(PNPath)"), tr("Folder of PN-Qt itself")},
        {QStringLiteral("$(ProjectProp:group.category.name)"), tr("A setting of the active project (project template)")},
        {QStringLiteral("$(FileProp:group.category.name)"), tr("A setting of the current file in the active project (project template)")},
        {QStringLiteral("$$"), tr("A $ sign")},
    };
}

} // namespace Tools
