#include "projects/ProjectTemplate.h"

#include "projects/Project.h"
#include "settings/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace Projects {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("ProjectTemplate", s); }

TemplateProperty::Type typeOf(QStringView tag, bool *ok)
{
    *ok = true;
    if (tag == QLatin1String("option"))
        return TemplateProperty::Type::Bool;
    if (tag == QLatin1String("int"))
        return TemplateProperty::Type::Int;
    if (tag == QLatin1String("text"))
        return TemplateProperty::Type::Text;
    if (tag == QLatin1String("optionlist"))
        return TemplateProperty::Type::Choice;
    if (tag == QLatin1String("filePath"))
        return TemplateProperty::Type::File;
    if (tag == QLatin1String("folderPath"))
        return TemplateProperty::Type::Folder;
    *ok = false;
    return TemplateProperty::Type::Text;
}

QVector<ProjectTemplate> &store()
{
    static QVector<ProjectTemplate> list;
    return list;
}

bool &loaded()
{
    static bool b = false;
    return b;
}

// Values of one group element: category -> (name -> text), in order.
struct GroupData {
    QList<QPair<QString, QList<QPair<QString, QString>>>> categories;
};

// Parses a captured user-data element if it is `group` in `ns`.
bool readGroup(const QString &xml, const QString &ns, const QString &group, GroupData *out)
{
    QXmlStreamReader r(xml);
    if (!r.readNextStartElement())
        return false;
    if (r.namespaceUri() != ns || r.name() != group)
        return false;
    while (r.readNextStartElement()) {   // categories
        QPair<QString, QList<QPair<QString, QString>>> cat;
        cat.first = r.name().toString();
        while (r.readNextStartElement())   // values
            cat.second.append({r.name().toString(), r.readElementText(QXmlStreamReader::SkipChildElements)});
        out->categories.append(cat);
    }
    return true;
}

QString writeGroup(const QString &ns, const QString &group, const GroupData &data)
{
    QString out;
    QXmlStreamWriter w(&out);
    w.writeDefaultNamespace(ns);
    w.writeStartElement(ns, group);
    for (const auto &cat : data.categories) {
        w.writeStartElement(ns, cat.first);
        for (const auto &v : cat.second)
            w.writeTextElement(ns, v.first, v.second);
        w.writeEndElement();
    }
    w.writeEndElement();
    return out;
}

} // namespace

const TemplateProperty *ProjectTemplate::find(bool file, const QString &group, const QString &category,
                                              const QString &name) const
{
    for (const TemplateGroup &g : file ? fileSet : projectSet) {
        if (g.name != group)
            continue;
        for (const TemplateCategory &c : g.categories) {
            if (c.name != category)
                continue;
            for (const TemplateProperty &p : c.properties)
                if (p.name == name)
                    return &p;
        }
    }
    return nullptr;
}

bool parseTemplate(const QByteArray &xml, ProjectTemplate *out, QString *error)
{
    QXmlStreamReader r(xml);
    ProjectTemplate t;
    if (!r.readNextStartElement() || r.name() != QLatin1String("projectConfig")) {
        if (error)
            *error = r.hasError() ? r.errorString() : tr("not a project template (<projectConfig> expected)");
        return false;
    }
    const auto a = r.attributes();
    t.id = a.value(QLatin1String("id")).toString();
    t.name = a.value(QLatin1String("name")).toString();
    t.ns = a.value(QLatin1String("ns")).toString();
    while (r.readNextStartElement()) {
        if (r.name() != QLatin1String("set")) {
            r.skipCurrentElement();
            continue;
        }
        const bool file = r.attributes().value(QLatin1String("type")) == QLatin1String("file");
        QVector<TemplateGroup> &set = file ? t.fileSet : t.projectSet;
        while (r.readNextStartElement()) {
            if (r.name() != QLatin1String("group")) {
                r.skipCurrentElement();
                continue;
            }
            TemplateGroup g;
            g.name = r.attributes().value(QLatin1String("name")).toString();
            g.description = r.attributes().value(QLatin1String("description")).toString();
            while (r.readNextStartElement()) {
                if (r.name() != QLatin1String("category")) {
                    r.skipCurrentElement();
                    continue;
                }
                TemplateCategory c;
                c.name = r.attributes().value(QLatin1String("name")).toString();
                c.description = r.attributes().value(QLatin1String("description")).toString();
                while (r.readNextStartElement()) {
                    bool ok = false;
                    TemplateProperty p;
                    p.type = typeOf(r.name(), &ok);
                    p.name = r.attributes().value(QLatin1String("name")).toString();
                    p.description = r.attributes().value(QLatin1String("description")).toString();
                    p.defaultValue = r.attributes().value(QLatin1String("default")).toString();
                    if (p.type == TemplateProperty::Type::Bool && p.defaultValue.isEmpty())
                        p.defaultValue = QStringLiteral("false");
                    if (p.type == TemplateProperty::Type::Choice) {
                        while (r.readNextStartElement()) {
                            if (r.name() == QLatin1String("value"))
                                p.choices.append({r.attributes().value(QLatin1String("description")).toString(),
                                                  r.attributes().value(QLatin1String("value")).toString()});
                            r.skipCurrentElement();
                        }
                        if (p.defaultValue.isEmpty() && !p.choices.isEmpty())
                            p.defaultValue = p.choices.first().second;
                    } else {
                        r.skipCurrentElement();
                    }
                    if (ok && !p.name.isEmpty())
                        c.properties << p;
                }
                g.categories << c;
            }
            set << g;
        }
    }
    if (r.hasError()) {
        if (error)
            *error = tr("line %1: %2").arg(r.lineNumber()).arg(r.errorString());
        return false;
    }
    if (t.id.isEmpty() || t.ns.isEmpty()) {
        if (error)
            *error = tr("the template needs an id and a namespace (ns)");
        return false;
    }
    if (t.name.isEmpty())
        t.name = t.id;
    *out = t;
    return true;
}

