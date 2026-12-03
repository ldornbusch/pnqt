#pragma once

#include <QHash>
#include <QKeySequence>
#include <QToolBar>

class QAction;

// PN's mini editor toolbar: a flat strip at the bottom of each document
// window with PN's six check buttons plus the minimap (Options > Interface > Show Mini Editor
// Toolbar). The buttons ask for the View/File commands by id, so they act
// exactly like the menu items (macro recording, keyboard mapping).
class MiniToolBar : public QToolBar {
    Q_OBJECT
public:
    explicit MiniToolBar(QWidget *parent = nullptr);

    // The command ids, left to right (as in PN).
    static QStringList commandIds();
    // The write-protect lock, for the document tabs.
    static QIcon lockIcon(const QPalette &palette);

    void setChecked(const QString &id, bool on);
    // The command's current shortcut, shown in the tooltip.
    void setShortcut(const QString &id, const QKeySequence &keys);

signals:
    void commandRequested(const QString &id);

protected:
    void changeEvent(QEvent *event) override;

private:
    void updateIcons();
    void updateToolTip(const QString &id);

    QHash<QString, QAction *> m_actions;
    QHash<QString, QString> m_texts;
    QHash<QString, QKeySequence> m_keys;
};
