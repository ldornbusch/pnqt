#include "prefs/SchemeOptionsPage.h"

#include "prefs/ColourPair.h"

#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "schemes/lexers/Lexers.h"
#include "settings/Settings.h"

#include <ILexer.h>
#include <toml.hpp>

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QGridLayout>
#include <QGuiApplication>
#include <QToolButton>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSaveFile>
#include <QSet>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <sstream>

namespace Prefs {

namespace {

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

QString builtinFile(const QString &scheme)
{
    return QStringLiteral(":/schemes/%1.toml").arg(scheme);
}

// The lexer's description of a style / keyword sets, from a fresh lexer.
struct LexerInfo {
    QStringList styleNames;   // index = style number
    QStringList styleTags;
    QStringList wordLists;
};

LexerInfo lexerInfo(const QString &lexerName)
{
    LexerInfo info;
    Scintilla::ILexer5 *lexer = PnLexers::create(lexerName.toUtf8().constData());
    if (!lexer)
        return info;
    const int n = std::min(lexer->NamedStyles(), 256);
    for (int i = 0; i < n; ++i) {
        info.styleNames << QString::fromUtf8(lexer->NameOfStyle(i));
        info.styleTags << QString::fromUtf8(lexer->TagsOfStyle(i));
    }
    const QString sets = QString::fromUtf8(lexer->DescribeWordListSets());
    info.wordLists = sets.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    lexer->Release();
    return info;
}

QStringList allRoles()
{
    QSet<QString> roles;
    for (const QString &t : SchemeRegistry::instance().themeNames())
        if (const Theme *theme = SchemeRegistry::instance().theme(t))
            for (auto it = theme->roles.cbegin(); it != theme->roles.cend(); ++it)
                roles.insert(it.key());
    QStringList out(roles.begin(), roles.end());
    out.sort();
    return out;
}

void reloadSchemes()
{
    SchemeRegistry::instance().load();
    emit SchemeRegistry::instance().reloaded();
}

} // namespace

QString SchemeOptionsPage::userFile(const QString &scheme)
{
    return QDir(Settings::userSchemesDir()).filePath(scheme + QStringLiteral(".toml"));
}

SchemeOptionsPage::SchemeOptionsPage(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("prefs.schemeOptions"));
    m_scheme = new QComboBox(this);
    m_scheme->setObjectName(QStringLiteral("advanced.scheme"));
    m_scheme->setToolTip(tr("The scheme to change"));
    std::vector<const Scheme *> schemes;
    for (const Scheme *s : SchemeRegistry::instance().schemes())
        schemes.push_back(s);
    std::sort(schemes.begin(), schemes.end(),
              [](const Scheme *a, const Scheme *b) { return a->title.compare(b->title, Qt::CaseInsensitive) < 0; });
    for (const Scheme *s : schemes)
        m_scheme->addItem(s->title, s->name);
    m_scheme->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_scheme->setMinimumContentsLength(16);

    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("advanced.tabs"));

    // Styles: lexer style -> role.
    auto *stylesPage = new QWidget;
    auto *sv = new QVBoxLayout(stylesPage);
    auto *stylesNote = new QLabel(tr("Each style of the scheme's lexer shows in the colours of a style role "
                                     "(Styles page). Choose a different role for a style here, or give it own colours "
                                     "in this language."), stylesPage);
    stylesNote->setWordWrap(true);
    sv->addWidget(stylesNote);
    m_styles = new QTreeWidget(stylesPage);
    m_styles->setObjectName(QStringLiteral("advanced.styles"));
    m_styles->setRootIsDecorated(false);
    m_styles->setHeaderLabels({tr("Style"), tr("Name"), tr("Role")});
    m_styles->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    sv->addWidget(m_styles, 1);
    auto *roleRow = new QHBoxLayout;
    auto *roleLabel = new QLabel(tr("&Role:"), stylesPage);
    auto *role = new QComboBox(stylesPage);
    role->setObjectName(QStringLiteral("advanced.role"));
    role->setToolTip(tr("Role of the selected style; \"automatic\" takes it from the lexer's description"));
    roleLabel->setBuddy(role);
    roleRow->addWidget(roleLabel);
    roleRow->addWidget(role, 1);
    sv->addLayout(roleRow);
    // PN: colours per scheme. Over the role, for this language only.
    m_ownColours = new QCheckBox(tr("Own &colours for this language"), stylesPage);
    m_ownColours->setObjectName(QStringLiteral("advanced.ownColours"));
    sv->addWidget(m_ownColours);
    auto *cg = new QGridLayout;
    cg->setColumnStretch(1, 1);
    cg->setColumnStretch(3, 1);
    for (int col : {1, 3}) {
        auto *h = new QLabel(QStringLiteral("<b>%1</b>").arg(col == 1 ? tr("Light") : tr("Night")), stylesPage);
        cg->addWidget(h, 0, col);
        m_colourWidgets << h;
    }
    for (int bg = 0; bg < 2; ++bg) {
        const QString field = bg ? QStringLiteral("bg") : QStringLiteral("fg");
        auto *label = new QLabel(bg ? tr("Background:") : tr("Text colour:"), stylesPage);
        cg->addWidget(label, bg + 1, 0);
        m_colourWidgets << label;
        for (int night = 0; night < 2; ++night) {
            auto *b = new QPushButton(stylesPage);
            b->setAutoDefault(false);
            b->setObjectName(QStringLiteral("advanced.%1.%2").arg(night ? QStringLiteral("night") : QStringLiteral("light"), field));
            connect(b, &QPushButton::clicked, this, [this, b, night, field] {
                QTreeWidgetItem *item = m_styles->currentItem();
                if (!item)
                    return;
                const QColor c = QColorDialog::getColor(b->property("pnqtColour").value<QColor>(), this,
                                                        field == QLatin1String("fg") ? tr("Text Colour") : tr("Background Colour"));
                if (c.isValid())
                    setStyleColour(item->data(0, Qt::UserRole).toInt(), night, field, c);
            });
            m_colour[night][bg] = b;
            m_colourWidgets << b;
            cg->addWidget(b, bg + 1, night ? 3 : 1);
        }
        auto *arrows = new QHBoxLayout;
        arrows->setSpacing(0);
        for (bool toNight : {true, false}) {
            QToolButton *a = ColourPair::copyButton(toNight, bg ? tr("background colour") : tr("text colour"), stylesPage);
            a->setObjectName(QStringLiteral("advanced.copy.%1.%2").arg(field, toNight ? QStringLiteral("toNight")
                                                                                   : QStringLiteral("toLight")));
            connect(a, &QToolButton::clicked, this, [this, field, toNight] {
                if (QTreeWidgetItem *item = m_styles->currentItem())
                    copyStyleColour(item->data(0, Qt::UserRole).toInt(), field, toNight,
                                    QGuiApplication::keyboardModifiers() & Qt::ShiftModifier);
            });
            a->setProperty("pnqtTip", a->toolTip());
            arrows->addWidget(a);
            m_colourWidgets << a;
        }
        cg->addLayout(arrows, bg + 1, 2);
    }
    sv->addLayout(cg);
    connect(m_ownColours, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating)
            return;
        if (QTreeWidgetItem *item = m_styles->currentItem())
            setOwnColours(item->data(0, Qt::UserRole).toInt(), on);
    });
    connect(m_styles, &QTreeWidget::currentItemChanged, this, [this] { updateColourControls(); });
    m_tabs->addTab(stylesPage, tr("Styles"));
    connect(m_styles, &QTreeWidget::currentItemChanged, this, [this, role](QTreeWidgetItem *item) {
        const QSignalBlocker block(role);
        role->clear();
        role->setEnabled(item);
        if (!item) {
            role->setToolTip(tr("Select a style first"));
            return;
        }
        role->setToolTip(tr("Role of the selected style; \"automatic\" takes it from the lexer's description"));
        role->addItem(tr("(automatic: %1)").arg(item->data(2, Qt::UserRole + 1).toString()), QString());
        for (const QString &r : allRoles())
            role->addItem(r, r);
        role->setCurrentIndex(std::max(0, role->findData(item->data(2, Qt::UserRole).toString())));
    });
    connect(role, &QComboBox::activated, this, [this, role](int i) {
        if (QTreeWidgetItem *item = m_styles->currentItem())
            setStyleRole(item->data(0, Qt::UserRole).toInt(), role->itemData(i).toString());
    });

    // Keywords.
    auto *kwPage = new QWidget;
    auto *kv = new QVBoxLayout(kwPage);
    auto *setRow = new QHBoxLayout;
    auto *setLabel = new QLabel(tr("&Keyword set:"), kwPage);
    m_set = new QComboBox(kwPage);
    m_set->setObjectName(QStringLiteral("advanced.keywordSet"));
    setLabel->setBuddy(m_set);
    setRow->addWidget(setLabel);
    setRow->addWidget(m_set, 1);
    kv->addLayout(setRow);
    m_words = new QPlainTextEdit(kwPage);
    m_words->setObjectName(QStringLiteral("advanced.keywords"));
    m_words->setToolTip(tr("The words, separated by spaces or line breaks"));
    kv->addWidget(m_words, 1);
    auto *kwButtons = new QHBoxLayout;
    m_sort = new QPushButton(tr("&Sort"), kwPage);
    m_sort->setObjectName(QStringLiteral("advanced.sort"));
    m_sort->setToolTip(tr("Sort the words alphabetically"));
    m_resetKeywords = new QPushButton(tr("R&eset"), kwPage);
    m_resetKeywords->setObjectName(QStringLiteral("advanced.resetKeywords"));
    kwButtons->addWidget(m_sort);
    kwButtons->addWidget(m_resetKeywords);
    kwButtons->addStretch();
    kv->addLayout(kwButtons);
    m_tabs->addTab(kwPage, tr("Keywords"));
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(700);
    connect(m_saveTimer, &QTimer::timeout, this, &SchemeOptionsPage::saveKeywordsNow);
    connect(m_words, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_updating)
            m_saveTimer->start();
    });
    connect(m_set, &QComboBox::currentIndexChanged, this, [this] {
        if (m_updating)
            return;
        saveKeywordsNow();
        fillKeywords();
    });
    connect(m_sort, &QPushButton::clicked, this, &SchemeOptionsPage::sortKeywords);
    connect(m_resetKeywords, &QPushButton::clicked, this, [this] {
        toml::table builtin;
        if (!readToml(builtinFile(m_name), &builtin))
            return;
        const std::string key = std::to_string(m_set->currentIndex());
        const auto words = builtin["keywords"][key].value<std::string>();
        setKeywords(m_set->currentIndex(), words ? QString::fromStdString(*words) : QString());
        fillKeywords();
    });

    // More Options: PN's Override indentation.
    auto *morePage = new QWidget;
    auto *mv = new QVBoxLayout(morePage);
    auto *indent = new QGroupBox(tr("Override indentation"), morePage);
    auto *iv = new QVBoxLayout(indent);
    m_indentNone = new QRadioButton(tr("&Use the defaults (Options > Defaults)"), indent);
    m_indentNone->setObjectName(QStringLiteral("advanced.indent.none"));
    m_indentTabs = new QRadioButton(tr("Indent with &tabs"), indent);
    m_indentTabs->setObjectName(QStringLiteral("advanced.indent.tabs"));
    m_indentSpaces = new QRadioButton(tr("Indent with &spaces"), indent);
    m_indentSpaces->setObjectName(QStringLiteral("advanced.indent.spaces"));
    m_tabWidth = new QSpinBox(indent);
    m_tabWidth->setObjectName(QStringLiteral("advanced.tabWidth"));
    m_tabWidth->setRange(1, 16);
    auto *widthRow = new QHBoxLayout;
    auto *widthLabel = new QLabel(tr("Tab &width:"), indent);
    widthLabel->setBuddy(m_tabWidth);
    widthRow->addWidget(widthLabel);
    widthRow->addWidget(m_tabWidth);
    widthRow->addStretch();
    for (QRadioButton *b : {m_indentNone, m_indentTabs, m_indentSpaces})
        iv->addWidget(b);
    iv->addLayout(widthRow);
    mv->addWidget(indent);
    mv->addStretch();
    m_tabs->addTab(morePage, tr("More Options"));
    auto indentChanged = [this] {
        if (m_updating)
            return;
        setIndentation(m_indentTabs->isChecked()     ? QStringLiteral("tabs")
                       : m_indentSpaces->isChecked() ? QStringLiteral("spaces")
                                                     : QStringLiteral("none"),
                       m_tabWidth->value());
    };
    for (QRadioButton *b : {m_indentNone, m_indentTabs, m_indentSpaces})
        connect(b, &QRadioButton::toggled, this, [indentChanged](bool on) {
            if (on)
                indentChanged();
        });
    connect(m_tabWidth, &QSpinBox::valueChanged, this, indentChanged);

    m_resetScheme = new QPushButton(tr("Reset &Scheme"), this);
    m_resetScheme->setObjectName(QStringLiteral("advanced.resetScheme"));
    connect(m_resetScheme, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Advanced"), tr("Delete your changes to the scheme \"%1\"?").arg(m_scheme->currentText()))
            == QMessageBox::Yes)
            resetScheme();
    });
    m_where = new QLabel(this);
    m_where->setWordWrap(true);
    m_where->setObjectName(QStringLiteral("advanced.where"));

    auto *top = new QHBoxLayout;
    auto *schemeLabel = new QLabel(tr("S&cheme:"), this);
    schemeLabel->setBuddy(m_scheme);
    top->addWidget(schemeLabel);
    top->addWidget(m_scheme, 1);
    top->addWidget(m_resetScheme);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(m_tabs, 1);
    layout->addWidget(m_where);

    connect(m_scheme, &QComboBox::activated, this, [this](int i) {
        saveKeywordsNow();
        setScheme(m_scheme->itemData(i).toString());
    });
    const int textAt = m_scheme->findData(QStringLiteral("cpp"));
    setScheme(m_scheme->itemData(std::max(0, textAt)).toString());
}

