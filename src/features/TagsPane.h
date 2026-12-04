#pragma once

#include "features/Tags.h"

#include <QDockWidget>

class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

// PN's Tags pane (View > Windows > Tags, Alt+F9): the tags of the active
// document from ctags, grouped by kind (Classes, Functions, ...) with
// members nested under their class / struct / enum. A filter box on top;
// click or Enter jumps to the tag. Context menu: Sort by Name, Expand All,
// Collapse All, Refresh.
class TagsPane : public QDockWidget {
    Q_OBJECT
public:
    explicit TagsPane(QWidget *parent = nullptr);

    // Shows `tags` (keeps expanded groups and the filter).
    void setTags(const QVector<Tags::Tag> &tags);
    // PN's layout (Classic or Modern): one root per open file, the kinds below.
    struct FileTags {
        QString title;
        QVector<Tags::Tag> tags;
    };
    void setFiles(const QList<FileTags> &files);
    // Shows a message instead of the tree ("no document", "ctags missing").
    void setMessage(const QString &message);
    QTreeWidget *tree() const { return m_tree; }
    QLineEdit *filter() const { return m_filter; }

    // Group title for a ctags kind: "function" -> "Functions".
    static QString groupTitle(const QString &kind);

signals:
    void tagActivated(const Tags::Tag &tag);
    void refreshRequested();

private:
    void rebuild();
    void applyFilter();
    void showMenu(const QPoint &pos);

    QVector<Tags::Tag> m_tags;
    QVector<int> m_tagFile;      // per tag: index into m_fileTitles (files mode)
    QStringList m_fileTitles;
    bool m_filesMode = false;
    QTreeWidget *m_tree;
    QLineEdit *m_filter;
    QLabel *m_message;
    bool m_sorted = true;
};
