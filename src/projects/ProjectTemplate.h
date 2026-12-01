#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QVector>

// PN's project templates (.pnpt, PN 2.4 format): a template declares
// settings for projects and for their files, grouped as group > category >
// property. A project refers to its template by id (<Project typeId=...>);
// the values are stored in the .pnproj like PN does, as XML in the
// template's namespace under the project or <File> element:
//
//   <build xmlns="urn:pnqt:build"><general><target>app</target></general></build>
//
// Tools read them as $(ProjectProp:group.category.name) and
// $(FileProp:group.category.name).
//
// Templates: built in (:/projects/*.pnpt) and <config>/projects/*.pnpt
// (a user file with the same id replaces a built-in one).
namespace Projects {

struct Node;

struct TemplateProperty {
    enum class Type { Bool, Int, Text, Choice, File, Folder };
    Type type = Type::Text;
    QString name;
    QString description;
    QString defaultValue;                          // "true"/"false" for Bool
    QList<QPair<QString, QString>> choices;        // description, value
};

struct TemplateCategory {
    QString name;
    QString description;
    QVector<TemplateProperty> properties;
};

struct TemplateGroup {
    QString name;
    QString description;
    QVector<TemplateCategory> categories;
};

struct ProjectTemplate {
    QString id;
    QString name;
    QString ns;
    QString path;
    QVector<TemplateGroup> projectSet;
    QVector<TemplateGroup> fileSet;

    // The property group.category.name of a set, or null.
    const TemplateProperty *find(bool fileSet, const QString &group, const QString &category, const QString &name) const;
};

bool parseTemplate(const QByteArray &xml, ProjectTemplate *out, QString *error = nullptr);

// Built-in and user templates (read once; reloadTemplates() reads again).
const QVector<ProjectTemplate> &templates();
void reloadTemplates();
const ProjectTemplate *templateById(const QString &id);

// Stored values (PN's user data) of a node in namespace `ns`.
QString userData(const Node &node, const QString &ns, const QString &group, const QString &category,
                 const QString &name, bool *found = nullptr);
void setUserData(Node &node, const QString &ns, const QString &group, const QString &category, const QString &name,
                 const QString &value);

// The value of a template property: stored, else the template's default.
// `key` is "group.category.name"; fileSet: a file property.
QString propertyValue(const Node &node, const ProjectTemplate &t, bool fileSet, const QString &key, bool *known = nullptr);

} // namespace Projects
