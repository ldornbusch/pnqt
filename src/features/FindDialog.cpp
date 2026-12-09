#include "features/FindDialog.h"
#include "app/CommandText.h"
#include "schemes/StyleApplier.h"
#include "prefs/Registry.h"

#include "help/HelpContext.h"

#include "settings/Settings.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QStandardItemModel>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

constexpr int kHistorySize = 20;
constexpr int kSpecialWhere = 4;   // fixed "Find where" entries before the history

QStringList comboItems(const QComboBox *c)
{
    QStringList out;
    for (int i = 0; i < c->count(); ++i)
        out << c->itemText(i);
    return out;
}

void addToHistory(QComboBox *c)
{
    const QString text = c->currentText();
    if (text.isEmpty())
        return;
    QStringList items = comboItems(c);
    items.removeAll(text);
    items.prepend(text);
    while (items.size() > kHistorySize)
        items.removeLast();
    c->blockSignals(true);
    c->clear();
    c->addItems(items);
    c->setCurrentIndex(0);
    c->blockSignals(false);
}

} // namespace

FindDialog::FindDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Find"));
    setObjectName(QStringLiteral("dialog.find"));

    m_tabs = new QTabBar(this);
    m_tabs->setObjectName(QStringLiteral("find.tabs"));
    m_tabs->addTab(tr("Find"));
    m_tabs->addTab(tr("Replace"));
    m_tabs->addTab(tr("Find in Files"));
    m_tabs->addTab(tr("Replace in Files"));
    m_tabs->setExpanding(false);
    m_tabs->setDrawBase(true);

    m_find = new QComboBox(this);
    m_find->setObjectName(QStringLiteral("find.what"));
    m_find->setEditable(true);
    m_find->setInsertPolicy(QComboBox::NoInsert);
    m_find->setMinimumWidth(280);
    m_find->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_replace = new QComboBox(this);
    m_replace->setObjectName(QStringLiteral("find.replaceWith"));
    m_replace->setEditable(true);
    m_replace->setInsertPolicy(QComboBox::NoInsert);
    m_replace->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *findLabel = new QLabel(tr("Fi&nd what:"), this);
    findLabel->setBuddy(m_find);
    m_replaceLabel = new QLabel(tr("Re&place with:"), this);
    m_replaceLabel->setBuddy(m_replace);
    m_replaceHelper = helperButton(m_replace, true);

    // Find in Files: where and which files (PN's FindEx rows).
    m_where = new QComboBox(this);
    m_where->setObjectName(QStringLiteral("find.where"));
    m_where->setEditable(true);
    m_where->setInsertPolicy(QComboBox::NoInsert);
    m_where->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_where->addItem(tr("Current File"), int(Where::CurrentFile));
    m_where->addItem(tr("Current Folder"), int(Where::CurrentFolder));
    m_where->addItem(tr("Current Project Files"), int(Where::CurrentProject));
    m_where->addItem(tr("All Open Files"), int(Where::OpenFiles));
    m_where->setToolTip(tr("Where to search: the current file, its folder, all open files, or a folder you type or browse to"));
    m_whereLabel = new QLabel(tr("Find w&here:"), this);
    m_whereLabel->setBuddy(m_where);
    m_browse = new QToolButton(this);
    m_browse->setObjectName(QStringLiteral("find.browse"));
    m_browse->setText(QStringLiteral("..."));
    m_browse->setToolTip(tr("Choose the folder to search"));
    connect(m_browse, &QToolButton::clicked, this, [this] {
        const QString start = where() == Where::Path ? wherePath() : QString();
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Find in Folder"), start);
        if (!dir.isEmpty())
            m_where->setEditText(QDir::toNativeSeparators(dir));
    });
    m_types = new QComboBox(this);
    m_types->setObjectName(QStringLiteral("find.fileTypes"));
    m_types->setEditable(true);
    m_types->setInsertPolicy(QComboBox::NoInsert);
    m_types->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_types->setToolTip(tr("File name masks separated by ; (e.g. *.cpp;*.h). *.* searches all files"));
    m_typesLabel = new QLabel(tr("File &types:"), this);
    m_typesLabel->setBuddy(m_types);

    auto *fields = new QGridLayout;
    fields->addWidget(findLabel, 0, 0);
    fields->addWidget(m_find, 0, 1);
    fields->addWidget(helperButton(m_find, false), 0, 2);
    fields->addWidget(m_replaceLabel, 1, 0);
    fields->addWidget(m_replace, 1, 1);
    fields->addWidget(m_replaceHelper, 1, 2);
    fields->addWidget(m_whereLabel, 2, 0);
    fields->addWidget(m_where, 2, 1);
    fields->addWidget(m_browse, 2, 2);
    fields->addWidget(m_typesLabel, 3, 0);
    fields->addWidget(m_types, 3, 1);
    fields->setColumnStretch(1, 1);

    m_wholeWord = new QCheckBox(tr("Match &whole word only"), this);
    m_matchCase = new QCheckBox(tr("Match &case"), this);
    m_regex = new QCheckBox(tr("Regular e&xpression"), this);
    m_backslashes = new QCheckBox(tr("Allow &backslash expressions"), this);
    m_searchUp = new QCheckBox(tr("Search &up"), this);
    m_wholeWord->setObjectName(QStringLiteral("find.wholeWord"));
    m_matchCase->setObjectName(QStringLiteral("find.matchCase"));
    m_regex->setObjectName(QStringLiteral("find.regex"));
    m_regex->setToolTip(tr("Perl-compatible regular expressions (PCRE): \\d \\w \\s \\b, look-ahead and look-behind, "
                           "named groups (?<name>...), \\< \\> word start/end.\n"
                           "Replace with: \\1 or $1, ${name}, $& (whole match), \\n \\t, \\U...\\E / \\L...\\E change case"));
    m_backslashes->setObjectName(QStringLiteral("find.backslashes"));
    m_searchUp->setObjectName(QStringLiteral("find.searchUp"));
    m_subfolders = new QCheckBox(tr("Search sub&directories"), this);
    m_subfolders->setObjectName(QStringLiteral("find.subfolders"));
    m_hidden = new QCheckBox(tr("Include &hidden"), this);
    m_hidden->setObjectName(QStringLiteral("find.includeHidden"));
    m_hidden->setToolTip(tr("Also search hidden files and folders (names starting with a dot, e.g. .git)"));
    m_backups = new QCheckBox(tr("&Keep backup copies (.bak)"), this);
    m_backups->setObjectName(QStringLiteral("find.backups"));
    m_backups->setToolTip(tr("Before a file on disk is changed, save the original next to it as <name>.bak"));
    m_backslashes->setToolTip(tr("\\n, \\r, \\t, \\\\ and \\xHH in the find and replace text"));
    connect(m_regex, &QCheckBox::toggled, m_backslashes, [this](bool on) { m_backslashes->setEnabled(!on); });
    auto *checks = new QVBoxLayout;
    for (QCheckBox *c : {m_wholeWord, m_matchCase, m_regex, m_backslashes, m_searchUp, m_subfolders, m_hidden, m_backups})
        checks->addWidget(c);
    checks->addStretch();

    auto *scopeBox = new QGroupBox(tr("Search"), this);
    m_scopeBox = scopeBox;
    m_scopeDoc = new QRadioButton(tr("Current &document"), scopeBox);
    m_scopeAll = new QRadioButton(tr("&All open documents"), scopeBox);
    m_scopeProject = new QRadioButton(tr("Current pro&ject"), scopeBox);
    m_scopeSelection = new QRadioButton(tr("In &selection"), scopeBox);
    m_scopeDoc->setChecked(true);
    m_scopeDoc->setObjectName(QStringLiteral("find.scope.document"));
    m_scopeAll->setObjectName(QStringLiteral("find.scope.allDocuments"));
    m_scopeProject->setObjectName(QStringLiteral("find.scope.project"));
    m_scopeSelection->setObjectName(QStringLiteral("find.scope.selection"));
    auto *scopeLayout = new QVBoxLayout(scopeBox);
    for (QRadioButton *r : {m_scopeDoc, m_scopeAll, m_scopeProject, m_scopeSelection})
        scopeLayout->addWidget(r);

    auto *options = new QHBoxLayout;
    options->addLayout(checks);
    options->addWidget(scopeBox);

    m_findNext = new QPushButton(tr("&Find Next"), this);
    m_markAll = new QPushButton(tr("&Mark All"), this);
    m_replaceBtn = new QPushButton(tr("&Replace"), this);
    m_replaceAll = new QPushButton(tr("Replace &All"), this);
    auto *close = new QPushButton(tr("Close"), this);
    m_findNext->setObjectName(QStringLiteral("find.findNext"));
    m_markAll->setObjectName(QStringLiteral("find.markAll"));
    m_replaceBtn->setObjectName(QStringLiteral("find.replace"));
    m_replaceAll->setObjectName(QStringLiteral("find.replaceAll"));
    m_findNext->setDefault(true);
    connect(m_findNext, &QPushButton::clicked, this, [this] {
        rememberHistory();
        if (mode() == Mode::FindInFiles) {
            emit findInFilesRequested();
            return;
        }
        if (mode() == Mode::ReplaceInFiles) {
            emit replaceInFilesRequested(false);
            return;
        }
        emit findNextRequested();
        if (Prefs::flag(QStringLiteral("find.hideOnFindNext")))
            hide();
    });
    connect(m_markAll, &QPushButton::clicked, this, [this] { rememberHistory(); emit markAllRequested(); });
    connect(m_replaceBtn, &QPushButton::clicked, this, [this] { rememberHistory(); emit replaceRequested(); });
    connect(m_replaceAll, &QPushButton::clicked, this, [this] {
        rememberHistory();
        if (mode() == Mode::ReplaceInFiles)
            emit replaceInFilesRequested(true);
        else
            emit replaceAllRequested();
    });
    connect(close, &QPushButton::clicked, this, &QDialog::hide);
    CommandText::keepToolTip(close, [] {
        return tr("Close the dialog (Esc); Find Next%1 searches again").arg(CommandText::suffix(QStringLiteral("search.findNext")));
    });
    auto *help = new QPushButton(tr("Help"), this);
    help->setObjectName(QStringLiteral("dialog.help"));
    help->setToolTip(tr("Help for this dialog (F1)"));
    help->setAutoDefault(false);
    connect(help, &QPushButton::clicked, this, [this] { Help::Context::showFor(this); });
    auto *buttons = new QVBoxLayout;
    for (QPushButton *b : {m_findNext, m_markAll, m_replaceBtn, m_replaceAll, close, help})
        buttons->addWidget(b);
    buttons->addStretch();

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("find.status"));

    auto *left = new QVBoxLayout;
    left->addLayout(fields);
    left->addLayout(options);
    auto *body = new QHBoxLayout;
    body->addLayout(left, 1);
    body->addLayout(buttons);
    auto *root = new QVBoxLayout(this);
    root->addWidget(m_tabs);
    root->addLayout(body);
    root->addWidget(m_status);

    connect(m_tabs, &QTabBar::currentChanged, this, &FindDialog::updateForMode);
    loadSettings();
    updateForMode();
}

