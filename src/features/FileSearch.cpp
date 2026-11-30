#include "features/FileSearch.h"

#include "editor/TextFile.h"
#include "features/Search.h"

#include <QDir>
#include <QDirIterator>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QThread>

namespace FileSearch {

namespace {

constexpr qint64 kMaxFileSize = 64 * 1024 * 1024;
constexpr int kBinaryProbe = 8000;
constexpr int kMaxLineText = 1000;   // longer lines are cut in the results

bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

// Finds the matches of a request in a line or, for multi-line patterns, in a
// whole text whose line endings are all "\n".
class Matcher {
public:
    explicit Matcher(const Request &r, bool withReplacements = false)
        : m_wholeWord(r.wholeWord), m_multiLine(isMultiLine(r)), m_replace(withReplacements)
    {
        if (r.regex) {
            QString pattern = r.findText;
            if (m_multiLine) {
                // The text is searched with every line ending as "\n".
                static const QRegularExpression eol(QStringLiteral("(?<!\\\\)((?:\\\\\\\\)*)\\\\r(?:\\\\n)?"));
                pattern.replace(eol, QStringLiteral("\\1\\n"));   // \r, \r\n -> \n
                pattern.replace(QLatin1String("\r\n"), QLatin1String("\n"));
                pattern.replace(QLatin1Char('\r'), QLatin1Char('\n'));
            }
            if (r.wholeWord)
                pattern = QStringLiteral("\\b(?:%1)\\b").arg(pattern);
            // ^ and $ at line starts/ends also when searching a whole file.
            QRegularExpression::PatternOptions opt = QRegularExpression::UseUnicodePropertiesOption
                                                     | QRegularExpression::MultilineOption;
            if (!r.matchCase)
                opt |= QRegularExpression::CaseInsensitiveOption;
            m_regex = QRegularExpression(pattern, opt);
            m_regex.optimize();
            m_useRegex = true;
            m_template = r.replaceText;
        } else {
            m_needle = r.backslashes ? QString::fromUtf8(Search::expandBackslashes(r.findText)) : r.findText;
            if (m_multiLine) {
                m_needle.replace(QLatin1String("\r\n"), QLatin1String("\n"));
                m_needle.replace(QLatin1Char('\r'), QLatin1Char('\n'));
            }
            m_cs = r.matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
            m_plainReplacement = r.backslashes ? QString::fromUtf8(Search::expandBackslashes(r.replaceText))
                                               : r.replaceText;
            m_plainReplacement.replace(QLatin1String("\r\n"), QLatin1String("\n"));
            m_plainReplacement.replace(QLatin1Char('\r'), QLatin1Char('\n'));
        }
    }

    bool isValid() const { return m_useRegex ? m_regex.isValid() : !m_needle.isEmpty(); }
    bool multiLine() const { return m_multiLine; }
    QString error() const { return m_useRegex ? m_regex.errorString() : QString(); }

    // Matches in `text`; positions are relative to it, `offset` is added.
    void find(const QString &text, int offset, QVector<Hit> &out) const
    {
        const qsizetype first = out.size();
        if (m_useRegex) {
            QRegularExpressionMatchIterator it = m_regex.globalMatch(text);
            while (it.hasNext()) {
                const QRegularExpressionMatch m = it.next();
                if (m.capturedLength() > 0 || out.size() == first)   // "^" etc.: one empty hit marks the line
                    out.append({offset + int(m.capturedStart()), int(m.capturedLength()),
                                m_replace ? expand(m) : QString()});
            }
            return;
        }
        int from = 0;
        while (true) {
            const int i = int(text.indexOf(m_needle, from, m_cs));
            if (i < 0)
                break;
            const int end = i + int(m_needle.size());
            const bool ok = !m_wholeWord
                            || ((i == 0 || !isWordChar(text.at(i - 1)))
                                && (end >= text.size() || !isWordChar(text.at(end))));
            if (ok) {
                out.append({offset + i, int(m_needle.size()), m_plainReplacement});
                from = end;
            } else {
                from = i + 1;
            }
        }
    }

private:
    // Regex replacement: \0..\9 and $0..$9 groups, $$, \n, \t, \\.
    QString expand(const QRegularExpressionMatch &m) const
    {
        QString out;
        const QString &t = m_template;
        for (int i = 0; i < t.size(); ++i) {
            const QChar c = t.at(i);
            const QChar next = i + 1 < t.size() ? t.at(i + 1) : QChar();
            if ((c == QLatin1Char('\\') || c == QLatin1Char('$')) && next.isDigit()) {
                out += m.captured(next.digitValue());
                ++i;
            } else if (c == QLatin1Char('$') && next == QLatin1Char('$')) {
                out += QLatin1Char('$');
                ++i;
            } else if (c == QLatin1Char('\\') && !next.isNull()) {
                ++i;
                if (next == QLatin1Char('n') || next == QLatin1Char('r'))
                    out += QLatin1Char('\n');
                else if (next == QLatin1Char('t'))
                    out += QLatin1Char('\t');
                else
                    out += next;   // \\ and anything else: the character itself
            } else {
                out += c;
            }
        }
        return out;
    }

