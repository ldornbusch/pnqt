#include "features/Follow.h"

#include "editor/SciUtil.h"
#include "editor/EditorChild.h"
#include "editor/Fade.h"
#include "editor/SciNumbers.h"
#include "prefs/Registry.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

#include <algorithm>

namespace {

// How much is read at most per check, so a huge burst doesn't freeze the
// window (the rest comes with the next checks).
constexpr qint64 kMaxRead = 16 * 1024 * 1024;
// Start with the last N lines: how far back from the end to look for them.
constexpr qint64 kMaxTail = 16 * 1024 * 1024;

// Held lines while paused, when follow.maxLines sets no limit.
constexpr int kMaxHeldLines = 100000;

int countLines(const QByteArray &utf8) { return int(utf8.count('\n')); }

constexpr int kNoteMask = 1 << SciNumbers::FollowNoteMarker;

#ifdef Q_OS_UNIX
QByteArray idOf(int fd)
{
    struct stat st;
    if (::fstat(fd, &st) == 0)
        return QByteArray::number(qulonglong(st.st_dev)) + ':' + QByteArray::number(qulonglong(st.st_ino));
    return {};
}
#endif

} // namespace

FollowSession::FollowSession(EditorChild *editor)
    : QObject(editor)
    , m_editor(editor)
{
    m_path = editor->filePath();

    // The bar above the text: what is followed, Pause/Resume, Stop.
    auto *bar = new QFrame(editor);
    bar->setObjectName(QStringLiteral("follow.bar"));
    bar->setFrameShape(QFrame::StyledPanel);
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(6, 1, 2, 1);
    layout->setSpacing(4);
    m_label = new QLabel(bar);
    m_label->setObjectName(QStringLiteral("follow.state"));
    layout->addWidget(m_label, 1);
    m_filterEdit = new QLineEdit(bar);
    m_filterEdit->setObjectName(QStringLiteral("follow.filter"));
    m_filterEdit->setPlaceholderText(tr("Filter lines"));
    m_filterEdit->setToolTip(tr("Show only the lines that contain this text (case is ignored); the others are hidden, not removed"));
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->setMaximumWidth(220);
    layout->addWidget(m_filterEdit);
    m_regexButton = new QToolButton(bar);
    m_regexButton->setObjectName(QStringLiteral("follow.filterRegex"));
    m_regexButton->setText(QStringLiteral(".*"));
    m_regexButton->setCheckable(true);
    m_regexButton->setAutoRaise(true);
    m_regexButton->setToolTip(tr("The filter is a regular expression"));
    layout->addWidget(m_regexButton);
    auto filterChanged = [this] { setFilter(m_filterEdit->text(), m_regexButton->isChecked()); };
    connect(m_filterEdit, &QLineEdit::textChanged, this, filterChanged);
    connect(m_regexButton, &QToolButton::toggled, this, filterChanged);
    m_count = new QLabel(bar);
    m_count->setObjectName(QStringLiteral("follow.count"));
    m_count->setToolTip(tr("Lines shown by the filter / all lines"));
    m_count->hide();
    layout->addWidget(m_count);
    auto *highlights = new QToolButton(bar);
    highlights->setObjectName(QStringLiteral("follow.highlights"));
    highlights->setAutoRaise(true);
    highlights->setText(tr("Highlights..."));
    highlights->setToolTip(tr("Colour the lines that match patterns, e.g. error|exception (saved for this file)"));
    connect(highlights, &QToolButton::clicked, this, &FollowSession::editPatterns);
    layout->addWidget(highlights);
    m_pause = new QToolButton(bar);
    m_pause->setObjectName(QStringLiteral("follow.pause"));
    m_pause->setAutoRaise(true);
    connect(m_pause, &QToolButton::clicked, this, [this] { setPaused(!m_paused); });
    layout->addWidget(m_pause);
    auto *stop = new QToolButton(bar);
    stop->setObjectName(QStringLiteral("follow.stop"));
    stop->setAutoRaise(true);
    stop->setText(tr("Stop Following"));
    stop->setToolTip(tr("Stop following the file and load it as a normal document (View > Follow File)"));
    connect(stop, &QToolButton::clicked, editor, [editor] { editor->setFollowing(false); });
    layout->addWidget(stop);
    m_bar = bar;
    editor->insertTopBar(bar);

    // The marker over the bottom of the text: new lines below.
    // Over the text, but not a child of the text area: that is a QSplitter,
    // which makes every child widget a pane of its own.
    m_marker = new QToolButton(editor->widget());
    m_marker->setObjectName(QStringLiteral("follow.marker"));
    m_marker->setToolTip(tr("New lines below. Click or press End to jump to them and keep following"));
    m_marker->setCursor(Qt::PointingHandCursor);
    m_marker->setStyleSheet(QStringLiteral("QToolButton { background: palette(highlight); color: palette(highlighted-text);"
                                           " border-radius: 9px; padding: 2px 10px; }"));
    m_marker->hide();
    connect(m_marker, &QToolButton::clicked, this, &FollowSession::jumpToEnd);
    editor->textArea()->installEventFilter(this);

    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { QTimer::singleShot(30, this, &FollowSession::poll); });
    // Polling as well: notifications don't come on network, FUSE and
    // container mounts, and stop after a file was replaced.
    m_timer = new QTimer(this);
    m_timer->setInterval(std::clamp(Prefs::number(QStringLiteral("follow.pollMs")), 100, 10000));
    connect(m_timer, &QTimer::timeout, this, &FollowSession::poll);

    m_patterns = HighlightPatterns::load(m_path);
    start();
    setPaused(false);
}

