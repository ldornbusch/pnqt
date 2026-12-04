#include "prefs/StylesPage.h"

#include "prefs/ColourPair.h"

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
#include <QGuiApplication>
#include <QHeaderView>
#include <QToolButton>
#include <QTreeWidget>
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
    list << SearchEntry{QString(), QStringLiteral("styles.theme"), QObject::tr("Light theme to edit"),
                        QObject::tr("theme colours colors styles edit theme light")};
    list << SearchEntry{QString(), QStringLiteral("styles.night.theme"), QObject::tr("Night theme to edit"),
                        QObject::tr("theme colours colors styles edit theme night dark mode")};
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

struct StylesColumn {
    ThemeDoc doc;
    QComboBox *theme = nullptr;
    QPushButton *import = nullptr;
    QPushButton *saveAs = nullptr;
    QCheckBox *systemFont = nullptr;
    QFontComboBox *font = nullptr;
    QSpinBox *size = nullptr;
    QCheckBox *ownFg = nullptr;
    QPushButton *fg = nullptr;
    QCheckBox *ownBg = nullptr;
    QPushButton *bg = nullptr;
    QCheckBox *bold = nullptr;
    QCheckBox *italic = nullptr;
    QCheckBox *underline = nullptr;
    QCheckBox *eol = nullptr;
    QCheckBox *ownFont = nullptr;
    QFontComboBox *roleFont = nullptr;
    QSpinBox *roleSize = nullptr;
    QLabel *preview = nullptr;
    QPushButton *resetRole = nullptr;
    QPushButton *resetTheme = nullptr;

    const Theme *themeData() const { return SchemeRegistry::instance().theme(doc.name); }
};

QString StylesPage::userFile(const QString &themeName)
{
    return QDir(Settings::userThemesDir()).filePath(themeName + QStringLiteral(".toml"));
}

