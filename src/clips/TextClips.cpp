#include "clips/TextClips.h"

#include "settings/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>
#include <map>

namespace TextClips {

// ------------------------------------------------------------ XML

bool parse(const QByteArray &xml, Set *set, QString *error)
{
    QXmlStreamReader r(xml);
    Clip *clip = nullptr;
    bool inClips = false;
    while (!r.atEnd()) {
        switch (r.readNext()) {
        case QXmlStreamReader::StartElement:
            if (r.name() == QLatin1String("clips")) {
                inClips = true;
                set->name = r.attributes().value(QLatin1String("name")).toString();
                const QString scheme = r.attributes().value(QLatin1String("scheme")).toString();
                if (set->scheme.isEmpty())
                    set->scheme = scheme;
            } else if (r.name() == QLatin1String("clip") && inClips) {
                set->clips.append({r.attributes().value(QLatin1String("name")).toString(),
                                   r.attributes().value(QLatin1String("shortcut")).toString(), QString()});
                clip = &set->clips.last();
            } else if (r.name() == QLatin1String("char") && clip) {
                // <char value="N"/>: a character that XML cannot hold as text.
                clip->text += QChar(r.attributes().value(QLatin1String("value")).toInt());
            }
            break;
        case QXmlStreamReader::Characters:
            if (clip)
                clip->text += r.text();
            break;
        case QXmlStreamReader::EndElement:
            if (r.name() == QLatin1String("clip"))
                clip = nullptr;
            break;
        default:
            break;
        }
    }
    if (r.hasError()) {
        if (error)
            *error = QCoreApplication::translate("TextClips", "Line %1: %2").arg(r.lineNumber()).arg(r.errorString());
        return false;
    }
    return true;
}

QByteArray toXml(const Set &set)
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.writeStartDocument();
    w.writeCharacters(QStringLiteral("\n"));
    w.writeStartElement(QStringLiteral("clips"));
    w.writeAttribute(QStringLiteral("name"), set.name);
    if (!set.scheme.isEmpty())
        w.writeAttribute(QStringLiteral("scheme"), set.scheme);
    for (const Clip &c : set.clips) {
        w.writeCharacters(QStringLiteral("\n"));
        w.writeStartElement(QStringLiteral("clip"));
        w.writeAttribute(QStringLiteral("name"), c.name);
        w.writeAttribute(QStringLiteral("shortcut"), c.shortcut);
        QString run;
        for (const QChar ch : c.text) {
            if (ch.unicode() < 0x20 && ch != QLatin1Char('\n') && ch != QLatin1Char('\t') && ch != QLatin1Char('\r')) {
                w.writeCharacters(run);
                run.clear();
                w.writeEmptyElement(QStringLiteral("char"));
                w.writeAttribute(QStringLiteral("value"), QString::number(ch.unicode()));
            } else {
                run += ch;
            }
        }
        w.writeCharacters(run);
        w.writeEndElement();
    }
    w.writeCharacters(QStringLiteral("\n"));
    w.writeEndElement();
    w.writeEndDocument();
    return out;
}

// ------------------------------------------------------------ Library

Library &Library::instance()
{
    static Library lib;
    return lib;
}

QString Library::userDir()
{
    return Settings::configDir() + QStringLiteral("/clips");
}

void Library::ensureLoaded()
{
    if (!m_loaded)
        reload();
}

void Library::reload()
{
    m_loaded = true;
    m_sets.clear();
    // scheme -> file name -> set; user files override built-in ones.
    std::map<QString, std::map<QString, std::unique_ptr<Set>>> found;
    auto scan = [&](const QString &root, bool builtin) {
        QDir dir(root);
        for (const QString &scheme : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            QDir sd(dir.filePath(scheme));
            for (const QString &file : sd.entryList({QStringLiteral("*.clips")}, QDir::Files)) {
                QFile f(sd.filePath(file));
                if (!f.open(QIODevice::ReadOnly))
                    continue;
                auto set = std::make_unique<Set>();
                set->scheme = scheme;   // the folder decides (as in PN)
                set->fileName = file;
                set->builtin = builtin;
                QString error;
                if (!parse(f.readAll(), set.get(), &error)) {
                    qWarning("%s: %s", qPrintable(f.fileName()), qPrintable(error));
                    continue;
                }
                set->scheme = scheme;
                found[scheme][file] = std::move(set);
            }
        }
    };
    scan(QStringLiteral(":/clips"), true);
    scan(userDir(), false);
    for (auto &files : found)
        for (auto &set : files.second)
            m_sets.push_back(std::move(set.second));
    emit changed();
}

QStringList Library::schemes() const
{
    QStringList out;
    for (const auto &s : m_sets)
        if (!out.contains(s->scheme))
            out << s->scheme;
    return out;
}

QList<Set *> Library::sets(const QString &scheme)
{
    ensureLoaded();
    QList<Set *> out;
    for (const auto &s : m_sets)
        if (s->scheme == scheme)
            out << s.get();
    return out;
}

QList<const Clip *> Library::clips(const QString &scheme)
{
    QList<const Clip *> out;
    for (Set *s : sets(scheme))
        for (const Clip &c : s->clips)
            out << &c;
    return out;
}

const Clip *Library::findShortcut(const QString &scheme, const QString &shortcut)
{
    if (shortcut.isEmpty())
        return nullptr;
    for (const Clip *c : clips(scheme))
        if (c->shortcut == shortcut)
            return c;
    return nullptr;
}

