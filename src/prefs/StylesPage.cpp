#include "prefs/StylesPage.h"

#include "schemes/SchemeRegistry.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <toml.hpp>

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QLineEdit>
#include <QRegularExpression>
#include <QFileDialog>
#include <QInputDialog>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QVBoxLayout>

#include <sstream>

namespace Prefs {

struct ThemeDoc {
    QString name;
    toml::table root;
    toml::table builtin;     // the shipped theme (empty if there is none)
    bool hasBuiltin = false;

    toml::table *roles()
    {
        if (!root["roles"].as_table())
            root.insert_or_assign("roles", toml::table{});
        return root["roles"].as_table();
    }
    toml::table *role(const QString &name, bool create)
    {
        toml::table *r = roles();
        const std::string key = name.toStdString();
        if (!r->get(key)) {
            if (!create)
                return nullptr;
            toml::table t;
            t.is_inline(true);
            r->insert_or_assign(key, std::move(t));
        }
        return r->get(key)->as_table();
    }
};

namespace {

constexpr int kRoleRole = Qt::UserRole;

bool readToml(const QString &path, toml::table *out)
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

QString roleTitle(const QString &role)
{
    // "comment.doc" -> "Comment (doc)", "string.escape" -> "String (escape)"
    QStringList parts = role.split(QLatin1Char('.'));
    for (QString &p : parts) {
        p.replace(QLatin1Char('_'), QLatin1Char(' '));
        if (!p.isEmpty())
            p[0] = p[0].toUpper();
    }
    if (parts.size() == 1)
        return parts.first();
    const QString head = parts.takeFirst();
    return QStringLiteral("%1 (%2)").arg(head, parts.join(QStringLiteral(", ")).toLower());
}

QString colourName(const QColor &c)
{
    return c.alpha() < 255 ? c.name(QColor::HexArgb) : c.name(QColor::HexRgb);
}

void showColour(QPushButton *b, const std::optional<QColor> &own, const QColor &effective)
{
    QPixmap pm(28, 14);
    pm.fill(effective);
    b->setIcon(QIcon(pm));
    b->setText(own ? colourName(*own) : QObject::tr("inherited"));
}

QList<SearchEntry> entries()
{
    QList<SearchEntry> list;
    list << SearchEntry{QString(), QStringLiteral("styles.font"), QObject::tr("Editor font"),
                        QObject::tr("font family typeface monospace size editor font text size zoom")};
    list << SearchEntry{QString(), QStringLiteral("styles.theme"), QObject::tr("Theme to edit"),
                        QObject::tr("theme colours colors styles edit theme")};
    QSet<QString> roles;
    for (const QString &t : SchemeRegistry::instance().themeNames())
        if (const Theme *theme = SchemeRegistry::instance().theme(t))
            for (auto it = theme->roles.cbegin(); it != theme->roles.cend(); ++it)
                roles.insert(it.key());
    QStringList sorted(roles.begin(), roles.end());
    sorted.sort();
    for (const QString &r : std::as_const(sorted))
        list << SearchEntry{QString(), QStringLiteral("style:") + r, QObject::tr("Style: %1").arg(roleTitle(r)),
                            roleTitle(r) + QLatin1Char(' ') + r
                                + QObject::tr(" style colour color foreground background bold italic underline")};
    return list;
}

} // namespace

QString StylesPage::userFile(const QString &themeName)
{
    return QDir(Settings::userThemesDir()).filePath(themeName + QStringLiteral(".toml"));
}

StylesPage::StylesPage(QWidget *parent) : QWidget(parent), m_doc(std::make_unique<ThemeDoc>())
{
    setObjectName(QStringLiteral("prefs.styles"));

    m_theme = new QComboBox(this);
    m_theme->setObjectName(QStringLiteral("styles.theme"));
    m_theme->setToolTip(tr("The theme to edit (Fonts and Colours chooses which themes are used)"));
    for (const QString &n : SchemeRegistry::instance().themeNames()) {
        const Theme *t = SchemeRegistry::instance().theme(n);
        m_theme->addItem(t && !t->title.isEmpty() ? t->title : n, n);
    }

    m_systemFont = new QCheckBox(tr("Use the system's fixed-width font"), this);
    m_systemFont->setObjectName(QStringLiteral("styles.systemFont"));
    m_font = new QFontComboBox(this);
    m_font->setObjectName(QStringLiteral("styles.font"));
    m_font->setToolTip(tr("Editor font of this theme"));
    m_size = new QSpinBox(this);
    m_size->setObjectName(QStringLiteral("styles.size"));
    m_size->setRange(4, 72);
    m_size->setSuffix(tr(" pt"));
    m_size->setToolTip(tr("Font size (View > Zoom changes it per window)"));

    m_roles = new QListWidget(this);
    m_roles->setObjectName(QStringLiteral("styles.roles"));
    m_roles->setToolTip(tr("Style roles; schemes map their styles to these"));
    m_roles->setMinimumWidth(170);

    m_ownFg = new QCheckBox(tr("&Text colour:"), this);
    m_ownFg->setObjectName(QStringLiteral("styles.ownFg"));
    m_ownFg->setToolTip(tr("Off: inherited from the parent style"));
    m_fg = new QPushButton(this);
    m_fg->setObjectName(QStringLiteral("styles.fg"));
    m_ownBg = new QCheckBox(tr("Bac&kground:"), this);
    m_ownBg->setObjectName(QStringLiteral("styles.ownBg"));
    m_ownBg->setToolTip(m_ownFg->toolTip());
    m_bg = new QPushButton(this);
    m_bg->setObjectName(QStringLiteral("styles.bg"));
    const QString triTip = tr("Half-checked: inherited from the parent style");
    m_bold = new QCheckBox(tr("&Bold"), this);
    m_italic = new QCheckBox(tr("&Italic"), this);
    m_underline = new QCheckBox(tr("&Underline"), this);
    m_eol = new QCheckBox(tr("Fill to &end of line"), this);
    const std::pair<QCheckBox *, const char *> tris[] = {
        {m_bold, "bold"}, {m_italic, "italic"}, {m_underline, "underline"}, {m_eol, "eol_filled"}};
    for (const auto &[box, field] : tris) {
        box->setTristate(true);
        box->setObjectName(QStringLiteral("styles.") + QString::fromLatin1(field));
        box->setToolTip(triTip);
        connect(box, &QCheckBox::stateChanged, this, [this, field = QString::fromLatin1(field)](int state) {
            if (!m_updating)
                setRoleValue(field, state == Qt::PartiallyChecked ? QVariant() : QVariant(state == Qt::Checked));
        });
    }
    // PN: a font and size per style, and a preview.
    m_ownFont = new QCheckBox(tr("F&ont:"), this);
    m_ownFont->setObjectName(QStringLiteral("styles.ownFont"));
    m_roleFont = new QFontComboBox(this);
    m_roleFont->setObjectName(QStringLiteral("styles.roleFont"));
    m_roleSize = new QSpinBox(this);
    m_roleSize->setObjectName(QStringLiteral("styles.roleSize"));
    m_roleSize->setRange(4, 72);
    m_roleSize->setSuffix(tr(" pt"));
    m_preview = new QLabel(tr("AaBbCcXxYyZz 0123"), this);
    m_preview->setObjectName(QStringLiteral("styles.preview"));
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setFrameShape(QFrame::StyledPanel);
    m_preview->setMinimumHeight(44);
    m_preview->setAutoFillBackground(true);
    m_preview->setToolTip(tr("Preview of the selected style"));
    connect(m_ownFont, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_updating)
            setRoleFont(on ? m_roleFont->currentFont().family() : QString(), m_roleSize->value());
    });
    connect(m_roleFont, &QFontComboBox::currentFontChanged, this, [this](const QFont &f) {
        if (!m_updating && m_ownFont->isChecked())
            setRoleFont(f.family(), m_roleSize->value());
    });
    connect(m_roleSize, &QSpinBox::valueChanged, this, [this](int size) {
        if (!m_updating && m_ownFont->isChecked())
            setRoleFont(m_roleFont->currentFont().family(), size);
    });
    // PN's presets: our themes. Save the current one under a new name, or
    // import a theme file.
    m_saveAs = new QPushButton(tr("&Save As..."), this);
    m_saveAs->setObjectName(QStringLiteral("styles.saveAs"));
    m_saveAs->setToolTip(tr("Save this theme with all its styles under a new name (PN: save preset)"));
    m_import = new QPushButton(tr("&Load..."), this);
    m_import->setObjectName(QStringLiteral("styles.import"));
    m_import->setToolTip(tr("Add a theme file (.toml) to your themes (PN: load preset)"));
    connect(m_saveAs, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString title = QInputDialog::getText(this, tr("Save Theme As"), tr("Name of the new theme:"),
                                                    QLineEdit::Normal, m_theme->currentText() + tr(" (mine)"), &ok);
        if (ok && !title.trimmed().isEmpty())
            saveThemeAs(title.trimmed());
    });
    connect(m_import, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Load Theme"), QString(), tr("Themes (*.toml)"));
        if (!path.isEmpty() && importTheme(path).isEmpty())
            QMessageBox::warning(this, tr("Load Theme"), tr("%1 is not a PN-Qt theme.").arg(QDir::toNativeSeparators(path)));
    });

    m_resetRole = new QPushButton(tr("&Reset Style"), this);
    m_resetRole->setObjectName(QStringLiteral("styles.resetRole"));
    m_resetTheme = new QPushButton(tr("Reset T&heme"), this);
    m_resetTheme->setObjectName(QStringLiteral("styles.resetTheme"));
    for (QPushButton *b : {m_fg, m_bg, m_resetRole, m_resetTheme, m_saveAs, m_import})
        b->setAutoDefault(false);
    m_where = new QLabel(this);
    m_where->setWordWrap(true);
    m_where->setObjectName(QStringLiteral("styles.where"));

    // Combos must not widen the page (it is in a scroll area).
    for (QComboBox *combo : std::initializer_list<QComboBox *>{m_theme, m_font, m_roleFont}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(12);
    }

    // Layout: theme + font on top, roles list left, style fields right.
    auto *top = new QFormLayout;
    auto *themeRow = new QHBoxLayout;
    themeRow->addWidget(m_theme, 1);
    themeRow->addWidget(m_import);
    themeRow->addWidget(m_saveAs);
    auto *themeLabel = new QLabel(tr("T&heme:"), this);
    themeLabel->setBuddy(m_theme);
    top->addRow(themeLabel, themeRow);
    auto *fontRow = new QHBoxLayout;
    fontRow->addWidget(m_font, 1);
    fontRow->addWidget(m_size);
    auto *fontLabel = new QLabel(tr("&Font:"), this);
    fontLabel->setBuddy(m_font);
    top->addRow(fontLabel, fontRow);
    top->addRow(QString(), m_systemFont);

    auto *fields = new QGridLayout;
    fields->addWidget(m_ownFg, 0, 0);
    fields->addWidget(m_fg, 0, 1);
    fields->addWidget(m_ownBg, 1, 0);
    fields->addWidget(m_bg, 1, 1);
    auto *fontStyle = new QGroupBox(tr("Font Style"), this);
    auto *fs = new QGridLayout(fontStyle);
    fs->addWidget(m_bold, 0, 0);
    fs->addWidget(m_italic, 0, 1);
    fs->addWidget(m_underline, 1, 0);
    fields->addWidget(fontStyle, 2, 0, 1, 2);
    fields->addWidget(m_eol, 3, 0, 1, 2);
    auto *roleFontRow = new QHBoxLayout;
    roleFontRow->addWidget(m_roleFont, 1);
    roleFontRow->addWidget(m_roleSize);
    fields->addWidget(m_ownFont, 4, 0);
    fields->addLayout(roleFontRow, 4, 1);
    fields->addWidget(m_preview, 5, 0, 1, 2);
    auto *resets = new QHBoxLayout;
    resets->addWidget(m_resetRole);
    resets->addWidget(m_resetTheme);
    resets->addStretch();
    fields->addLayout(resets, 6, 0, 1, 2);
    fields->setRowStretch(7, 1);

    auto *middle = new QHBoxLayout;
    middle->addWidget(m_roles, 1);
    middle->addLayout(fields, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(middle, 1);
    layout->addWidget(m_where);

    connect(m_theme, &QComboBox::activated, this, [this](int i) { load(m_theme->itemData(i).toString()); });
    connect(m_systemFont, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_updating)
            setFont(on ? QString() : m_font->currentFont().family(), m_size->value());
    });
    connect(m_font, &QFontComboBox::currentFontChanged, this, [this](const QFont &f) {
        if (!m_updating)
            setFont(f.family(), m_size->value());
    });
    connect(m_size, &QSpinBox::valueChanged, this, [this](int size) {
        if (!m_updating)
            setFont(m_systemFont->isChecked() ? QString() : m_font->currentFont().family(), size);
    });
    connect(m_roles, &QListWidget::currentRowChanged, this, &StylesPage::updateRoleControls);
    connect(m_ownFg, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating)
            return;
        if (on)
            pickColour(QStringLiteral("fg"));
        else
            setRoleValue(QStringLiteral("fg"), QVariant());
    });
    connect(m_ownBg, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating)
            return;
        if (on)
            pickColour(QStringLiteral("bg"));
        else
            setRoleValue(QStringLiteral("bg"), QVariant());
    });
    connect(m_fg, &QPushButton::clicked, this, [this] { pickColour(QStringLiteral("fg")); });
    connect(m_bg, &QPushButton::clicked, this, [this] { pickColour(QStringLiteral("bg")); });
    connect(m_resetRole, &QPushButton::clicked, this, &StylesPage::resetRole);
    connect(m_resetTheme, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Styles"),
                                  tr("Delete your changes to the theme \"%1\"?").arg(m_theme->currentText()))
            == QMessageBox::Yes)
            resetTheme();
    });

    load(ThemeManager::instance().currentTheme()->name);
}

