#pragma once

#include "tools/Tool.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QRadioButton;
class QTreeWidget;

// PN's "New Tool" / "Edit Tool" property sheet: Properties and Console I/O.
class ToolEditorDialog : public QDialog {
    Q_OBJECT
public:
    // `usedShortcut(seq)` names what already uses a shortcut (or empty).
    ToolEditorDialog(const Tools::Tool &tool, bool isNew, std::function<QString(const QKeySequence &)> usedShortcut,
                     QWidget *parent = nullptr);
    Tools::Tool tool() const;

private:
    void enableButtons();
    void testPattern();

    std::function<QString(const QKeySequence &)> m_usedShortcut;
    QLineEdit *m_name, *m_command, *m_folder, *m_params, *m_pattern;
    QKeySequenceEdit *m_shortcut;
    QLabel *m_shortcutNote, *m_testResult;
    QCheckBox *m_isFilter, *m_stdin, *m_capture, *m_clear, *m_slashes;
    QComboBox *m_save, *m_outputTo;
    QRadioButton *m_builtin, *m_custom;
    QPlainTextEdit *m_test;
    QTreeWidget *m_symbols;
    unsigned m_otherFlags;
};

// Tools > Add Tools...: PN's Tools options page as a dialog (it becomes an
// Options page in milestone 4): tools per scheme, add/edit/remove/reorder.
class ToolsDialog : public QDialog {
    Q_OBJECT
public:
    ToolsDialog(const Tools::Store &store, const QString &scheme,
                std::function<QString(const QKeySequence &)> usedShortcut, QWidget *parent = nullptr);
    Tools::Store store() const { return m_store; }
    // As a page inside another window (Options > Tools, as in PN): no
    // OK/Cancel of its own; the owner takes store() when it is accepted.
    void embed();

private:
    QString group() const;
    void fill();
    void edit(bool isNew);
    void move(int delta);
    void updateButtons();

    Tools::Store m_store;
    std::function<QString(const QKeySequence &)> m_usedShortcut;
    QComboBox *m_scheme;
    QTreeWidget *m_list;
    QWidget *m_edit, *m_remove, *m_up, *m_down;
};
