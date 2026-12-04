#pragma once

#include "editor/TextFile.h"

#include <QString>
#include <QStringList>

#include <optional>

class QWidget;

// File > Open and Save As (PN: filedialogs.cpp). Qt's own file dialog on
// every platform (main.cpp turns native dialogs off), because only that one
// can carry PN's extra choice: the encoding in Open, the line endings
// ("File Format") in Save As. Filters: All Files, then one per scheme.
namespace FileDialogs {

// "All Files (*)" then "<scheme title> (*.ext ...)" for every scheme with
// extensions or file names, sorted by title.
QStringList schemeFilters();

struct OpenResult {
    QStringList files;
    std::optional<TextFile::Encoding> encoding;   // empty: Automatic
};
OpenResult open(QWidget *parent, const QString &dir);

struct SaveResult {
    QString path;
    std::optional<TextFile::Eol> eol;   // empty: No change
};
SaveResult saveAs(QWidget *parent, const QString &start);

} // namespace FileDialogs
