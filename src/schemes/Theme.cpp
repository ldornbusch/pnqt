#include "schemes/Theme.h"

#include "schemes/TomlUtil.h"

#include <QFontDatabase>

void RoleStyle::inheritFrom(const RoleStyle &p)
{
    if (!fg) fg = p.fg;
    if (!bg) bg = p.bg;
    if (!bold) bold = p.bold;
    if (!italic) italic = p.italic;
    if (!underline) underline = p.underline;
    if (!eolFilled) eolFilled = p.eolFilled;
    if (!font) font = p.font;
    if (!size) size = p.size;
}

RoleStyle Theme::resolve(const QString &role) const
{
    RoleStyle out;
    QString r = role;
    while (!r.isEmpty()) {
        if (auto it = roles.constFind(r); it != roles.constEnd())
            out.inheritFrom(*it);
        const int dot = r.lastIndexOf(QLatin1Char('.'));
        r = dot < 0 ? QString() : r.left(dot);
    }
    if (role != QLatin1String("default"))
        out.inheritFrom(roles.value(QStringLiteral("default")));

    RoleStyle base;
    base.fg = dark ? QColor(0xd4, 0xd4, 0xd4) : QColor(Qt::black);
    base.bg = dark ? QColor(0x1e, 0x1e, 0x1e) : QColor(Qt::white);
    base.bold = base.italic = base.underline = base.eolFilled = false;
    out.inheritFrom(base);
    return out;
}

QColor Theme::editorColor(const char *key, const QColor &fallback) const
{
    return editor.value(QLatin1String(key), fallback);
}

namespace {

bool parseColor(const toml::node &n, QColor *out)
{
    auto s = n.value<std::string>();
    if (!s)
        return false;
    QColor c(QString::fromStdString(*s));
    if (!c.isValid())
        return false;
    *out = c;
    return true;
}

struct PaletteKey {
    const char *key;
    QPalette::ColorGroup group;
    QPalette::ColorRole role;
};

const PaletteKey kPaletteKeys[] = {
    {"window", QPalette::All, QPalette::Window},
    {"window_text", QPalette::All, QPalette::WindowText},
    {"base", QPalette::All, QPalette::Base},
    {"alternate_base", QPalette::All, QPalette::AlternateBase},
    {"text", QPalette::All, QPalette::Text},
    {"button", QPalette::All, QPalette::Button},
    {"button_text", QPalette::All, QPalette::ButtonText},
    {"bright_text", QPalette::All, QPalette::BrightText},
    {"highlight", QPalette::All, QPalette::Highlight},
    {"highlighted_text", QPalette::All, QPalette::HighlightedText},
    {"tooltip_base", QPalette::All, QPalette::ToolTipBase},
    {"tooltip_text", QPalette::All, QPalette::ToolTipText},
    {"link", QPalette::All, QPalette::Link},
    {"placeholder_text", QPalette::All, QPalette::PlaceholderText},
    {"light", QPalette::All, QPalette::Light},
    {"midlight", QPalette::All, QPalette::Midlight},
    {"mid", QPalette::All, QPalette::Mid},
    {"dark", QPalette::All, QPalette::Dark},
    {"shadow", QPalette::All, QPalette::Shadow},
    {"disabled_text", QPalette::Disabled, QPalette::Text},
    {"disabled_window_text", QPalette::Disabled, QPalette::WindowText},
    {"disabled_button_text", QPalette::Disabled, QPalette::ButtonText},
};

} // namespace

bool Theme::parse(const QByteArray &toml, const QString &fallbackName, Theme *out,
                  QString *error)
{
    auto fail = [error](const QString &msg) {
        if (error)
            *error = msg;
        return false;
    };

    toml::parse_result result = toml::parse(std::string_view(toml.constData(), toml.size()));
    if (!result)
        return fail(TomlUtil::errorText(result.error()));
    const toml::table &root = result.table();

    Theme t;
    t.name = TomlUtil::str(root["theme"]["name"], fallbackName);
    t.title = TomlUtil::str(root["theme"]["title"], t.name);
    t.dark = root["theme"]["dark"].value_or(false);
    t.fontFamily = TomlUtil::str(root["font"]["family"]);
    if (t.fontFamily.isEmpty())
        t.fontFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    t.fontSize = int(root["font"]["size"].value_or(int64_t(10)));

    if (const toml::table *ed = root["editor"].as_table()) {
        for (const auto &[key, value] : *ed) {
            QColor c;
            if (!parseColor(value, &c))
                return fail(QStringLiteral("[editor] %1: expected a colour like \"#rrggbb\"")
                                .arg(QString::fromStdString(std::string(key.str()))));
            t.editor.insert(QString::fromStdString(std::string(key.str())), c);
        }
    }

    if (const toml::table *roles = root["roles"].as_table()) {
        for (const auto &[key, value] : *roles) {
            const QString name = QString::fromStdString(std::string(key.str()));
            const toml::table *def = value.as_table();
            if (!def)
                return fail(QStringLiteral("[roles] %1: expected { fg = ..., ... }").arg(name));
            RoleStyle rs;
            QColor c;
            if (const toml::node *n = def->get("fg")) {
                if (!parseColor(*n, &c))
                    return fail(QStringLiteral("[roles] %1.fg: bad colour").arg(name));
                rs.fg = c;
            }
            if (const toml::node *n = def->get("bg")) {
                if (!parseColor(*n, &c))
                    return fail(QStringLiteral("[roles] %1.bg: bad colour").arg(name));
                rs.bg = c;
            }
            if (auto b = (*def)["bold"].value<bool>()) rs.bold = *b;
            if (auto b = (*def)["italic"].value<bool>()) rs.italic = *b;
            if (auto b = (*def)["underline"].value<bool>()) rs.underline = *b;
            if (auto b = (*def)["eol_filled"].value<bool>()) rs.eolFilled = *b;
            if (auto f = (*def)["font"].value<std::string>(); f && !f->empty()) rs.font = QString::fromStdString(*f);
            if (auto z = (*def)["size"].value<double>(); z && *z > 0) rs.size = *z;
            t.roles.insert(name, rs);
        }
    }

    if (const toml::table *pal = root["palette"].as_table()) {
        QPalette p;
        for (const PaletteKey &k : kPaletteKeys) {
            QColor c;
            if (const toml::node *n = pal->get(k.key)) {
                if (!parseColor(*n, &c))
                    return fail(QStringLiteral("[palette] %1: bad colour").arg(QLatin1String(k.key)));
                p.setColor(k.group, k.role, c);
            }
        }
        t.palette = p;
        if (const toml::node *n = pal->get("separator")) {
            if (!parseColor(*n, &t.separator))
                return fail(QStringLiteral("[palette] separator: bad colour"));
        }
    }

    *out = std::move(t);
    return true;
}