bool Library::save(Set *set, QString *error)
{
    const QString dir = userDir() + QLatin1Char('/') + set->scheme;
    QDir().mkpath(dir);
    QSaveFile f(dir + QLatin1Char('/') + set->fileName);
    const QByteArray xml = toXml(*set);
    if (!f.open(QIODevice::WriteOnly) || f.write(xml) != xml.size() || !f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    set->builtin = false;
    emit changed();
    return true;
}

Set *Library::addSet(const QString &scheme, const QString &name, QString *error)
{
    ensureLoaded();
    // <scheme>.clips, <scheme>1.clips, ... (PN's naming)
    QString file = scheme + QStringLiteral(".clips");
    for (int n = 1;; ++n) {
        const bool taken = std::any_of(m_sets.begin(), m_sets.end(), [&](const auto &s) {
            return s->scheme == scheme && s->fileName == file;
        });
        if (!taken)
            break;
        file = scheme + QString::number(n) + QStringLiteral(".clips");
    }
    auto set = std::make_unique<Set>();
    set->name = name;
    set->scheme = scheme;
    set->fileName = file;
    Set *raw = set.get();
    m_sets.push_back(std::move(set));
    if (!save(raw, error)) {
        m_sets.pop_back();
        return nullptr;
    }
    return raw;
}

bool Library::removeSet(Set *set, QString *error)
{
    if (set->builtin) {
        if (error)
            *error = tr("Built-in clip sets cannot be removed");
        return false;
    }
    const QString path = userDir() + QLatin1Char('/') + set->scheme + QLatin1Char('/') + set->fileName;
    if (QFile::exists(path) && !QFile::remove(path)) {
        if (error)
            *error = tr("%1 could not be deleted").arg(QDir::toNativeSeparators(path));
        return false;
    }
    // A user copy of a built-in set: the built-in one comes back.
    reload();
    return true;
}

// ------------------------------------------------------------ snippets

bool usesSelection(const QString &text)
{
    static const QRegularExpression re(QStringLiteral(R"(\$\{(PN_SelectedText|TM_SELECTED_TEXT)\b)"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re.match(text).hasMatch();
}

Expansion expand(const QString &text, const Variables &vars, const QString &indent, const QString &eol)
{
    Expansion out;
    QMap<int, QString> masterText;   // number -> default of its first use
    auto isNameChar = [](QChar c) { return c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('-'); };
    QString &r = out.text;
    auto addField = [&](int number, const QString &defaultText, bool hasDefault) {
        if (number == 0) {
            out.caret = int(r.size());
            r += defaultText;
            return;
        }
        Field f;
        f.number = number;
        f.start = int(r.size());
        if (masterText.contains(number)) {
            f.mirror = true;
            r += masterText.value(number);
        } else {
            masterText.insert(number, defaultText);
            r += defaultText;
        }
        Q_UNUSED(hasDefault);
        f.length = int(r.size()) - f.start;
        out.fields.append(f);
    };
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('\\') && i + 1 < text.size()) {
            r += text.at(++i);
            continue;
        }
        if (c == QLatin1Char('\r')) {
            if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n'))
                ++i;
            r += eol + indent;
            continue;
        }
        if (c == QLatin1Char('\n')) {
            r += eol + indent;
            continue;
        }
        if (c != QLatin1Char('$') || i + 1 >= text.size()) {
            r += c;
            continue;
        }
        const QChar n = text.at(i + 1);
        if (n.isDigit()) {
            int j = i + 1;
            while (j < text.size() && text.at(j).isDigit())
                ++j;
            addField(text.mid(i + 1, j - i - 1).toInt(), QString(), false);
            i = j - 1;
            continue;
        }
        if (n != QLatin1Char('{')) {
            r += c;
            continue;
        }
        // ${...}: find the matching brace (escapes allowed inside).
        int j = i + 2;
        QString body;
        int depth = 1;
        for (; j < text.size(); ++j) {
            const QChar b = text.at(j);
            if (b == QLatin1Char('\\') && j + 1 < text.size()) {
                body += b;
                body += text.at(++j);
                continue;
            }
            if (b == QLatin1Char('{'))
                ++depth;
            if (b == QLatin1Char('}') && --depth == 0)
                break;
            body += b;
        }
        if (j >= text.size()) {   // unterminated: literal
            r += c;
            continue;
        }
        i = j;
        const int colon = body.indexOf(QLatin1Char(':'));
        const QString head = colon < 0 ? body : body.left(colon);
        QString def = colon < 0 ? QString() : body.mid(colon + 1);
        // Escapes in the default text.
        QString defText;
        for (int k = 0; k < def.size(); ++k) {
            if (def.at(k) == QLatin1Char('\\') && k + 1 < def.size())
                ++k;
            defText += def.at(k);
        }
        defText.replace(QLatin1Char('\n'), eol + indent);
        bool number = !head.isEmpty();
        for (QChar h : head)
            number = number && h.isDigit();
        if (number) {
            addField(head.toInt(), defText, colon >= 0);
            continue;
        }
        bool name = !head.isEmpty();
        for (QChar h : head)
            name = name && isNameChar(h);
        if (!name) {
            r += QStringLiteral("${") + body + QLatin1Char('}');
            continue;
        }
        QString value;
        if (vars && vars(head, &value) && !(value.isEmpty() && colon >= 0))
            r += value;
        else
            r += defText;
    }
    return out;
}

} // namespace TextClips