void SchemeOptionsPage::setScheme(const QString &name)
{
    m_name = name;
    const QSignalBlocker block(m_scheme);
    m_scheme->setCurrentIndex(m_scheme->findData(name));
    load();
}

void SchemeOptionsPage::load()
{
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    if (!s)
        return;
    fillStyles();
    m_updating = true;
    const LexerInfo info = lexerInfo(s->lexer);
    const int keep = m_set->currentIndex();
    m_set->clear();
    for (int i = 0; i < std::max<qsizetype>(info.wordLists.size(), s->keywords.size()); ++i)
        m_set->addItem(i < info.wordLists.size() ? QStringLiteral("%1: %2").arg(i).arg(info.wordLists[i])
                                                 : tr("%1: (not used by the lexer)").arg(i));
    m_set->setCurrentIndex(std::clamp(keep, 0, std::max(0, m_set->count() - 1)));
    const bool hasSets = m_set->count() > 0;
    for (QWidget *w : std::initializer_list<QWidget *>{m_set, m_words, m_sort, m_resetKeywords})
        w->setEnabled(hasSets);
    if (!hasSets)
        m_words->setToolTip(tr("The lexer of this scheme has no keyword sets"));
    m_updating = false;
    fillKeywords();

    m_updating = true;
    m_indentNone->setChecked(!s->useTabs);
    m_indentTabs->setChecked(s->useTabs && *s->useTabs);
    m_indentSpaces->setChecked(s->useTabs && !*s->useTabs);
    m_tabWidth->setValue(s->tabWidth > 0 ? s->tabWidth : 4);
    m_tabWidth->setEnabled(s->useTabs.has_value());
    m_tabWidth->setToolTip(s->useTabs ? tr("Tab width for this scheme")
                                      : tr("Choose tabs or spaces first; else the default tab width applies"));
    m_updating = false;

    const bool user = QFileInfo::exists(userFile(m_name));
    const bool builtin = QFileInfo::exists(builtinFile(m_name));
    m_resetScheme->setEnabled(user && builtin);
    m_resetScheme->setToolTip(!user    ? tr("The scheme has no changes of yours")
                              : builtin ? tr("Delete your copy and use the built-in scheme again")
                                        : tr("This scheme exists only as your file; delete it in the config folder"));
    m_where->setText(user ? tr("Your copy of this scheme: %1").arg(QDir::toNativeSeparators(userFile(m_name)))
                          : tr("Changes are saved as your copy of the scheme in %1")
                                .arg(QDir::toNativeSeparators(Settings::userSchemesDir())));
}