StylesPage::~StylesPage() = default;

QString StylesPage::themeName() const
{
    return m_doc->name;
}

void StylesPage::setTheme(const QString &name)
{
    load(name);
}

void StylesPage::load(const QString &name)
{
    const Theme *t = SchemeRegistry::instance().theme(name);
    if (!t)
        return;
    m_doc->name = name;
    m_doc->root = toml::table{};
    readToml(t->sourcePath, &m_doc->root);
    m_doc->builtin = toml::table{};
    m_doc->hasBuiltin = readToml(QStringLiteral(":/themes/%1.toml").arg(name), &m_doc->builtin);

    m_updating = true;
    m_theme->setCurrentIndex(m_theme->findData(name));
    const QString family = QString::fromStdString(m_doc->root["font"]["family"].value_or(std::string()));
    m_systemFont->setChecked(family.isEmpty());
    m_font->setEnabled(!family.isEmpty());
    m_font->setToolTip(family.isEmpty() ? tr("Turn off \"Use the system's fixed-width font\" to pick a font")
                                        : tr("Editor font of this theme"));
    m_font->setCurrentFont(QFont(t->fontFamily));
    m_size->setValue(t->fontSize);
    m_updating = false;
    fillRoles();
    const bool user = QFileInfo::exists(userFile(name));
    m_resetTheme->setEnabled(user && m_doc->hasBuiltin);
    m_resetTheme->setToolTip(!user               ? tr("The theme has no changes of yours")
                             : m_doc->hasBuiltin ? tr("Delete your copy and use the built-in theme again")
                                                 : tr("This theme exists only as your file; delete it in the "
                                                      "config folder"));
    m_where->setText(user ? tr("Your copy of this theme: %1").arg(QDir::toNativeSeparators(userFile(name)))
                          : tr("Changes are saved as your copy of the theme in %1")
                                .arg(QDir::toNativeSeparators(Settings::userThemesDir())));
}

