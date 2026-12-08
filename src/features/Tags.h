#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QIcon>
#include <QString>
#include <QVector>

class QProcess;
class QTimer;

// Tags with universal-ctags (PN's Tags pane, Jump To, Go to Definition, tags
// in autocomplete). ctags runs in the background (QProcess) on a copy of the
// buffer, so unsaved changes count; output is JSON lines.
namespace Tags {

struct Tag {
    QString name;
    QString kind;        // long kind name: "function", "class", ...
    QString scope;       // "Outer::Inner" or empty
    QString scopeKind;   // kind of the scope: "class", "namespace", ...
    QString signature;   // "(int a, int b)" for functions
    QString typeRef;     // "typename:int" etc. (shown as type)
    QString language;    // ctags language name: "C++", "Python", ...
    int line = 0;        // 1-based
    int end = 0;         // last line, 0 if unknown
    QString file;        // the document's path ("" for an unsaved document)
};

// The ctags program: Options > Tools > Tags, else universal-ctags from PATH.
QString program();
// Empty if ctags can be used, else why not (for disabled commands' tooltips).
// Checked once per program path by running "ctags --list-features" in the
// background: until that answers, this is empty (ctags counts as usable)
// and checkNotifier() says when the answer is there.
QString unavailableReason();
// Forget the cached check (the option changed).
void resetCheck();
// Waits for a running check (tests; the interface never waits).
void waitForCheck(int msecs = 10000);

class CheckNotifier : public QObject {
    Q_OBJECT
signals:
    void checked();   // unavailableReason() has its answer
};
CheckNotifier *checkNotifier();

// Parses ctags' --output-format=json output.
QVector<Tag> parseJson(const QByteArray &out, const QString &file = {});

// The arguments for one file (exposed for tests).
QStringList arguments(const QString &file);

// "Outer::Inner::name" or the plain name.
QString qualifiedName(const Tag &t);
// Display text, e.g. "add(int a, int b)".
QString displayText(const Tag &t);

// Small icon for a tag kind (PN's tag type images): a coloured shape with
// the kind's letter, e.g. purple "f" for functions, orange "c" for classes.
QIcon kindIcon(const QString &kind);

// Runs ctags for documents and caches the result per document object.
// One run at a time per document; a request during a run is queued.
class Manager : public QObject {
    Q_OBJECT
public:
    explicit Manager(QObject *parent = nullptr);
    ~Manager() override;

    // Starts ctags on `text` (UTF-8). `path` is the saved file ("" if none);
    // `suffix` picks the language when there is no path (scheme extension).
    // `key` identifies the document (an EditorChild); results are dropped
    // when it is destroyed.
    void update(QObject *key, const QByteArray &text, const QString &path, const QString &suffix);
    QVector<Tag> tags(QObject *key) const { return m_cache.value(key); }
    bool hasTags(QObject *key) const { return m_cache.contains(key); }
    bool isRunning(QObject *key) const;
    // Every document's tags (for Go to Definition across open files).
    QList<QObject *> keys() const { return m_cache.keys(); }

    // Waits for the running ctags of `key` (tests, Jump To).
    bool waitFor(QObject *key, int msecs = 5000);

signals:
    void updated(QObject *key);
    void failed(QObject *key, const QString &message);

private:
    struct Job {
        QPointer<QProcess> process;
        QString tempPath;
        QString path;
        bool queued = false;
        QByteArray queuedText;
        QString queuedPath;
        QString queuedSuffix;
    };
    void start(QObject *key, const QByteArray &text, const QString &path, const QString &suffix);
    void finished(QObject *key);

    QHash<QObject *, QVector<Tag>> m_cache;
    QHash<QObject *, Job> m_jobs;
};

} // namespace Tags