void SchemeOptionsPage::fillStyles()
{
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    const Theme *theme = ThemeManager::instance().currentTheme();
    const int keep = m_styles->currentItem() ? m_styles->currentItem()->data(0, Qt::UserRole).toInt() : -1;
    m_styles->blockSignals(true);
    m_styles->clear();
    m_styles->blockSignals(false);
    if (!s)
        return;
    m_styles->blockSignals(true);
    const LexerInfo info = lexerInfo(s->lexer);
    QTreeWidgetItem *select = nullptr;
    for (int i = 0; i < info.styleNames.size(); ++i) {
        if (i >= 32 && i <= 39)
            continue;   // Scintilla's predefined styles
        const QString automatic = roleFromLexerTags(info.styleTags.value(i));
        const QString own = s->styles.value(i);
        const QString role = own.isEmpty() ? automatic : own;
        auto *item = new QTreeWidgetItem(m_styles, {QString::number(i), info.styleNames[i],
                                                    own.isEmpty() ? tr("%1 (automatic)").arg(role) : role});
        item->setData(0, Qt::UserRole, i);
        item->setData(2, Qt::UserRole, own);
        item->setData(2, Qt::UserRole + 1, automatic);
        item->setToolTip(1, info.styleTags.value(i));
        if (theme) {
            RoleStyle rs = theme->resolve(role);
            if (const auto own = s->colours[theme->dark ? 1 : 0].constFind(i); own != s->colours[theme->dark ? 1 : 0].cend()) {
                RoleStyle mine = *own;
                mine.inheritFrom(rs);
                rs = mine;
            }
            item->setForeground(2, *rs.fg);
            item->setBackground(2, *rs.bg);
        }
        if (i == keep)
            select = item;
    }
    m_styles->blockSignals(false);
    m_styles->setCurrentItem(nullptr);
    m_styles->setCurrentItem(select ? select : m_styles->topLevelItem(0));
}