void StylesPage::buildColumn(Mode m)
{
    StylesColumn &c = col(m);
    const bool night = m == Night;
    // Object names: the light column keeps the old ones (search, tests).
    auto name = [night](const char *n) {
        return QStringLiteral("styles.") + (night ? QStringLiteral("night.") : QString()) + QString::fromLatin1(n);
    };
    const QString mode = night ? tr("night") : tr("light");
    auto use = [this, m] { m_cur = m; };

    c.theme = new QComboBox(this);
    c.theme->setObjectName(name("theme"));
    c.theme->setToolTip(night ? tr("The night theme to edit (Fonts and Colours chooses which themes are used)")
                              : tr("The light theme to edit (Fonts and Colours chooses which themes are used)"));
    for (const QString &n : SchemeRegistry::instance().themeNames()) {
        const Theme *t = SchemeRegistry::instance().theme(n);
        c.theme->addItem(t && !t->title.isEmpty() ? t->title : n, n);
    }
    c.saveAs = new QPushButton(night ? tr("Save As...") : tr("&Save As..."), this);
    c.saveAs->setObjectName(name("saveAs"));
    c.saveAs->setToolTip(tr("Save the %1 theme with all its styles under a new name (PN: save preset)").arg(mode));
    c.import = new QPushButton(night ? tr("Load...") : tr("&Load..."), this);
    c.import->setObjectName(name("import"));
    c.import->setToolTip(tr("Add a theme file (.toml) to your themes and edit it here (PN: load preset)"));

    c.systemFont = new QCheckBox(tr("System fixed font"), this);
    c.systemFont->setObjectName(name("systemFont"));
    c.systemFont->setToolTip(tr("Use the system's fixed-width font in the %1 theme").arg(mode));
    c.font = new QFontComboBox(this);
    c.font->setObjectName(name("font"));
    c.size = new QSpinBox(this);
    c.size->setObjectName(name("size"));
    c.size->setRange(4, 72);
    c.size->setSuffix(tr(" pt"));
    c.size->setToolTip(tr("Font size of the %1 theme (View > Zoom changes it per window)").arg(mode));

    c.ownFg = new QCheckBox(this);
    c.ownFg->setObjectName(name("ownFg"));
    c.fg = new QPushButton(this);
    c.fg->setObjectName(name("fg"));
    c.ownBg = new QCheckBox(this);
    c.ownBg->setObjectName(name("ownBg"));
    c.bg = new QPushButton(this);
    c.bg->setObjectName(name("bg"));
    c.bold = new QCheckBox(night ? tr("Bold") : tr("&Bold"), this);
    c.italic = new QCheckBox(night ? tr("Italic") : tr("&Italic"), this);
    c.underline = new QCheckBox(night ? tr("Underline") : tr("&Underline"), this);
    c.eol = new QCheckBox(night ? tr("Fill to end of line") : tr("Fill to &end of line"), this);
    const std::pair<QCheckBox *, const char *> tris[] = {
        {c.bold, "bold"}, {c.italic, "italic"}, {c.underline, "underline"}, {c.eol, "eol_filled"}};
    for (const auto &[box, field] : tris) {
        box->setTristate(true);
        box->setObjectName(name(field));
        box->setToolTip(tr("Half-checked: inherited from the parent style"));
        connect(box, &QCheckBox::stateChanged, this, [this, use, field = QString::fromLatin1(field)](int state) {
            if (m_updating)
                return;
            use();
            setRoleValue(field, state == Qt::PartiallyChecked ? QVariant() : QVariant(state == Qt::Checked));
        });
    }
    c.ownFont = new QCheckBox(this);
    c.ownFont->setObjectName(name("ownFont"));
    c.ownFont->setToolTip(tr("Own font for this style; off: the font of the parent style (in the end the theme's)"));
    c.roleFont = new QFontComboBox(this);
    c.roleFont->setObjectName(name("roleFont"));
    c.roleSize = new QSpinBox(this);
    c.roleSize->setObjectName(name("roleSize"));
    c.roleSize->setRange(4, 72);
    c.roleSize->setSuffix(tr(" pt"));
    c.preview = new QLabel(tr("AaBbCcXxYyZz 0123"), this);
    c.preview->setObjectName(name("preview"));
    c.preview->setAlignment(Qt::AlignCenter);
    c.preview->setFrameShape(QFrame::StyledPanel);
    c.preview->setMinimumHeight(40);
    c.preview->setAutoFillBackground(true);
    c.preview->setToolTip(tr("Preview of the selected style in the %1 theme").arg(mode));
    c.resetRole = new QPushButton(night ? tr("Reset Style") : tr("&Reset Style"), this);
    c.resetRole->setObjectName(name("resetRole"));
    c.resetTheme = new QPushButton(night ? tr("Reset Theme") : tr("Reset The&me"), this);
    c.resetTheme->setObjectName(name("resetTheme"));
    for (QPushButton *b : {c.fg, c.bg, c.resetRole, c.resetTheme, c.saveAs, c.import})
        b->setAutoDefault(false);
    // Combos must not widen the page (it is in a scroll area).
    for (QComboBox *combo : std::initializer_list<QComboBox *>{c.theme, c.font, c.roleFont}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(6);
    }

    connect(c.theme, &QComboBox::activated, this, [this, m](int i) {
        m_cur = m;
        load(m, col(m).theme->itemData(i).toString());
        updateItems();
    });
    connect(c.saveAs, &QPushButton::clicked, this, [this, m] {
        m_cur = m;
        bool ok = false;
        const QString title = QInputDialog::getText(this, tr("Save Theme As"), tr("Name of the new theme:"),
                                                    QLineEdit::Normal, col(m).theme->currentText() + tr(" (mine)"), &ok);
        if (ok && !title.trimmed().isEmpty())
            saveThemeAs(title.trimmed());
    });
    connect(c.import, &QPushButton::clicked, this, [this, m] {
        m_cur = m;
        const QString path = QFileDialog::getOpenFileName(this, tr("Load Theme"), QString(), tr("Themes (*.toml)"));
        if (!path.isEmpty() && importTheme(path).isEmpty())
            QMessageBox::warning(this, tr("Load Theme"), tr("%1 is not a PN-Qt theme.").arg(QDir::toNativeSeparators(path)));
    });
    connect(c.systemFont, &QCheckBox::toggled, this, [this, m](bool on) {
        if (m_updating)
            return;
        m_cur = m;
        setFont(on ? QString() : col(m).font->currentFont().family(), col(m).size->value());
    });
    connect(c.font, &QFontComboBox::currentFontChanged, this, [this, m](const QFont &f) {
        if (m_updating)
            return;
        m_cur = m;
        setFont(f.family(), col(m).size->value());
    });
    connect(c.size, &QSpinBox::valueChanged, this, [this, m](int size) {
        if (m_updating)
            return;
        m_cur = m;
        setFont(col(m).systemFont->isChecked() ? QString() : col(m).font->currentFont().family(), size);
    });
    for (const char *field : {"fg", "bg"}) {
        const QString f = QString::fromLatin1(field);
        QCheckBox *own = f == QLatin1String("fg") ? c.ownFg : c.ownBg;
        QPushButton *button = f == QLatin1String("fg") ? c.fg : c.bg;
        connect(own, &QCheckBox::toggled, this, [this, m, f](bool on) {
            if (m_updating)
                return;
            m_cur = m;
            if (on)
                pickColour(m, f);
            else
                setRoleValue(f, QVariant());
        });
        connect(button, &QPushButton::clicked, this, [this, m, f] { pickColour(m, f); });
    }
    connect(c.ownFont, &QCheckBox::toggled, this, [this, m](bool on) {
        if (m_updating)
            return;
        m_cur = m;
        setRoleFont(on ? col(m).roleFont->currentFont().family() : QString(), col(m).roleSize->value());
    });
    connect(c.roleFont, &QFontComboBox::currentFontChanged, this, [this, m](const QFont &f) {
        if (m_updating || !col(m).ownFont->isChecked())
            return;
        m_cur = m;
        setRoleFont(f.family(), col(m).roleSize->value());
    });
    connect(c.roleSize, &QSpinBox::valueChanged, this, [this, m](int size) {
        if (m_updating || !col(m).ownFont->isChecked())
            return;
        m_cur = m;
        setRoleFont(col(m).roleFont->currentFont().family(), size);
    });
    connect(c.resetRole, &QPushButton::clicked, this, [this, m] {
        m_cur = m;
        resetRole();
    });
    connect(c.resetTheme, &QPushButton::clicked, this, [this, m] {
        m_cur = m;
        if (QMessageBox::question(this, tr("Styles"),
                                  tr("Delete your changes to the theme \"%1\"?").arg(col(m).theme->currentText()))
            == QMessageBox::Yes)
            resetTheme();
    });
}