    bool m_useRegex = false;
    bool m_wholeWord = false;
    bool m_multiLine = false;
    bool m_replace = false;
    QRegularExpression m_regex;
    QString m_needle;
    QString m_template;
    QString m_plainReplacement;
    Qt::CaseSensitivity m_cs = Qt::CaseInsensitive;
};

// Line starts and ends of a text with any line endings (\r\n, \n, \r).
struct Lines {
    QVector<int> starts;   // first character of each line
    QVector<int> ends;     // end of the line's text (where its line ending starts)

    explicit Lines(const QString &text)
    {
        const int n = int(text.size());
        int start = 0;
        while (true) {
            int end = start;
            while (end < n && text.at(end) != QLatin1Char('\n') && text.at(end) != QLatin1Char('\r'))
                ++end;
            starts.append(start);
            ends.append(end);
            if (end >= n)
                break;
            start = end + ((text.at(end) == QLatin1Char('\r') && end + 1 < n && text.at(end + 1) == QLatin1Char('\n')) ? 2 : 1);
            if (start >= n) {   // text ends with a line break: one more, empty line
                starts.append(start);
                ends.append(start);
                break;
            }
        }
    }
    int count() const { return int(starts.size()); }
    int lineOf(int pos) const   // 0-based
    {
        return int(std::upper_bound(starts.cbegin(), starts.cend(), pos) - starts.cbegin()) - 1;
    }
};

QVector<Hit> hitsWith(const Matcher &matcher, const QString &text, const Lines &lines)
{
    QVector<Hit> out;
    if (!matcher.multiLine()) {
        for (int i = 0; i < lines.count(); ++i)
            matcher.find(text.mid(lines.starts[i], lines.ends[i] - lines.starts[i]), lines.starts[i], out);
        return out;
    }
    // Multi-line: search the text with every line ending as "\n", then map
    // the positions back (a position just after a "\n" is the next line's start).
    QString normal;
    normal.reserve(text.size());
    QVector<int> nStarts;
    for (int i = 0; i < lines.count(); ++i) {
        if (i > 0)
            normal += QLatin1Char('\n');
        nStarts.append(int(normal.size()));
        normal += QStringView(text).mid(lines.starts[i], lines.ends[i] - lines.starts[i]);
    }
    auto map = [&](int pos) {
        const int line = int(std::upper_bound(nStarts.cbegin(), nStarts.cend(), pos) - nStarts.cbegin()) - 1;
        return lines.starts[line] + (pos - nStarts[line]);
    };
    QVector<Hit> raw;
    matcher.find(normal, 0, raw);
    for (Hit &h : raw) {
        const int start = map(h.start);
        const int end = map(h.start + h.length);
        out.append({start, end - start, h.replacement});
    }
    return out;
}

QString cut(const QString &line)
{
    return line.size() > kMaxLineText ? line.left(kMaxLineText) : line;
}

// Rows of the Find Results pane: one per line on which matches start.
QVector<Match> matchesFrom(const QVector<Hit> &hits, const QString &file, const QString &text, const Lines &lines)
{
    QVector<Match> out;
    for (const Hit &h : hits) {
        const int line = lines.lineOf(h.start);
        const int column = h.start - lines.starts[line];
        const int lineLength = lines.ends[line] - lines.starts[line];
        const int visible = std::min(h.length, lineLength - column);   // up to the line end
        if (!out.isEmpty() && out.last().line == line + 1) {
            if (column < out.last().text.size())
                out.last().ranges.append({column, std::min(visible, int(out.last().text.size()) - column)});
            continue;
        }
        Match m;
        m.file = file;
        m.line = line + 1;
        m.text = cut(text.mid(lines.starts[line], lineLength));
        m.ranges.append(column < m.text.size() ? QPair<int, int>{column, std::min(visible, int(m.text.size()) - column)}
                                               : QPair<int, int>{0, 0});   // match only beyond the cut
        const int endLine = lines.lineOf(h.start + h.length);
        m.endLine = endLine + 1;
        m.endColumn = h.start + h.length - lines.starts[endLine];
        out.append(std::move(m));
    }
    return out;
}

// Replace preview: one change per match, its line before and after.
QVector<Change> changesFrom(const QVector<Hit> &hits, const QString &text, const Lines &lines)
{
    QVector<Change> out;
    for (const Hit &h : hits) {
        Change c;
        const int line = lines.lineOf(h.start);
        const int endLine = lines.lineOf(h.start + h.length);
        c.line = line + 1;
        c.column = h.start - lines.starts[line];
        c.endLine = endLine + 1;
        c.endColumn = h.start + h.length - lines.starts[endLine];
        const QString first = text.mid(lines.starts[line], lines.ends[line] - lines.starts[line]);
        const QString last = text.mid(lines.starts[endLine], lines.ends[endLine] - lines.starts[endLine]);
        QString shown = h.replacement;
        shown.replace(QLatin1Char('\n'), QChar(0x21B5));   // ↵
        c.before = cut(first);
        c.beforeRange = {std::min(c.column, int(c.before.size())),
                         std::max(0, std::min(int(first.size()) - c.column, std::min(h.length, int(c.before.size()) - c.column)))};
        if (endLine > line)
            c.before += QChar(0x21B5) + QStringLiteral(" …");   // continues on later lines
        c.after = cut(first.left(c.column) + shown + last.mid(c.endColumn));
        c.afterRange = {std::min(c.column, int(c.after.size())),
                        std::max(0, std::min(int(shown.size()), int(c.after.size()) - c.column))};
        out.append(std::move(c));
    }
    return out;
}

bool hasHiddenPart(const QString &relative)
{
    for (const QString &part : relative.split(QLatin1Char('/'), Qt::SkipEmptyParts))
        if (part.startsWith(QLatin1Char('.')))
            return true;
    return false;
}

QString key(const QString &path)
{
    const QFileInfo fi(path);
    return fi.isAbsolute() || fi.exists() ? QDir::cleanPath(fi.absoluteFilePath()) : path;
}

// All files to search, in a stable order.
QStringList collectFiles(const Request &r, const std::atomic<bool> &cancel)
{
    QStringList out;
    QSet<QString> seen;
    auto add = [&](const QString &path) {
        const QString k = key(path);
        if (!seen.contains(k)) {
            seen.insert(k);
            out << k;
        }
    };
    for (const QString &f : r.files)
        add(f);
    for (const QString &folder : r.folders) {
        const QString root = QDir::cleanPath(QDir(folder).absolutePath());
        QDir::Filters filters = QDir::Files | QDir::NoDotAndDotDot;
        if (r.includeHidden)
            filters |= QDir::Hidden;
        QDirIterator it(root, filters, r.subfolders ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
        QStringList found;
        while (it.hasNext()) {
            if (cancel)
                return out;
            const QString path = it.next();
            if (!r.includeHidden && hasHiddenPart(path.mid(root.size())))
                continue;
            if (matchesMasks(it.fileName(), r.masks))
                found << path;
        }
        found.sort();
        for (const QString &f : std::as_const(found))
            add(f);
    }
    return out;
}

} // namespace

bool isMultiLine(const Request &r)
{
    if (r.regex) {
        // \n or \r escapes (not \\n), or a literal line break.
        static const QRegularExpression escape(QStringLiteral("(?<!\\\\)(?:\\\\\\\\)*\\\\[nr]"));
        return escape.match(r.findText).hasMatch() || r.findText.contains(QLatin1Char('\n'));
    }
    const QString text = r.backslashes ? QString::fromUtf8(Search::expandBackslashes(r.findText)) : r.findText;
    return text.contains(QLatin1Char('\n')) || text.contains(QLatin1Char('\r'));
}

QString validate(const Request &r)
{
    if (r.findText.isEmpty())
        return QObject::tr("Enter the text to find");
    const Matcher m(r);
    if (!m.isValid())
        return QObject::tr("Invalid regular expression: %1").arg(m.error());
    return QString();
}

QVector<Match> searchText(const Request &r, const QString &file, const QByteArray &utf8)
{
    const Matcher m(r);
    if (!m.isValid())
        return {};
    const QString text = QString::fromUtf8(utf8);
    const Lines lines(text);
    return matchesFrom(hitsWith(m, text, lines), file, text, lines);
}

QVector<Hit> findHits(const Request &r, const QString &text)
{
    const Matcher m(r, true);
    if (!m.isValid())
        return {};
    return hitsWith(m, text, Lines(text));
}

QVector<Change> previewText(const Request &r, const QString &text)
{
    const Matcher m(r, true);
    if (!m.isValid())
        return {};
    const Lines lines(text);
    return changesFrom(hitsWith(m, text, lines), text, lines);
}

QByteArray fingerprint(const QByteArray &utf8)
{
    return QCryptographicHash::hash(utf8, QCryptographicHash::Sha1);
}

bool matchesMasks(const QString &fileName, const QString &masks)
{
    const QStringList list = masks.split(QRegularExpression(QStringLiteral("[;, ]+")), Qt::SkipEmptyParts);
    if (list.isEmpty())
        return true;
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    for (const QString &mask : list) {
        if (mask == QLatin1String("*") || mask == QLatin1String("*.*"))
            return true;   // also files without an extension (Makefile)
        const QRegularExpression re(QRegularExpression::wildcardToRegularExpression(mask),
                                    cs == Qt::CaseInsensitive ? QRegularExpression::CaseInsensitiveOption
                                                              : QRegularExpression::NoPatternOption);
        if (re.match(fileName).hasMatch())
            return true;
    }
    return false;
}

// ------------------------------------------------------------ Searcher

Searcher::Searcher(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<FileSearch::Match>();
    qRegisterMetaType<QVector<FileSearch::Match>>();
    qRegisterMetaType<FileSearch::Summary>();
    qRegisterMetaType<FileSearch::FileChanges>();
}

Searcher::~Searcher()
{
    cancel();
    wait();
    delete m_thread;
}

bool Searcher::isRunning() const
{
    return m_thread && m_thread->isRunning();
}

void Searcher::cancel()
{
    if (m_cancel)
        *m_cancel = true;
}

void Searcher::wait()
{
    if (m_thread)
        m_thread->wait();
}

void Searcher::start(const Request &request)
{
    cancel();
    wait();
    if (m_thread) {
        m_thread->deleteLater();
        m_thread = nullptr;
    }
    const quint64 gen = ++m_generation;
    m_cancel = std::make_shared<std::atomic<bool>>(false);
    auto cancelFlag = m_cancel;
    emit started(request.findText);

    // Results are posted to this object; ~Searcher waits for the thread,
    // so `this` outlives it. Old generations (cancelled searches) are dropped.
    m_thread = QThread::create([this, request, cancelFlag, gen] {
        QElapsedTimer timer;
        timer.start();
        Summary summary;
        const Matcher matcher(request, request.preview);
        QHash<QString, QByteArray> open;
        for (auto it = request.openDocuments.cbegin(); it != request.openDocuments.cend(); ++it)
            open.insert(key(it.key()), it.value());
        const QStringList files = collectFiles(request, *cancelFlag);
        QElapsedTimer sinceProgress;
        sinceProgress.start();
        for (const QString &file : files) {
            if (*cancelFlag)
                break;
            if (sinceProgress.elapsed() > 100) {
                sinceProgress.restart();
                QMetaObject::invokeMethod(this, [this, gen, file] {
                    if (gen == m_generation)
                        emit progress(file);
                }, Qt::QueuedConnection);
            }
            QByteArray utf8;
            if (auto it = open.constFind(file); it != open.cend()) {
                utf8 = it.value();
            } else {
                QFile f(file);
                if (f.size() > kMaxFileSize || !f.open(QIODevice::ReadOnly)) {
                    summary.skipped << file;
                    continue;
                }
                const QByteArray raw = f.readAll();
                const bool utf16 = raw.startsWith("\xFF\xFE") || raw.startsWith("\xFE\xFF");
                if (!utf16 && raw.left(kBinaryProbe).contains('\0')) {
                    summary.skipped << file;   // binary
                    continue;
                }
                utf8 = TextFile::decode(raw, TextFile::Eol::Lf).utf8;
            }
            ++summary.searched;
            const QString text = QString::fromUtf8(utf8);
            const Lines lines(text);
            const QVector<Hit> hits = hitsWith(matcher, text, lines);
            if (hits.isEmpty())
                continue;
            ++summary.files;
            if (request.preview) {
                FileChanges changes{file, fingerprint(utf8), changesFrom(hits, text, lines)};
                summary.lines += int(changes.changes.size());
                QMetaObject::invokeMethod(this, [this, gen, changes = std::move(changes)] {
                    if (gen == m_generation)
                        emit changesFound(changes);
                }, Qt::QueuedConnection);
                continue;
            }
            QVector<Match> found = matchesFrom(hits, file, text, lines);
            summary.lines += int(found.size());
            QMetaObject::invokeMethod(this, [this, gen, found = std::move(found)] {
                if (gen == m_generation)
                    emit matchesFound(found);
            }, Qt::QueuedConnection);
        }
        summary.cancelled = *cancelFlag;
        summary.milliseconds = timer.elapsed();
        QMetaObject::invokeMethod(this, [this, gen, summary] {
            if (gen == m_generation)
                emit finished(summary);
        }, Qt::QueuedConnection);
    });
    m_thread->start();
}

} // namespace FileSearch