void SchemeOptionsPage::fillKeywords()
{
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    m_updating = true;
    const int set = m_set->currentIndex();
    m_words->setPlainText(s && set >= 0 && set < s->keywords.size() ? s->keywords[set].simplified() : QString());
    toml::table builtin;
    const bool hasBuiltin = readToml(builtinFile(m_name), &builtin);
    const auto orig = builtin["keywords"][std::to_string(std::max(0, set))].value<std::string>();
    const bool same = QString::fromStdString(orig.value_or(std::string())).simplified() == m_words->toPlainText().simplified();
    m_resetKeywords->setEnabled(hasBuiltin && !same);
    m_resetKeywords->setToolTip(!hasBuiltin ? tr("This scheme has no built-in version")
                                : same      ? tr("The keywords are as the scheme ships them")
                                            : tr("Back to the built-in keywords of this set"));
    m_updating = false;
}

void SchemeOptionsPage::saveKeywordsNow()
{
    m_saveTimer->stop();
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    const int set = m_set->currentIndex();
    if (!s || set < 0)
        return;
    const QString now = m_words->toPlainText().simplified();
    if (now == (set < s->keywords.size() ? s->keywords[set].simplified() : QString()))
        return;
    setKeywords(set, now);
}

bool SchemeOptionsPage::write(const std::function<void(void *)> &edit)
{
    toml::table root;
    const QString user = userFile(m_name);
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    if (!readToml(user, &root) && !readToml(builtinFile(m_name), &root) && !(s && readToml(s->sourcePath, &root)))
        return false;
    edit(&root);
    std::ostringstream out;
    out << "# Your copy of the scheme \"" << m_name.toStdString()
        << "\" (Tools > Options > Fonts and Colours > Advanced).\n"
        << "# Delete this file (or Reset Scheme) to use the built-in scheme again.\n\n"
        << root << '\n';
    const std::string text = out.str();
    QDir().mkpath(Settings::userSchemesDir());
    QSaveFile f(user);
    if (!f.open(QIODevice::WriteOnly) || f.write(text.data(), qint64(text.size())) != qint64(text.size()) || !f.commit()) {
        QMessageBox::warning(this, tr("Advanced"), tr("Could not save the scheme: %1").arg(f.errorString()));
        return false;
    }
    reloadSchemes();
    load();
    return true;
}

