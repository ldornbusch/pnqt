#include "clips/ClipSession.h"
#include "schemes/StyleApplier.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QKeyEvent>
#include <QLocale>
#include <QTimer>

#include <algorithm>

namespace {

constexpr int kFieldIndicator = 13;

QHash<ScintillaEditBase *, QPointer<ClipSession>> &sessions()
{
    static QHash<ScintillaEditBase *, QPointer<ClipSession>> map;
    return map;
}

QString eolOf(ScintillaEditBase *sci)
{
    switch (int(sci->send(SCI_GETEOLMODE))) {
    case SC_EOL_CRLF: return QStringLiteral("\r\n");
    case SC_EOL_CR: return QStringLiteral("\r");
    default: return QStringLiteral("\n");
    }
}

QByteArray range(ScintillaEditBase *sci, sptr_t start, sptr_t end)
{
    if (end <= start)
        return {};
    return QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, start, end - start)),
                      int(end - start));
}

} // namespace

TextClips::Variables clipVariables(const ClipContext &ctx)
{
    return [ctx](const QString &name, QString *value) {
        const QFileInfo fi(ctx.filePath);
        auto dirOf = [](const QString &f) {
            if (f.isEmpty())
                return QString();
            return QDir::toNativeSeparators(QFileInfo(f).absolutePath()) + QDir::separator();
        };
        const QString n = name.toLower();
        static const QHash<QString, QString> aliases = {
            {QStringLiteral("tm_filename"), QStringLiteral("pn_filename")},
            {QStringLiteral("tm_filepath"), QStringLiteral("pn_filepath")},
            {QStringLiteral("tm_directory"), QStringLiteral("pn_filedirectory")},
            {QStringLiteral("tm_line_number"), QStringLiteral("pn_currentline")},
            {QStringLiteral("tm_line_index"), QStringLiteral("pn_currentcolumn")},
            {QStringLiteral("tm_current_word"), QStringLiteral("pn_currentword")},
            {QStringLiteral("tm_current_line"), QStringLiteral("pn_currentlinetext")},
            {QStringLiteral("tm_selected_text"), QStringLiteral("pn_selectedtext")},
            {QStringLiteral("tm_soft_tabs"), QStringLiteral("tm_soft_tabs")},
            {QStringLiteral("tm_tab_size"), QStringLiteral("pn_tabsize")},
            {QStringLiteral("tm_project_directory"), QStringLiteral("pn_projectpath")},
        };
        const QString key = aliases.value(n, n);
        if (key == QLatin1String("pn_filename"))
            *value = fi.fileName();
        else if (key == QLatin1String("pn_filedirectory"))
            *value = dirOf(ctx.filePath);
        else if (key == QLatin1String("pn_filenamenoext"))
            *value = fi.completeBaseName();
        else if (key == QLatin1String("pn_filepath"))
            *value = ctx.filePath.isEmpty() ? QString() : QDir::toNativeSeparators(ctx.filePath);
        else if (key == QLatin1String("pn_currentline"))
            *value = QString::number(ctx.line);
        else if (key == QLatin1String("pn_currentcolumn"))
            *value = QString::number(ctx.column);
        else if (key == QLatin1String("pn_currentword"))
            *value = ctx.word;
        else if (key == QLatin1String("pn_currentlinetext"))
            *value = ctx.lineText;
        else if (key == QLatin1String("pn_selectedtext"))
            *value = ctx.selectedText;
        else if (key == QLatin1String("pn_currentprojectfile"))
            *value = QDir::toNativeSeparators(ctx.projectFile);
        else if (key == QLatin1String("pn_currentprojectgroupfile"))
            *value = QDir::toNativeSeparators(ctx.groupFile);
        else if (key == QLatin1String("pn_projectpath"))
            *value = dirOf(ctx.projectFile);
        else if (key == QLatin1String("pn_projectgrouppath"))
            *value = dirOf(ctx.groupFile);
        else if (key == QLatin1String("pn_projectname"))
            *value = ctx.projectName;
        else if (key == QLatin1String("pn_projectgroupname"))
            *value = ctx.groupName;
        else if (key == QLatin1String("pn_pnpath"))
            *value = dirOf(QCoreApplication::applicationFilePath());
        else if (key == QLatin1String("pn_usetabsyesno"))
            *value = ctx.useTabs ? QStringLiteral("YES") : QStringLiteral("NO");
        else if (key == QLatin1String("tm_soft_tabs"))
            *value = ctx.useTabs ? QStringLiteral("NO") : QStringLiteral("YES");
        else if (key == QLatin1String("pn_tabsize"))
            *value = QString::number(ctx.tabSize);
        else if (key == QLatin1String("pn_time"))
            *value = QLocale().toString(QTime::currentTime(), QLocale::ShortFormat);
        else if (key == QLatin1String("pn_date"))
            *value = QLocale().toString(QDate::currentDate(), QLocale::ShortFormat);
        else
            return false;
        return true;
    };
}

// ------------------------------------------------------------ session