void StylesPage::fillRoles()
{
    const QString keep = selectedRole();
    QSet<QString> names;
    for (const toml::table *tbl : {m_doc->root["roles"].as_table(), m_doc->builtin["roles"].as_table()})
        if (tbl)
            for (const auto &[key, value] : *tbl)
                names.insert(QString::fromStdString(std::string(key.str())));
    names.insert(QStringLiteral("default"));
    QStringList sorted(names.begin(), names.end());
    sorted.sort();
    sorted.removeAll(QStringLiteral("default"));
    sorted.prepend(QStringLiteral("default"));
    {
        const QSignalBlocker block(m_roles);
        m_roles->clear();
        for (const QString &r : std::as_const(sorted)) {
            auto *item = new QListWidgetItem(roleTitle(r), m_roles);
            item->setData(kRoleRole, r);
            item->setToolTip(r);
        }
        for (int i = 0; i < m_roles->count(); ++i)
            updateItem(i);
    }
    if (!selectRole(keep))
        m_roles->setCurrentRow(0);
    updateRoleControls();
}

void StylesPage::updateItem(int row)
{
    QListWidgetItem *item = m_roles->item(row);
    const Theme *t = SchemeRegistry::instance().theme(m_doc->name);
    if (!item || !t)
        return;
    const RoleStyle rs = t->resolve(item->data(kRoleRole).toString());
    item->setForeground(*rs.fg);
    item->setBackground(*rs.bg);
    QFont f(t->fontFamily);
    f.setBold(*rs.bold);
    f.setItalic(*rs.italic);
    f.setUnderline(*rs.underline);
    item->setFont(f);
}

