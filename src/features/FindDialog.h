#pragma once

#include "features/Search.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QTabBar;
class QToolButton;

// PN's Find dialog ("FindEx"): one non-modal window with tabs for Find,
// Replace, Find in Files and Replace in Files. The searching itself is done
// by MainWindow through the signals below, using options().
class FindDialog : public QDialog {
    Q_OBJECT
public:
    enum class Mode { Find, Replace, FindInFiles, ReplaceInFiles };
    enum class Scope { CurrentDocument, AllDocuments, CurrentProject, Selection };
    // Find in Files: PN's "Find where" entries, or a typed folder/file.
    enum class Where { Path, CurrentFile, CurrentFolder, CurrentProject, OpenFiles };

    explicit FindDialog(QWidget *parent = nullptr);

    // Shows the dialog on the given tab. A non-empty text (word at the
    // caret or the selection) goes into "Find what".
    void showMode(Mode mode, const QString &findText, bool hasMultiLineSelection);

    Mode mode() const;
    Scope scope() const;
    Search::Options options() const;
    Where where() const;
    QString wherePath() const;      // for Where::Path
    QString fileTypes() const;      // "*.c;*.h"
    bool subfolders() const;
    bool includeHidden() const;
    bool backups() const;           // Replace in Files: keep <file>.bak

    // Message line at the bottom ("Passed the end of the document", ...).
    void setStatus(const QString &text, bool error = false);
    // "Current Project Files" / "Current project": only with an active project.
    void setProjectAvailable(bool available, const QString &reason);
    // Remembers the current find/replace text in the history.
    void rememberHistory();

signals:
    void findNextRequested();
    void markAllRequested();
    void replaceRequested();
    void replaceAllRequested();
    void findInFilesRequested();
    // Replace in Files: preview in Find Results, or replace all at once.
    void replaceInFilesRequested(bool withoutPreview);

protected:
    void changeEvent(QEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void updateForMode();
    void loadSettings();
    void saveSettings() const;
    QToolButton *helperButton(QComboBox *target, bool forReplace);

    QTabBar *m_tabs;
    QComboBox *m_find;
    QComboBox *m_replace;
    QLabel *m_replaceLabel;
    QToolButton *m_replaceHelper;
    QCheckBox *m_wholeWord;
    QCheckBox *m_matchCase;
    QCheckBox *m_regex;
    QCheckBox *m_backslashes;
    QCheckBox *m_searchUp;
    QCheckBox *m_subfolders;
    QCheckBox *m_hidden;
    QCheckBox *m_backups;
    QLabel *m_whereLabel;
    QComboBox *m_where;
    QToolButton *m_browse;
    QLabel *m_typesLabel;
    QComboBox *m_types;
    QWidget *m_scopeBox;
    QRadioButton *m_scopeDoc;
    QRadioButton *m_scopeAll;
    QRadioButton *m_scopeProject;
    QRadioButton *m_scopeSelection;
    QPushButton *m_findNext;
    QPushButton *m_markAll;
    QPushButton *m_replaceBtn;
    QPushButton *m_replaceAll;
    QLabel *m_status;
};
