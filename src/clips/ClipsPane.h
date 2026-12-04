#pragma once

#include "clips/TextClips.h"

#include <QDialog>
#include <QDockWidget>

class QAction;
class QComboBox;
class QLineEdit;
class ScintillaEditBase;
class QTreeWidget;
class QTreeWidgetItem;

// PN's "Text Clip Editor": Shortcut, Hint and the clip text, edited in a
// Scintilla editor with the colours of the clip set's scheme (as PN).
class ClipEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit ClipEditorDialog(const TextClips::Clip &clip, const QString &scheme = QString(), QWidget *parent = nullptr);
    ScintillaEditBase *textEditor() const { return m_text; }
    TextClips::Clip clip() const;

private:
    void validate();
    QLineEdit *m_shortcut;
    QLineEdit *m_hint;
    ScintillaEditBase *m_text;
    QPushButton *m_ok;
};

// The Text Clips pane (View > Windows > Text Clips, Alt+F7): the clips of
// one scheme, grouped by clip set; double-click inserts one.
class ClipsPane : public QDockWidget {
    Q_OBJECT
public:
    explicit ClipsPane(QWidget *parent = nullptr);

    QString scheme() const;
    // Shows the clips of `scheme` (follows the active editor).
    void setScheme(const QString &scheme);
    QTreeWidget *tree() const { return m_tree; }

    // The toolbar commands (also on the context menu).
    void addClip();
    void editClip();
    void removeClip();
    void addClipSet();
    void removeClipSet();

signals:
    void clipActivated(const TextClips::Clip &clip);

private:
    void fill();
    void updateActions();
    // The set (and clip index, -1 for a set row) of a tree item.
    TextClips::Set *setOf(QTreeWidgetItem *item, int *clip = nullptr) const;
    TextClips::Set *targetSet();   // where Add Clip puts a clip
    void select(const QString &setFile, int clip);
    void fail(const QString &error);

    QComboBox *m_scheme;
    QTreeWidget *m_tree;
    QAction *m_add, *m_edit, *m_remove, *m_addSet, *m_removeSet;
};