FollowSession::~FollowSession()
{
    delete m_bar;
    delete m_marker;
}

QByteArray FollowSession::fileId() const
{
#ifdef Q_OS_UNIX
    struct stat st;
    if (::stat(QFile::encodeName(m_path).constData(), &st) == 0)
        return QByteArray::number(qulonglong(st.st_dev)) + ':' + QByteArray::number(qulonglong(st.st_ino));
    return {};
#elif defined(Q_OS_WIN)
    // The file's index on its volume. (Not the creation time: Windows hands
    // a new file with the same name the old file's creation time.)
    const QString native = QDir::toNativeSeparators(m_path);
    const HANDLE h = CreateFileW(reinterpret_cast<const wchar_t *>(native.utf16()), 0,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return {};
    QByteArray id;
    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileInformationByHandle(h, &info))
        id = QByteArray::number(qulonglong(info.dwVolumeSerialNumber)) + ':'
             + QByteArray::number((qulonglong(info.nFileIndexHigh) << 32) | qulonglong(info.nFileIndexLow));
    CloseHandle(h);
    return id;
#else
    return QByteArray::number(QFileInfo(m_path).birthTime().toMSecsSinceEpoch());
#endif
}

QString FollowSession::eolString() const
{
    return QString::fromLatin1(SciUtil::eolBytes(m_editor->eol()));
}

