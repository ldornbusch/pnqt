#include "tools/ToolDialogs.h"
#include "schemes/StyleApplier.h"

#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "projects/ProjectTemplate.h"
#include "tools/Output.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QTabWidget>
#include <QTextBlock>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

using namespace Tools;

namespace {

// A form label for a row whose field is a layout: QFormLayout only sets the
// buddy for plain widgets, and without one the "&" would show literally.
QLabel *buddyLabel(const QString &text, QWidget *buddy)
{
    auto *label = new QLabel(text);
    label->setBuddy(buddy);
    return label;
}

QHBoxLayout *withBrowse(QLineEdit *edit, QToolButton *button)
{
    auto *l = new QHBoxLayout;
    l->setContentsMargins(0, 0, 0, 0);
    l->addWidget(edit, 1);
    l->addWidget(button);
    return l;
}

} // namespace

ToolEditorDialog::ToolEditorDialog(const Tool &tool, bool isNew,
                                   std::function<QString(const QKeySequence &)> usedShortcut, QWidget *parent)
    : QDialog(parent), m_usedShortcut(std::move(usedShortcut)),
      m_otherFlags(tool.flags & (IsProjectTool))
{
    setWindowTitle(isNew ? tr("New Tool") : tr("Edit Tool"));
    setObjectName(QStringLiteral("dialog.tool"));
    auto *tabs = new QTabWidget(this);

    // ---- Properties
    auto *props = new QWidget;
    auto *form = new QFormLayout(props);
    m_name = new QLineEdit(tool.name);
    m_name->setObjectName(QStringLiteral("tool.name"));
    m_command = new QLineEdit(tool.command);
    m_command->setObjectName(QStringLiteral("tool.command"));
    m_command->setToolTip(tr("The program to run (found on the PATH, or a full path)"));
    auto *browseCommand = new QToolButton;
    browseCommand->setText(QStringLiteral("..."));
    browseCommand->setToolTip(tr("Select Tool Command..."));
    connect(browseCommand, &QToolButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, tr("Select Tool Command..."), m_command->text());
        if (!f.isEmpty())
            m_command->setText(QDir::toNativeSeparators(f));
    });
    m_folder = new QLineEdit(tool.folder);
    m_folder->setObjectName(QStringLiteral("tool.folder"));
    m_folder->setPlaceholderText(QStringLiteral("%d"));
    m_folder->setToolTip(tr("Working folder; may use the special symbols, e.g. %d for the file's folder"));
    auto *browseFolder = new QToolButton;
    browseFolder->setText(QStringLiteral("..."));
    browseFolder->setToolTip(tr("Select the working folder for the tool:"));
    connect(browseFolder, &QToolButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Select the working folder for the tool:"),
                                                            m_folder->text());
        if (!d.isEmpty())
            m_folder->setText(QDir::toNativeSeparators(d));
    });
    m_params = new QLineEdit(tool.params);
    m_params->setObjectName(QStringLiteral("tool.params"));
    m_params->setToolTip(tr("Arguments; quote ones with spaces. Double-click a special symbol below to insert it"));
    m_shortcut = new QKeySequenceEdit(tool.shortcut);
    m_shortcut->setObjectName(QStringLiteral("tool.shortcut"));
    auto *clear = new QPushButton(tr("C&lear"));
    clear->setToolTip(tr("No shortcut"));
    connect(clear, &QPushButton::clicked, m_shortcut, &QKeySequenceEdit::clear);
    auto *shortcutRow = new QHBoxLayout;
    shortcutRow->addWidget(m_shortcut, 1);
    shortcutRow->addWidget(clear);
    m_shortcutNote = new QLabel;
    m_shortcutNote->setStyleSheet(StyleApplier::messageStyle(StyleApplier::Message::Warning));
    connect(m_shortcut, &QKeySequenceEdit::keySequenceChanged, this, &ToolEditorDialog::enableButtons);
    m_isFilter = new QCheckBox(tr("This tool will modify the current file."));
    m_isFilter->setToolTip(tr("The file is reloaded when the tool has finished"));
    m_isFilter->setChecked(tool.has(IsFilter));
    m_save = new QComboBox;
    m_save->setObjectName(QStringLiteral("tool.save"));
    m_save->addItems({tr("None"), tr("Current File"), tr("All Files"), tr("Project Group Files")});
    m_save->setCurrentIndex(tool.has(SaveAll) ? 2 : tool.has(SaveProjectGroup) ? 3 : tool.has(SaveOne) ? 1 : 0);
    m_slashes = new QCheckBox(tr("Use forward slashes in paths (%d, %p, %g, $(ProjectPath)...)"));
    m_slashes->setChecked(tool.has(ReverseSlashes));
    m_symbols = new QTreeWidget;
    m_symbols->setObjectName(QStringLiteral("tool.symbols"));
    m_symbols->setHeaderLabels({tr("Text"), tr("Meaning")});
    m_symbols->setRootIsDecorated(false);
    m_symbols->setToolTip(tr("Double-click to insert into Parameters"));
    for (const auto &[text, meaning] : symbols())
        m_symbols->addTopLevelItem(new QTreeWidgetItem({text, meaning}));
    m_symbols->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    connect(m_symbols, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        m_params->insert(item->text(0));
        m_params->setFocus();
    });
    form->addRow(tr("&Name:"), m_name);
    form->addRow(buddyLabel(tr("&Command:"), m_command), withBrowse(m_command, browseCommand));
    form->addRow(buddyLabel(tr("&Folder:"), m_folder), withBrowse(m_folder, browseFolder));
    form->addRow(tr("&Parameters:"), m_params);
    form->addRow(buddyLabel(tr("S&hortcut:"), m_shortcut), shortcutRow);
    form->addRow(QString(), m_shortcutNote);
    form->addRow(QString(), m_isFilter);
    form->addRow(tr("&Save:"), m_save);
    form->addRow(QString(), m_slashes);
    form->addRow(tr("Special Symbols:"), m_symbols);
    tabs->addTab(props, tr("Properties"));

    // ---- Console I/O
    auto *io = new QWidget;
    auto *ioLayout = new QVBoxLayout(io);
    auto *std = new QGroupBox(tr("Standard Input and Output:"));
    auto *stdLayout = new QFormLayout(std);
    m_stdin = new QCheckBox(tr("Pass my selection to this tool using Standard Input"));
    m_stdin->setObjectName(QStringLiteral("tool.stdin"));
    m_stdin->setToolTip(tr("Without a selection the whole document is passed"));
    m_stdin->setChecked(tool.has(WantStdin));
    m_capture = new QCheckBox(tr("Capture output?"));
    m_capture->setObjectName(QStringLiteral("tool.capture"));
    m_capture->setChecked(tool.has(Capture));
    m_outputTo = new QComboBox;
    m_outputTo->setObjectName(QStringLiteral("tool.outputTo"));
    m_outputTo->addItems({tr("Use the main output window."), tr("Use an individual output window."),
                          tr("Replace my selection.")});
    m_outputTo->setCurrentIndex(tool.has(IsTextFilter) ? 2 : tool.has(GlobalOutput) ? 0 : 1);
    m_outputTo->setToolTip(tr("\"Replace my selection\" makes this a text filter: its output replaces the "
                              "selection (or the whole document), one undo step"));
    m_clear = new QCheckBox(tr("Clear output before running?"));
    m_clear->setChecked(tool.has(ClearOutput));
    stdLayout->addRow(m_stdin);
    stdLayout->addRow(m_capture);
    stdLayout->addRow(tr("Output:"), m_outputTo);
    stdLayout->addRow(m_clear);
    auto *parsing = new QGroupBox(tr("Output Parsing:"));
    auto *parsingLayout = new QVBoxLayout(parsing);
    m_builtin = new QRadioButton(tr("Use the built-in error parser."));
    m_builtin->setToolTip(tr("Recognises GCC/Clang, Microsoft, Borland, lcc, Perl, Python and rustc messages"));
    m_custom = new QRadioButton(tr("Look for a custom pattern:"));
    m_custom->setObjectName(QStringLiteral("tool.customParser"));
    (tool.has(CustomParser) ? m_custom : m_builtin)->setChecked(true);
    auto *custom = new QGroupBox(tr("Custom Output Parsing"));
    auto *customLayout = new QFormLayout(custom);
    m_pattern = new QLineEdit(tool.parsePattern);
    m_pattern->setObjectName(QStringLiteral("tool.pattern"));
    m_pattern->setPlaceholderText(tr("example: %f:%l: "));
    m_test = new QPlainTextEdit;
    m_test->setObjectName(QStringLiteral("tool.test"));
    m_test->setPlaceholderText(tr("Paste a line of output here to test the pattern"));
    m_test->setMaximumHeight(70);
    m_testResult = new QLabel;
    m_testResult->setObjectName(QStringLiteral("tool.testResult"));
    customLayout->addRow(tr("Pattern:"), m_pattern);
    customLayout->addRow(tr("Shortcuts:"), new QLabel(tr("%f: File Name, %l: Line Number, %c: Column")));
    customLayout->addRow(tr("Testing:"), m_test);
    customLayout->addRow(QString(), m_testResult);
    parsingLayout->addWidget(m_builtin);
    parsingLayout->addWidget(m_custom);
    parsingLayout->addWidget(custom);
    ioLayout->addWidget(std);
    ioLayout->addWidget(parsing);
    ioLayout->addStretch(1);
    tabs->addTab(io, tr("Console I/O"));

    for (QCheckBox *c : {m_capture, m_stdin})
        connect(c, &QCheckBox::toggled, this, &ToolEditorDialog::enableButtons);
    for (QRadioButton *r : {m_builtin, m_custom})
        connect(r, &QRadioButton::toggled, this, &ToolEditorDialog::enableButtons);
    connect(m_outputTo, &QComboBox::currentIndexChanged, this, &ToolEditorDialog::enableButtons);
    connect(m_pattern, &QLineEdit::textChanged, this, &ToolEditorDialog::testPattern);
    connect(m_test, &QPlainTextEdit::cursorPositionChanged, this, &ToolEditorDialog::testPattern);
    connect(m_name, &QLineEdit::textChanged, this, &ToolEditorDialog::enableButtons);
    connect(m_command, &QLineEdit::textChanged, this, &ToolEditorDialog::enableButtons);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->setObjectName(QStringLiteral("tool.buttons"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(tabs);
    layout->addWidget(buttons);
    resize(560, 560);
    enableButtons();
    testPattern();
}

void ToolEditorDialog::enableButtons()
{
    // PN's enableButtons(): output options only while capturing, custom
    // parsing only with a custom pattern.
    const bool capture = m_capture->isChecked();
    const bool filter = m_outputTo->currentIndex() == 2;
    m_outputTo->setEnabled(capture);
    m_clear->setEnabled(capture && !filter);
    m_builtin->setEnabled(capture && !filter);
    m_custom->setEnabled(capture && !filter);
    const bool custom = capture && !filter && m_custom->isChecked();
    for (QWidget *w : {static_cast<QWidget *>(m_pattern), static_cast<QWidget *>(m_test)})
        w->setEnabled(custom);
    const QString why = !capture ? tr("Only when the output is captured")
                        : filter ? tr("Not for text filters: their output replaces the selection")
                                 : QString();
    for (QWidget *w : {static_cast<QWidget *>(m_clear), static_cast<QWidget *>(m_builtin), static_cast<QWidget *>(m_custom)})
        w->setToolTip(why);

    const QString used = m_shortcut->keySequence().isEmpty() || !m_usedShortcut
                             ? QString()
                             : m_usedShortcut(m_shortcut->keySequence());
    m_shortcutNote->setText(used.isEmpty() ? QString() : tr("Already used by %1: neither will work").arg(used));
    m_shortcutNote->setVisible(!used.isEmpty());

    if (auto *box = findChild<QDialogButtonBox *>(QStringLiteral("tool.buttons"))) {
        QPushButton *ok = box->button(QDialogButtonBox::Ok);
        const bool valid = !m_name->text().trimmed().isEmpty() && !m_command->text().trimmed().isEmpty();
        ok->setEnabled(valid);
        ok->setToolTip(valid ? QString() : tr("A tool needs a name and a command"));
    }
}

void ToolEditorDialog::testPattern()
{
    const QString line = m_test->textCursor().block().text();
    if (line.isEmpty() || m_pattern->text().isEmpty()) {
        m_testResult->clear();
        return;
    }
    if (!QRegularExpression(Output::patternToRegex(m_pattern->text())).isValid()) {
        m_testResult->setText(tr("Error: the pattern is not a valid regular expression"));
        return;
    }
    const auto ref = Output::parseLine(line, m_pattern->text());
    m_testResult->setText(ref ? QStringLiteral("f: %1, l: %2, c: %3").arg(ref->file).arg(ref->line).arg(ref->column)
                              : tr("Error: no match"));
}

Tool ToolEditorDialog::tool() const
{
    Tool t;
    t.name = m_name->text().trimmed();
    t.command = m_command->text().trimmed();
    t.folder = m_folder->text().trimmed();
    t.params = m_params->text();
    t.parsePattern = m_pattern->text();
    t.shortcut = m_shortcut->keySequence();
    t.flags = m_otherFlags;
    t.set(IsFilter, m_isFilter->isChecked());
    t.set(SaveOne, m_save->currentIndex() == 1);
    t.set(SaveAll, m_save->currentIndex() == 2);
    t.set(SaveProjectGroup, m_save->currentIndex() == 3);
    t.set(ReverseSlashes, m_slashes->isChecked());
    t.set(WantStdin, m_stdin->isChecked());
    t.set(Capture, m_capture->isChecked());
    t.set(GlobalOutput, m_outputTo->currentIndex() == 0);
    t.set(IsTextFilter, m_outputTo->currentIndex() == 2);
    t.set(ClearOutput, m_clear->isChecked());
    t.set(CustomParser, m_custom->isChecked());
    return t;
}

// ------------------------------------------------------------ ToolsDialog

ToolsDialog::ToolsDialog(const Store &store, const QString &scheme,
                         std::function<QString(const QKeySequence &)> usedShortcut, QWidget *parent)
    : QDialog(parent), m_store(store), m_usedShortcut(std::move(usedShortcut))
{
    setWindowTitle(tr("Tools"));
    setObjectName(QStringLiteral("dialog.tools"));
    m_scheme = new QComboBox;
    m_scheme->setObjectName(QStringLiteral("tools.scheme"));
    m_scheme->addItem(tr("(None - Global Tools)"), kGlobal);
    m_scheme->addItem(tr("(None - All Projects)"), kAllProjects);
    // PN: Tools > Project Tools, per project template.
    for (const Projects::ProjectTemplate &t : Projects::templates())
        m_scheme->addItem(tr("(Projects: %1)").arg(t.name), Tools::projectGroup(t.id));
    for (const Scheme *s : SchemeRegistry::instance().schemes())
        m_scheme->addItem(s->title, s->name);
    const int current = m_scheme->findData(scheme);
    m_scheme->setCurrentIndex(current >= 0 ? current : 0);
    connect(m_scheme, &QComboBox::currentIndexChanged, this, &ToolsDialog::fill);

    m_list = new QTreeWidget;
    m_list->setObjectName(QStringLiteral("tools.list"));
    m_list->setHeaderLabels({tr("Name"), tr("Command"), tr("Params"), tr("Shortcut")});
    m_list->setRootIsDecorated(false);
    m_list->setAlternatingRowColors(true);
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this] { edit(false); });
    connect(m_list, &QTreeWidget::currentItemChanged, this, &ToolsDialog::updateButtons);

    auto button = [this](const QString &text, const QString &id, const QString &tip) {
        auto *b = new QPushButton(text, this);
        b->setObjectName(id);
        b->setToolTip(tip);
        return b;
    };
    auto *add = button(tr("&Add"), QStringLiteral("tools.add"), tr("Add a tool to this list"));
    auto *editB = button(tr("&Edit"), QStringLiteral("tools.edit"), QString());
    auto *remove = button(tr("&Remove"), QStringLiteral("tools.remove"), QString());
    auto *up = button(tr("Move &Up"), QStringLiteral("tools.up"), QString());
    auto *down = button(tr("Move &Down"), QStringLiteral("tools.down"), QString());
    m_edit = editB;
    m_remove = remove;
    m_up = up;
    m_down = down;
    connect(add, &QPushButton::clicked, this, [this] { edit(true); });
    connect(editB, &QPushButton::clicked, this, [this] { edit(false); });
    connect(remove, &QPushButton::clicked, this, [this] {
        const int row = m_list->indexOfTopLevelItem(m_list->currentItem());
        if (row < 0)
            return;
        m_store.groups[group()].removeAt(row);
        fill();
    });
    connect(up, &QPushButton::clicked, this, [this] { move(-1); });
    connect(down, &QPushButton::clicked, this, [this] { move(1); });

    auto *buttons = new QVBoxLayout;
    for (QPushButton *b : {add, editB, remove, up, down})
        buttons->addWidget(b);
    buttons->addStretch(1);
    auto *middle = new QHBoxLayout;
    middle->addWidget(m_list, 1);
    middle->addLayout(buttons);
    auto *note = new QLabel(tr("Tools appear in the Tools menu: global tools always, scheme tools for documents "
                               "of that scheme, project tools while a project is open."));
    note->setWordWrap(true);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->setObjectName(QStringLiteral("tools.buttons"));
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *top = new QHBoxLayout;
    auto *schemeLabel = new QLabel(tr("&Scheme:"));
    schemeLabel->setBuddy(m_scheme);
    top->addWidget(schemeLabel);
    top->addWidget(m_scheme, 1);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(middle, 1);
    layout->addWidget(note);
    layout->addWidget(box);
    resize(680, 420);
    fill();
}