StylesPage::StylesPage(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("prefs.styles"));
    m_cols[Light] = std::make_unique<StylesColumn>();
    m_cols[Night] = std::make_unique<StylesColumn>();
    buildColumn(Light);
    buildColumn(Night);

    m_roles = new QTreeWidget(this);
    m_roles->setObjectName(QStringLiteral("styles.roles"));
    m_roles->setToolTip(tr("Style roles, shown in the light and the night theme; schemes map their styles to these"));
    m_roles->setRootIsDecorated(false);
    m_roles->setUniformRowHeights(true);
    m_roles->setColumnCount(2);
    m_roles->setHeaderLabels({tr("Light"), tr("Night")});
    m_roles->header()->setSectionResizeMode(QHeaderView::Stretch);
    m_roles->setMinimumHeight(150);

    // One grid: labels | light | arrows | night.
    auto *grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    int row = 0;
    auto heading = [this](const QString &text) {
        auto *l = new QLabel(QStringLiteral("<b>%1</b>").arg(text), this);
        return l;
    };
    grid->addWidget(heading(tr("Light")), row, 1);
    grid->addWidget(heading(tr("Night")), row, 3);
    ++row;
    auto label = [this](const QString &text, QWidget *buddy) {
        auto *l = new QLabel(text, this);
        if (buddy)
            l->setBuddy(buddy);
        return l;
    };
    auto pair = [&](QWidget *labelWidget, auto make) {
        if (labelWidget)
            grid->addWidget(labelWidget, row, 0);
        for (Mode m : {Light, Night}) {
            auto *box = new QHBoxLayout;
            box->setContentsMargins(0, 0, 0, 0);
            make(col(m), box);
            grid->addLayout(box, row, m == Light ? 1 : 3);
        }
        ++row;
    };
    pair(label(tr("T&heme:"), col(Light).theme), [](StylesColumn &c, QHBoxLayout *box) {
        box->addWidget(c.theme, 1);
    });
    pair(nullptr, [](StylesColumn &c, QHBoxLayout *box) {
        box->addWidget(c.import);
        box->addWidget(c.saveAs);
        box->addStretch();
    });
    pair(label(tr("&Font:"), col(Light).font), [](StylesColumn &c, QHBoxLayout *box) {
        box->addWidget(c.font, 1);
        box->addWidget(c.size);
    });
    pair(nullptr, [](StylesColumn &c, QHBoxLayout *box) { box->addWidget(c.systemFont); });
    grid->addWidget(m_roles, row++, 0, 1, 4);

    // Colour rows with the copy arrows in the middle.
    auto colourRow = [&](const QString &text, const char *field) {
        const bool fg = qstrcmp(field, "fg") == 0;
        grid->addWidget(label(text, fg ? col(Light).fg : col(Light).bg), row, 0);
        for (Mode m : {Light, Night}) {
            auto *box = new QHBoxLayout;
            box->addWidget(fg ? col(m).ownFg : col(m).ownBg);
            box->addWidget(fg ? col(m).fg : col(m).bg, 1);
            grid->addLayout(box, row, m == Light ? 1 : 3);
        }
        auto *arrows = new QHBoxLayout;
        arrows->setSpacing(0);
        const QString what = fg ? tr("text colour") : tr("background colour");
        for (bool toNight : {true, false}) {
            QToolButton *b = ColourPair::copyButton(toNight, what, this);
            b->setObjectName(QStringLiteral("styles.copy.%1.%2").arg(QString::fromLatin1(field),
                                                                     toNight ? QStringLiteral("toNight")
                                                                             : QStringLiteral("toLight")));
            connect(b, &QToolButton::clicked, this, [this, toNight, f = QString::fromLatin1(field)] {
                copyColour(f, toNight, QGuiApplication::keyboardModifiers() & Qt::ShiftModifier);
            });
            arrows->addWidget(b);
        }
        grid->addLayout(arrows, row, 2);
        ++row;
    };
    colourRow(tr("&Text colour:"), "fg");
    colourRow(tr("Bac&kground:"), "bg");
    pair(new QLabel(tr("Font style:"), this), [](StylesColumn &c, QHBoxLayout *box) {
        box->addWidget(c.bold);
        box->addWidget(c.italic);
        box->addStretch();
    });
    pair(nullptr, [](StylesColumn &c, QHBoxLayout *box) { box->addWidget(c.underline); });
    pair(nullptr, [](StylesColumn &c, QHBoxLayout *box) { box->addWidget(c.eol); });
    pair(label(tr("F&ont:"), col(Light).ownFont), [](StylesColumn &c, QHBoxLayout *box) {
        box->addWidget(c.ownFont);
        box->addWidget(c.roleFont, 1);
        box->addWidget(c.roleSize);
    });
    pair(new QLabel(tr("Preview:"), this), [](StylesColumn &c, QHBoxLayout *box) { box->addWidget(c.preview); });
    pair(nullptr, [](StylesColumn &c, QHBoxLayout *box) {
        box->addWidget(c.resetRole);
        box->addWidget(c.resetTheme);
        box->addStretch();
    });

    m_where = new QLabel(this);
    m_where->setWordWrap(true);
    m_where->setObjectName(QStringLiteral("styles.where"));
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(m_where);
    layout->addStretch();

    connect(m_roles, &QTreeWidget::currentItemChanged, this, [this] { updateRoleControls(); });

    const ThemeManager &tm = ThemeManager::instance();
    load(Light, tm.lightThemeName());
    load(Night, tm.nightThemeName());
    fillRoles();
}

