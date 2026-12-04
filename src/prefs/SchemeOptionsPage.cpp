#include "prefs/SchemeOptionsPage.h"

#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "schemes/lexers/Lexers.h"
#include "settings/Settings.h"

#include <ILexer.h>
#include <toml.hpp>

#include <QComboBox>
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
                                     "(Styles page). Choose a different role for a style here."), stylesPage);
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
            const RoleStyle rs = theme->resolve(role);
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
