#pragma once

#include <ScintillaEditBase.h>

#include <QDockWidget>
#include <QHash>
#include <QString>

#include <optional>

class QMenu;

namespace Output {

// A file position found in tool output ("main.c:12:5: error ...").
struct ErrorRef {
    QString file;    // as written; resolve with baseDir
    int line = 0;    // 1-based
    int column = 0;  // 1-based, 0 = none
    QString baseDir; // folder the tool ran in
};

// PN's built-in parser: GCC, Microsoft, Borland, lcc, Perl, Python (and
// rustc's "--> file:line:col"). With a custom pattern (PN syntax: %f file,
// %l line, %c column, the rest a regular expression) only that is used.
std::optional<ErrorRef> parseLine(const QString &line, const QString &customPattern = QString());
// PN's custom pattern as a regular expression.
QString patternToRegex(const QString &pattern);

} // namespace Output

// Read-only output text (the Output pane and each window's individual
// output). Error lines are links: a click asks to open the file there.
class OutputView : public ScintillaEditBase {
    Q_OBJECT
public:
    explicit OutputView(QWidget *parent = nullptr);

    // Appends text from a tool; complete lines are parsed with `pattern`
    // (empty: built-in parser) and file names resolved against `baseDir`.
    // Follows the end unless the user scrolled up.
    void append(const QString &text, const QString &pattern = QString(), const QString &baseDir = QString());
    // An informational line ("> Process Exit Code: 0"), shown dimmed.
    void appendInfo(const QString &line);
    void clear();
    QString text() const;
    // The error found on a line (0-based), if any.
    std::optional<Output::ErrorRef> errorAt(int line) const;

    bool wordWrap() const;
    void setWordWrap(bool on);   // remembered (Interface/OutputWrap in PN)
    void applyTheme();

signals:
    void errorActivated(const Output::ErrorRef &ref);
    void hideRequested();

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    void styleNewLines(const QString &pattern, const QString &baseDir);

    int m_styledLines = 0;   // lines 0..m_styledLines-1 are final
    QHash<int, Output::ErrorRef> m_errors;
};

// View > Output (F8): the global output dock.
class OutputPane : public QDockWidget {
    Q_OBJECT
public:
    explicit OutputPane(QWidget *parent = nullptr);
    OutputView *view() const { return m_view; }

private:
    OutputView *m_view;
};