StylesPage::~StylesPage() = default;

QString StylesPage::themeName(Mode m) const
{
    return col(m).doc.name;
}

void StylesPage::setTheme(const QString &name)
{
    const Theme *t = SchemeRegistry::instance().theme(name);
    if (!t)
        return;
    setTheme(t->dark ? Night : Light, name);
}

void StylesPage::setTheme(Mode m, const QString &name)
{
    m_cur = m;
    load(m, name);
    fillRoles();
}

void StylesPage::load(Mode m, const QString &name)
{
    StylesColumn &c = col(m);
    const Theme *t = SchemeRegistry::instance().theme(name);
    if (!t)
        return;
    c.doc.name = name;
    c.doc.root = toml::table{};
    readToml(t->sourcePath, &c.doc.root);
    c.doc.builtin = toml::table{};
    c.doc.hasBuiltin = readToml(QStringLiteral(":/themes/%1.toml").arg(name), &c.doc.builtin);

    m_updating = true;
    c.theme->setCurrentIndex(c.theme->findData(name));
    const QString family = QString::fromStdString(c.doc.root["font"]["family"].value_or(std::string()));
    c.systemFont->setChecked(family.isEmpty());
    c.font->setEnabled(!family.isEmpty());
    c.font->setToolTip(family.isEmpty() ? tr("Turn off \"System fixed font\" to pick a font")
                                        : tr("Editor font of this theme"));
    c.font->setCurrentFont(QFont(t->fontFamily));
    c.size->setValue(t->fontSize);
    m_updating = false;
    const bool user = QFileInfo::exists(userFile(name));
    c.resetTheme->setEnabled(user && c.doc.hasBuiltin);
    c.resetTheme->setToolTip(!user               ? tr("The theme has no changes of yours")
                             : c.doc.hasBuiltin ? tr("Delete your copy and use the built-in theme again")
                                                : tr("This theme exists only as your file; delete it in the "
                                                     "config folder"));
    QStringList where;
    for (Mode mode : {Light, Night})
        if (!col(mode).doc.name.isEmpty() && QFileInfo::exists(userFile(col(mode).doc.name)))
            where << QDir::toNativeSeparators(userFile(col(mode).doc.name));
    where.removeDuplicates();
    m_where->setText(where.isEmpty() ? tr("Changes are saved as your copy of the theme in %1")
                                           .arg(QDir::toNativeSeparators(Settings::userThemesDir()))
                                     : tr("Your copies: %1").arg(where.join(QStringLiteral(", "))));
}

