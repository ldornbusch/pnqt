#include "editor/Exporter.h"

#include <ScintillaEditBase.h>

#include <QColor>
#include <QList>
#include <QMap>
#include <QStringList>

namespace Exporter {

namespace {

struct Style {
    QString font;
    double size = 10;
    QColor fore, back;
    bool bold = false, italic = false, underline = false;
};

QColor fromBgr(sptr_t c)
{
    return QColor(int(c & 0xff), int((c >> 8) & 0xff), int((c >> 16) & 0xff));
}

Style styleOf(ScintillaEditBase *sci, int s)
{
    Style st;
    QByteArray font(256, '\0');
    const sptr_t n = sci->send(SCI_STYLEGETFONT, s, reinterpret_cast<sptr_t>(font.data()));
    font.truncate(int(qMax<sptr_t>(0, n)));
    st.font = QString::fromUtf8(font.constData());
    st.size = double(sci->send(SCI_STYLEGETSIZEFRACTIONAL, s)) / SC_FONT_SIZE_MULTIPLIER;
    st.fore = fromBgr(sci->send(SCI_STYLEGETFORE, s));
    st.back = fromBgr(sci->send(SCI_STYLEGETBACK, s));
    st.bold = sci->send(SCI_STYLEGETWEIGHT, s) >= SC_WEIGHT_BOLD;
    st.italic = sci->send(SCI_STYLEGETITALIC, s) != 0;
    st.underline = sci->send(SCI_STYLEGETUNDERLINE, s) != 0;
    return st;
}

// Runs of text with the same style.
struct Run {
    int style;
    QByteArray text;   // UTF-8
};

QList<Run> runs(ScintillaEditBase *sci, qint64 start, qint64 end)
{
    QList<Run> out;
    const sptr_t length = sci->send(SCI_GETLENGTH);
    end = qMin<qint64>(end, length);
    const char *text = reinterpret_cast<const char *>(sci->send(SCI_GETCHARACTERPOINTER));
    for (qint64 pos = start; pos < end;) {
        const int style = int(sci->send(SCI_GETSTYLEINDEXAT, pos));
        qint64 next = pos + 1;
        while (next < end && int(sci->send(SCI_GETSTYLEINDEXAT, next)) == style)
            ++next;
        out.append({style, QByteArray(text + pos, int(next - pos))});
        pos = next;
    }
    return out;
}

QString cssColor(const QColor &c)
{
    return c.name(QColor::HexRgb);
}

QString css(const Style &st, const Style &def)
{
    QStringList p;
    if (st.fore != def.fore)
        p << QStringLiteral("color: %1").arg(cssColor(st.fore));
    if (st.back != def.back)
        p << QStringLiteral("background: %1").arg(cssColor(st.back));
    if (st.bold != def.bold)
        p << QStringLiteral("font-weight: %1").arg(st.bold ? QStringLiteral("bold") : QStringLiteral("normal"));
    if (st.italic != def.italic)
        p << QStringLiteral("font-style: %1").arg(st.italic ? QStringLiteral("italic") : QStringLiteral("normal"));
    if (st.underline)
        p << QStringLiteral("text-decoration: underline");
    if (st.font != def.font && !st.font.isEmpty())
        p << QStringLiteral("font-family: \"%1\", monospace").arg(st.font);
    if (st.size != def.size)
        p << QStringLiteral("font-size: %1pt").arg(st.size);
    return p.join(QStringLiteral("; "));
}

QString defaultCss(const Style &def, int tabWidth)
{
    return QStringLiteral("color: %1; background: %2; font: %3%4%5pt \"%6\", monospace; tab-size: %7")
        .arg(cssColor(def.fore), cssColor(def.back), def.italic ? QStringLiteral("italic ") : QString(),
             def.bold ? QStringLiteral("bold ") : QString(), QString::number(def.size), def.font)
        .arg(tabWidth);
}

QString escape(const QByteArray &utf8)
{
    return QString::fromUtf8(utf8).toHtmlEscaped();
}

} // namespace

QString toHtml(ScintillaEditBase *sci, qint64 start, qint64 end, const QString &title)
{
    const Style def = styleOf(sci, STYLE_DEFAULT);
    const QList<Run> rs = runs(sci, start, end);
    QMap<int, QString> classes;   // style -> css
    for (const Run &r : rs)
        if (!classes.contains(r.style))
            classes.insert(r.style, css(styleOf(sci, r.style), def));
    QString html;
    html += QStringLiteral("<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>%1</title>\n<style>\n")
                .arg(title.toHtmlEscaped());
    html += QStringLiteral("body { background: %1; }\n").arg(cssColor(def.back));
    html += QStringLiteral("pre.code { %1; }\n").arg(defaultCss(def, int(sci->send(SCI_GETTABWIDTH))));
    for (auto it = classes.cbegin(); it != classes.cend(); ++it)
        if (!it.value().isEmpty())
            html += QStringLiteral(".s%1 { %2; }\n").arg(it.key()).arg(it.value());
    html += QStringLiteral("</style>\n</head>\n<body>\n<pre class=\"code\">");
    for (const Run &r : rs) {
        if (classes.value(r.style).isEmpty())
            html += escape(r.text);
        else
            html += QStringLiteral("<span class=\"s%1\">%2</span>").arg(r.style).arg(escape(r.text));
    }
    html += QStringLiteral("</pre>\n</body>\n</html>\n");
    return html;
}

QString toHtmlFragment(ScintillaEditBase *sci, qint64 start, qint64 end)
{
    const Style def = styleOf(sci, STYLE_DEFAULT);
    QMap<int, QString> cache;
    QString html = QStringLiteral("<pre style=\"%1\">").arg(defaultCss(def, int(sci->send(SCI_GETTABWIDTH))).toHtmlEscaped());
    for (const Run &r : runs(sci, start, end)) {
        if (!cache.contains(r.style))
            cache.insert(r.style, css(styleOf(sci, r.style), def));
        const QString &c = cache[r.style];
        html += c.isEmpty() ? escape(r.text) : QStringLiteral("<span style=\"%1\">%2</span>").arg(c.toHtmlEscaped(), escape(r.text));
    }
    html += QStringLiteral("</pre>");
    return html;
}

QByteArray toRtf(ScintillaEditBase *sci, qint64 start, qint64 end)
{
    const Style def = styleOf(sci, STYLE_DEFAULT);
    const QList<Run> rs = runs(sci, start, end);
    QStringList fonts{def.font};
    QList<QColor> colours{def.fore, def.back};
    QMap<int, Style> styles;
    for (const Run &r : rs) {
        if (styles.contains(r.style))
            continue;
        const Style st = styleOf(sci, r.style);
        styles.insert(r.style, st);
        if (!fonts.contains(st.font))
            fonts << st.font;
        for (const QColor &c : {st.fore, st.back})
            if (!colours.contains(c))
                colours << c;
    }
    auto esc = [](const QString &s) {
        QByteArray out;
        for (int i = 0; i < s.size(); ++i) {
            const QChar c = s[i];
            const ushort u = c.unicode();
            if (u == '\\' || u == '{' || u == '}') {
                out += '\\';
                out += char(u);
            } else if (u == '\t') {
                out += "\\tab ";
            } else if (u == '\n') {
                out += "\\par\n";
            } else if (u == '\r') {
                if (i + 1 < s.size() && s[i + 1] == QLatin1Char('\n'))
                    continue;
                out += "\\par\n";
            } else if (u < 0x80) {
                out += char(u);
            } else {
                out += "\\u" + QByteArray::number(qint16(u)) + '?';   // surrogates come as two \u
            }
        }
        return out;
    };
    QByteArray rtf = "{\\rtf1\\ansi\\ansicpg1252\\deff0\\uc1";
    // Tab stops: tab width in characters of the default font (about 0.6 em).
    const int tabTwips = qMax(1, int(sci->send(SCI_GETTABWIDTH) * def.size * 0.6 * 20));
    rtf += "\\deftab" + QByteArray::number(tabTwips) + "\n{\\fonttbl";
    for (int i = 0; i < fonts.size(); ++i)
        rtf += "{\\f" + QByteArray::number(i) + "\\fmodern " + esc(fonts[i]) + ";}";
    rtf += "}\n{\\colortbl;";
    for (const QColor &c : colours)
        rtf += "\\red" + QByteArray::number(c.red()) + "\\green" + QByteArray::number(c.green()) + "\\blue"
               + QByteArray::number(c.blue()) + ";";
    rtf += "}\n";
    const QByteArray defFs = QByteArray::number(qRound(def.size * 2));
    rtf += "\\f0\\fs" + defFs + "\\cf1 ";
    for (const Run &r : rs) {
        const Style &st = styles[r.style];
        QByteArray fmt = "{\\f" + QByteArray::number(fonts.indexOf(st.font)) + "\\fs" + QByteArray::number(qRound(st.size * 2))
                         + "\\cf" + QByteArray::number(colours.indexOf(st.fore) + 1);
        if (st.back != def.back) {
            const QByteArray b = QByteArray::number(colours.indexOf(st.back) + 1);
            fmt += "\\cb" + b + "\\chcbpat" + b;   // \chcbpat for Word
        }
        if (st.bold)
            fmt += "\\b";
        if (st.italic)
            fmt += "\\i";
        if (st.underline)
            fmt += "\\ul";
        rtf += fmt + ' ' + esc(QString::fromUtf8(r.text)) + '}';
    }
    rtf += "}\n";
    return rtf;
}

} // namespace Exporter