ClipSession *ClipSession::active(ScintillaEditBase *sci)
{
    ClipSession *s = sessions().value(sci);
    return s && !s->m_done ? s : nullptr;
}

ClipSession *ClipSession::insert(ScintillaEditBase *sci, const TextClips::Clip &clip, const TextClips::Variables &vars,
                                 sptr_t start, sptr_t end)
{
    if (ClipSession *old = active(sci))
        old->finish();
    // Indentation of the current line goes onto every following line.
    const sptr_t line = sci->send(SCI_LINEFROMPOSITION, start);
    const sptr_t lineStart = sci->send(SCI_POSITIONFROMLINE, line);
    QString indent;
    for (const char c : range(sci, lineStart, start)) {
        if (c != ' ' && c != '\t')
            break;
        indent += QLatin1Char(c);
    }
    const TextClips::Expansion e = TextClips::expand(clip.text, vars, indent, eolOf(sci));
    const QByteArray utf8 = e.text.toUtf8();
    auto bytes = [&e](int utf16) { return sptr_t(QStringView(e.text).left(utf16).toUtf8().size()); };

    sci->send(SCI_BEGINUNDOACTION);
    sci->send(SCI_SETTARGETRANGE, start, end);
    sci->send(SCI_REPLACETARGET, utf8.size(), reinterpret_cast<sptr_t>(utf8.constData()));
    sci->send(SCI_ENDUNDOACTION);

    std::vector<Field> fields;
    for (const TextClips::Field &f : e.fields)
        fields.push_back({f.number, start + bytes(f.start), start + bytes(f.start + f.length), f.mirror});
    Field final;
    final.start = final.end = start + (e.caret >= 0 ? bytes(e.caret) : utf8.size());
    if (fields.empty()) {
        sci->send(SCI_SETEMPTYSELECTION, final.start);
        sci->send(SCI_SCROLLCARET);
        return nullptr;
    }
    Field whole;
    whole.start = start;
    whole.end = start + utf8.size();
    auto *s = new ClipSession(sci, std::move(fields), final, whole);
    sessions().insert(sci, s);
    s->select(s->numbers().front());
    return s;
}

ClipSession::ClipSession(ScintillaEditBase *sci, std::vector<Field> fields, Field final, Field range)
    : QObject(sci), m_sci(sci), m_fields(std::move(fields)), m_final(final), m_range(range)
{
    sci->send(SCI_INDICSETSTYLE, kFieldIndicator, INDIC_STRAIGHTBOX);
    const QColor field = StyleApplier::editorColour("template_field", QColor(0x30, 0x70, 0xd0));
    sci->send(SCI_INDICSETFORE, kFieldIndicator, field.red() | (field.green() << 8) | (field.blue() << 16));
    sci->send(SCI_INDICSETALPHA, kFieldIndicator, 40);
    sci->send(SCI_INDICSETOUTLINEALPHA, kFieldIndicator, 160);
    sci->send(SCI_INDICSETUNDER, kFieldIndicator, 1);
    connect(sci, &ScintillaEditBase::modified, this,
            [this](Scintilla::ModificationFlags type, Scintilla::Position position, Scintilla::Position length,
                   Scintilla::Position, const QByteArray &, Scintilla::Position, Scintilla::FoldLevel,
                   Scintilla::FoldLevel) { modified(int(type), position, length); });
    connect(sci, &ScintillaEditBase::updateUi, this, [this](Scintilla::Update) { caretMoved(); });
    draw();
}

std::vector<int> ClipSession::numbers() const
{
    std::vector<int> out;
    for (const Field &f : m_fields)
        if (!f.mirror && std::find(out.begin(), out.end(), f.number) == out.end())
            out.push_back(f.number);
    std::sort(out.begin(), out.end());
    return out;
}

ClipSession::Field *ClipSession::master(int number)
{
    for (Field &f : m_fields)
        if (f.number == number && !f.mirror)
            return &f;
    return nullptr;
}

QString ClipSession::fieldText(const Field &f) const
{
    return m_sci ? QString::fromUtf8(range(m_sci, f.start, f.end)) : QString();
}

void ClipSession::select(int number)
{
    Field *f = master(number);
    if (!f || !m_sci)
        return;
    m_current = number;
    m_growing = int(f - m_fields.data());
    m_internal = true;
    m_sci->send(SCI_SETSEL, f->start, f->end);
    m_sci->send(SCI_SCROLLCARET);
    m_internal = false;
}

void ClipSession::next()
{
    const std::vector<int> n = numbers();
    auto it = std::upper_bound(n.begin(), n.end(), m_current);
    if (it == n.end()) {
        // Past the last field: to $0, done.
        if (m_sci) {
            m_internal = true;
            m_sci->send(SCI_SETEMPTYSELECTION, m_final.start);
            m_internal = false;
        }
        finish();
        return;
    }
    select(*it);
}

void ClipSession::previous()
{
    const std::vector<int> n = numbers();
    auto it = std::lower_bound(n.begin(), n.end(), m_current);
    if (it == n.begin())
        return;
    select(*std::prev(it));
}

