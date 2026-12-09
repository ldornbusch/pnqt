#pragma once

// Small helpers around toml++ for reading Qt types (schemes/, and the
// options pages that edit theme and scheme files).

#include "schemes/Theme.h"

#include <QColor>
#include <QFile>
#include <QString>
#include <QStringList>

#include <toml.hpp>

namespace TomlUtil {

// Reads and parses a TOML file; false if it cannot be read or is not TOML.
inline bool readFile(const QString &path, toml::table *out)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = f.readAll();
    toml::parse_result r = toml::parse(std::string_view(data.constData(), size_t(data.size())));
    if (!r)
        return false;
    *out = std::move(r).table();
    return true;
}

template <typename View>
inline QString str(const View &v, const QString &fallback = QString())
{
    if (auto s = v.template value<std::string>())
        return QString::fromStdString(*s);
    return fallback;
}

// Accepts a single string or an array of strings.
template <typename View>
inline QStringList strList(const View &v)
{
    QStringList out;
    if (const toml::array *arr = v.as_array()) {
        for (const toml::node &el : *arr)
            if (auto s = el.value<std::string>())
                out << QString::fromStdString(*s);
    } else if (auto s = v.template value<std::string>()) {
        out << QString::fromStdString(*s);
    }
    return out;
}

inline QString scalarToString(const toml::node &n)
{
    if (auto s = n.value<std::string>())
        return QString::fromStdString(*s);
    if (auto b = n.value<bool>())
        return *b ? QStringLiteral("1") : QStringLiteral("0");
    if (auto i = n.value<int64_t>())
        return QString::number(*i);
    if (auto d = n.value<double>())
        return QString::number(*d);
    return {};
}

// A colour string ("#rrggbb", "red", ...); false if missing or not a colour.
inline bool color(const toml::node &n, QColor *out)
{
    auto s = n.value<std::string>();
    if (!s)
        return false;
    const QColor c(QString::fromStdString(*s));
    if (!c.isValid())
        return false;
    *out = c;
    return true;
}

// One style table { fg, bg, bold, italic, underline, eol_filled, font,
// size }: theme [roles] and the scheme's own [colours.light|night]. A colour
// that is not one is an error (`*badField` names it); fields not given stay
// unset and are inherited.
inline bool roleStyle(const toml::table &def, RoleStyle *out, QString *badField)
{
    RoleStyle rs;
    for (const char *field : {"fg", "bg"})
        if (const toml::node *n = def.get(field)) {
            QColor c;
            if (!color(*n, &c)) {
                *badField = QLatin1String(field);
                return false;
            }
            (field[0] == 'f' ? rs.fg : rs.bg) = c;
        }
    if (auto b = def["bold"].value<bool>()) rs.bold = *b;
    if (auto b = def["italic"].value<bool>()) rs.italic = *b;
    if (auto b = def["underline"].value<bool>()) rs.underline = *b;
    if (auto b = def["eol_filled"].value<bool>()) rs.eolFilled = *b;
    if (auto f = def["font"].value<std::string>(); f && !f->empty()) rs.font = QString::fromStdString(*f);
    if (auto z = def["size"].value<double>(); z && *z > 0) rs.size = *z;
    *out = rs;
    return true;
}

inline QString errorText(const toml::parse_error &e)
{
    return QStringLiteral("line %1, column %2: %3")
        .arg(e.source().begin.line)
        .arg(e.source().begin.column)
        .arg(QString::fromUtf8(e.description().data(), int(e.description().size())));
}

} // namespace TomlUtil
