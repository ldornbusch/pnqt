#pragma once

#include <QString>

class QCoreApplication;

// The interface language (Tools > Options > General > Interface > Language,
// read straight from the settings file because it is needed before the
// options are declared) and loading the matching translations.
namespace Translation {

// "en", "de", ...: the setting, or for "auto" the system language if PN-Qt
// has a translation for it, else "en". The help uses the same (at once,
// the menus and dialogs from the next start).
QString language();

// Installs PN-Qt's translation (:/i18n/pnqt_<language>.qm) and Qt's own (for
// the standard buttons and dialogs). PNQT_TRANSLATION=<file.qm> loads that
// file instead (for trying a translation without building).
void install(QCoreApplication *app);

} // namespace Translation