void ToolsDialog::embed()
{
    setWindowFlags(Qt::Widget);
    if (auto *box = findChild<QDialogButtonBox *>(QStringLiteral("tools.buttons")))
        box->hide();
    layout()->setContentsMargins(0, 0, 0, 0);
}

QString ToolsDialog::group() const
{
    return m_scheme->currentData().toString();
}

void ToolsDialog::fill()
{
    m_list->clear();
    for (const Tool &t : m_store.groups.value(group()))
        m_list->addTopLevelItem(new QTreeWidgetItem(
            {t.name, t.command, t.params, t.shortcut.toString(QKeySequence::NativeText)}));
    if (m_list->topLevelItemCount() > 0)
        m_list->setCurrentItem(m_list->topLevelItem(0));
    updateButtons();
}

void ToolsDialog::updateButtons()
{
    const int row = m_list->indexOfTopLevelItem(m_list->currentItem());
    const int count = m_list->topLevelItemCount();
    const QString none = tr("Select a tool first");
    m_edit->setEnabled(row >= 0);
    m_remove->setEnabled(row >= 0);
    m_up->setEnabled(row > 0);
    m_down->setEnabled(row >= 0 && row < count - 1);
    m_edit->setToolTip(row >= 0 ? tr("Edit the selected tool") : none);
    m_remove->setToolTip(row >= 0 ? tr("Remove the selected tool") : none);
    m_up->setToolTip(row > 0 ? tr("Move up (the order of the Tools menu)") : row < 0 ? none : tr("Already at the top"));
    m_down->setToolTip(row >= 0 && row < count - 1 ? tr("Move down (the order of the Tools menu)")
                       : row < 0                   ? none
                                                   : tr("Already at the bottom"));
}

void ToolsDialog::edit(bool isNew)
{
    const int row = m_list->indexOfTopLevelItem(m_list->currentItem());
    if (!isNew && row < 0)
        return;
    QList<Tool> &tools = m_store.groups[group()];
    Tool t;
    if (!isNew)
        t = tools.at(row);
    else
        t.folder = QStringLiteral("%d");
    ToolEditorDialog dlg(t, isNew, m_usedShortcut, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (isNew)
        tools.append(dlg.tool());
    else
        tools[row] = dlg.tool();
    fill();
    m_list->setCurrentItem(m_list->topLevelItem(isNew ? int(tools.size()) - 1 : row));
}

void ToolsDialog::move(int delta)
{
    const int row = m_list->indexOfTopLevelItem(m_list->currentItem());
    QList<Tool> &tools = m_store.groups[group()];
    const int to = row + delta;
    if (row < 0 || to < 0 || to >= tools.size())
        return;
    tools.move(row, to);
    fill();
    m_list->setCurrentItem(m_list->topLevelItem(to));
}