QToolButton *FindDialog::helperButton(QComboBox *target, bool forReplace)
{
    auto *b = new QToolButton(this);
    b->setText(QStringLiteral("▸"));
    b->setToolTip(forReplace ? tr("Insert a replacement token") : tr("Insert a regular expression"));
    b->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(b);
    struct Item { const char *token; const char *text; };
    static const Item findItems[] = {
        {".", "Any character"},       {"*", "Zero or more"},       {"+", "One or more"},
        {"?", "Zero or one"},         {"^", "Beginning of line"},  {"$", "End of line"},
        {"[]", "Any one character in the set"}, {"[^]", "Any one character not in the set"},
        {"|", "Or"},                  {"()", "Group"},             {"\\b", "Word boundary"},
        {"\\d", "Digit"},             {"\\s", "Whitespace"},       {"\\w", "Word character"},
        {"\\t", "Tab"},                {"(?!)", "Not (the following does not match)"},
    };
    // PN: Tagged Expression 1-9.
    static const Item replaceItems[] = {
        {"\\0", "Whole match"},           {"\\1", "Tagged Expression 1"}, {"\\2", "Tagged Expression 2"},
        {"\\3", "Tagged Expression 3"},   {"\\4", "Tagged Expression 4"}, {"\\5", "Tagged Expression 5"},
        {"\\6", "Tagged Expression 6"},   {"\\7", "Tagged Expression 7"}, {"\\8", "Tagged Expression 8"},
        {"\\9", "Tagged Expression 9"},   {"\\n", "Line feed"},           {"\\t", "Tab"},
    };
    const Item *items = forReplace ? replaceItems : findItems;
    const int n = forReplace ? int(std::size(replaceItems)) : int(std::size(findItems));
    for (int i = 0; i < n; ++i) {
        const QString token = QString::fromLatin1(items[i].token);
        QAction *a = menu->addAction(QStringLiteral("%1\t%2").arg(token, tr(items[i].text)));
        connect(a, &QAction::triggered, this, [this, target, token] {
            QLineEdit *le = target->lineEdit();
            le->insert(token);
            if (token.size() == 2 && (token == QLatin1String("[]") || token == QLatin1String("()")))
                le->cursorBackward(false);
            else if (token == QLatin1String("[^]"))
                le->cursorBackward(false);
            else if (token == QLatin1String("(?!)"))
                le->cursorBackward(false);
            m_regex->setChecked(true);
            target->setFocus();
        });
    }
    b->setMenu(menu);
    return b;
}

