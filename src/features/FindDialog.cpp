#include "features/FindDialog.h"

#include "settings/Settings.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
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
    for (int i : {2, 3}) {
        m_tabs->setTabEnabled(i, false);
        m_tabs->setTabToolTip(i, tr("Coming in milestone 3"));
    }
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

    auto *fields = new QGridLayout;
    fields->addWidget(findLabel, 0, 0);
    fields->addWidget(m_find, 0, 1);
    fields->addWidget(helperButton(m_find, false), 0, 2);
    fields->addWidget(m_replaceLabel, 1, 0);
    fields->addWidget(m_replace, 1, 1);
    fields->addWidget(m_replaceHelper, 1, 2);
    fields->setColumnStretch(1, 1);

    m_wholeWord = new QCheckBox(tr("Match &whole word only"), this);
    m_matchCase = new QCheckBox(tr("Match &case"), this);
    m_regex = new QCheckBox(tr("Regular e&xpression"), this);
    m_backslashes = new QCheckBox(tr("Allow &backslash expressions"), this);
    m_searchUp = new QCheckBox(tr("Search &up"), this);
    m_wholeWord->setObjectName(QStringLiteral("find.wholeWord"));
    m_matchCase->setObjectName(QStringLiteral("find.matchCase"));
    m_regex->setObjectName(QStringLiteral("find.regex"));
    m_backslashes->setObjectName(QStringLiteral("find.backslashes"));
    m_searchUp->setObjectName(QStringLiteral("find.searchUp"));
    m_backslashes->setToolTip(tr("\\n, \\r, \\t, \\\\ and \\xHH in the find and replace text"));
    connect(m_regex, &QCheckBox::toggled, m_backslashes, [this](bool on) { m_backslashes->setEnabled(!on); });
    auto *checks = new QVBoxLayout;
    for (QCheckBox *c : {m_wholeWord, m_matchCase, m_regex, m_backslashes, m_searchUp})
        checks->addWidget(c);
    checks->addStretch();

    auto *scopeBox = new QGroupBox(tr("Search"), this);
    m_scopeDoc = new QRadioButton(tr("Current &document"), scopeBox);
    m_scopeAll = new QRadioButton(tr("&All open documents"), scopeBox);
    m_scopeProject = new QRadioButton(tr("Current pro&ject"), scopeBox);
    m_scopeSelection = new QRadioButton(tr("In &selection"), scopeBox);
    m_scopeProject->setEnabled(false);
    m_scopeProject->setToolTip(tr("Projects come in milestone 3"));
    m_scopeDoc->setChecked(true);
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
        emit findNextRequested();
        if (Settings::ini().value(QStringLiteral("find/close_on_find_next"), false).toBool())
            hide();
    });
    connect(m_markAll, &QPushButton::clicked, this, [this] { rememberHistory(); emit markAllRequested(); });
    connect(m_replaceBtn, &QPushButton::clicked, this, [this] { rememberHistory(); emit replaceRequested(); });
    connect(m_replaceAll, &QPushButton::clicked, this, [this] { rememberHistory(); emit replaceAllRequested(); });
    connect(close, &QPushButton::clicked, this, &QDialog::hide);
    auto *buttons = new QVBoxLayout;
    for (QPushButton *b : {m_findNext, m_markAll, m_replaceBtn, m_replaceAll, close})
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
        {"\\t", "Tab"},
    };
    static const Item replaceItems[] = {
        {"\\0", "Whole match"}, {"\\1", "Group 1"}, {"\\2", "Group 2"}, {"\\3", "Group 3"},
        {"\\n", "Line feed"},   {"\\t", "Tab"},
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

void FindDialog::setStatus(const QString &text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color: #d03030;") : QString());
}

void FindDialog::rememberHistory()
{
    addToHistory(m_find);
    if (mode() == Mode::Replace)
        addToHistory(m_replace);
    saveSettings();
}

void FindDialog::updateForMode()
{
    const bool replace = mode() == Mode::Replace;
    setWindowTitle(replace ? tr("Replace") : tr("Find"));
    m_replaceLabel->setVisible(replace);
    m_replace->setVisible(replace);
    m_replaceHelper->setVisible(replace);
    m_markAll->setVisible(!replace);
    m_replaceBtn->setVisible(replace);
    m_replaceAll->setVisible(replace);
    adjustSize();
}

void FindDialog::changeEvent(QEvent *event)
{
    // PN: the dialog turns semi-transparent while the editor has focus.
    if (event->type() == QEvent::ActivationChange) {
        const bool transparent = Settings::ini().value(QStringLiteral("find/transparent"), true).toBool();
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
}