QString StylesPage::selectedRole() const
{
    QListWidgetItem *item = m_roles->currentItem();
    return item ? item->data(kRoleRole).toString() : QString();
}

bool StylesPage::selectRole(const QString &role)
{
    for (int i = 0; i < m_roles->count(); ++i)
        if (m_roles->item(i)->data(kRoleRole).toString() == role) {
            m_roles->setCurrentRow(i);
            m_roles->scrollToItem(m_roles->item(i));
            return true;
        }
    return false;
}

void StylesPage::updateRoleControls()
{
    const QString role = selectedRole();
    const Theme *t = SchemeRegistry::instance().theme(m_doc->name);
    const bool have = !role.isEmpty() && t;
    for (QWidget *w : std::initializer_list<QWidget *>{m_ownFg, m_fg, m_ownBg, m_bg, m_bold, m_italic, m_underline, m_eol,
                                                       m_ownFont, m_roleFont, m_roleSize, m_preview})
        w->setEnabled(have);
    if (!have)
        return;
    m_updating = true;
    const toml::table *own = m_doc->role(role, false);
    auto colour = [&](const char *key) -> std::optional<QColor> {
        if (own)
            if (auto s = (*own)[key].value<std::string>())
                return QColor(QString::fromStdString(*s));
        return std::nullopt;
    };
    auto flag = [&](const char *key) -> Qt::CheckState {
        if (own)
            if (auto b = (*own)[key].value<bool>())
                return *b ? Qt::Checked : Qt::Unchecked;
        return Qt::PartiallyChecked;
    };
    const RoleStyle rs = t->resolve(role);
    const std::optional<QColor> fg = colour("fg"), bg = colour("bg");
    m_ownFg->setChecked(fg.has_value());
    m_ownBg->setChecked(bg.has_value());
    showColour(m_fg, fg, *rs.fg);
    showColour(m_bg, bg, *rs.bg);
    m_fg->setToolTip(fg ? tr("Choose the text colour") : tr("Inherited; click to choose an own colour"));
    m_bg->setToolTip(bg ? tr("Choose the background colour") : tr("Inherited; click to choose an own colour"));
    m_bold->setCheckState(flag("bold"));
    m_italic->setCheckState(flag("italic"));
    m_underline->setCheckState(flag("underline"));
    m_eol->setCheckState(flag("eol_filled"));
    const std::optional<std::string> ownFamily = own ? (*own)["font"].value<std::string>() : std::nullopt;
    m_ownFont->setChecked(ownFamily.has_value());
    m_ownFont->setToolTip(tr("Off: the font of the parent style (in the end the theme's editor font)"));
    m_roleFont->setEnabled(ownFamily.has_value());
    m_roleSize->setEnabled(ownFamily.has_value());
    const QString why = tr("Check \"Font\" to give this style its own font");
    m_roleFont->setToolTip(ownFamily ? tr("Font of this style") : why);
    m_roleSize->setToolTip(ownFamily ? tr("Size of this style") : why);
    m_roleFont->setCurrentFont(QFont(rs.font.value_or(t->fontFamily)));
    m_roleSize->setValue(int(rs.size.value_or(t->fontSize)));
    QFont pf(rs.font.value_or(t->fontFamily));
    pf.setPointSizeF(rs.size.value_or(t->fontSize));
    pf.setBold(*rs.bold);
    pf.setItalic(*rs.italic);
    pf.setUnderline(*rs.underline);
    m_preview->setFont(pf);
    QPalette pal = m_preview->palette();
    pal.setColor(QPalette::Window, *rs.bg);
    pal.setColor(QPalette::WindowText, *rs.fg);
    m_preview->setPalette(pal);
    // "default" has nothing to inherit from: its colours must stay set.
    const bool isDefault = role == QLatin1String("default");
    m_ownFg->setEnabled(!isDefault);
    m_ownBg->setEnabled(!isDefault);
    if (isDefault) {
        m_ownFg->setToolTip(tr("The default style always has its own colours"));
        m_ownBg->setToolTip(m_ownFg->toolTip());
    } else {
        m_ownFg->setToolTip(tr("Off: inherited from the parent style"));
        m_ownBg->setToolTip(m_ownFg->toolTip());
    }
    // Reset: only when the theme has a built-in version of this role.
    const bool changed = [&] {
        const toml::table *b = m_doc->builtin["roles"].as_table();
        const toml::node *mine = m_doc->roles()->get(role.toStdString());
        const toml::node *orig = b ? b->get(role.toStdString()) : nullptr;
        if (!mine && !orig)
            return false;
        if (!mine || !orig)
            return true;
        return !(*mine->as_table() == *orig->as_table());
    }();
    m_resetRole->setEnabled(changed && m_doc->hasBuiltin);
    m_resetRole->setToolTip(!m_doc->hasBuiltin ? tr("This theme has no built-in version to reset to")
                            : changed          ? tr("Set this style back to the theme's original")
                                               : tr("The style is as the theme ships it"));
    m_updating = false;
}

