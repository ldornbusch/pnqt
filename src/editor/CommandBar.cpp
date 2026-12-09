#include "editor/CommandBar.h"
#include "app/CommandText.h"
#include "schemes/StyleApplier.h"

#include "settings/Settings.h"

#include <QAbstractItemView>
#include <QCompleter>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QStringListModel>

namespace {

std::function<QStringList()> &provider()
{
    static std::function<QStringList()> p;
    return p;
}

constexpr int kHistoryMax = 50;

} // namespace

CommandBar::CommandBar(QWidget *parent)
    : QWidget(parent), m_edit(new QLineEdit(this)), m_message(new QLabel(this)), m_model(new QStringListModel(this))
{
    setObjectName(QStringLiteral("editor.commandBar"));
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(2, 1, 2, 1);
    layout->setSpacing(6);
    m_edit->setObjectName(QStringLiteral("commandBar.edit"));
    CommandText::keepUpdated(m_edit, [this] {
        m_edit->setPlaceholderText(tr("Command%1").arg(CommandText::suffix(QStringLiteral("tools.commandMode"))));
    });
    m_edit->setToolTip(tr("Command bar: a command name (with completion), or\n"
                          ":42  go to line 42\n"
                          "/text  find (regular expression), ?text  find backwards\n"
                          "s/old/new/gi  replace in the selection or the document (g: all, i: ignore case)\n"
                          "w  save, q  close, wq  save and close, e file  open\n"
                          "Up/Down: history, Esc: back to the text"));
    m_message->setObjectName(QStringLiteral("commandBar.message"));
    m_message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_edit, 3);
    layout->addWidget(m_message, 2);

    m_completer = new QCompleter(m_model, this);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setFilterMode(Qt::MatchContains);
    m_completer->setCompletionMode(QCompleter::PopupCompletion);
    m_completer->setMaxVisibleItems(12);
    m_edit->setCompleter(m_completer);
    m_edit->installEventFilter(this);

    connect(m_edit, &QLineEdit::returnPressed, this, [this] {
        if (m_completer->popup()->isVisible())
            return;   // the completer takes this Enter
        const QString line = m_edit->text().trimmed();
        if (line.isEmpty())
            return;
        addToHistory(line);
        m_historyPos = -1;
        m_edit->clear();
        emit submitted(line);
    });
}

QString CommandBar::message() const
{
    return m_message->text();
}

void CommandBar::activate()
{
    if (provider())
        m_model->setStringList(provider()());
    show();
    m_edit->setFocus(Qt::ShortcutFocusReason);
    m_edit->selectAll();
}

void CommandBar::setMessage(const QString &text, bool error)
{
    m_message->setText(text);
    QPalette pal = m_message->palette();
    if (error)
        pal.setColor(QPalette::WindowText, StyleApplier::messageColour(StyleApplier::Message::Error));
    else
        pal.setColor(QPalette::WindowText, palette().color(QPalette::WindowText));
    m_message->setPalette(pal);
}

void CommandBar::setCompletionProvider(std::function<QStringList()> p)
{
    provider() = std::move(p);
}

QStringList CommandBar::history()
{
    return Settings::ini().value(QStringLiteral("commandBar/history")).toStringList();
}

void CommandBar::addToHistory(const QString &line)
{
    QStringList h = history();
    h.removeAll(line);
    h.prepend(line);
    while (h.size() > kHistoryMax)
        h.removeLast();
    Settings::ini().setValue(QStringLiteral("commandBar/history"), h);
}

bool CommandBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_edit && event->type() == QEvent::KeyPress && !m_completer->popup()->isVisible()) {
        auto *k = static_cast<QKeyEvent *>(event);
        if (k->key() == Qt::Key_Escape) {
            m_historyPos = -1;
            emit dismissed();
            return true;
        }
        if (k->key() == Qt::Key_Up || k->key() == Qt::Key_Down) {
            const QStringList h = history();
            if (m_historyPos < 0)
                m_typed = m_edit->text();
            int pos = m_historyPos + (k->key() == Qt::Key_Up ? 1 : -1);
            pos = qBound(-1, pos, int(h.size()) - 1);
            m_historyPos = pos;
            m_edit->setText(pos < 0 ? m_typed : h.at(pos));
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