static toml::table *subTable(toml::table *root, const char *name)
{
    if (!(*root)[name].as_table())
        root->insert_or_assign(name, toml::table{});
    return (*root)[name].as_table();
}

void SchemeOptionsPage::setKeywords(int set, const QString &words)
{
    write([set, words](void *p) {
        subTable(static_cast<toml::table *>(p), "keywords")
            ->insert_or_assign(std::to_string(set), words.simplified().toStdString());
    });
}

void SchemeOptionsPage::sortKeywords()
{
    QStringList words = m_words->toPlainText().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    words.sort(Qt::CaseInsensitive);
    words.removeDuplicates();
    m_words->setPlainText(words.join(QLatin1Char(' ')));
    saveKeywordsNow();
}

void SchemeOptionsPage::setStyleRole(int style, const QString &role)
{
    write([style, role](void *p) {
        toml::table *styles = subTable(static_cast<toml::table *>(p), "styles");
        const std::string key = std::to_string(style);
        if (role.isEmpty())
            styles->erase(key);
        else
            styles->insert_or_assign(key, role.toStdString());
    });
}

namespace {

// The light or night theme in use.
const Theme *modeTheme(bool night)
{
    const ThemeManager &tm = ThemeManager::instance();
    return SchemeRegistry::instance().theme(night ? tm.nightThemeName() : tm.lightThemeName());
}

QString roleOfStyle(const Scheme *s, int style)
{
    const QString own = s->styles.value(style);
    if (!own.isEmpty())
        return own;
    const LexerInfo info = lexerInfo(s->lexer);
    return roleFromLexerTags(info.styleTags.value(style));
}

// The colour a style shows in a mode: own colour, else the role's.
QColor effectiveColour(const Scheme *s, int style, bool night, bool bg)
{
    const auto &own = s->colours[night ? 1 : 0];
    if (const auto it = own.constFind(style); it != own.cend()) {
        const std::optional<QColor> &c = bg ? it->bg : it->fg;
        if (c)
            return *c;
    }
    const Theme *t = modeTheme(night);
    if (!t)
        return bg ? QColor(Qt::white) : QColor(Qt::black);
    const RoleStyle rs = t->resolve(roleOfStyle(s, style));
    return bg ? *rs.bg : *rs.fg;
}

} // namespace

