#pragma once

#include "features/Tags.h"

#include <QDialog>

class QLineEdit;
class QListWidget;

// PN's Jump To (Edit > Jump To, Alt+G): type part of a tag name, the list
// narrows (fuzzy: the letters in order, e.g. "gtd" finds "gotoDefinition";
// whole-word and prefix matches first), Enter jumps.
class JumpToDialog : public QDialog {
    Q_OBJECT
public:
    explicit JumpToDialog(const QVector<Tags::Tag> &tags, QWidget *parent = nullptr);

    // The chosen tag (valid after accept()).
    Tags::Tag selected() const;
    QLineEdit *filter() const { return m_filter; }
    QListWidget *list() const { return m_list; }

    // Score of `pattern` against `text`: -1 = no match; higher is better.
    static int fuzzyScore(const QString &pattern, const QString &text);

private:
    void refill();

    QVector<Tags::Tag> m_tags;
    QLineEdit *m_filter;
    QListWidget *m_list;
};
