#include "schemes/Scheme.h"

#include "schemes/TomlUtil.h"

bool Scheme::parse(const QByteArray &toml, const QString &fallbackName, Scheme *out,
                   QString *error)
{
    toml::parse_result result = toml::parse(std::string_view(toml.constData(), toml.size()));
    if (!result) {
        if (error)
            *error = TomlUtil::errorText(result.error());
        return false;
    }
    const toml::table &root = result.table();
    const toml::node_view<const toml::node> head = root["scheme"];

    Scheme s;
    s.name = TomlUtil::str(head["name"], fallbackName);
    s.title = TomlUtil::str(head["title"], s.name);
    s.lexer = TomlUtil::str(head["lexer"], QStringLiteral("null"));
    for (const QString &e : TomlUtil::strList(head["extensions"]))
        s.extensions << e.toLower();
    for (const QString &f : TomlUtil::strList(head["filenames"]))
        s.filenames << f.toLower();
    // wordchars: literal characters, "a-z" style ranges expanded.
    const QString wc = TomlUtil::str(head["wordchars"]);
    for (int i = 0; i < wc.size(); ++i) {
        if (i + 2 < wc.size() && wc[i + 1] == QLatin1Char('-') && wc[i].unicode() < wc[i + 2].unicode()) {
            // An int: a char16_t would never get past U+FFFF.
            for (int c = wc[i].unicode(); c <= wc[i + 2].unicode(); ++c)
                s.wordChars += QChar(char16_t(c));
            i += 2;
        } else {
            s.wordChars += wc[i];
        }
    }

    if (auto b = head["use_tabs"].value<bool>())
        s.useTabs = *b;
    s.tabWidth = int(head["tab_width"].value_or(int64_t(0)));

    const auto comments = root["comments"];
    s.lineComment = TomlUtil::str(comments["line"]);
    const QStringList block = TomlUtil::strList(comments["block"]);
    if (block.size() == 2) {
        s.blockCommentStart = block[0];
        s.blockCommentEnd = block[1];
    }

    if (const toml::table *kw = root["keywords"].as_table()) {
        for (const auto &[key, value] : *kw) {
            bool ok = false;
            const int set = QString::fromUtf8(key.str().data(), int(key.str().size())).toInt(&ok);
            const auto words = value.value<std::string>();
            if (!ok || set < 0 || set > 8 || !words) {
                if (error)
                    *error = QStringLiteral("[keywords] needs set number 0..8 = \"words\"");
                return false;
            }
            while (s.keywords.size() <= set)
                s.keywords << QString();
            s.keywords[set] = QString::fromStdString(*words);
        }
    }

    if (const toml::table *props = root["properties"].as_table()) {
        for (const auto &[key, value] : *props)
            s.properties[QString::fromUtf8(key.str().data(), int(key.str().size()))] =
                TomlUtil::scalarToString(value);
    }

    if (const toml::table *styles = root["styles"].as_table()) {
        for (const auto &[key, value] : *styles) {
            bool ok = false;
            const QString k = QString::fromUtf8(key.str().data(), int(key.str().size()));
            const int style = k.toInt(&ok);
            const auto role = value.value<std::string>();
            if (!ok || style < 0 || style > 255 || !role) {
                if (error)
                    *error = QStringLiteral("[styles] needs style number = \"role\", got %1").arg(k);
                return false;
            }
            s.styles.insert(style, QString::fromStdString(*role));
        }
    }

    if (const toml::table *colours = root["colours"].as_table()) {
        for (int mode = 0; mode < 2; ++mode) {
            const toml::table *t = (*colours)[mode ? "night" : "light"].as_table();
            if (!t)
                continue;
            for (const auto &[key, value] : *t) {
                bool ok = false;
                const int style = QString::fromUtf8(key.str().data(), int(key.str().size())).toInt(&ok);
                const toml::table *def = value.as_table();
                if (!ok || style < 0 || style > 255 || !def) {
                    if (error)
                        *error = QStringLiteral("[colours.%1] needs style number = { fg = ..., ... }")
                                     .arg(QLatin1String(mode ? "night" : "light"));
                    return false;
                }
                RoleStyle rs;
                for (const char *field : {"fg", "bg"})
                    if (auto c = (*def)[field].value<std::string>()) {
                        const QColor colour(QString::fromStdString(*c));
                        if (colour.isValid())
                            (qstrcmp(field, "fg") == 0 ? rs.fg : rs.bg) = colour;
                    }
                if (auto b = (*def)["bold"].value<bool>()) rs.bold = *b;
                if (auto b = (*def)["italic"].value<bool>()) rs.italic = *b;
                if (auto b = (*def)["underline"].value<bool>()) rs.underline = *b;
                if (auto b = (*def)["eol_filled"].value<bool>()) rs.eolFilled = *b;
                s.colours[mode].insert(style, rs);
            }
        }
    }

    *out = std::move(s);
    return true;
}

QString roleFromLexerTags(const QString &tags)
{
    const QStringList t = tags.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    auto has = [&t](const char *w) { return t.contains(QLatin1String(w)); };

    if (t.isEmpty())
        return QStringLiteral("default");
    if (has("error"))
        return QStringLiteral("error");
    if (has("comment"))
        return has("documentation") ? QStringLiteral("comment.doc") : QStringLiteral("comment");
    if (has("literal")) {
        if (has("numeric"))
            return QStringLiteral("number");
        if (has("regex"))
            return QStringLiteral("regex");
        if (has("escapesequence"))
            return QStringLiteral("string.escape");
        if (has("string"))
            return QStringLiteral("string");
        return QStringLiteral("constant");
    }
    if (has("keyword"))
        return QStringLiteral("keyword");
    if (has("preprocessor") || has("macro"))
        return QStringLiteral("preprocessor");
    if (has("operator"))
        return QStringLiteral("operator");
    if (has("tag"))
        return QStringLiteral("tag");
    if (has("attribute") || has("annotation"))
        return QStringLiteral("attribute");
    if (has("label"))
        return QStringLiteral("label");
    if (has("identifier"))
        return QStringLiteral("identifier");
    if (has("data"))
        return QStringLiteral("comment.doc");
    return QStringLiteral("default");
}
