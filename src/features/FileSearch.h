#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <memory>

class QThread;

// Find in Files: searches files on disk (and the text of open documents) in
// a background thread. Line by line like PN, unless the pattern contains a
// line break (\n or \r in a regex, or with backslash expressions): then the
// whole file is searched and \n matches any line ending (CRLF, LF, CR).
//
// Plain text, whole word, match case, or a regular expression
// (QRegularExpression, i.e. PCRE; the usual ECMAScript syntax of the
// in-document search works the same).
namespace FileSearch {

struct Request {
    QString findText;
    bool matchCase = false;
    bool wholeWord = false;
    bool regex = false;
    bool backslashes = false;     // \t, \\, \xHH in plain text

    // Folders are walked (subfolders optional); files are searched as given.
    QStringList folders;
    QStringList files;
    bool subfolders = true;
    bool includeHidden = false;
    QString masks;                // "*.c;*.h"; empty, "*" or "*.*" = all files

    // Text of open documents by path (or display name for unsaved ones):
    // searched instead of the file on disk, so unsaved edits are found.
    QHash<QString, QByteArray> openDocuments;
};

// One line with at least one match (starting on it). Ranges are
// (start, length) in `text` (UTF-16 units of the line, without its line
// ending); a match running into later lines is highlighted to the line end.
struct Match {
    QString file;
    int line = 0;                 // 1-based
    QString text;
    QVector<QPair<int, int>> ranges;
    // End of the first match: same line unless it spans lines.
    int endLine = 0;              // 1-based
    int endColumn = 0;            // UTF-16 units in the end line
};

struct Summary {
    int lines = 0;
    int files = 0;                // files with matches
    int searched = 0;             // files searched
    QStringList skipped;          // binary, too large or unreadable
    qint64 milliseconds = 0;
    bool cancelled = false;
};

// True if the pattern can match across lines (contains \n or \r).
bool isMultiLine(const Request &r);

// Checks the pattern; returns an error message for a bad regex.
QString validate(const Request &r);

// Searches one text (UTF-8, any line endings). Used by the worker and tests.
QVector<Match> searchText(const Request &r, const QString &file, const QByteArray &utf8);

// True if `fileName` matches one of the masks ("*.c;*.h", also ',' or ' ').
bool matchesMasks(const QString &fileName, const QString &masks);

// Runs one search at a time in a worker thread. Results arrive in batches
// (one per file) on the thread this object lives in.
class Searcher : public QObject {
    Q_OBJECT
public:
    explicit Searcher(QObject *parent = nullptr);
    ~Searcher() override;

    // Cancels a running search first.
    void start(const Request &request);
    void cancel();
    bool isRunning() const;
    // Blocks until the current search has finished (tests, shutdown).
    void wait();

signals:
    void started(const QString &findText);
    void matchesFound(const QVector<FileSearch::Match> &matches);
    void progress(const QString &file);
    void finished(const FileSearch::Summary &summary);

private:
    QThread *m_thread = nullptr;
    std::shared_ptr<std::atomic<bool>> m_cancel;
    quint64 m_generation = 0;
};

} // namespace FileSearch

Q_DECLARE_METATYPE(FileSearch::Match)
Q_DECLARE_METATYPE(FileSearch::Summary)