void StylesPage::fillRoles()
{
    const QString keep = selectedRole();
    QSet<QString> names;
    for (Mode m : {Light, Night}) {
        ThemeDoc &d = col(m).doc;
        for (const toml::table *tbl : {d.root["roles"].as_table(), d.builtin["roles"].as_table()})
            if (tbl)
                for (const auto &[key, value] : *tbl)
                    names.insert(QString::fromStdString(std::string(key.str())));
    }
    names.insert(QStringLiteral("default"));
    QStringList sorted(names.begin(), names.end());
    sorted.sort();
    sorted.removeAll(QStringLiteral("default"));
    sorted.prepend(QStringLiteral("default"));
    {
        const QSignalBlocker block(m_roles);
        m_roles->clear();
        for (const QString &r : std::as_const(sorted)) {
            auto *item = new QTreeWidgetItem(m_roles, {roleTitle(r), roleTitle(r)});
            item->setData(0, kRoleRole, r);
            item->setToolTip(0, r);
            item->setToolTip(1, r);
        }
        updateItems();
    }
    if (!selectRole(keep) && m_roles->topLevelItemCount() > 0)
        m_roles->setCurrentItem(m_roles->topLevelItem(0));
    updateRoleControls();
}

void StylesPage::updateItems()
{
    m_roles->setHeaderLabels({col(Light).theme->currentText(), col(Night).theme->currentText()});
    for (int i = 0; i < m_roles->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = m_roles->topLevelItem(i);
        for (Mode m : {Light, Night}) {
            const Theme *t = col(m).themeData();
            if (!t)
                continue;
            const RoleStyle rs = t->resolve(item->data(0, kRoleRole).toString());
            item->setForeground(m, *rs.fg);
            item->setBackground(m, *rs.bg);
            QFont f(t->fontFamily);
            f.setBold(*rs.bold);
            f.setItalic(*rs.italic);
            f.setUnderline(*rs.underline);
            item->setFont(m, f);
        }
    }
}