void SchemeOptionsPage::setOwnColours(int style, bool on)
{
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    if (!s)
        return;
    // On: both modes start from what the style shows now.
    QColor start[2][2];
    for (int night = 0; night < 2; ++night)
        for (int bg = 0; bg < 2; ++bg)
            start[night][bg] = effectiveColour(s, style, night, bg);
    write([style, on, start](void *p) {
        toml::table *colours = subTable(static_cast<toml::table *>(p), "colours");
        for (int night = 0; night < 2; ++night) {
            toml::table *mode = subTable(colours, night ? "night" : "light");
            const std::string key = std::to_string(style);
            if (!on) {
                mode->erase(key);
                continue;
            }
            toml::table t;
            t.is_inline(true);
            t.insert_or_assign("fg", start[night][0].name().toStdString());
            t.insert_or_assign("bg", start[night][1].name().toStdString());
            mode->insert_or_assign(key, std::move(t));
        }
        if ((*colours)["light"].as_table()->empty() && (*colours)["night"].as_table()->empty())
            static_cast<toml::table *>(p)->erase("colours");
    });
}

void SchemeOptionsPage::setStyleColour(int style, bool night, const QString &field, const QColor &colour)
{
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    if (!s)
        return;
    const bool had = s->colours[0].contains(style) || s->colours[1].contains(style);
    if (!had)
        setOwnColours(style, true);
    write([style, night, field, colour](void *p) {
        toml::table *mode = subTable(subTable(static_cast<toml::table *>(p), "colours"), night ? "night" : "light");
        const std::string key = std::to_string(style);
        if (!mode->get(key)) {
            toml::table t;
            t.is_inline(true);
            mode->insert_or_assign(key, std::move(t));
        }
        mode->get(key)->as_table()->insert_or_assign(field.toStdString(), colour.name().toStdString());
    });
}

