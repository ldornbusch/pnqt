#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// Converts PN 2.4 .scheme files (XML) to our TOML schemes:
//
//   pnqt --import-scheme lua.scheme [--import-scheme ...] [--output-dir DIR] [--force]
//
// Each <language> becomes one <name>.toml. PN's style classes map to roles
// (comment, keyword, string, ...); styles without a class get a role from
// their name, else the lexer's own style tags decide (as for built-in
// schemes). PN's explicit colours on a style become the language's own
// colours ([colours.light] as in PN, [colours.night] adjusted). Keyword classes (also include-class and master.scheme next to
// the file), base languages, properties, folding flags and comment tokens
// are converted. Extensions come from PN's extmap.dat next to the scheme
// file, else from a built-in scheme of the same name.
namespace PnSchemeImport {

struct Converted {
    QString name;          // scheme name (the file is <name>.toml)
    QString title;
    QByteArray toml;
    QStringList warnings;
};

// extmap.dat: ".ext=scheme" and "filename=scheme" lines -> scheme -> entries
// (extensions without the dot; file names as they are, marked with a
// leading '=' in the list).
QHash<QString, QStringList> parseExtMap(const QByteArray &data);

// Converts the XML of one .scheme file. `master` is master.scheme's XML (for
// shared keyword classes), `extMap` from parseExtMap. Returns an empty list
// and sets *error if the XML cannot be read.
QList<Converted> convert(const QByteArray &xml, const QByteArray &master,
                         const QHash<QString, QStringList> &extMap, QString *error);

// Reads `path` plus master.scheme and extmap.dat from its folder.
QList<Converted> convertFile(const QString &path, QString *error);

// The command line tool: writes <outputDir>/<name>.toml for every language,
// skipping existing files unless `force`. Prints what it did; returns the
// process exit code.
int run(const QStringList &files, const QString &outputDir, bool force);

} // namespace PnSchemeImport
