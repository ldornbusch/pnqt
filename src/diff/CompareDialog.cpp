#include "diff/CompareDialog.h"
#include "schemes/StyleApplier.h"

#include "editor/EditorChild.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

CompareDialog::CompareDialog(const QList<EditorChild *> &open, EditorChild *current, const QString &startDir,
                             QWidget *parent)
    : QDialog(parent), m_startDir(startDir)
{
    setWindowTitle(tr("Compare Files"));
    setObjectName(QStringLiteral("dialog.compare"));
    for (EditorChild *e : open)
        m_open << e;

    auto *grid = new QGridLayout;
    const QString labels[] = {tr("&Left (old):"), tr("&Right (new):")};
    for (int i : {0, 1}) {
        auto *combo = new QComboBox(this);
        combo->setObjectName(i == 0 ? QStringLiteral("compare.left") : QStringLiteral("compare.right"));
        combo->setEditable(true);
        combo->setInsertPolicy(QComboBox::NoInsert);
        combo->setMinimumWidth(380);
        combo->setToolTip(tr("An open document, or the path of a file"));
        for (EditorChild *e : open)
            combo->addItem(e->windowTitle().remove(QStringLiteral(" *")), QVariant::fromValue(static_cast<QObject *>(e)));
        m_combo[i] = combo;
        auto *label = new QLabel(labels[i], this);
        label->setBuddy(combo);
        auto *browse = new QToolButton(this);
        browse->setText(QStringLiteral("..."));
        browse->setToolTip(tr("Choose a file"));
        connect(browse, &QToolButton::clicked, this, [this, combo] {
            const QString path = QFileDialog::getOpenFileName(this, tr("Compare"), m_startDir);
            if (!path.isEmpty())
                combo->setEditText(QDir::toNativeSeparators(path));
        });
        grid->addWidget(label, i, 0);
        grid->addWidget(combo, i, 1);
        grid->addWidget(browse, i, 2);
    }
    // Defaults: the current document on the right, another one on the left.
    const int cur = int(open.indexOf(current));
    if (cur >= 0)
        m_combo[1]->setCurrentIndex(cur);
    int other = -1;
    for (int i = 0; i < open.size(); ++i)
        if (i != cur) {
            other = i;
            break;
        }
    if (other >= 0)
        m_combo[0]->setCurrentIndex(other);
    else
        m_combo[0]->setEditText(QString());

    auto *swap = new QPushButton(tr("&Swap"), this);
    swap->setToolTip(tr("Exchange left and right"));
    connect(swap, &QPushButton::clicked, this, [this] {
        const QString left = m_combo[0]->currentText();
        m_combo[0]->setEditText(m_combo[1]->currentText());
        m_combo[1]->setEditText(left);
    });
    grid->addWidget(swap, 0, 3, 2, 1);

    m_error = new QLabel(this);
    m_error->setStyleSheet(StyleApplier::messageStyle(StyleApplier::Message::Error));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("&Compare"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(m_error);
    layout->addWidget(buttons);
    // Only now: filling the combos above emits editTextChanged.
    for (QComboBox *combo : m_combo)
        connect(combo, &QComboBox::editTextChanged, this, &CompareDialog::validate);
    validate();
}

CompareDialog::Choice CompareDialog::choice(int side) const
{
    Choice c;
    const QString text = m_combo[side]->currentText().trimmed();
    for (int i = 0; i < m_combo[side]->count(); ++i)
        if (m_combo[side]->itemText(i) == text && i < m_open.size() && m_open[i]) {
            c.editor = m_open[i];
            return c;
        }
    c.path = QDir::fromNativeSeparators(text);
    return c;
}

void CompareDialog::validate()
{
    QString error;
    for (int i : {0, 1}) {
        const Choice c = choice(i);
        if (c.editor)
            continue;
        if (c.path.isEmpty())
            error = i == 0 ? tr("Choose the left side") : tr("Choose the right side");
        else if (!QFileInfo(c.path).isFile())
            error = tr("No such file: %1").arg(QDir::toNativeSeparators(c.path));
        if (!error.isEmpty())
            break;
    }
    m_error->setText(error);
    m_ok->setEnabled(error.isEmpty());
    m_ok->setToolTip(error.isEmpty() ? tr("Open a Diff window") : tr("Open a Diff window") + QLatin1Char('\n') + error);
}