void reloadTemplates()
{
    QVector<ProjectTemplate> list;
    auto readDir = [&list](const QString &dir) {
        const QStringList files = QDir(dir).entryList({QStringLiteral("*.pnpt")}, QDir::Files, QDir::Name);
        for (const QString &f : files) {
            QFile file(dir + QLatin1Char('/') + f);
            ProjectTemplate t;
            QString error;
            if (!file.open(QIODevice::ReadOnly) || !parseTemplate(file.readAll(), &t, &error)) {
                qWarning("pnqt: project template %s: %s", qPrintable(file.fileName()), qPrintable(error));
                continue;
            }
            t.path = file.fileName();
            // A user template replaces a built-in one with the same id.
            for (int i = 0; i < list.size(); ++i)
                if (list[i].id == t.id) {
                    list.removeAt(i);
                    break;
                }
            list << t;
        }
    };
    readDir(QStringLiteral(":/projects"));
    readDir(Settings::configDir() + QStringLiteral("/projects"));
    store() = list;
    loaded() = true;
}

const QVector<ProjectTemplate> &templates()
{
    if (!loaded())
        reloadTemplates();
    return store();
}

const ProjectTemplate *templateById(const QString &id)
{
    if (id.isEmpty())
        return nullptr;
    for (const ProjectTemplate &t : templates())
        if (t.id.compare(id, Qt::CaseInsensitive) == 0)
            return &t;
    return nullptr;
}

QString userData(const Node &node, const QString &ns, const QString &group, const QString &category,
                 const QString &name, bool *found)
{
    if (found)
        *found = false;
    for (const QString &xml : node.extraXml) {
        GroupData data;
        if (!readGroup(xml, ns, group, &data))
            continue;
        for (const auto &cat : std::as_const(data.categories))
            if (cat.first == category)
                for (const auto &v : cat.second)
                    if (v.first == name) {
                        if (found)
                            *found = true;
                        return v.second;
                    }
    }
    return {};
}

void setUserData(Node &node, const QString &ns, const QString &group, const QString &category, const QString &name,
                 const QString &value)
{
    int index = -1;
    GroupData data;
    for (int i = 0; i < node.extraXml.size(); ++i)
        if (readGroup(node.extraXml.at(i), ns, group, &data)) {
            index = i;
            break;
        }
    auto cat = std::find_if(data.categories.begin(), data.categories.end(),
                            [&](const auto &c) { return c.first == category; });
    if (cat == data.categories.end()) {
        data.categories.append({category, {}});
        cat = data.categories.end() - 1;
    }
    auto v = std::find_if(cat->second.begin(), cat->second.end(), [&](const auto &p) { return p.first == name; });
    if (v == cat->second.end())
        cat->second.append({name, value});
    else
        v->second = value;
    const QString xml = writeGroup(ns, group, data);
    if (index >= 0)
        node.extraXml[index] = xml;
    else
        node.extraXml << xml;
}

QString propertyValue(const Node &node, const ProjectTemplate &t, bool fileSet, const QString &key, bool *known)
{
    const QStringList parts = key.split(QLatin1Char('.'));
    if (known)
        *known = false;
    if (parts.size() != 3)
        return {};
    const TemplateProperty *p = t.find(fileSet, parts[0], parts[1], parts[2]);
    bool found = false;
    const QString stored = userData(node, t.ns, parts[0], parts[1], parts[2], &found);
    if (known)
        *known = p || found;
    if (found)
        return stored;
    return p ? p->defaultValue : QString();
}

} // namespace Projects