void StylesPage::pickColour(const QString &field)
{
    const QString role = selectedRole();
    const Theme *t = SchemeRegistry::instance().theme(m_doc->name);
    if (role.isEmpty() || !t)
        return;
    const RoleStyle rs = t->resolve(role);
    const QColor start = field == QLatin1String("fg") ? *rs.fg : *rs.bg;
    const QColor c = QColorDialog::getColor(start, this, field == QLatin1String("fg") ? tr("Text Colour")
                                                                                       : tr("Background Colour"));
    if (c.isValid())
        setRoleValue(field, c);
    else
        updateRoleControls();   // cancelled: the check box goes back
}

void StylesPage::setRoleValue(const QString &field, const QVariant &value)
{
    const QString role = selectedRole();
    if (role.isEmpty())
        return;
    toml::table *r = m_doc->role(role, true);
    const std::string key = field.toStdString();
    if (!value.isValid())
        r->erase(key);
    else if (value.typeId() == QMetaType::QColor)
        r->insert_or_assign(key, colourName(value.value<QColor>()).toStdString());
    else
        r->insert_or_assign(key, value.toBool());
    if (r->empty() && role != QLatin1String("default"))
        m_doc->roles()->erase(role.toStdString());
    save();
}

void StylesPage::setRoleFont(const QString &family, double size)
{
    const QString role = selectedRole();
    if (role.isEmpty())
        return;
    toml::table *r = m_doc->role(role, true);
    if (family.isEmpty()) {
        r->erase("font");
        r->erase("size");
    } else {
        r->insert_or_assign("font", family.toStdString());
        r->insert_or_assign("size", size);
    }
    if (r->empty() && role != QLatin1String("default"))
        m_doc->roles()->erase(role.toStdString());
    save();
}

