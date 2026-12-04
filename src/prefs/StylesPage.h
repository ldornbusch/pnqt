#pragma once

#include "prefs/PreferencesDialog.h"

#include <QWidget>

#include <memory>

class QCheckBox;
class QComboBox;
class QFontComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;

namespace Prefs {

struct ThemeDoc;

// Options > Fonts and Colours > Styles (PN's Styles page, for themes): the
// editor font, and per style role its text/background colour, bold, italic,
// underline and fill-to-end-of-line. Unset values inherit from the parent
// role ("comment.doc" from "comment", everything from "default").
//
// Changes are written at once as the user's copy of the theme,
// <config>/themes/<name>.toml, which overrides the built-in one; Reset Theme
// deletes that copy. Cancel in the Options dialog restores the files.
class StylesPage : public QWidget {
    Q_OBJECT
public:
    explicit StylesPage(QWidget *parent = nullptr);
    ~StylesPage() override;

    static CustomPage customPage();

    // For tests and the search.
    QString themeName() const;
    void setTheme(const QString &name);
    bool selectRole(const QString &role);
    QString selectedRole() const;
    void setFont(const QString &family, int size);   // family empty: the system's fixed font
    // Field: "fg", "bg" (colour or invalid = inherit), "bold", "italic",
    // "underline", "eol_filled" (bool, or invalid = inherit).
    void setRoleValue(const QString &field, const QVariant &value);
    // PN's per-style font: family empty = inherit (and the size with it).
    void setRoleFont(const QString &family, double size);
    // PN's presets: the current theme saved under a new name; a theme file
    // copied into the user themes. Return the new theme's name ("" = failed).
    QString saveThemeAs(const QString &title);
    QString importTheme(const QString &path);
    void resetRole();
    void resetTheme();
    static QString userFile(const QString &themeName);

private:
    void load(const QString &name);
    void save();
    void fillRoles();
    void updateRoleControls();
    void updateItem(int row);
    void pickColour(const QString &field);

    std::unique_ptr<ThemeDoc> m_doc;
    bool m_updating = false;
    QComboBox *m_theme;
    QCheckBox *m_systemFont;
    QFontComboBox *m_font;
    QSpinBox *m_size;
    QListWidget *m_roles;
    QPushButton *m_fg;
    QCheckBox *m_ownFg;
    QPushButton *m_bg;
    QCheckBox *m_ownBg;
    QCheckBox *m_bold;
    QCheckBox *m_italic;
    QCheckBox *m_underline;
    QCheckBox *m_eol;
    QCheckBox *m_ownFont;
    QFontComboBox *m_roleFont;
    QSpinBox *m_roleSize;
    QLabel *m_preview;
    QPushButton *m_saveAs;
    QPushButton *m_import;
    QPushButton *m_resetRole;
    QPushButton *m_resetTheme;
    QLabel *m_where;
};

} // namespace Prefs