QString StylesPage::selectedRole() const
{
    QTreeWidgetItem *item = m_roles->currentItem();
    return item ? item->data(0, kRoleRole).toString() : QString();
}

bool StylesPage::selectRole(const QString &role)
{
    for (int i = 0; i < m_roles->topLevelItemCount(); ++i)
        if (m_roles->topLevelItem(i)->data(0, kRoleRole).toString() == role) {
            m_roles->setCurrentItem(m_roles->topLevelItem(i));
            m_roles->scrollToItem(m_roles->topLevelItem(i));
            return true;
        }
    return false;
}

void StylesPage::updateRoleControls()
{
    updateRoleControls(Light);
    updateRoleControls(Night);
}

void StylesPage::updateRoleControls(Mode m)
{
    StylesColumn &c = col(m);
    const QString role = selectedRole();
    const Theme *t = c.themeData();
    const bool have = !role.isEmpty() && t;
    for (QWidget *w : std::initializer_list<QWidget *>{c.ownFg, c.fg, c.ownBg, c.bg, c.bold, c.italic, c.underline,
                                                       c.eol, c.ownFont, c.roleFont, c.roleSize, c.preview})
        w->setEnabled(have);
    if (!have)
        return;
    m_updating = true;
    const toml::table *own = c.doc.role(role, false);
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
    c.ownFg->setChecked(fg.has_value());
    c.ownBg->setChecked(bg.has_value());
    showColour(c.fg, fg, *rs.fg);
    showColour(c.bg, bg, *rs.bg);
    c.fg->setToolTip(fg ? tr("Choose the text colour") : tr("Inherited; click to choose an own colour"));
    c.bg->setToolTip(bg ? tr("Choose the background colour") : tr("Inherited; click to choose an own colour"));
    c.bold->setCheckState(flag("bold"));
    c.italic->setCheckState(flag("italic"));
    c.underline->setCheckState(flag("underline"));
    c.eol->setCheckState(flag("eol_filled"));
    const std::optional<std::string> ownFamily = own ? (*own)["font"].value<std::string>() : std::nullopt;
    c.ownFont->setChecked(ownFamily.has_value());
    c.roleFont->setEnabled(ownFamily.has_value());
    c.roleSize->setEnabled(ownFamily.has_value());
    const QString why = tr("Check the box before it to give this style its own font");
    c.roleFont->setToolTip(ownFamily ? tr("Font of this style") : why);
    c.roleSize->setToolTip(ownFamily ? tr("Size of this style") : why);
    c.roleFont->setCurrentFont(QFont(rs.font.value_or(t->fontFamily)));
    c.roleSize->setValue(int(rs.size.value_or(t->fontSize)));
    QFont pf(rs.font.value_or(t->fontFamily));
    pf.setPointSizeF(rs.size.value_or(t->fontSize));
    pf.setBold(*rs.bold);
    pf.setItalic(*rs.italic);
    pf.setUnderline(*rs.underline);
    c.preview->setFont(pf);
    QPalette pal = c.preview->palette();
    pal.setColor(QPalette::Window, *rs.bg);
    pal.setColor(QPalette::WindowText, *rs.fg);
    c.preview->setPalette(pal);
    // "default" has nothing to inherit from: its colours must stay set.
    const bool isDefault = role == QLatin1String("default");
    c.ownFg->setEnabled(!isDefault);
    c.ownBg->setEnabled(!isDefault);
    c.ownFg->setToolTip(isDefault ? tr("The default style always has its own colours")
                                  : tr("Own text colour; off: inherited from the parent style"));
    c.ownBg->setToolTip(isDefault ? c.ownFg->toolTip() : tr("Own background; off: inherited from the parent style"));
    // Reset: only when the theme has a built-in version of this role.
    const bool changed = [&] {
        const toml::table *b = c.doc.builtin["roles"].as_table();
        const toml::node *mine = c.doc.roles()->get(role.toStdString());
        const toml::node *orig = b ? b->get(role.toStdString()) : nullptr;
        if (!mine && !orig)
            return false;
        if (!mine || !orig)
            return true;
        return !(*mine->as_table() == *orig->as_table());
    }();
    c.resetRole->setEnabled(changed && c.doc.hasBuiltin);
    c.resetRole->setToolTip(!c.doc.hasBuiltin ? tr("This theme has no built-in version to reset to")
                            : changed          ? tr("Set this style back to the theme's original")
                                               : tr("The style is as the theme ships it"));
    m_updating = false;
}

