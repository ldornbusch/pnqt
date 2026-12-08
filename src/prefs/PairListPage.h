#pragma once

#include "prefs/PreferencesDialog.h"
#include "schemes/FileAssoc.h"

#include <functional>

// PN's two-column list pages with Add / Edit / Remove and a small editor
// dialog: File Types (Match | Scheme), SmartStart (Starting Phrase | Scheme)
// and Alternate Files (Files | Alternates). Changes are saved at once; Cancel
// in the Options dialog puts the list back as it was.
namespace Prefs {

struct PairListSpec {
    QString name;                 // object name prefix: "<name>.list", "<name>.add", ...
    QString groupTitle;           // group box title
    QString intro;                // text above the list ("" = none)
    QString firstHeader, secondHeader;
    QString firstLabel, secondLabel;   // in the editor dialog
    bool secondIsScheme = false;  // the second column is a scheme (combo)
    std::function<QList<FileAssoc::Pair>()> load;
    std::function<void(const QList<FileAssoc::Pair> &)> save;
    std::function<QList<FileAssoc::Pair>()> defaults;   // optional: "Reset" button
    QStringList keywords;         // quick search
};

CustomPage pairListPage(const PairListSpec &spec);

} // namespace Prefs