void FollowSession::start()
{
    ScintillaEditBase *sci = m_editor->views().first();
    m_decoder = std::make_unique<TextFile::StreamDecoder>(m_editor->encoding());
    QByteArray text;
    m_hasNote = false;
    if (openFile()) {
        QFile &f = *m_file;
        const qint64 size = f.size();
        qint64 from = 0;
        // Start with the last N lines (like tail -n): look for them in the
        // end of the file. UTF-16 can't be cut at a byte, so it's read whole.
        const int startLines = Prefs::number(QStringLiteral("follow.startLines"));
        const bool utf16 = m_editor->encoding() == TextFile::Encoding::Utf16LE
                           || m_editor->encoding() == TextFile::Encoding::Utf16BE;
        if (startLines > 0 && !utf16 && size > 0) {
            const qint64 tailStart = std::max<qint64>(0, size - kMaxTail);
            f.seek(tailStart);
            const QByteArray tail = f.read(size - tailStart);
            qsizetype i = tail.size() - 1;
            if (i >= 0 && tail.at(i) == '\n')
                --i;   // the line end of the last line
            int lines = 0;
            for (; i >= 0; --i)
                if (tail.at(i) == '\n' && ++lines == startLines)
                    break;
            if (i >= 0 || tailStart > 0) {
                // Not enough lines in the tail: start after its first line end.
                if (i < 0)
                    i = tail.indexOf('\n');
                from = tailStart + i + 1;
            }
        }
        f.seek(from);
        text = m_decoder->decode(f.read(size - from));
        m_offset = size;
        if (from > 0) {
            m_hasNote = true;
            text.prepend((tr("— earlier lines not shown (Follow File starts with the last %n line(s)) —", nullptr,
                             Prefs::number(QStringLiteral("follow.startLines")))
                          + eolString())
                             .toUtf8());
        }
    } else {
        m_gone = true;
        m_offset = 0;
    }
#ifndef Q_OS_UNIX
    m_file.reset();   // Windows: an open file could not be renamed or deleted
#endif
    sci->send(SCI_SETREADONLY, 0);
    sci->send(SCI_SETUNDOCOLLECTION, 0);
    SciUtil::setText(sci, text);
    sci->send(SCI_MARKERDELETEALL, SciNumbers::FollowNoteMarker);
    if (m_hasNote)
        sci->send(SCI_MARKERADD, 0, SciNumbers::FollowNoteMarker);
    sci->send(SCI_EMPTYUNDOBUFFER);
    sci->send(SCI_SETSAVEPOINT);
    sci->send(SCI_SETREADONLY, 1);
    capLines();
    HighlightPatterns::apply(sci, m_patterns);
    applyFilter(0);
    for (ScintillaEditBase *v : m_editor->views()) {
        v->send(SCI_SETREADONLY, 1);
        v->send(SCI_DOCUMENTEND);
    }
    if (!m_gone)
        m_watcher->addPath(m_path);
    m_timer->start();
}

bool FollowSession::viewAtEnd(ScintillaEditBase *sci) const
{
    const sptr_t lastVisible = sci->send(SCI_VISIBLEFROMDOCLINE, sci->send(SCI_GETLINECOUNT) - 1);
    return sci->send(SCI_GETFIRSTVISIBLELINE) + sci->send(SCI_LINESONSCREEN) > lastVisible;
}

void FollowSession::insertAtEnd(const QByteArray &utf8)
{
    ScintillaEditBase *sci = m_editor->views().first();
    sci->send(SCI_SETREADONLY, 0);
    sci->send(SCI_APPENDTEXT, utf8.size(), reinterpret_cast<sptr_t>(utf8.constData()));
    sci->send(SCI_SETREADONLY, 1);
    sci->send(SCI_SETSAVEPOINT);
}

void FollowSession::append(const QByteArray &utf8)
{
    append(utf8, false);
}