void StylesPage::pickColour(Mode m, const QString &field)
{
    m_cur = m;
    const QString role = selectedRole();
    const Theme *t = col(m).themeData();
    if (role.isEmpty() || !t)
        return;
    const RoleStyle rs = t->resolve(role);
    const QColor start = field == QLatin1String("fg") ? *rs.fg : *rs.bg;
    const QColor c = QColorDialog::getColor(start, this, field == QLatin1String("fg") ? tr("Text Colour")
                                                                                       : tr("Background Colour"));
    if (c.isValid())
        setRoleValue(field, c);
    else
        updateRoleControls(m);   // cancelled: the check box goes back
}

void StylesPage::copyColour(const QString &field, bool toNight, bool exact)
{
    const Mode from = toNight ? Light : Night, to = toNight ? Night : Light;
    const QString role = selectedRole();
    const Theme *src = col(from).themeData();
    const Theme *dst = col(to).themeData();
    if (role.isEmpty() || !src || !dst)
        return;
    QVariant value;   // invalid: inherited stays inherited
    if (const toml::table *own = col(from).doc.role(role, false))
        if (auto s = (*own)[field.toStdString()].value<std::string>()) {
            const QColor c(QString::fromStdString(*s));
            value = exact ? c
                          : ColourPair::adapt(c, field == QLatin1String("fg"), *src->resolve(QStringLiteral("default")).bg,
                                              *dst->resolve(QStringLiteral("default")).bg);
        }
    if (role == QLatin1String("default") && !value.isValid())
        return;
    m_cur = to;
    setRoleValue(field, value);
}

void StylesPage::setRoleValue(const QString &field, const QVariant &value)
{
    const QString role = selectedRole();
    if (role.isEmpty())
        return;
    ThemeDoc &d = col(m_cur).doc;
    toml::table *r = d.role(role, true);
    const std::string key = field.toStdString();
    if (!value.isValid())
        r->erase(key);
    else if (value.typeId() == QMetaType::QColor)
        r->insert_or_assign(key, colourName(value.value<QColor>()).toStdString());
    else
        r->insert_or_assign(key, value.toBool());
    if (r->empty() && role != QLatin1String("default"))
        d.roles()->erase(role.toStdString());
    save(m_cur);
}