void FindDialog::showMode(Mode mode, const QString &findText, bool hasMultiLineSelection)
{
    m_tabs->setCurrentIndex(int(mode));
    updateForMode();
    if (!findText.isEmpty())
        m_find->setEditText(findText);
    if (hasMultiLineSelection)
        m_scopeSelection->setChecked(true);
    else if (m_scopeSelection->isChecked())
        m_scopeDoc->setChecked(true);
    setStatus(QString());
    show();
    raise();
    activateWindow();
    m_find->setFocus();
    m_find->lineEdit()->selectAll();
}

FindDialog::Mode FindDialog::mode() const
{
    return Mode(m_tabs->currentIndex());
}

FindDialog::Scope FindDialog::scope() const
{
    if (m_scopeAll->isChecked())
        return Scope::AllDocuments;
    if (m_scopeProject->isChecked())
        return Scope::CurrentProject;
    if (m_scopeSelection->isChecked())
        return Scope::Selection;
    return Scope::CurrentDocument;
}

Search::Options FindDialog::options() const
{
    Search::Options o;
    o.findText = m_find->currentText();
    o.replaceText = m_replace->currentText();
    o.matchCase = m_matchCase->isChecked();
    o.wholeWord = m_wholeWord->isChecked();
    o.regex = m_regex->isChecked();
    o.backslashes = m_backslashes->isChecked() && !o.regex;
    o.searchUp = m_searchUp->isChecked();
    o.inSelection = scope() == Scope::Selection;
    return o;
}