void FollowSession::append(const QByteArray &utf8, bool note)
{
    if (utf8.isEmpty() || !m_editor)
        return;
    if (m_paused) {
        m_held.append({utf8, note});
        m_heldLines += countLines(utf8);
        if (!note)
            m_newLines += countLines(utf8);
        trimHeld();
        updateMarker();
        emit stateChanged();
        return;
    }
    const QList<ScintillaEditBase *> views = m_editor->views();
    ScintillaEditBase *sci = views.first();
    const sptr_t oldLength = sci->send(SCI_GETLENGTH);
    QList<int> atEnd;   // 0: no, 1: view shows the end, 2: and the caret is there
    for (ScintillaEditBase *v : views)
        atEnd << (v->send(SCI_GETCURRENTPOS) == oldLength && v->send(SCI_GETANCHOR) == oldLength ? 2
                  : viewAtEnd(v)                                                                   ? 1
                                                                                                   : 0);
    const int firstLine = int(sci->send(SCI_LINEFROMPOSITION, oldLength));
    // An unfinished last line is counted again once it is complete.
    if (!m_filter.isEmpty()) {
        const sptr_t ls = sci->send(SCI_POSITIONFROMLINE, firstLine);
        const QString partial = QString::fromUtf8(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, ls, oldLength - ls)),
                                                  oldLength - ls);
        if (oldLength > ls && lineMatches(partial) && !isNote(firstLine))
            --m_shownLines;
    }
    insertAtEnd(utf8);
    if (note)   // a note starts at a line start (addNote)
        for (int l = firstLine; l < int(sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETLENGTH))); ++l)
            sci->send(SCI_MARKERADD, l, SciNumbers::FollowNoteMarker);
    const sptr_t length = sci->send(SCI_GETLENGTH);
    int lastLine = int(sci->send(SCI_GETLINECOUNT)) - 1;
    if (sci->send(SCI_POSITIONFROMLINE, lastLine) == length)
        --lastLine;   // an empty last line only ends the text
    if (lastLine >= firstLine)
        Fade::lines(sci, firstLine, lastLine);
    HighlightPatterns::apply(sci, m_patterns, firstLine);
    // With a filter, only the matching new lines count.
    const int matching = applyFilter(firstLine);
    const sptr_t linesBefore = sci->send(SCI_GETLINECOUNT);
    capLines();
    if (sci->send(SCI_GETLINECOUNT) != linesBefore && !m_filter.isEmpty())
        applyFilter(0);   // lines dropped from the top: count again
    for (int i = 0; i < views.size(); ++i) {
        ScintillaEditBase *v = views.at(i);
        if (atEnd.at(i) == 2) {
            v->send(SCI_DOCUMENTEND);
        } else if (atEnd.at(i) == 1) {
            const sptr_t lines = v->send(SCI_VISIBLEFROMDOCLINE, v->send(SCI_GETLINECOUNT) - 1) + 1;
            v->send(SCI_SETFIRSTVISIBLELINE, std::max<sptr_t>(0, lines - v->send(SCI_LINESONSCREEN)));
        }
    }
    if (!atEnd.at(std::max(0, int(views.indexOf(m_editor->editor())))) && !note)
        m_newLines += m_filter.isEmpty() ? countLines(utf8) : matching;
    updateMarker();
    emit stateChanged();
}

void FollowSession::addNote(const QString &text)
{
    // On a line of its own: end an unfinished last line first (held text
    // included).
    char last = '\n';
    if (m_paused && !m_held.isEmpty() && !m_held.last().text.isEmpty()) {
        last = m_held.last().text.back();
    } else {
        ScintillaEditBase *sci = m_editor->views().first();
        const sptr_t length = sci->send(SCI_GETLENGTH);
        if (length > 0)
            last = char(sci->send(SCI_GETCHARAT, length - 1));
    }
    if (last != '\n' && last != '\r')
        append(eolString().toUtf8(), false);
    append((text + eolString()).toUtf8(), true);
}

void FollowSession::separator(const QString &what)
{
    addNote(QStringLiteral("— %1 %2 —").arg(what, QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))));
}

bool FollowSession::isNote(int line) const
{
    return m_editor && (m_editor->views().first()->send(SCI_MARKERGET, line) & kNoteMask);
}

void FollowSession::trimHeld()
{
    // At most as many lines as the window keeps: the rest would be dropped
    // from the top when they are shown anyway.
    const int max = Prefs::number(QStringLiteral("follow.maxLines"));
    const int cap = max > 0 ? max : kMaxHeldLines;
    while (m_heldLines > cap && !m_held.isEmpty()) {
        Held &h = m_held.first();
        const int n = countLines(h.text);
        if (m_heldLines - n >= cap) {
            if (!h.note)
                m_heldDropped += n;
            m_heldLines -= n;
            m_held.removeFirst();
            continue;
        }
        const int drop = m_heldLines - cap;
        qsizetype pos = 0;
        for (int i = 0; i < drop; ++i)
            pos = h.text.indexOf('\n', pos) + 1;
        h.text.remove(0, pos);
        m_heldLines -= drop;
        if (!h.note)
            m_heldDropped += drop;
    }
}