void StylesPage::setRoleFont(const QString &family, double size)
{
    const QString role = selectedRole();
    if (role.isEmpty())
        return;
    ThemeDoc &d = col(m_cur).doc;
    toml::table *r = d.role(role, true);
    if (family.isEmpty()) {
        r->erase("font");
        r->erase("size");
    } else {
        r->insert_or_assign("font", family.toStdString());
        r->insert_or_assign("size", size);
    }
    if (r->empty() && role != QLatin1String("default"))
        d.roles()->erase(role.toStdString());
    save(m_cur);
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
    StylesColumn &c = col(m_cur);
    toml::table root = c.doc.root;
    if (!root["theme"].as_table())
        root.insert_or_assign("theme", toml::table{});
    toml::table *th = root["theme"].as_table();
    th->insert_or_assign("name", name.toStdString());
    th->insert_or_assign("title", title.toStdString());
    std::ostringstream out;
    out << "# Theme \"" << title.toStdString() << "\", saved from \"" << c.doc.name.toStdString()
        << "\" (Tools > Options > Fonts and Colours > Styles).\n\n"
        << root << '\n';
    const std::string text = out.str();
    QDir().mkpath(Settings::userThemesDir());
    QSaveFile f(userFile(name));
    if (!f.open(QIODevice::WriteOnly) || f.write(text.data(), qint64(text.size())) != qint64(text.size()) || !f.commit())
        return QString();
    SchemeRegistry::instance().load();
    for (Mode m : {Light, Night})
        col(m).theme->addItem(title, name);
    setTheme(m_cur, name);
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
    const Theme *t = SchemeRegistry::instance().theme(name);
    if (!t)
        return QString();
    for (Mode m : {Light, Night})
        if (col(m).theme->findData(name) < 0)
            col(m).theme->addItem(t->title.isEmpty() ? name : t->title, name);
    setTheme(name);
    return name;
}

void StylesPage::setFont(const QString &family, int size)
{
    ThemeDoc &d = col(m_cur).doc;
    if (!d.root["font"].as_table())
        d.root.insert_or_assign("font", toml::table{});
    toml::table *font = d.root["font"].as_table();
    font->insert_or_assign("family", family.toStdString());
    font->insert_or_assign("size", int64_t(size));
    save(m_cur);
}

void StylesPage::resetRole()
{
    ThemeDoc &d = col(m_cur).doc;
    const QString role = selectedRole();
    const toml::table *b = d.builtin["roles"].as_table();
    const toml::node *orig = b ? b->get(role.toStdString()) : nullptr;
    if (orig)
        d.roles()->insert_or_assign(role.toStdString(), *orig->as_table());
    else
        d.roles()->erase(role.toStdString());
    save(m_cur);
}

void StylesPage::resetTheme()
{
    ThemeDoc &d = col(m_cur).doc;
    if (!d.hasBuiltin)
        return;
    QFile::remove(userFile(d.name));
    SchemeRegistry::instance().load();
    load(Light, col(Light).doc.name);
    load(Night, col(Night).doc.name);
    fillRoles();
}

void StylesPage::save(Mode m)
{
    ThemeDoc &d = col(m).doc;
    std::ostringstream out;
    out << "# Your copy of the theme \"" << d.name.toStdString()
        << "\" (Tools > Options > Fonts and Colours > Styles).\n"
        << "# Delete this file (or Reset Theme) to use the built-in theme again.\n\n"
        << d.root << '\n';
    const std::string text = out.str();
    QDir().mkpath(Settings::userThemesDir());
    QSaveFile f(userFile(d.name));
    if (!f.open(QIODevice::WriteOnly) || f.write(text.data(), qint64(text.size())) != qint64(text.size())
        || !f.commit()) {
        QMessageBox::warning(this, tr("Styles"), tr("Could not save the theme: %1").arg(f.errorString()));
        return;
    }
    SchemeRegistry::instance().load();   // editors restyle (themeChanged)
    const QString role = selectedRole();
    load(Light, col(Light).doc.name);   // both: they may be the same theme
    load(Night, col(Night).doc.name);
    fillRoles();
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
