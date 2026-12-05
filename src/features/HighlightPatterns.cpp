#include "features/HighlightPatterns.h"

#include "settings/Settings.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QColorDialog>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace HighlightPatterns {
namespace {

QString key(const QString &path)
{
    return QStringLiteral("highlight_patterns/")
           + QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex());
}

int toValue(const QColor &c) { return (c.red() | (c.green() << 8) | (c.blue() << 16)) | SC_INDICVALUEBIT; }

} // namespace

QList<QColor> palette()
{
    return {QColor(0xff, 0x60, 0x60), QColor(0xff, 0xd0, 0x40), QColor(0x60, 0xc0, 0x60), QColor(0x60, 0xa0, 0xff),
            QColor(0xc0, 0x80, 0xff), QColor(0xff, 0x90, 0x30)};
}

QList<Pattern> load(const QString &path)
{
    QList<Pattern> out;
    for (const QString &entry : Settings::ini().value(key(path)).toStringList()) {
        const qsizetype tab = entry.indexOf(QLatin1Char('\t'));
        if (tab > 0)
            out.append({entry.mid(tab + 1), QColor(entry.left(tab))});
    }
    return out;
}

void save(const QString &path, const QList<Pattern> &patterns)
{
    QStringList list;
    for (const Pattern &p : patterns)
        if (!p.regex.isEmpty())
            list << p.colour.name() + QLatin1Char('\t') + p.regex;
    if (list.isEmpty())
        Settings::ini().remove(key(path));
    else
        Settings::ini().setValue(key(path), list);
}

void setupView(ScintillaEditBase *sci)
{
    sci->send(SCI_INDICSETSTYLE, kIndicator, INDIC_STRAIGHTBOX);
    sci->send(SCI_INDICSETFLAGS, kIndicator, SC_INDICFLAG_VALUEFORE);
    sci->send(SCI_INDICSETALPHA, kIndicator, 70);
    sci->send(SCI_INDICSETOUTLINEALPHA, kIndicator, 0);
    sci->send(SCI_INDICSETUNDER, kIndicator, 1);
}

void apply(ScintillaEditBase *sci, const QList<Pattern> &patterns, int firstLine)
{
    const sptr_t length = sci->send(SCI_GETLENGTH);
    const sptr_t start = sci->send(SCI_POSITIONFROMLINE, firstLine);
    if (start < 0 || start > length)
        return;
    sci->send(SCI_SETINDICATORCURRENT, kIndicator);
    sci->send(SCI_INDICATORCLEARRANGE, start, length - start);
    QList<QPair<QRegularExpression, int>> res;
    for (const Pattern &p : patterns) {
        QRegularExpression re(p.regex, QRegularExpression::CaseInsensitiveOption);
        if (!p.regex.isEmpty() && re.isValid())
            res.append({re, toValue(p.colour)});
    }
    if (res.isEmpty())
        return;
    const sptr_t lines = sci->send(SCI_GETLINECOUNT);
    for (sptr_t line = firstLine; line < lines; ++line) {
        const sptr_t ls = sci->send(SCI_POSITIONFROMLINE, line);
        const sptr_t le = sci->send(SCI_GETLINEENDPOSITION, line);
        if (le <= ls)
            continue;
        const QString text = QString::fromUtf8(reinterpret_cast<const char *>(sci->send(SCI_GETRANGEPOINTER, ls, le - ls)),
                                               le - ls);
        for (const auto &[re, value] : res)
            if (re.match(text).hasMatch()) {
                sci->send(SCI_SETINDICATORVALUE, value);
                sci->send(SCI_INDICATORFILLRANGE, ls, le - ls);
                break;
            }
    }
}

} // namespace HighlightPatterns

using namespace HighlightPatterns;

HighlightPatternsDialog::HighlightPatternsDialog(const QString &fileName, const QList<Pattern> &patterns,
                                                 QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("dialog.highlightPatterns"));
    setWindowTitle(tr("Highlight Patterns"));
    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("Lines of %1 that match a pattern get its colour. Patterns are regular expressions "
                                "and ignore case; the first matching one counts.")
                                 .arg(fileName),
                             this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    m_table = new QTableWidget(0, 2, this);
    m_table->setObjectName(QStringLiteral("highlightPatterns.table"));
    m_table->setHorizontalHeaderLabels({tr("Pattern"), tr("Colour")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->hide();
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(m_table, 1);
    auto *row = new QHBoxLayout;
    auto *add = new QPushButton(tr("&Add"), this);
    add->setObjectName(QStringLiteral("highlightPatterns.add"));
    add->setToolTip(tr("Add a pattern; type the regular expression into the new row"));
    auto *remove = new QPushButton(tr("&Remove"), this);
    remove->setObjectName(QStringLiteral("highlightPatterns.remove"));
    remove->setToolTip(tr("Remove the selected pattern"));
    row->addWidget(add);
    row->addWidget(remove);
    row->addStretch();
    layout->addLayout(row);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(add, &QPushButton::clicked, this, [this] {
        const QList<QColor> colours = HighlightPatterns::palette();
        addRow({QString(), colours.at(m_table->rowCount() % colours.size())});
        m_table->setCurrentCell(m_table->rowCount() - 1, 0);
        m_table->editItem(m_table->item(m_table->rowCount() - 1, 0));
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        if (m_table->currentRow() >= 0)
            m_table->removeRow(m_table->currentRow());
    });
    auto updateRemove = [this, remove] {
        remove->setEnabled(m_table->currentRow() >= 0);
        remove->setToolTip(remove->isEnabled() ? tr("Remove the selected pattern") : tr("Select a pattern first"));
    };
    connect(m_table, &QTableWidget::currentCellChanged, this, updateRemove);
    for (const Pattern &p : patterns)
        addRow(p);
    updateRemove();
    resize(460, 300);
}

void HighlightPatternsDialog::addRow(const Pattern &p)
{
    const int r = m_table->rowCount();
    m_table->insertRow(r);
    m_table->setItem(r, 0, new QTableWidgetItem(p.regex));
    auto *swatch = new QToolButton(m_table);
    swatch->setToolTip(tr("Choose the colour"));
    swatch->setProperty("colour", p.colour);
    auto paint = [swatch] {
        swatch->setStyleSheet(QStringLiteral("QToolButton { background: %1; border: 1px solid palette(mid); min-width: 40px; }")
                                  .arg(swatch->property("colour").value<QColor>().name()));
    };
    paint();
    connect(swatch, &QToolButton::clicked, this, [this, swatch, paint] {
        const QColor c = QColorDialog::getColor(swatch->property("colour").value<QColor>(), this, tr("Pattern Colour"));
        if (c.isValid()) {
            swatch->setProperty("colour", c);
            paint();
        }
    });
    m_table->setCellWidget(r, 1, swatch);
}

QList<Pattern> HighlightPatternsDialog::patterns() const
{
    QList<Pattern> out;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QString re = m_table->item(r, 0) ? m_table->item(r, 0)->text().trimmed() : QString();
        if (!re.isEmpty())
            out.append({re, m_table->cellWidget(r, 1)->property("colour").value<QColor>()});
    }
    return out;
}
