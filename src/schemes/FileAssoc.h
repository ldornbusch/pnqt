#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// PN's user lists that tie files to schemes and to each other
// (Options > Files): File Types, SmartStart and Alternate Files. Each list is
// stored in pnqt.ini; until the user changes it, PN's defaults apply.
namespace FileAssoc {

struct Pair {
    QString first, second;
    bool operator==(const Pair &o) const { return first == o.first && second == o.second; }
};

// File Types: Match | Scheme. Match is an extension (".foo", "foo"), a file
// name ("Makefile.am") or a wildcard ("*.inc", "SCons*"). Beats the schemes'
// own extensions.
QList<Pair> fileTypes();
void setFileTypes(const QList<Pair> &list);
QString schemeForFile(const QString &path);   // "" = no user entry

// SmartStart: Starting Phrase | Scheme. A new or plain-text document whose
// text starts with the phrase gets the scheme (longest phrase wins).
QList<Pair> smartStart();
QList<Pair> defaultSmartStart();
void setSmartStart(const QList<Pair> &list);
QString smartStartScheme(const QByteArray &start);   // "" = none
int smartStartLongest();   // the longest phrase, in bytes

// Alternate Files: Extensions | Alternates (";"-separated, with dots), for
// Switch to Header/Source. The lists work in both directions.
QList<Pair> alternates();
QList<Pair> defaultAlternates();
void setAlternates(const QList<Pair> &list);
QStringList alternateExtensions(const QString &suffix);   // without dots, in order

} // namespace FileAssoc
