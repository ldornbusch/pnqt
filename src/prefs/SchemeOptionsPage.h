#pragma once

#include "prefs/PreferencesDialog.h"

#include <QWidget>

#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QTabWidget;
class QTimer;
class QTreeWidget;

namespace Prefs {

// Options > Fonts and Colors > Advanced (PN's per-scheme settings): pick a
// scheme, then
//   Styles:       which style role each of the lexer's styles gets
//                 (colors come from the theme's roles: Styles page),
//   Keywords:     the keyword sets in an editor, with Sort and Reset,
//   More Options: PN's "Override indentation" (tabs / spaces, tab width).
// Changes go to the user's copy of the scheme, <config>/schemes/<name>.toml,
// which overrides the built-in one; Reset Scheme deletes it. Cancel in the
// Options dialog restores the files.
class SchemeOptionsPage : public QWidget {
    Q_OBJECT
public:
    explicit SchemeOptionsPage(QWidget *parent = nullptr);

    static CustomPage customPage();
    static QString userFile(const QString &scheme);

    // For tests.
    void setScheme(const QString &name);
    QString schemeName() const { return m_name; }
    void setKeywords(int set, const QString &words);   // saves
    void sortKeywords();
    void setStyleRole(int style, const QString &role);  // "" = automatic
    void setIndentation(const QString &mode, int width);   // "none", "tabs", "spaces"
    // The language's own colors for a style (PN: colors per scheme), light
    // and night: on = starts from the themes' colors, off = the role's again.
    void setOwnColors(int style, bool on);
    void setStyleColor(int style, bool night, const QString &field, const QColor &color);   // "fg", "bg"
    void copyStyleColor(int style, const QString &field, bool toNight, bool exact);
    void resetScheme();
    QTabWidget *tabs() const { return m_tabs; }

private:
    void load();
    void fillKeywords();
    void fillStyles();
    void saveKeywordsNow();
    void updateColorControls();
    bool write(const std::function<void(void *table)> &edit);   // toml::table*

    QString m_name;
    bool m_updating = false;
    QComboBox *m_scheme;
    QTabWidget *m_tabs;
    QTreeWidget *m_styles;
    QCheckBox *m_ownColors;
    QPushButton *m_color[2][2];   // [night][bg]
    QList<QWidget *> m_colorWidgets;
    QComboBox *m_set;
    QPlainTextEdit *m_words;
    QPushButton *m_sort;
    QPushButton *m_resetKeywords;
    QTimer *m_saveTimer;
    QRadioButton *m_indentNone;
    QRadioButton *m_indentTabs;
    QRadioButton *m_indentSpaces;
    QSpinBox *m_tabWidth;
    QPushButton *m_resetScheme;
    QLabel *m_where;
};

} // namespace Prefs
