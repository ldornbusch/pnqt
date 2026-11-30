#pragma once

#include <QDialog>
#include <QList>
#include <QPointer>

class EditorChild;
class QComboBox;
class QLabel;
class QPushButton;

// Tools > Compare Files: pick the left and right side, each an open
// document or a file (typed or browsed).
class CompareDialog : public QDialog {
    Q_OBJECT
public:
    struct Choice {
        QPointer<EditorChild> editor;   // an open document, or
        QString path;                   // a file
    };

    CompareDialog(const QList<EditorChild *> &open, EditorChild *current, const QString &startDir,
                  QWidget *parent = nullptr);
    Choice choice(int side) const;

private:
    void validate();

    QList<QPointer<EditorChild>> m_open;
    QComboBox *m_combo[2] = {};
    QLabel *m_error = nullptr;
    QPushButton *m_ok = nullptr;
    QString m_startDir;
};
