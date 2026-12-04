#include "features/Regex.h"

#include <QCoreApplication>

namespace Regex {

QString translate(const QString &pattern)
{
    QString out;
    out.reserve(pattern.size() + 16);
    bool inClass = false;
    for (int i = 0; i < pattern.size(); ++i) {
        const QChar c = pattern.at(i);
        if (c == QLatin1Char('\\') && i + 1 < pattern.size()) {
            const QChar n = pattern.at(i + 1);
            if (!inClass && n == QLatin1Char('<'))
                out += QLatin1String("\\b(?=\\w)");
            else if (!inClass && n == QLatin1Char('>'))
                out += QLatin1String("\\b(?<=\\w)");
            else {
                out += c;
                out += n;
            }
            ++i;
            continue;
        }
        if (c == QLatin1Char('[') && !inClass)
            inClass = true;
        else if (c == QLatin1Char(']') && inClass)
            inClass = false;
        out += c;
    }
    return out;
}

QRegularExpression compile(const QString &pattern, bool matchCase, bool wholeWord)
{
    QString p = translate(pattern);
    if (wholeWord)
        p = QStringLiteral("\\b(?:%1)\\b").arg(p);
    QRegularExpression::PatternOptions opt = QRegularExpression::UseUnicodePropertiesOption
                                             | QRegularExpression::MultilineOption;
    if (!matchCase)
        opt |= QRegularExpression::CaseInsensitiveOption;
    QRegularExpression re(p, opt);
    re.optimize();
    return re;
}

QString expand(const QRegularExpressionMatch &m, const QString &t, const QString &cr)
{
    enum class Case { None, Upper, Lower } mode = Case::None;
    enum class One { None, Upper, Lower } one = One::None;
    QString out;
    auto put = [&](const QString &s) {
        for (QChar ch : s) {
            if (one == One::Upper)
                ch = ch.toUpper();
            else if (one == One::Lower)
                ch = ch.toLower();
            else if (mode == Case::Upper)
                ch = ch.toUpper();
            else if (mode == Case::Lower)
                ch = ch.toLower();
            one = One::None;
            out += ch;
        }
    };
    for (int i = 0; i < t.size(); ++i) {
        const QChar c = t.at(i);
        const QChar next = i + 1 < t.size() ? t.at(i + 1) : QChar();
        if ((c == QLatin1Char('\\') || c == QLatin1Char('$')) && next.isDigit()) {
            put(m.captured(next.digitValue()));
            ++i;
        } else if (c == QLatin1Char('$') && next == QLatin1Char('{')) {
            const int close = int(t.indexOf(QLatin1Char('}'), i + 2));
            if (close < 0) {
                put(QString(c));
                continue;
            }
            const QString name = t.mid(i + 2, close - i - 2);
            bool numeric = false;
            const int n = name.toInt(&numeric);
            put(numeric ? m.captured(n) : m.captured(name));
            i = close;
        } else if (c == QLatin1Char('$') && next == QLatin1Char('&')) {
            put(m.captured(0));
            ++i;
        } else if (c == QLatin1Char('$') && next == QLatin1Char('$')) {
            put(QStringLiteral("$"));
            ++i;
        } else if (c == QLatin1Char('\\') && !next.isNull()) {
            ++i;
            switch (next.unicode()) {
            case 'n': put(QStringLiteral("\n")); break;
            case 'r': put(cr); break;
            case 't': put(QStringLiteral("\t")); break;
            case 'x': {   // \xHH or \x{HHHH}: the character with that code
                const bool braced = i + 1 < t.size() && t.at(i + 1) == QLatin1Char('{');
                const int close = braced ? int(t.indexOf(QLatin1Char('}'), i + 2)) : -1;
                const QString hex = braced ? (close > 0 ? t.mid(i + 2, close - i - 2) : QString()) : t.mid(i + 1, 2);
                bool ok = false;
                const uint code = hex.toUInt(&ok, 16);
                if (ok && (braced || hex.size() == 2) && code <= 0x10FFFF) {
                    put(QString::fromUcs4(reinterpret_cast<const char32_t *>(&code), 1));
                    i = braced ? close : i + 2;
                } else {
                    put(QStringLiteral("x"));
                }
                break;
            }
            case 'U': mode = Case::Upper; break;
            case 'L': mode = Case::Lower; break;
            case 'E': mode = Case::None; break;
            case 'u': one = One::Upper; break;
            case 'l': one = One::Lower; break;
            default: put(QString(next));   // \\ and anything else: the character itself
            }
        } else {
            put(QString(c));
        }
    }
    return out;
}

QString errorText(const QRegularExpression &re)
{
    if (re.isValid())
        return {};
    return QCoreApplication::translate("Regex", "%1 at position %2")
        .arg(re.errorString())
        .arg(re.patternErrorOffset());
}

} // namespace Regex
