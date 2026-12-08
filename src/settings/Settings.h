#pragma once

#include <QSettings>
#include <QString>

// All settings live in plain files in the config dir (never the Windows
// registry):
//   Linux:   ~/.config/pnqt/
//   Windows: %APPDATA%/pnqt/
//   portable: <program dir>/settings if a file "portable" is next to the program
//   PNQT_CONFIG_DIR overrides all (tests)
// Milestone 4 replaces the ad-hoc keys with the settings registry.
namespace Settings {

QString configDir();          // created if missing
QString userSchemesDir();     // <config>/schemes, overrides/adds *.toml schemes
QString userThemesDir();      // <config>/themes, overrides/adds *.toml themes

// pnqt.ini in the config dir.
QSettings &ini();
// Takes over values stored under names that are no longer used (done for
// ini() when it is first opened).
void migrate(QSettings &settings);

} // namespace Settings
