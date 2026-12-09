#include "features/QuickFindBar.h"
#include "schemes/StyleApplier.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QStyle>
#include <QToolButton>

QuickFindBar::QuickFindBar(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("quickFind"));
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 2, 6, 2);

    auto *close = new QToolButton(this);
    close->setObjectName(QStringLiteral("quickFind.close"));
    close->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
    close->setAutoRaise(true);
    close->setToolTip(tr("Close (Esc)"));
    connect(close, &QToolButton::clicked, this, [this] { hide(); emit closed(); });

    auto *label = new QLabel(tr("&Quick Find:"), this);
    m_edit = new QLineEdit(this);
    m_edit->setObjectName(QStringLiteral("quickFind.text"));
    m_edit->setClearButtonEnabled(true);
    m_edit->setMaximumWidth(320);
    label->setBuddy(m_edit);
    m_edit->installEventFilter(this);
    connect(m_edit, &QLineEdit::textEdited, this, [this] { emit findRequested(false, true); });

    auto *next = new QToolButton(this);
    next->setObjectName(QStringLiteral("quickFind.next"));
    next->setText(tr("&Next"));
    next->setToolTip(tr("Find Next (Enter)"));
    connect(next, &QToolButton::clicked, this, [this] { emit findRequested(false, false); });
    auto *prev = new QToolButton(this);
    prev->setObjectName(QStringLiteral("quickFind.previous"));
    prev->setText(tr("&Previous"));
    prev->setToolTip(tr("Find Previous (Shift+Enter)"));
    connect(prev, &QToolButton::clicked, this, [this] { emit findRequested(true, false); });

    m_matchCase = new QCheckBox(tr("Match &case"), this);
    m_wholeWord = new QCheckBox(tr("&Whole word"), this);
    m_matchCase->setObjectName(QStringLiteral("quickFind.matchCase"));
    m_wholeWord->setObjectName(QStringLiteral("quickFind.wholeWord"));

    layout->addWidget(close);
    layout->addWidget(label);
    layout->addWidget(m_edit);
    layout->addWidget(next);
    layout->addWidget(prev);
    layout->addWidget(m_matchCase);
    layout->addWidget(m_wholeWord);
    layout->addStretch();
    m_message = new QLabel(this);
    m_message->setObjectName(QStringLiteral("quickFind.message"));
    layout->addWidget(m_message);
}

void QuickFindBar::activate(const QString &text)
{
    show();
    if (!text.isEmpty())
        m_edit->setText(text);
    setNotFound(false);
    m_edit->setFocus();
    m_edit->selectAll();
}

QString QuickFindBar::text() const { return m_edit->text(); }
bool QuickFindBar::matchCase() const { return m_matchCase->isChecked(); }
bool QuickFindBar::wholeWord() const { return m_wholeWord->isChecked(); }

void QuickFindBar::setNotFound(bool notFound)
{
    m_edit->setStyleSheet(notFound && !m_edit->text().isEmpty()
                              ? StyleApplier::messageStyle(StyleApplier::Message::ErrorBackground)
                              : QString());
}

bool QuickFindBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_edit && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            emit findRequested(ke->modifiers() & Qt::ShiftModifier, false);
            return true;
        }
        if (ke->key() == Qt::Key_Escape) {
            hide();
            emit closed();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void QuickFindBar::setMessage(const QString &message)
{
    m_message->setText(message);
}

QString QuickFindBar::message() const
{
    return m_message->text();
}
