#pragma once

#include "prefs/PreferencesDialog.h"

#include <QWidget>

#include <memory>

class QLabel;
class QTreeWidget;

namespace Prefs {

struct StylesColumn;

// Options > Fonts and Colours > Styles (PN's Styles page, for themes): the
// editor font, and per style role its text/background colour, bold, italic,
// underline, fill-to-end-of-line and font. Light and night theme side by
// side; the arrow buttons between them copy a colour across (adjusted for
// the other background, Shift+click exactly). Unset values inherit from the
// parent role ("comment.doc" from "comment", everything from "default").
//
// Changes are written at once as the user's copy of the theme,
// <config>/themes/<name>.toml, which overrides the built-in one; Reset Theme
// deletes that copy. Cancel in the Options dialog restores the files.
class StylesPage : public QWidget {
    Q_OBJECT
public:
    enum Mode { Light = 0, Night = 1 };

    explicit StylesPage(QWidget *parent = nullptr);
    ~StylesPage() override;

    static CustomPage customPage();

    // The column the functions below work on: set by setTheme / setCurrent
    // and by using a column's controls.
    Mode current() const { return m_cur; }
    void setCurrent(Mode m) { m_cur = m; }
    QString themeName() const { return themeName(m_cur); }
    QString themeName(Mode m) const;
    // Edits `name` in its column (dark themes: Night) and makes it current.
    void setTheme(const QString &name);
    void setTheme(Mode m, const QString &name);
    bool selectRole(const QString &role);
    QString selectedRole() const;
    QTreeWidget *roles() const { return m_roles; }
    void setFont(const QString &family, int size);   // family empty: the system's fixed font
    // Field: "fg", "bg" (colour or invalid = inherit), "bold", "italic",
    // "underline", "eol_filled" (bool, or invalid = inherit).
    void setRoleValue(const QString &field, const QVariant &value);
    // PN's per-style font: family empty = inherit (and the size with it).
    void setRoleFont(const QString &family, double size);
    // The arrow buttons: the selected role's "fg"/"bg" from one mode to the
    // other (inherited stays inherited); `exact` = no adjustment.
    void copyColour(const QString &field, bool toNight, bool exact);
    // PN's presets: the current theme saved under a new name; a theme file
    // copied into the user themes. Return the new theme's name ("" = failed).
    QString saveThemeAs(const QString &title);
    QString importTheme(const QString &path);
    void resetRole();
    void resetTheme();
    static QString userFile(const QString &themeName);

private:
    StylesColumn &col(Mode m) const { return *m_cols[m]; }
    void buildColumn(Mode m);
    void load(Mode m, const QString &name);
    void save(Mode m);
    void fillRoles();
    void updateRoleControls();
    void updateRoleControls(Mode m);
    void updateItems();
    void pickColour(Mode m, const QString &field);

    std::unique_ptr<StylesColumn> m_cols[2];
    Mode m_cur = Light;
    bool m_updating = false;
    QTreeWidget *m_roles;
    QLabel *m_where;
};

} // namespace Prefs