bool FollowSession::openFile()
{
    m_file = std::make_unique<QFile>(m_path);
    if (!m_file->open(QIODevice::ReadOnly | QIODevice::Unbuffered)) {
        m_file.reset();
        m_id = fileId();
        return false;
    }
#ifdef Q_OS_UNIX
    m_id = idOf(m_file->handle());   // the file opened, not whatever is at the path now
#else
    m_id = fileId();
#endif
    return true;
}

void FollowSession::readRest()
{
    // The file was renamed away (rotation) or deleted: what was written to
    // it since the last check is still there to read (Unix; Windows can't
    // rename or delete a file someone has open, so it isn't kept open).
    if (m_file && m_file->seek(m_offset))
        append(m_decoder->decode(m_file->readAll()));
    m_file.reset();
}

void FollowSession::capLines()
{
    const int max = Prefs::number(QStringLiteral("follow.maxLines"));
    if (max <= 0)
        return;
    ScintillaEditBase *sci = m_editor->views().first();
    const int first = m_hasNote ? 1 : 0;
    int lines = int(sci->send(SCI_GETLINECOUNT)) - first;
    if (sci->send(SCI_POSITIONFROMLINE, sci->send(SCI_GETLINECOUNT) - 1) == sci->send(SCI_GETLENGTH))
        --lines;   // the empty line after the last line end
    if (lines <= max)
        return;
    const QByteArray note = (tr("— older lines removed (Follow File keeps at most %n line(s)) —", nullptr, max)
                             + eolString())
                                .toUtf8();
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, first);
    const sptr_t end = sci->send(SCI_POSITIONFROMLINE, first + (lines - max));
    // Deleted lines leave their markers on the line that stays: put back
    // whether it is a note.
    const bool keptIsNote = isNote(first + (lines - max));
    sci->send(SCI_SETREADONLY, 0);
    sci->send(SCI_DELETERANGE, start, end - start);
    sci->send(SCI_MARKERDELETE, first, SciNumbers::FollowNoteMarker);
    if (keptIsNote)
        sci->send(SCI_MARKERADD, first, SciNumbers::FollowNoteMarker);
    // The note in the first line says why the top is missing.
    sci->send(SCI_SETTARGETRANGE, 0, m_hasNote ? sci->send(SCI_POSITIONFROMLINE, 1) : 0);
    sci->send(SCI_REPLACETARGET, note.size(), reinterpret_cast<sptr_t>(note.constData()));
    if (!isNote(0))
        sci->send(SCI_MARKERADD, 0, SciNumbers::FollowNoteMarker);
    m_hasNote = true;
    sci->send(SCI_SETREADONLY, 1);
    sci->send(SCI_SETSAVEPOINT);
}

void FollowSession::poll()
{
    if (!m_editor)
        return;
    const QFileInfo fi(m_path);
    if (!fi.exists()) {
        if (!m_gone) {
            m_gone = true;
            readRest();
            separator(tr("file deleted"));
        }
        return;
    }
    const QByteArray id = fileId();
    if (m_gone) {
        m_gone = false;
        separator(tr("file created"));
        m_offset = 0;
        m_decoder->reset();
        m_file.reset();
        m_id = id;
    } else if (id != m_id) {
        // Log rotation by renaming: a new file at the same path.
        readRest();
        separator(tr("file replaced"));
        m_offset = 0;
        m_decoder->reset();
        m_id = id;
    }
    const qint64 size = fi.size();
    if (size < m_offset) {
        // Truncated in place (> file, logrotate copytruncate).
        if (Prefs::flag(QStringLiteral("follow.clearOnTruncate"))) {
            ScintillaEditBase *sci = m_editor->views().first();
            sci->send(SCI_SETREADONLY, 0);
            sci->send(SCI_CLEARALL);
            sci->send(SCI_SETREADONLY, 1);
            sci->send(SCI_SETSAVEPOINT);
            m_held.clear();
            m_heldLines = m_heldDropped = 0;
            m_newLines = 0;
            m_hasNote = false;
        } else {
            separator(tr("file truncated"));
        }
        m_offset = 0;
        m_decoder->reset();
    }
    if (size > m_offset) {
        if ((m_file || openFile()) && m_file->seek(m_offset)) {
            const QByteArray bytes = m_file->read(std::min(size - m_offset, kMaxRead));
            m_offset += bytes.size();
            append(m_decoder->decode(bytes));
            if (m_offset < size)
                QTimer::singleShot(0, this, &FollowSession::poll);
        }
#ifndef Q_OS_UNIX
        m_file.reset();
#endif
    }
    if (!m_watcher->files().contains(m_path))
        m_watcher->addPath(m_path);
}