void SchemeOptionsPage::copyStyleColour(int style, const QString &field, bool toNight, bool exact)
{
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    const Theme *from = modeTheme(!toNight), *to = modeTheme(toNight);
    if (!s || !from || !to)
        return;
    const bool bg = field == QLatin1String("bg");
    QColor c = effectiveColour(s, style, !toNight, bg);
    if (!exact)
        c = ColourPair::adapt(c, !bg, *from->resolve(QStringLiteral("default")).bg, *to->resolve(QStringLiteral("default")).bg);
    setStyleColour(style, toNight, field, c);
}

void SchemeOptionsPage::updateColourControls()
{
    const Scheme *s = SchemeRegistry::instance().scheme(m_name);
    QTreeWidgetItem *item = m_styles->currentItem();
    const int style = item ? item->data(0, Qt::UserRole).toInt() : -1;
    const bool own = s && item && (s->colours[0].contains(style) || s->colours[1].contains(style));
    m_updating = true;
    m_ownColours->setEnabled(s && item);
    m_ownColours->setChecked(own);
    m_ownColours->setToolTip(!item ? tr("Select a style first")
                                   : tr("Give this style its own light and night colours in this language only; "
                                        "off: the colours of its role (Styles page)"));
    m_updating = false;
    const QString why = !item ? tr("Select a style first")
                              : tr("Check \"Own colours for this language\" to change the colours here");
    for (QWidget *w : std::as_const(m_colourWidgets)) {
        w->setEnabled(own);
        if (auto *a = qobject_cast<QToolButton *>(w))
            a->setToolTip(own ? a->property("pnqtTip").toString() : why);
    }
    for (int night = 0; night < 2; ++night)
        for (int bg = 0; bg < 2; ++bg) {
            QPushButton *b = m_colour[night][bg];
            const QColor c = s && item ? effectiveColour(s, style, night, bg) : QColor();
            QPixmap pm(28, 14);
            pm.fill(c.isValid() ? c : Qt::transparent);
            b->setIcon(QIcon(pm));
            b->setText(c.isValid() ? c.name() : QString());
            b->setProperty("pnqtColour", c);
            b->setToolTip(own ? (bg ? tr("Choose the background colour") : tr("Choose the text colour")) : why);
        }
}

void SchemeOptionsPage::setIndentation(const QString &mode, int width)
{
    write([mode, width](void *p) {
        toml::table *head = subTable(static_cast<toml::table *>(p), "scheme");
        if (mode == QLatin1String("none")) {
            head->erase("use_tabs");
            head->erase("tab_width");
        } else {
            head->insert_or_assign("use_tabs", mode == QLatin1String("tabs"));
            head->insert_or_assign("tab_width", int64_t(width));
        }
    });
}

void SchemeOptionsPage::resetScheme()
{
    if (!QFileInfo::exists(builtinFile(m_name)))
        return;
    QFile::remove(userFile(m_name));
    reloadSchemes();
    load();
}

CustomPage SchemeOptionsPage::customPage()
{
    CustomPage page;
    page.create = [](QWidget *parent) {
        auto *p = new SchemeOptionsPage(parent);
        // Cancel in the Options dialog puts the scheme files back.
        if (auto *dlg = qobject_cast<QDialog *>(parent->window())) {
            QHash<QString, QByteArray> before;   // null: there was no user file
            for (const Scheme *s : SchemeRegistry::instance().schemes()) {
                QFile f(userFile(s->name));
                before.insert(s->name, f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray());
            }
            QObject::connect(dlg, &QDialog::accepted, p, [p] { p->saveKeywordsNow(); });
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
                    reloadSchemes();
            });
        }
        return p;
    };
    page.entries = [] {
        return QList<SearchEntry>{
            {{}, QStringLiteral("advanced.keywords"), tr("Keywords of a scheme"),
             tr("keywords keyword sets reserved words per scheme language sort")},
            {{}, QStringLiteral("advanced.styles"), tr("Styles of a scheme"),
             tr("scheme styles lexer style role per scheme language colours")},
            {{}, QStringLiteral("advanced.indent.tabs"), tr("Override indentation"),
             tr("override indentation tabs spaces tab width per scheme language")}};
    };
    return page;
}

} // namespace Prefs
