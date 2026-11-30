#include "features/FileSearch.h"

#include "editor/TextFile.h"
#include "features/Search.h"

#include <QDir>
#include <QDirIterator>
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

// Finds all matches in one line.
class Matcher {
public:
    explicit Matcher(const Request &r) : m_wholeWord(r.wholeWord), m_multiLine(isMultiLine(r))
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
        } else {
            m_needle = r.backslashes ? QString::fromUtf8(Search::expandBackslashes(r.findText)) : r.findText;
            if (m_multiLine) {
                m_needle.replace(QLatin1String("\r\n"), QLatin1String("\n"));
                m_needle.replace(QLatin1Char('\r'), QLatin1Char('\n'));
            }
            m_cs = r.matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
        }
    }

    bool isValid() const { return m_useRegex ? m_regex.isValid() : !m_needle.isEmpty(); }
    bool multiLine() const { return m_multiLine; }
    QString error() const { return m_useRegex ? m_regex.errorString() : QString(); }

    QVector<QPair<int, int>> find(const QString &line) const
    {
        QVector<QPair<int, int>> out;
        if (m_useRegex) {
            QRegularExpressionMatchIterator it = m_regex.globalMatch(line);
            while (it.hasNext()) {
                const QRegularExpressionMatch m = it.next();
                if (m.capturedLength() > 0 || out.isEmpty())   // "^" etc.: one empty hit marks the line
                    out.append({int(m.capturedStart()), int(m.capturedLength())});
            }
            return out;
        }
        int from = 0;
        while (true) {
            const int i = int(line.indexOf(m_needle, from, m_cs));
            if (i < 0)
                break;
            const int end = i + int(m_needle.size());
            const bool ok = !m_wholeWord
                            || ((i == 0 || !isWordChar(line.at(i - 1)))
                                && (end >= line.size() || !isWordChar(line.at(end))));
            if (ok) {
                out.append({i, int(m_needle.size())});
                from = end;
            } else {
                from = i + 1;
            }
        }
        return out;
    }

private:
    bool m_useRegex = false;
    bool m_wholeWord = false;
    bool m_multiLine = false;
    QRegularExpression m_regex;
    QString m_needle;
    Qt::CaseSensitivity m_cs = Qt::CaseInsensitive;
};

// Multi-line patterns: the whole text with every line ending turned into
// "\n" (line numbers and columns stay the same), matches mapped back to lines.
QVector<Match> searchWhole(const Matcher &matcher, const QString &file, const QByteArray &utf8)
{
    QString text = QString::fromUtf8(utf8);
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    QVector<int> lineStarts{0};
    for (int i = 0; i < text.size(); ++i)
        if (text.at(i) == QLatin1Char('\n'))
            lineStarts.append(i + 1);
    auto lineOf = [&](int pos) {   // 0-based
        return int(std::upper_bound(lineStarts.cbegin(), lineStarts.cend(), pos) - lineStarts.cbegin()) - 1;
    };
    auto lineText = [&](int line) {
        const int start = lineStarts.at(line);
        const int end = line + 1 < lineStarts.size() ? lineStarts.at(line + 1) - 1 : int(text.size());
        return text.mid(start, end - start);
    };

    QVector<Match> out;
    for (const auto &[pos, len] : matcher.find(text)) {
        const int line = lineOf(pos);
        const int column = pos - lineStarts.at(line);
        const int endLine = lineOf(pos + len);   // the next line if the match ends with the line break
        const QString first = lineText(line);
        const int visible = int(std::min<qsizetype>(len, first.size() - column));   // up to the line end
        if (!out.isEmpty() && out.last().line == line + 1) {
            if (column < out.last().text.size())
                out.last().ranges.append({column, std::min(visible, int(out.last().text.size()) - column)});
            continue;
        }
        Match m;
        m.file = file;
        m.line = line + 1;
        m.text = first.size() > kMaxLineText ? first.left(kMaxLineText) : first;
        m.ranges.append(column < m.text.size() ? QPair<int, int>{column, std::min(visible, int(m.text.size()) - column)}
                                               : QPair<int, int>{0, 0});
        m.endLine = endLine + 1;
        m.endColumn = pos + len - lineStarts.at(endLine);
        out.append(std::move(m));
    }
    return out;
}

QVector<Match> searchWith(const Matcher &matcher, const QString &file, const QByteArray &utf8)
{
    if (matcher.multiLine())
        return searchWhole(matcher, file, utf8);
    QVector<Match> out;
    const QString text = QString::fromUtf8(utf8);
    const qsizetype n = text.size();
    qsizetype start = 0;
    int lineNo = 1;
    while (start <= n) {
        qsizetype end = start;
        while (end < n && text.at(end) != QLatin1Char('\n') && text.at(end) != QLatin1Char('\r'))
            ++end;
        const QString line = text.mid(start, end - start);
        QVector<QPair<int, int>> ranges = matcher.find(line);
        if (!ranges.isEmpty()) {
            Match m;
            m.file = file;
            m.line = lineNo;
            m.text = line.size() > kMaxLineText ? line.left(kMaxLineText) : line;
            for (const auto &r : std::as_const(ranges))
                if (r.first < m.text.size())
                    m.ranges.append({r.first, int(std::min<qsizetype>(r.second, m.text.size() - r.first))});
            if (m.ranges.isEmpty())
                m.ranges.append({0, 0});   // match only beyond the cut
            m.endLine = lineNo;
            m.endColumn = ranges.first().first + ranges.first().second;
            out.append(std::move(m));
        }
        if (end >= n)
            break;
        // \r\n, \n or \r
        start = end + ((text.at(end) == QLatin1Char('\r') && end + 1 < n && text.at(end + 1) == QLatin1Char('\n')) ? 2 : 1);
        ++lineNo;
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
    return m.isValid() ? searchWith(m, file, utf8) : QVector<Match>{};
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
        const Matcher matcher(request);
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
            QVector<Match> found = searchWith(matcher, file, utf8);
            if (found.isEmpty())
                continue;
            ++summary.files;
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
