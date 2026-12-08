#include "editor/TextFile.h"

#include "prefs/Registry.h"

#include <QSaveFile>
#include <QTextCodec>

#include <memory>

namespace TextFile {

namespace {

const QByteArray kBomUtf8("\xEF\xBB\xBF", 3);
const QByteArray kBomUtf16LE("\xFF\xFE", 2);
const QByteArray kBomUtf16BE("\xFE\xFF", 2);

QTextCodec *ansiCodec()
{
    // Options > Defaults > Multi-Byte Character Support.
    const QString mb = Prefs::text(QStringLiteral("editor.ansiCharset"));
    if (!mb.isEmpty() && mb != QLatin1String("default"))
        if (QTextCodec *codec = QTextCodec::codecForName(mb.toLatin1()))
            return codec;
#ifdef Q_OS_WIN
    return QTextCodec::codecForLocale();
#else
    // "ANSI" files on Linux are almost always Windows files.
    static QTextCodec *codec = QTextCodec::codecForName("windows-1252");
    return codec ? codec : QTextCodec::codecForName("ISO-8859-1");
#endif
}

} // namespace

// Strict UTF-8 check (RFC 3629): no overlong forms, no surrogates, nothing
// above U+10FFFF, no sequence cut off at the end of the file.
// QStringDecoder doesn't report a truncated final sequence, so it can't be used.
bool isValidUtf8(const QByteArray &raw)
{
    const auto *p = reinterpret_cast<const unsigned char *>(raw.constData());
    const auto *end = p + raw.size();
    while (p < end) {
        const unsigned char c = *p;
        if (c < 0x80) {
            ++p;
            continue;
        }
        int len;
        unsigned char lo = 0x80, hi = 0xBF;   // allowed range of the 2nd byte
        if (c >= 0xC2 && c <= 0xDF) {
            len = 2;
        } else if (c >= 0xE0 && c <= 0xEF) {
            len = 3;
            if (c == 0xE0) lo = 0xA0;          // overlong
            if (c == 0xED) hi = 0x9F;          // surrogates
        } else if (c >= 0xF0 && c <= 0xF4) {
            len = 4;
            if (c == 0xF0) lo = 0x90;          // overlong
            if (c == 0xF4) hi = 0x8F;          // > U+10FFFF
        } else {
            return false;
        }
        if (end - p < len || p[1] < lo || p[1] > hi)
            return false;
        for (int i = 2; i < len; ++i)
            if ((p[i] & 0xC0) != 0x80)
                return false;
        p += len;
    }
    return true;
}

namespace {

void appendUtf8(QByteArray &out, char32_t cp)
{
    if (cp < 0x80) {
        out += char(cp);
    } else if (cp < 0x800) {
        out += char(0xC0 | (cp >> 6));
        out += char(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        // A lone surrogate comes out as the three bytes it would have
        // (ED A0..BF xx): not valid UTF-8, so the editor shows them as bytes,
        // and toUtf16 writes the code unit back.
        out += char(0xE0 | (cp >> 12));
        out += char(0x80 | ((cp >> 6) & 0x3F));
        out += char(0x80 | (cp & 0x3F));
    } else {
        out += char(0xF0 | (cp >> 18));
        out += char(0x80 | ((cp >> 12) & 0x3F));
        out += char(0x80 | ((cp >> 6) & 0x3F));
        out += char(0x80 | (cp & 0x3F));
    }
}

// UTF-16 to UTF-8, keeping what is not valid UTF-16: unpaired surrogates
// (see appendUtf8). Returns how many bytes were used: with `more` (a stream)
// a cut-off code unit or a high surrogate at the end is left for the next
// piece; without, a single last byte is left (it cannot be shown as text).
qsizetype utf16ToUtf8(const QByteArray &raw, bool le, bool more, QByteArray &out)
{
    const auto *p = reinterpret_cast<const uchar *>(raw.constData());
    const qsizetype n = raw.size() & ~qsizetype(1);
    auto unit = [p, le](qsizetype i) -> char32_t { return le ? p[i] | p[i + 1] << 8 : p[i] << 8 | p[i + 1]; };
    out.reserve(out.size() + n * 3 / 2);
    qsizetype i = 0;
    while (i < n) {
        const char32_t u = unit(i);
        if (u >= 0xD800 && u <= 0xDBFF) {
            if (i + 2 >= n && more)
                break;   // the low surrogate may come with the next piece
            if (i + 2 < n) {
                const char32_t v = unit(i + 2);
                if (v >= 0xDC00 && v <= 0xDFFF) {
                    appendUtf8(out, 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00));
                    i += 4;
                    continue;
                }
            }
        }
        appendUtf8(out, u);
        i += 2;
    }
    return i;
}

QByteArray fromUtf16(const QByteArray &raw, bool le, int *oddByte)
{
    QByteArray out;
    const qsizetype used = utf16ToUtf8(raw, le, false, out);
    if (oddByte)
        *oddByte = used < raw.size() ? uchar(raw.at(used)) : -1;
    return out;
}

// UTF-8 document text to UTF-16. The three bytes of a kept lone surrogate
// become that code unit again; any other byte that is not valid UTF-8
// becomes U+FFFD (as Qt does; the Byte View counts on one per byte).
QByteArray toUtf16(const QByteArray &utf8, bool le)
{
    QByteArray out;
    out.reserve(utf8.size() * 2);
    auto put = [&out, le](char32_t u) {
        const char a = char(u & 0xFF), b = char(u >> 8);
        out += le ? a : b;
        out += le ? b : a;
    };
    const auto *p = reinterpret_cast<const uchar *>(utf8.constData());
    const qsizetype n = utf8.size();
    for (qsizetype i = 0; i < n;) {
        const uchar c = p[i];
        int len = 0;
        char32_t cp = 0, min = 0;
        if (c < 0x80)
            len = 1, cp = c;
        else if (c >= 0xC2 && c <= 0xDF)
            len = 2, cp = c & 0x1F, min = 0x80;
        else if (c >= 0xE0 && c <= 0xEF)
            len = 3, cp = c & 0x0F, min = 0x800;
        else if (c >= 0xF0 && c <= 0xF4)
            len = 4, cp = c & 0x07, min = 0x10000;
        bool ok = len > 0 && n - i >= len;
        for (int k = 1; ok && k < len; ++k) {
            ok = (p[i + k] & 0xC0) == 0x80;
            cp = cp << 6 | (p[i + k] & 0x3F);
        }
        if (!ok || cp < min || cp > 0x10FFFF) {
            put(0xFFFD);
            ++i;
            continue;
        }
        if (cp >= 0x10000) {
            put(0xD800 + ((cp - 0x10000) >> 10));
            put(0xDC00 + ((cp - 0x10000) & 0x3FF));
        } else {
            put(cp);   // lone surrogates included
        }
        i += len;
    }
    return out;
}

} // namespace

struct StreamDecoder::Private {
    Encoding encoding;
    bool start = true;
    QByteArray carry;                          // an unfinished character
    std::unique_ptr<QTextDecoder> ansi;
};

StreamDecoder::StreamDecoder(Encoding encoding)
    : d(new Private)
{
    d->encoding = encoding;
    reset();
}

StreamDecoder::~StreamDecoder() { delete d; }

void StreamDecoder::reset()
{
    d->start = true;
    d->carry.clear();
    d->ansi.reset();
    if (d->encoding == Encoding::Ansi)
        d->ansi.reset(ansiCodec()->makeDecoder());
}

QByteArray StreamDecoder::decode(const QByteArray &chunk)
{
    QByteArray in = chunk;
    if (d->start && !in.isEmpty()) {
        // A byte order mark only counts at the start of the file; wait for
        // enough bytes to tell.
        const QByteArray bom = d->encoding == Encoding::Utf16LE   ? kBomUtf16LE
                               : d->encoding == Encoding::Utf16BE ? kBomUtf16BE
                               : d->encoding == Encoding::Ansi    ? QByteArray()
                                                                  : kBomUtf8;
        in = d->carry + in;
        d->carry.clear();
        if (!bom.isEmpty() && in.size() < bom.size() && bom.startsWith(in)) {
            d->carry = in;
            return {};
        }
        if (!bom.isEmpty() && in.startsWith(bom))
            in.remove(0, bom.size());
        d->start = false;
    }
    if (d->encoding == Encoding::Utf16LE || d->encoding == Encoding::Utf16BE) {
        in.prepend(d->carry);
        QByteArray out;
        const qsizetype used = utf16ToUtf8(in, d->encoding == Encoding::Utf16LE, true, out);
        d->carry = in.mid(used);
        return out;
    }
    if (d->ansi)
        return d->ansi->toUnicode(in).toUtf8();
    // UTF-8: hold back a character that is cut off at the end.
    in.prepend(d->carry);
    d->carry.clear();
    qsizetype i = in.size() - 1;
    int back = 0;
    while (i >= 0 && back < 3 && (static_cast<unsigned char>(in.at(i)) & 0xC0) == 0x80) {
        --i;
        ++back;
    }
    if (i >= 0) {
        const unsigned char lead = static_cast<unsigned char>(in.at(i));
        const int need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
        if (need > 1 && in.size() - i < need) {
            d->carry = in.mid(i);
            in.truncate(i);
        }
    }
    return in;
}

bool looksBinary(const QByteArray &raw)
{
    const qsizetype n = std::min<qsizetype>(raw.size(), 64 * 1024);
    qsizetype control = 0;
    for (qsizetype i = 0; i < n; ++i) {
        const uchar c = uchar(raw[i]);
        if (c == 0)
            return true;
        if (c < 0x20 && c != '\t' && c != '\n' && c != '\r' && c != '\f' && c != 0x1b)
            ++control;
    }
    return n > 0 && control * 10 > n;
}

Decoded decode(const QByteArray &raw, Eol defaultEol)
{
    Decoded d;
    if (raw.startsWith(kBomUtf8)) {
        d.encoding = Encoding::Utf8Bom;
        d.utf8 = raw.mid(3);
    } else if (raw.startsWith(kBomUtf16LE)) {
        d.encoding = Encoding::Utf16LE;
        d.utf8 = fromUtf16(raw.mid(2), true, &d.oddByte);
    } else if (raw.startsWith(kBomUtf16BE)) {
        d.encoding = Encoding::Utf16BE;
        d.utf8 = fromUtf16(raw.mid(2), false, &d.oddByte);
    } else if (looksBinary(raw)) {
        d.encoding = Encoding::Utf8;
        d.utf8 = raw;
        d.binary = true;
    } else if (isValidUtf8(raw)) {
        d.encoding = Encoding::Utf8;
        d.utf8 = raw;
    } else {
        d.encoding = Encoding::Ansi;
        d.utf8 = ansiCodec()->toUnicode(raw).toUtf8();
    }
    d.eol = detectEol(d.utf8, defaultEol);
    return d;
}

Decoded decodeAs(const QByteArray &raw, Encoding encoding, Eol defaultEol)
{
    Decoded d;
    d.encoding = encoding;
    switch (encoding) {
    case Encoding::Utf8:
    case Encoding::Utf8Bom: {
        // Invalid bytes stay as they are: the editor shows them (xFF), the
        // Byte View marks them, Tools > Fix Characters repairs them, and
        // saving writes them back unchanged.
        d.utf8 = raw.startsWith(kBomUtf8) ? raw.mid(3) : raw;
        break;
    }
    case Encoding::Utf16LE:
        d.utf8 = fromUtf16(raw.startsWith(kBomUtf16LE) ? raw.mid(2) : raw, true, &d.oddByte);
        break;
    case Encoding::Utf16BE:
        d.utf8 = fromUtf16(raw.startsWith(kBomUtf16BE) ? raw.mid(2) : raw, false, &d.oddByte);
        break;
    case Encoding::Ansi:
        d.utf8 = ansiCodec()->toUnicode(raw).toUtf8();
        break;
    }
    d.eol = detectEol(d.utf8, defaultEol);
    return d;
}

QByteArray encode(const QByteArray &utf8, Encoding encoding)
{
    switch (encoding) {
    case Encoding::Utf8:
        return utf8;
    case Encoding::Utf8Bom:
        return kBomUtf8 + utf8;
    case Encoding::Utf16LE:
    case Encoding::Utf16BE: {
        const bool le = encoding == Encoding::Utf16LE;
        return (le ? kBomUtf16LE : kBomUtf16BE) + toUtf16(utf8, le);
    }
    case Encoding::Ansi:
        return ansiCodec()->fromUnicode(QString::fromUtf8(utf8));
    }
    return utf8;
}

bool writeAtomic(const QString &path, const QByteArray &bytes, QString *error)
{
    QSaveFile f(path);
    // Where no file can be created next to it (a writable file in a folder
    // that is not), the file is written in place.
    f.setDirectWriteFallback(true);
    if (f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit())
        return true;
    if (error)
        *error = f.errorString();
    return false;
}

bool canEncode(const QByteArray &utf8, Encoding encoding)
{
    if (encoding != Encoding::Ansi)
        return true;
    // By round trip: the codec's own canEncode() says yes to everything
    // for the system code page on Windows.
    QTextCodec *codec = ansiCodec();
    const QString text = QString::fromUtf8(utf8);
    return codec->toUnicode(codec->fromUnicode(text)) == text;
}

Eol detectEol(const QByteArray &text, Eol defaultEol)
{
    const int n = text.size();
    for (int i = 0; i < n; ++i) {
        if (text[i] == '\n')
            return Eol::Lf;
        if (text[i] == '\r')
            return (i + 1 < n && text[i + 1] == '\n') ? Eol::CrLf : Eol::Cr;
    }
    return defaultEol;
}

Eol platformEol()
{
#ifdef Q_OS_WIN
    return Eol::CrLf;
#else
    return Eol::Lf;
#endif
}

QString encodingName(Encoding encoding)
{
    switch (encoding) {
    case Encoding::Ansi:    return QStringLiteral("ANSI");
    case Encoding::Utf8Bom: return QStringLiteral("UTF-8 with BOM");
    case Encoding::Utf16BE: return QStringLiteral("UTF-16 BE");
    case Encoding::Utf16LE: return QStringLiteral("UTF-16 LE");
    case Encoding::Utf8:    return QStringLiteral("UTF-8");
    }
    return {};
}

QString eolName(Eol eol)
{
    switch (eol) {
    case Eol::CrLf: return QStringLiteral("CR+LF");
    case Eol::Lf:   return QStringLiteral("LF");
    case Eol::Cr:   return QStringLiteral("CR");
    }
    return {};
}

Eol eolFromName(const QString &name)
{
    if (name == QLatin1String("crlf"))
        return Eol::CrLf;
    if (name == QLatin1String("lf"))
        return Eol::Lf;
    if (name == QLatin1String("cr"))
        return Eol::Cr;
    return platformEol();
}

Encoding encodingFromName(const QString &name)
{
    if (name == QLatin1String("utf8bom"))
        return Encoding::Utf8Bom;
    if (name == QLatin1String("utf16le"))
        return Encoding::Utf16LE;
    if (name == QLatin1String("utf16be"))
        return Encoding::Utf16BE;
    if (name == QLatin1String("ansi"))
        return Encoding::Ansi;
    return Encoding::Utf8;
}

QList<QPair<QString, QString>> multiByteCodePages()
{
    static const QList<QPair<QString, QString>> all{
        {QStringLiteral("Shift-JIS (Japanese)"), QStringLiteral("Shift_JIS")},
        {QStringLiteral("GBK (Simplified Chinese)"), QStringLiteral("GBK")},
        {QStringLiteral("Unified Hangul (Korean)"), QStringLiteral("windows-949")},
        {QStringLiteral("Big5 (Traditional Chinese)"), QStringLiteral("Big5")},
        {QStringLiteral("Johab (Korean)"), QStringLiteral("Johab")}};
    QList<QPair<QString, QString>> out;
    for (const auto &p : all)
        if (QTextCodec::codecForName(p.second.toLatin1()))
            out.append(p);
    return out;
}

} // namespace TextFile
