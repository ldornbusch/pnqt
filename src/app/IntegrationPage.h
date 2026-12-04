#pragma once

#include "prefs/PreferencesDialog.h"

// Options > Integration (PN's File Associations page): Extension + Method,
// the list with a marker where PN-Qt is not the handler, Check Now and
// "Add Edit With...". The list is registered when the Options dialog is
// closed with OK (as in PN).
namespace IntegrationPage {

Prefs::CustomPage customPage();

} // namespace IntegrationPage