void FindDialog::setProjectAvailable(bool available, const QString &reason)
{
    if (auto *model = qobject_cast<QStandardItemModel *>(m_where->model())) {
        QStandardItem *project = model->item(2);
        project->setEnabled(available);
        project->setToolTip(available ? tr("All files of the active project (magic folders included)") : reason);
        if (!available && where() == Where::CurrentProject)
            m_where->setCurrentIndex(1);
    }
    m_scopeProject->setEnabled(available);
    m_scopeProject->setToolTip(available ? tr("The open documents that belong to the active project") : reason);
    if (!available && m_scopeProject->isChecked())
        m_scopeDoc->setChecked(true);
}

FindDialog::Where FindDialog::where() const
{
    const QString text = m_where->currentText();
    for (int i = 0; i < kSpecialWhere; ++i)
        if (m_where->itemText(i) == text)
            return Where(m_where->itemData(i).toInt());
    return Where::Path;
}

QString FindDialog::wherePath() const
{
    return QDir::fromNativeSeparators(m_where->currentText().trimmed());
}

QString FindDialog::fileTypes() const
{
    return m_types->currentText().trimmed();
}

bool FindDialog::subfolders() const
{
    return m_subfolders->isChecked();
}

bool FindDialog::includeHidden() const
{
    return m_hidden->isChecked();
}

bool FindDialog::backups() const
{
    return m_backups->isChecked();
}

void FindDialog::setStatus(const QString &text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? StyleApplier::messageStyle(StyleApplier::Message::Error) : QString());
}

void FindDialog::rememberHistory()
{
    addToHistory(m_find);
    if (mode() == Mode::Replace || mode() == Mode::ReplaceInFiles)
        addToHistory(m_replace);
    if (mode() == Mode::FindInFiles || mode() == Mode::ReplaceInFiles) {
        addToHistory(m_types);
        if (where() == Where::Path && !wherePath().isEmpty()) {
            // Paths go after the fixed entries.
            const QString text = m_where->currentText();
            for (int i = m_where->count() - 1; i >= kSpecialWhere; --i)
                if (m_where->itemText(i) == text)
                    m_where->removeItem(i);
            m_where->insertItem(kSpecialWhere, text);
            while (m_where->count() > kSpecialWhere + kHistorySize)
                m_where->removeItem(m_where->count() - 1);
            m_where->setCurrentIndex(kSpecialWhere);
        }
    }
    saveSettings();
}

