#pragma once

#include <QDialog>
#include <QIcon>
#include <QList>
#include <QStringList>

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

// Tools > Customize Toolbar (PN: the Windows toolbar customize dialog):
// available buttons on the left, the toolbar's buttons on the right, Add,
// Remove, Move Up / Down, Reset. Every change applies at once.
class ToolbarDialog : public QDialog {
    Q_OBJECT
public:
    struct Item {
        QString id;      // command id, a toolbar widget id; "-" = separator
        QString text;
        QIcon icon;
    };
    // `all`: every item that can go on the toolbar, in menu order (PN's
    // extra buttons first); `current` and `defaults` are lists of ids.
    ToolbarDialog(const QList<Item> &all, const QStringList &current, const QStringList &defaults,
                  QWidget *parent = nullptr);
    QStringList items() const;

signals:
    void changed(const QStringList &items);

private:
    QListWidgetItem *makeItem(const QString &id) const;
    void fillAvailable();
    void add();
    void remove();
    void move(int step);
    void reset();
    void updateButtons();
    void emitChanged();

    QList<Item> m_all;
    QStringList m_defaults;
    QLineEdit *m_filter;
    QListWidget *m_available;
    QListWidget *m_current;
    QPushButton *m_add;
    QPushButton *m_remove;
    QPushButton *m_up;
    QPushButton *m_down;
};