bool FollowSession::lineMatches(const QString &line) const
{
    if (m_filter.isEmpty())
        return true;
    return m_filterRegex ? m_filterRe.match(line).hasMatch() : line.contains(m_filter, Qt::CaseInsensitive);
}

int FollowSession::applyFilter(int firstLine)
{
    if (!m_editor)
        return 0;
    ScintillaEditBase *sci = m_editor->views().first();
    const int lines = int(sci->send(SCI_GETLINECOUNT));
    if (firstLine == 0)
        m_shownLines = 0;
    if (m_filter.isEmpty()) {
        if (firstLine == 0)
            sci->send(SCI_SHOWLINES, 0, lines - 1);
        updateCount();
        return 0;
    }
    int matching = 0;
    int runStart = -1;   // a run of lines to hide
    auto flush = [&](int end) {
        if (runStart >= 0)
            sci->send(SCI_HIDELINES, runStart, end - 1);
        runStart = -1;
    };
    for (int line = firstLine; line < lines; ++line) {
        const sptr_t ls = sci->send(SCI_POSITIONFROMLINE, line);
        const sptr_t le = sci->send(SCI_GETLINEENDPOSITION, line);
        if (line == lines - 1 && le == ls)
            break;   // the empty line after the last line end
        const QString text = QString::fromUtf8(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, ls, le - ls)),
                                               le - ls);
        const bool note = isNote(line);   // separators and notes always show
        if (note || lineMatches(text)) {
            flush(line);
            sci->send(SCI_SHOWLINES, line, line);
            if (!note)
                ++matching;
        } else if (runStart < 0) {
            runStart = line;
        }
    }
    flush(lines);
    m_shownLines += matching;
    updateCount();
    return matching;
}

void FollowSession::updateCount()
{
    if (!m_count || !m_editor)
        return;
    m_count->setVisible(!m_filter.isEmpty());
    if (m_filter.isEmpty())
        return;
    ScintillaEditBase *sci = m_editor->views().first();
    int total = int(sci->send(SCI_GETLINECOUNT));
    if (sci->send(SCI_POSITIONFROMLINE, total - 1) == sci->send(SCI_GETLENGTH))
        --total;
    const QLocale locale;
    m_count->setText(tr("%1 / %2 lines").arg(locale.toString(m_shownLines), locale.toString(total)));
}

void FollowSession::setFilter(const QString &text, bool regex)
{
    m_filter = text;
    m_filterRegex = regex;
    m_filterRe = QRegularExpression(text, QRegularExpression::CaseInsensitiveOption);
    if (regex && !m_filterRe.isValid())
        m_filter.clear();   // while typing an unfinished pattern: show everything
    if (m_filterEdit) {
        m_filterEdit->setStyleSheet(regex && !text.isEmpty() && !m_filterRe.isValid()
                                        ? QStringLiteral("QLineEdit { color: #d03030; }")
                                        : QString());
        if (m_filterEdit->text() != text)
            m_filterEdit->setText(text);
        if (m_regexButton && m_regexButton->isChecked() != regex)
            m_regexButton->setChecked(regex);
    }
    m_newLines = 0;
    applyFilter(0);
    for (ScintillaEditBase *v : m_editor->views())
        v->send(SCI_SCROLLCARET);
    updateMarker();
    emit stateChanged();
}

