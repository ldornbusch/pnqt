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

    explicit FindDialog(QWidget *parent = nullptr);

    // Shows the dialog on the given tab. A non-empty text (word at the
    // caret or the selection) goes into "Find what".
    void showMode(Mode mode, const QString &findText, bool hasMultiLineSelection);

    Mode mode() const;
    Scope scope() const;
    Search::Options options() const;

    // Message line at the bottom ("Passed the end of the document", ...).
    void setStatus(const QString &text, bool error = false);
    // Remembers the current find/replace text in the history.
    void rememberHistory();

signals:
    void findNextRequested();
    void markAllRequested();
    void replaceRequested();
    void replaceAllRequested();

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