void ClipSession::finish()
{
    if (m_done)
        return;
    m_done = true;
    if (m_sci) {
        m_sci->send(SCI_SETINDICATORCURRENT, kFieldIndicator);
        m_sci->send(SCI_INDICATORCLEARRANGE, 0, m_sci->send(SCI_GETLENGTH));
        sessions().remove(m_sci);
    }
    emit finished();
    deleteLater();
}

bool ClipSession::handleKey(QKeyEvent *event)
{
    if (m_done)
        return false;
    const bool plain = !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
    if (event->key() == Qt::Key_Tab && plain && !(event->modifiers() & Qt::ShiftModifier)) {
        next();
        return true;
    }
    if (event->key() == Qt::Key_Backtab || (event->key() == Qt::Key_Tab && (event->modifiers() & Qt::ShiftModifier))) {
        previous();
        return true;
    }
    if (event->key() == Qt::Key_Escape) {
        finish();
        return true;
    }
    return false;
}

void ClipSession::modified(int type, sptr_t p, sptr_t length)
{
    if (m_done)
        return;
    if (type & (SC_PERFORMED_UNDO | SC_PERFORMED_REDO)) {
        QTimer::singleShot(0, this, &ClipSession::finish);
        return;
    }
    if (type & SC_MOD_INSERTTEXT) {
        auto shift = [&](Field &f, bool grows) {
            if (p < f.start || (p == f.start && !grows)) {
                f.start += length;
                f.end += length;
            } else if (p < f.end || (p == f.end && grows)) {
                f.end += length;
            }
        };
        for (int i = 0; i < int(m_fields.size()); ++i)
            shift(m_fields[size_t(i)], i == m_growing);
        shift(m_final, false);
        shift(m_range, true);
    } else if (type & SC_MOD_DELETETEXT) {
        const sptr_t end = p + length;
        if (p <= m_range.start && end >= m_range.end && m_range.end > m_range.start) {
            // The whole clip is gone.
            finish();   // only indicators change: allowed inside a notification
            return;
        }
        auto shrink = [&](sptr_t x) { return x <= p ? x : (x >= end ? x - length : p); };
        for (Field &f : m_fields) {
            f.start = shrink(f.start);
            f.end = shrink(f.end);
        }
        m_final.start = m_final.end = shrink(m_final.start);
        m_range.start = shrink(m_range.start);
        m_range.end = shrink(m_range.end);
    } else {
        return;
    }
    // A change in the current field: its mirrors follow (after this
    // notification; Scintilla cannot be changed from inside it).
    if (!m_internal && !m_syncPending) {
        m_syncPending = true;
        QTimer::singleShot(0, this, &ClipSession::syncMirrors);
    }
    QTimer::singleShot(0, this, &ClipSession::draw);
}

void ClipSession::syncMirrors()
{
    m_syncPending = false;
    Field *m = master(m_current);
    if (m_done || !m || !m_sci)
        return;
    const QByteArray text = range(m_sci, m->start, m->end);
    const int masterIndex = int(m - m_fields.data());
    m_internal = true;
    const sptr_t caret = m_sci->send(SCI_GETCURRENTPOS);
    const sptr_t anchor = m_sci->send(SCI_GETANCHOR);
    for (int i = 0; i < int(m_fields.size()); ++i) {
        Field &f = m_fields[size_t(i)];
        if (!f.mirror || f.number != m_current || range(m_sci, f.start, f.end) == text)
            continue;
        // Keep the caret where it is in the master, even if the mirror is before it.
        const sptr_t before = f.start < m_fields[size_t(masterIndex)].start ? text.size() - (f.end - f.start) : 0;
        m_growing = i;
        m_sci->send(SCI_SETTARGETRANGE, f.start, f.end);
        m_sci->send(SCI_REPLACETARGET, text.size(), reinterpret_cast<sptr_t>(text.constData()));
        m_growing = masterIndex;
        m_sci->send(SCI_SETSEL, anchor + before, caret + before);
    }
    m_growing = masterIndex;
    m_internal = false;
    draw();
}

void ClipSession::caretMoved()
{
    if (m_done || m_internal || !m_sci)
        return;
    // Leaving the fields ends the session.
    const sptr_t caret = m_sci->send(SCI_GETCURRENTPOS);
    for (const Field &f : m_fields)
        if (caret >= f.start && caret <= f.end) {
            if (!f.mirror && f.number != m_current) {
                m_current = f.number;   // clicked into another field
                m_growing = int(&f - m_fields.data());
            }
            return;
        }
    if (caret == m_final.start)
        return;
    QTimer::singleShot(0, this, &ClipSession::finish);
}

void ClipSession::draw()
{
    if (m_done || !m_sci)
        return;
    m_sci->send(SCI_SETINDICATORCURRENT, kFieldIndicator);
    m_sci->send(SCI_INDICATORCLEARRANGE, 0, m_sci->send(SCI_GETLENGTH));
    for (const Field &f : m_fields)
        if (f.end > f.start)
            m_sci->send(SCI_INDICATORFILLRANGE, f.start, f.end - f.start);
}
