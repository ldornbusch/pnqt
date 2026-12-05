#pragma once

// Small helpers around toml++ for reading Qt types (schemes/, and the
// options pages that edit theme and scheme files).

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

inline QString errorText(const toml::parse_error &e)
{
    return QStringLiteral("line %1, column %2: %3")
        .arg(e.source().begin.line)
        .arg(e.source().begin.column)
        .arg(QString::fromUtf8(e.description().data(), int(e.description().size())));
}

} // namespace TomlUtil
