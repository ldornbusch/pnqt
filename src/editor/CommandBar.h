#pragma once

#include <QWidget>

#include <functional>

class QCompleter;
class QLabel;
class QLineEdit;
class QStringListModel;

// PN's command bar (Tools > Command Mode, Alt+X; Options > Interface >
// Enable Command Bar): a one-line box at the bottom of a document window.
// It takes command names with completion (menu commands, tools, scripts)
// and a few vi-style commands (`:42`, `/text`, `s/a/b/g`, `w`, `q`); the
// main window runs them (MainWindow::runCommandLine). Up/Down walk the
// history; Esc goes back to the text.
class CommandBar : public QWidget {
    Q_OBJECT
public:
    explicit CommandBar(QWidget *parent = nullptr);

    QLineEdit *edit() const { return m_edit; }
    QString message() const;
    // Shows the bar and puts the cursor into it.
    void activate();
    // The result of the last command, next to the box (red for errors).
    void setMessage(const QString &text, bool error);

    // Completion entries ("Duplicate Line (edit.line.duplicate)"), asked
    // for each time the bar is activated.
    static void setCompletionProvider(std::function<QStringList()> provider);
    static QStringList history();
    static void addToHistory(const QString &line);

signals:
    void submitted(const QString &line);
    void dismissed();   // Esc

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QLineEdit *m_edit;
    QLabel *m_message;
    QCompleter *m_completer;
    QStringListModel *m_model;
    int m_historyPos = -1;
    QString m_typed;   // the text before walking the history
};
