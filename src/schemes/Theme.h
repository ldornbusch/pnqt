#pragma once

#include <QColor>
#include <QHash>
#include <QPalette>
#include <QString>

#include <optional>

// Text style of one semantic role. Unset fields inherit from the parent role.
struct RoleStyle {
    std::optional<QColor> fg;
    std::optional<QColor> bg;
    std::optional<bool> bold;
    std::optional<bool> italic;
    std::optional<bool> underline;
    std::optional<bool> eolFilled;   // background extends to the end of the line
    std::optional<QString> font;     // own font family (PN: per-style font); unset = the theme's
    std::optional<double> size;      // own size in points; unset = the theme's

    void inheritFrom(const RoleStyle &parent);
};

// A colour theme, loaded from data/themes/<name>.toml. Maps semantic roles
// ("keyword", "comment.doc", "diff.added", ...) to styles, so every scheme
// works with every theme.
//
//   [theme]   name, title, dark = true|false
//   [font]    family, size
//   [editor]  caret, selection_bg, current_line, line_number_fg, ... (colours)
//   [roles]   default = { fg = "#rrggbb", bg = "...", bold = true, italic = true, ... }
//   [palette] optional Qt palette for the window chrome (window, base, text, ...)
//
// Role lookup falls back from the most specific name: "comment.doc.line" ->
// "comment.doc" -> "comment" -> "default".
struct Theme {
    QString name;
    QString title;
    bool dark = false;
    QString fontFamily;
    int fontSize = 10;
    QHash<QString, RoleStyle> roles;
    QHash<QString, QColor> editor;
    std::optional<QPalette> palette;   // unset: keep the platform palette
    QColor separator;                  // [palette] separator: menu/toolbar separator lines (unset: derived)
    QString sourcePath;

    // Fully resolved style for a role: every field set.
    RoleStyle resolve(const QString &role) const;

    // Colour from [editor], or fallback if the theme doesn't set it.
    QColor editorColor(const char *key, const QColor &fallback) const;

    static bool parse(const QByteArray &toml, const QString &fallbackName, Theme *out,
                      QString *error);
};