void FindDialog::updateForMode()
{
    const bool replace = mode() == Mode::Replace || mode() == Mode::ReplaceInFiles;
    const bool files = mode() == Mode::FindInFiles || mode() == Mode::ReplaceInFiles;
    const QString titles[] = {tr("Find"), tr("Replace"), tr("Find in Files"), tr("Replace in Files")};
    setWindowTitle(titles[int(mode())]);
    m_backups->setVisible(mode() == Mode::ReplaceInFiles);
    for (QWidget *w : std::initializer_list<QWidget *>{m_whereLabel, m_where, m_browse, m_typesLabel, m_types,
                                                       m_subfolders, m_hidden})
        w->setVisible(files);
    m_searchUp->setVisible(!files);
    m_scopeBox->setVisible(!files);
    m_findNext->setText(files ? tr("&Find All") : tr("&Find Next"));
    m_replaceLabel->setVisible(replace);
    m_replace->setVisible(replace);
    m_replaceHelper->setVisible(replace);
    m_markAll->setVisible(!replace && !files);
    m_replaceBtn->setVisible(replace && !files);
    m_findNext->setToolTip(mode() == Mode::ReplaceInFiles
                               ? tr("List every change in Find Results with a tick box, to review before replacing")
                               : QString());
    m_replaceAll->setToolTip(mode() == Mode::ReplaceInFiles ? tr("Replace everything at once, without a preview")
                                                            : QString());
    m_replaceAll->setVisible(replace);
    adjustSize();
}

void FindDialog::changeEvent(QEvent *event)
{
    // PN: the dialog turns semi-transparent while the editor has focus.
    if (event->type() == QEvent::ActivationChange) {
        const bool transparent = Prefs::flag(QStringLiteral("find.transparent"));
        setWindowOpacity(isActiveWindow() || !transparent ? 1.0 : 0.75);
    }
    QDialog::changeEvent(event);
}

void FindDialog::hideEvent(QHideEvent *event)
{
    saveSettings();
    QDialog::hideEvent(event);
}

void FindDialog::loadSettings()
{
    QSettings &ini = Settings::ini();
    m_find->addItems(ini.value(QStringLiteral("find/history")).toStringList());
    m_replace->addItems(ini.value(QStringLiteral("find/replace_history")).toStringList());
    m_find->setEditText(QString());
    m_replace->setEditText(QString());
    m_wholeWord->setChecked(ini.value(QStringLiteral("find/whole_word"), false).toBool());
    m_matchCase->setChecked(ini.value(QStringLiteral("find/match_case"), false).toBool());
    m_regex->setChecked(ini.value(QStringLiteral("find/regex"), false).toBool());
    m_backslashes->setChecked(ini.value(QStringLiteral("find/backslashes"), false).toBool());
    m_searchUp->setChecked(ini.value(QStringLiteral("find/search_up"), false).toBool());
    if (ini.value(QStringLiteral("find/all_documents"), false).toBool())
        m_scopeAll->setChecked(true);
    m_where->addItems(ini.value(QStringLiteral("find/where_history")).toStringList());
    m_where->setEditText(ini.value(QStringLiteral("find/where"), m_where->itemText(1)).toString());
    m_types->addItems(ini.value(QStringLiteral("find/types_history"), QStringList{QStringLiteral("*.*")}).toStringList());
    m_types->setCurrentIndex(0);
    m_subfolders->setChecked(ini.value(QStringLiteral("find/subfolders"), true).toBool());
    m_hidden->setChecked(ini.value(QStringLiteral("find/include_hidden"), false).toBool());
    m_backups->setChecked(ini.value(QStringLiteral("find/backups"), false).toBool());
}

void FindDialog::saveSettings() const
{
    QSettings &ini = Settings::ini();
    ini.setValue(QStringLiteral("find/history"), comboItems(m_find));
    ini.setValue(QStringLiteral("find/replace_history"), comboItems(m_replace));
    ini.setValue(QStringLiteral("find/whole_word"), m_wholeWord->isChecked());
    ini.setValue(QStringLiteral("find/match_case"), m_matchCase->isChecked());
    ini.setValue(QStringLiteral("find/regex"), m_regex->isChecked());
    ini.setValue(QStringLiteral("find/backslashes"), m_backslashes->isChecked());
    ini.setValue(QStringLiteral("find/search_up"), m_searchUp->isChecked());
    ini.setValue(QStringLiteral("find/all_documents"), m_scopeAll->isChecked());
    QStringList whereHistory;
    for (int i = kSpecialWhere; i < m_where->count(); ++i)
        whereHistory << m_where->itemText(i);
    ini.setValue(QStringLiteral("find/where_history"), whereHistory);
    ini.setValue(QStringLiteral("find/where"), m_where->currentText());
    ini.setValue(QStringLiteral("find/types_history"), comboItems(m_types));
    ini.setValue(QStringLiteral("find/subfolders"), m_subfolders->isChecked());
    ini.setValue(QStringLiteral("find/include_hidden"), m_hidden->isChecked());
    ini.setValue(QStringLiteral("find/backups"), m_backups->isChecked());
}
