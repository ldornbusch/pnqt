#include "features/EncodingFixes.h"

#include "editor/ByteView.h"
#include "editor/CharInfo.h"
#include "editor/EditorChild.h"
#include "editor/Fade.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QCoreApplication>

namespace EncodingFixes {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("EncodingFixes", text);
}

bool latinLetter(int cp)
{
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z');
}

QByteArray utf8Of(int cp)
{
    const char32_t c = char32_t(cp);
    return QString::fromUcs4(&c, 1).toUtf8();
}

} // namespace

Result apply(Fix fix, const QByteArray &utf8)
{
    Result r;
    r.text.reserve(utf8.size());
    const char *p = utf8.constData();
    const qint64 n = utf8.size();
    int prev = 0;
    for (qint64 i = 0; i < n;) {
        const auto [cp, l] = Bytes::decodeUtf8(p + i, n - i);
        const int next = i + l < n ? Bytes::decodeUtf8(p + i + l, n - i - l).first : 0;
        QByteArray out;
        bool changed = false;
        if (cp >= 0 && cp < 0x80) {
            // plain ASCII: unchanged
        } else if (cp < 0) {
            if (fix == Fix::InvalidReplace)
                out = QByteArray("\xEF\xBF\xBD"), changed = true;
            else if (fix == Fix::InvalidRemove)
                changed = true;
            else if (fix == Fix::InvalidAnsi)
                out = TextFile::decodeAs(QByteArray(1, p[i]), TextFile::Encoding::Ansi, TextFile::Eol::Lf).utf8, changed = true;
        } else {
            const bool mixed = CharInfo::isCyrillicOrGreekLookAlike(cp) && (latinLetter(prev) || latinLetter(next));
            const QString ascii = CharInfo::asciiFor(cp, mixed);
            const Bytes::Kind kind = Bytes::classify(cp, l);
            switch (fix) {
            case Fix::Spaces:
                if (ascii == QLatin1String(" "))
                    out = " ", changed = true;
                break;
            case Fix::Invisible:
                if (kind == Bytes::Kind::Invisible && cp != 0x2028 && cp != 0x2029)
                    changed = true;
                break;
            case Fix::LookAlikes:
                if (!ascii.isEmpty() && ascii != QLatin1String(" "))
                    out = ascii.toLatin1(), changed = true;
                break;
            default:
                break;
            }
        }
        if (changed) {
            r.text += out;
            ++r.count;
        } else {
            r.text.append(p + i, l);
        }
        prev = cp;
        i += l;
    }
    return r;
}

Result normalizeLineEndings(const QByteArray &utf8, TextFile::Eol eol)
{
    const QByteArray want = eol == TextFile::Eol::CrLf ? QByteArray("\r\n") : eol == TextFile::Eol::Cr ? QByteArray("\r") : QByteArray("\n");
    Result r;
    r.text.reserve(utf8.size());
    for (qint64 i = 0; i < utf8.size(); ++i) {
        const char c = utf8[i];
        if (c != '\r' && c != '\n') {
            r.text += c;
            continue;
        }
        QByteArray have(1, c);
        if (c == '\r' && i + 1 < utf8.size() && utf8[i + 1] == '\n')
            have = "\r\n", ++i;
        if (have != want)
            ++r.count;
        r.text += want;
    }
    return r;
}

QByteArray reinterpret(const QByteArray &utf8, TextFile::Encoding from, TextFile::Encoding to)
{
    return TextFile::decodeAs(TextFile::encode(utf8, from), to, TextFile::Eol::Lf).utf8;
}

namespace {

QByteArray docText(ScintillaEditBase *sci)
{
    return QByteArray(reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER)), int(sci->send(SCI_GETLENGTH)));
}

bool writable(EditorChild *e, QString *error)
{
    if (e->isReadOnly()) {
        if (error)
            *error = tr("%1 is write protected (File > Write Protect)").arg(e->displayName());
        return false;
    }
    return true;
}

// Replaces the selection (or the whole text) with a transformed version.
int transform(EditorChild *e, const std::function<Result(const QByteArray &)> &f, QString *error)
{
    if (!writable(e, error))
        return 0;
    ScintillaEditBase *sci = e->editor();
    const Sci_Position start = sci->send(SCI_GETSELECTIONSTART), end = sci->send(SCI_GETSELECTIONEND);
    const bool selection = end > start && sci->send(SCI_GETSELECTIONS) == 1;
    if (!selection) {
        const Result r = f(docText(sci));
        if (r.count > 0)
            Fade::replaceText(e->views(), r.text);
        return r.count;
    }
    const QByteArray text(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, uptr_t(start), end - start)),
                          int(end - start));
    const Result r = f(text);
    if (r.count > 0) {
        sci->send(SCI_BEGINUNDOACTION);
        sci->send(SCI_SETTARGETRANGE, uptr_t(start), end);
        sci->send(SCI_REPLACETARGET, uptr_t(r.text.size()), reinterpret_cast<sptr_t>(r.text.constData()));
        sci->send(SCI_ENDUNDOACTION);
        sci->send(SCI_SETSEL, uptr_t(start), start + r.text.size());
        Fade::range(sci, start, start + r.text.size());
    }
    return r.count;
}

} // namespace

int applyTo(EditorChild *e, Fix fix, QString *error)
{
    return transform(e, [fix](const QByteArray &t) { return apply(fix, t); }, error);
}

int normalizeLineEndings(EditorChild *e, QString *error)
{
    const TextFile::Eol eol = e->eol();
    return transform(e, [eol](const QByteArray &t) { return normalizeLineEndings(t, eol); }, error);
}

bool reinterpretAs(EditorChild *e, TextFile::Encoding to, QString *error)
{
    if (!writable(e, error))
        return false;
    const QByteArray now = docText(e->editor());
    const QByteArray again = reinterpret(now, e->encoding(), to);
    if (again != now)
        Fade::replaceText(e->views(), again);
    e->setEncoding(to);
    return true;
}

QString fixName(Fix fix)
{
    switch (fix) {
    case Fix::Spaces:
        return tr("unusual spaces");
    case Fix::Invisible:
        return tr("invisible characters");
    case Fix::LookAlikes:
        return tr("look-alikes");
    case Fix::InvalidReplace:
    case Fix::InvalidRemove:
    case Fix::InvalidAnsi:
        return tr("invalid bytes");
    }
    return {};
}

static const struct {
    Fix fix;
    const char *id;
} kIds[] = {{Fix::Spaces, "spaces"},
            {Fix::Invisible, "invisible"},
            {Fix::LookAlikes, "lookAlikes"},
            {Fix::InvalidReplace, "invalidReplace"},
            {Fix::InvalidRemove, "invalidRemove"},
            {Fix::InvalidAnsi, "invalidAnsi"}};

QString fixId(Fix fix)
{
    for (const auto &k : kIds)
        if (k.fix == fix)
            return QString::fromLatin1(k.id);
    return {};
}

bool fixFromId(const QString &id, Fix *fix)
{
    for (const auto &k : kIds) {
        if (id == QLatin1String(k.id)) {
            *fix = k.fix;
            return true;
        }
    }
    return false;
}

} // namespace EncodingFixes
