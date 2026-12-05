#include "features/Follow.h"

#include "editor/EditorChild.h"
#include "editor/Fade.h"
#include "prefs/Registry.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif

#include <algorithm>

namespace {

// How much is read at most per check, so a huge burst doesn't freeze the
// window (the rest comes with the next checks).
constexpr qint64 kMaxRead = 16 * 1024 * 1024;
// Start with the last N lines: how far back from the end to look for them.
constexpr qint64 kMaxTail = 16 * 1024 * 1024;

int countLines(const QByteArray &utf8) { return int(utf8.count('\n')); }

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
    m_marker = new QToolButton(editor->textArea());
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
#else
    return QByteArray::number(QFileInfo(m_path).birthTime().toMSecsSinceEpoch());
#endif
}

QString FollowSession::eolString() const
{
    switch (m_editor->eol()) {
    case TextFile::Eol::CrLf: return QStringLiteral("\r\n");
    case TextFile::Eol::Cr: return QStringLiteral("\r");
    default: return QStringLiteral("\n");
    }
}

void FollowSession::start()
{
    ScintillaEditBase *sci = m_editor->views().first();
    m_decoder = std::make_unique<TextFile::StreamDecoder>(m_editor->encoding());
    m_id = fileId();
    QFile f(m_path);
    QByteArray text;
    m_hasNote = false;
    if (f.open(QIODevice::ReadOnly)) {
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
    sci->send(SCI_SETREADONLY, 0);
    sci->send(SCI_SETUNDOCOLLECTION, 0);
    sci->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
    sci->send(SCI_EMPTYUNDOBUFFER);
    sci->send(SCI_SETSAVEPOINT);
    sci->send(SCI_SETREADONLY, 1);
    capLines();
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
    if (utf8.isEmpty() || !m_editor)
        return;
    if (m_paused) {
        m_held += utf8;
        m_newLines += countLines(utf8);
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
    insertAtEnd(utf8);
    const sptr_t length = sci->send(SCI_GETLENGTH);
    int lastLine = int(sci->send(SCI_GETLINECOUNT)) - 1;
    if (sci->send(SCI_POSITIONFROMLINE, lastLine) == length)
        --lastLine;   // an empty last line only ends the text
    if (lastLine >= firstLine)
        Fade::lines(sci, firstLine, lastLine);
    capLines();
    for (int i = 0; i < views.size(); ++i) {
        ScintillaEditBase *v = views.at(i);
        if (atEnd.at(i) == 2) {
            v->send(SCI_DOCUMENTEND);
        } else if (atEnd.at(i) == 1) {
            const sptr_t lines = v->send(SCI_VISIBLEFROMDOCLINE, v->send(SCI_GETLINECOUNT) - 1) + 1;
            v->send(SCI_SETFIRSTVISIBLELINE, std::max<sptr_t>(0, lines - v->send(SCI_LINESONSCREEN)));
        }
    }
    if (!atEnd.at(std::max(0, int(views.indexOf(m_editor->editor())))))
        m_newLines += countLines(utf8);
    updateMarker();
    emit stateChanged();
}

void FollowSession::separator(const QString &what)
{
    ScintillaEditBase *sci = m_editor->views().first();
    const sptr_t length = sci->send(SCI_GETLENGTH);
    const char last = length > 0 ? char(sci->send(SCI_GETCHARAT, length - 1)) : '\n';
    QString line = QStringLiteral("— %1 %2 —").arg(what, QTime::currentTime().toString(QStringLiteral("HH:mm:ss")))
                   + eolString();
    if (last != '\n' && last != '\r')
        line.prepend(eolString());
    append(line.toUtf8());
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
    sci->send(SCI_SETREADONLY, 0);
    sci->send(SCI_DELETERANGE, start, end - start);
    // The note in the first line says why the top is missing.
    sci->send(SCI_SETTARGETRANGE, 0, m_hasNote ? sci->send(SCI_POSITIONFROMLINE, 1) : 0);
    sci->send(SCI_REPLACETARGET, note.size(), reinterpret_cast<sptr_t>(note.constData()));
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
        m_id = id;
    } else if (id != m_id) {
        // Log rotation by renaming: a new file at the same path.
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
            m_newLines = 0;
            m_hasNote = false;
        } else {
            separator(tr("file truncated"));
        }
        m_offset = 0;
        m_decoder->reset();
    }
    if (size > m_offset) {
        QFile f(m_path);
        if (f.open(QIODevice::ReadOnly) && f.seek(m_offset)) {
            const QByteArray bytes = f.read(std::min(size - m_offset, kMaxRead));
            m_offset += bytes.size();
            append(m_decoder->decode(bytes));
            if (m_offset < size)
                QTimer::singleShot(0, this, &FollowSession::poll);
        }
    }
    if (!m_watcher->files().contains(m_path))
        m_watcher->addPath(m_path);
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
        const QByteArray held = std::exchange(m_held, {});
        m_newLines = 0;
        append(held);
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
    m_marker->move((area->width() - m_marker->width()) / 2, area->height() - m_marker->height() - 24);
    m_marker->show();
    m_marker->raise();
}

bool FollowSession::eventFilter(QObject *watched, QEvent *event)
{
    if (m_editor && watched == m_editor->textArea() && event->type() == QEvent::Resize)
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
