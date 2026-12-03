#pragma once

#include <QDateTime>
#include <QDialog>
#include <QIcon>
#include <QList>

class QTreeWidget;

// PN's "Save Modified Items": one question for every modified document and
// project when several close at once (Exit, Close All, Close All Other).
// Each item has a tick; Yes saves the ticked ones, No saves nothing,
// Cancel closes nothing.
class SaveModifiedDialog : public QDialog {
    Q_OBJECT
public:
    struct Item {
        QString name;          // file name, project name
        QString description;   // full path, "New File: <scheme>", "Project: ..."
        QDateTime modified;    // file time on disk, if any
        QIcon icon;
    };
    enum Answer { Yes, No, Cancel };

    explicit SaveModifiedDialog(const QList<Item> &items, QWidget *parent = nullptr);
    Answer ask();   // exec()
    QList<int> ticked() const;   // indexes into the items, for Yes
    QTreeWidget *list() const { return m_list; }

private:
    QTreeWidget *m_list;
    Answer m_answer = Cancel;
};