QString StylesPage::saveThemeAs(const QString &title)
{
    // A file name from the title: "My Night" -> "my-night", unique.
    QString base = title.toLower();
    base.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    base = base.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (base.isEmpty())
        base = QStringLiteral("theme");
    QString name = base;
    for (int i = 2; SchemeRegistry::instance().theme(name) || QFileInfo::exists(userFile(name)); ++i)
        name = base + QLatin1Char('-') + QString::number(i);
    toml::table root = m_doc->root;
    if (!root["theme"].as_table())
        root.insert_or_assign("theme", toml::table{});
    toml::table *th = root["theme"].as_table();
    th->insert_or_assign("name", name.toStdString());
    th->insert_or_assign("title", title.toStdString());
    std::ostringstream out;
    out << "# Theme \"" << title.toStdString() << "\", saved from \"" << m_doc->name.toStdString()
        << "\" (Tools > Options > Fonts and Colours > Styles).\n\n"
        << root << '\n';
    const std::string text = out.str();
    QDir().mkpath(Settings::userThemesDir());
    QSaveFile f(userFile(name));
    if (!f.open(QIODevice::WriteOnly) || f.write(text.data(), qint64(text.size())) != qint64(text.size()) || !f.commit())
        return QString();
    SchemeRegistry::instance().load();
    m_theme->addItem(title, name);
    load(name);
    return name;
}

