#pragma once

#include "editor/SciNumbers.h"

#include <QColor>
#include <QDialog>
#include <QList>
#include <QString>

class QTableWidget;
class ScintillaEditBase;

// Highlight patterns for log files (docs/follow-mode.md, "Log display"):
// lines of a document matching a regular expression get a colored
// background, e.g. `error|exception` red, `user=alice` yellow. Saved per
// file path. The Follow bar's Highlights... button edits them.
namespace HighlightPatterns {

constexpr int kIndicator = SciNumbers::PatternIndicator;

struct Pattern {
    QString regex;
    QColor color;
};

QList<Pattern> load(const QString &path);
void save(const QString &path, const QList<Pattern> &patterns);

// Indicator style of a view (StyleApplier::apply).
void setupView(ScintillaEditBase *sci);
// Marks the matches in lines [firstLine, end) (whole lines get the color
// of the first pattern that matches); clears the marks there first.
void apply(ScintillaEditBase *sci, const QList<Pattern> &patterns, int firstLine = 0);

// The colors offered for new patterns (cycled).
QList<QColor> palette();

} // namespace HighlightPatterns

// Edits the highlight patterns of one file: pattern | color rows, Add,
// Remove, OK / Cancel.
class HighlightPatternsDialog : public QDialog {
    Q_OBJECT
public:
    HighlightPatternsDialog(const QString &fileName, const QList<HighlightPatterns::Pattern> &patterns,
                            QWidget *parent = nullptr);
    QList<HighlightPatterns::Pattern> patterns() const;

private:
    void addRow(const HighlightPatterns::Pattern &p);
    QTableWidget *m_table;
};