void FollowSession::setPatterns(const QList<HighlightPatterns::Pattern> &patterns)
{
    m_patterns = patterns;
    HighlightPatterns::save(m_path, patterns);
    HighlightPatterns::apply(m_editor->views().first(), patterns);
}

void FollowSession::editPatterns()
{
    HighlightPatternsDialog d(QFileInfo(m_path).fileName(), m_patterns, m_editor);
    if (d.exec() == QDialog::Accepted)
        setPatterns(d.patterns());
}

void FollowSession::setPaused(bool on)
{
    m_paused = on;
    if (!m_pause || !m_label)
        return;
    m_pause->setText(on ? tr("Resume") : tr("Pause"));
    m_pause->setToolTip(on ? tr("Show the lines that came in while paused and keep following (Pause)")
                           : tr("Hold new lines back; they are still read and counted (Pause)"));
    m_label->setText(on ? tr("Paused: %1").arg(QFileInfo(m_path).fileName())
                        : tr("Following %1").arg(QFileInfo(m_path).fileName()));
    m_label->setToolTip(m_path);
    if (!on && !m_held.isEmpty()) {
        const QList<Held> held = std::exchange(m_held, {});
        const int dropped = std::exchange(m_heldDropped, 0);
        m_heldLines = 0;
        m_newLines = 0;
        // (With a line limit, the note in the first line says it already.)
        if (dropped > 0 && Prefs::number(QStringLiteral("follow.maxLines")) <= 0)
            addNote(tr("— %n line(s) that came in while paused were dropped —", nullptr, dropped));
        for (const Held &h : held)
            append(h.text, h.note);
    }
    updateMarker();
    emit stateChanged();
}

void FollowSession::jumpToEnd()
{
    if (!m_editor)
        return;
    m_editor->editor()->send(SCI_DOCUMENTEND);
    m_newLines = m_paused ? m_newLines : 0;
    updateMarker();
    emit stateChanged();
}

void FollowSession::updateMarker()
{
    if (!m_editor || !m_marker)
        return;
    // Views of a split that came later: Pause / End keys and scrolling.
    for (ScintillaEditBase *v : m_editor->views()) {
        if (v->property("pnqtFollowHooked").toBool())
            continue;
        v->setProperty("pnqtFollowHooked", true);
        v->installEventFilter(this);
        connect(v, &ScintillaEditBase::updateUi, this, [this, v](Scintilla::Update u) {
            if ((int(u) & SC_UPDATE_V_SCROLL) && !m_paused && m_newLines && v == m_editor->editor() && viewAtEnd(v)) {
                m_newLines = 0;
                updateMarker();
                emit stateChanged();
            }
        });
    }
    if (m_newLines <= 0) {
        m_marker->hide();
        return;
    }
    m_marker->setText(m_paused ? tr("⏸ %n new line(s)", nullptr, m_newLines)
                               : tr("▼ %n new line(s)", nullptr, m_newLines));
    m_marker->adjustSize();
    QWidget *area = m_editor->textArea();
    const QPoint origin = area->mapTo(m_marker->parentWidget(), QPoint(0, 0));
    m_marker->move(origin.x() + (area->width() - m_marker->width()) / 2,
                   origin.y() + area->height() - m_marker->height() - 24);
    m_marker->show();
    m_marker->raise();
}

bool FollowSession::eventFilter(QObject *watched, QEvent *event)
{
    if (m_editor && watched == m_editor->textArea() && (event->type() == QEvent::Resize || event->type() == QEvent::Move))
        updateMarker();
    if (event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Pause) {
            setPaused(!m_paused);
            return true;
        }
        if (ke->key() == Qt::Key_End && ke->modifiers() == Qt::NoModifier && m_marker && m_marker->isVisible()) {
            jumpToEnd();
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}
