#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;

// PN's Quick Find (Ctrl+/): a slim bar under the editors that searches as
// you type. Enter = next, Shift+Enter = previous, Esc closes.
class QuickFindBar : public QWidget {
    Q_OBJECT
public:
    explicit QuickFindBar(QWidget *parent = nullptr);

    void activate(const QString &text);
    QString text() const;
    bool matchCase() const;
    bool wholeWord() const;
    // Red background while nothing matches.
    void setNotFound(bool notFound);
    // PN: a note at the right of the bar ("Passed the end of the document"); "" clears it.
    void setMessage(const QString &message);
    QString message() const;

signals:
    // incremental: typed (search from the start of the current match).
    void findRequested(bool backwards, bool incremental);
    void closed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QLineEdit *m_edit;
    QCheckBox *m_matchCase;
    QCheckBox *m_wholeWord;
    QLabel *m_message;
};