QString StylesPage::importTheme(const QString &path)
{
    toml::table root;
    if (!readToml(path, &root) || !root["roles"].as_table())
        return QString();
    QString name = QString::fromStdString(root["theme"]["name"].value_or(std::string()));
    if (name.isEmpty())
        name = QFileInfo(path).completeBaseName();
    QDir().mkpath(Settings::userThemesDir());
    const QString target = userFile(name);
    if (QFileInfo(target).absoluteFilePath() != QFileInfo(path).absoluteFilePath()) {
        if (QFileInfo::exists(target)
            && QMessageBox::question(this, tr("Load Theme"), tr("Replace your theme \"%1\"?").arg(name)) != QMessageBox::Yes)
            return QString();
        QFile::remove(target);
        if (!QFile::copy(path, target))
            return QString();
    }
    SchemeRegistry::instance().load();
    if (!SchemeRegistry::instance().theme(name))
        return QString();
    if (m_theme->findData(name) < 0) {
        const Theme *t = SchemeRegistry::instance().theme(name);
        m_theme->addItem(t->title.isEmpty() ? name : t->title, name);
    }
    load(name);
    return name;
}

void StylesPage::setFont(const QString &family, int size)
{
    if (!m_doc->root["font"].as_table())
        m_doc->root.insert_or_assign("font", toml::table{});
    toml::table *font = m_doc->root["font"].as_table();
    font->insert_or_assign("family", family.toStdString());
    font->insert_or_assign("size", int64_t(size));
    save();
}

void StylesPage::resetRole()
{
    const QString role = selectedRole();
    const toml::table *b = m_doc->builtin["roles"].as_table();
    const toml::node *orig = b ? b->get(role.toStdString()) : nullptr;
    if (orig)
        m_doc->roles()->insert_or_assign(role.toStdString(), *orig->as_table());
    else
        m_doc->roles()->erase(role.toStdString());
    save();
}

void StylesPage::resetTheme()
{
    if (!m_doc->hasBuiltin)
        return;
    QFile::remove(userFile(m_doc->name));
    SchemeRegistry::instance().load();
    load(m_doc->name);
}

void StylesPage::save()
{
    std::ostringstream out;
    out << "# Your copy of the theme \"" << m_doc->name.toStdString()
        << "\" (Tools > Options > Fonts and Colours > Styles).\n"
        << "# Delete this file (or Reset Theme) to use the built-in theme again.\n\n"
        << m_doc->root << '\n';
    const std::string text = out.str();
    QDir().mkpath(Settings::userThemesDir());
    QSaveFile f(userFile(m_doc->name));
    if (!f.open(QIODevice::WriteOnly) || f.write(text.data(), qint64(text.size())) != qint64(text.size())
        || !f.commit()) {
        QMessageBox::warning(this, tr("Styles"), tr("Could not save the theme: %1").arg(f.errorString()));
        return;
    }
    SchemeRegistry::instance().load();   // editors restyle (themeChanged)
    const QString role = selectedRole();
    load(m_doc->name);
    selectRole(role);
}

CustomPage StylesPage::customPage()
{
    CustomPage page;
    page.create = [](QWidget *parent) {
        auto *p = new StylesPage(parent);
        // Cancel in the Options dialog puts the theme files back.
        if (auto *dlg = qobject_cast<QDialog *>(parent->window())) {
            QHash<QString, QByteArray> before;   // null: there was no user file
            for (const QString &n : SchemeRegistry::instance().themeNames()) {
                QFile f(userFile(n));
                before.insert(n, f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray());
            }
            QObject::connect(dlg, &QDialog::rejected, dlg, [before] {
                bool changed = false;
                for (auto it = before.cbegin(); it != before.cend(); ++it) {
                    const QString path = userFile(it.key());
                    QFile f(path);
                    const QByteArray now = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
                    f.close();
                    if (now == it.value() && (QFileInfo::exists(path) == !it.value().isNull()))
                        continue;
                    changed = true;
                    if (it.value().isNull()) {
                        QFile::remove(path);
                    } else {
                        QSaveFile out(path);
                        if (out.open(QIODevice::WriteOnly)) {
                            out.write(it.value());
                            out.commit();
                        }
                    }
                }
                if (changed)
                    SchemeRegistry::instance().load();
            });
        }
        return p;
    };
    page.entries = entries;
    page.reveal = [](QWidget *pageWidget, const QString &target) {
        auto *p = qobject_cast<StylesPage *>(pageWidget);
        if (!p)
            p = pageWidget->findChild<StylesPage *>();
        if (p && target.startsWith(QLatin1String("style:")))
            p->selectRole(target.mid(6));
    };
    return page;
}

} // namespace Prefs
