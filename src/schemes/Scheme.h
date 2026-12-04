#pragma once

#include "schemes/Theme.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include <map>
#include <optional>

// A language scheme, loaded from one TOML file (data/schemes/<name>.toml).
//
//   [scheme]
//   name = "cpp"                 # unique id (defaults to the file name)
//   title = "C / C++"            # shown in menus
//   lexer = "cpp"                # Lexilla lexer name; "null" = plain text
//   extensions = ["c", "h"]      # without dot, case-insensitive
//   filenames = ["Makefile"]     # exact file names, case-insensitive
//   wordchars = "a-zA-Z0-9_-"    # optional: characters of a word (double-click,
//                                # Ctrl+arrows, whole word, highlight); ranges allowed
//
//   [comments]                   # used by Edit > Comments (milestone 2)
//   line = "//"
//   block = ["/*", "*/"]
//
//   [keywords]                   # Scintilla keyword sets 0..8
//   0 = "if else while ..."
//
//   [properties]                 # Lexilla properties
//   fold = "1"
//
//   [styles]                     # Lexilla style number -> semantic role.
//   16 = "type"                  # Styles not listed get a role from the lexer's
//                                # own style tags, or "default".
struct Scheme {
    QString name;
    QString title;
    QString lexer;
    QStringList extensions;
    QStringList filenames;
    QString wordChars;   // empty: Scintilla's default (letters, digits, '_')
    QString lineComment;
    QString blockCommentStart;
    QString blockCommentEnd;
    QStringList keywords;
    std::map<QString, QString> properties;
    QHash<int, QString> styles;
    // PN's "Override indentation" (Fonts and Colours > Advanced > More
    // Options): [scheme] use_tabs = true|false, tab_width = n (0 = keep).
    std::optional<bool> useTabs;
    int tabWidth = 0;
    // Own colours of this language, over the theme's roles (PN: colours per
    // scheme): [colours.light] / [colours.night], style number =
    // { fg, bg, bold, italic, underline, eol_filled }. Index 0 light, 1 night.
    QHash<int, RoleStyle> colours[2];
    QString sourcePath;

    // Parses TOML text. Returns false and fills *error on failure.
    // fallbackName is used when [scheme].name is missing.
    static bool parse(const QByteArray &toml, const QString &fallbackName,
                      Scheme *out, QString *error);
};

// Maps a Lexilla style tag string ("comment documentation line",
// "literal string", ...) to one of our semantic roles ("comment.doc", "string").
QString roleFromLexerTags(const QString &tags);
