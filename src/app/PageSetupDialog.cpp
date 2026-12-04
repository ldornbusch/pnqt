#include "app/PageSetupDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPrinterInfo>
#include <QRadioButton>
#include <QToolButton>
#include <QVBoxLayout>

// The preview: the page in proportion, margins dashed, header/footer rules.
class PagePreview : public QWidget {
public:
    explicit PagePreview(QWidget *parent) : QWidget(parent) { setMinimumSize(150, 190); }

    QSizeF page{210, 297};
    QMarginsF margins{10, 10, 10, 10};
    bool header = true, footer = true;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double s = qMin((width() - 16) / page.width(), (height() - 16) / page.height());
        const QSizeF size = page * s;
        const QRectF r(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size);
        p.fillRect(r.translated(3, 3), palette().color(QPalette::Mid));
        p.fillRect(r, Qt::white);
        p.setPen(QColor(150, 150, 150));
        p.drawRect(r);
        const QRectF body = r.adjusted(margins.left() * s, margins.top() * s, -margins.right() * s, -margins.bottom() * s);
        QRectF text = body;
        p.setPen(QPen(QColor(90, 90, 90), 0));
        if (header) {
            p.drawLine(QPointF(body.left(), body.top() + 4), QPointF(body.right(), body.top() + 4));
            text.setTop(body.top() + 7);
        }
        if (footer) {
            p.drawLine(QPointF(body.left(), body.bottom() - 4), QPointF(body.right(), body.bottom() - 4));
            text.setBottom(body.bottom() - 7);
        }
        // Lines of "text".
        p.setPen(QPen(QColor(170, 180, 200), 1.5));
        int i = 0;
        for (double y = text.top() + 3; y < text.bottom() - 1; y += 4, ++i)
            p.drawLine(QPointF(text.left() + 2, y), QPointF(text.left() + 2 + (text.width() - 4) * (0.4 + 0.6 * ((i * 37) % 10) / 10.0), y));
        p.setPen(QPen(QColor(120, 140, 200), 0, Qt::DashLine));
        p.drawRect(body);
    }
};

QList<QPair<QString, QString>> PageSetupDialog::fields()
{
    return {{tr("File Name (%f)"), QStringLiteral("%f")},       {tr("File Path (%d)"), QStringLiteral("%d")},
            {QString(), QString()},                             {tr("File Date (%D)"), QStringLiteral("%D")},
            {tr("File Time (%T)"), QStringLiteral("%T")},       {QString(), QString()},
            {tr("Current Date (%c)"), QStringLiteral("%c")},    {tr("Current Time (%t)"), QStringLiteral("%t")},
            {QString(), QString()},                             {tr("User Name (%u)"), QStringLiteral("%u")},
            {QString(), QString()},                             {tr("Current Page (%p)"), QStringLiteral("%p")},
            {tr("Page Count (%P)"), QStringLiteral("%P")}};
}

PageSetupDialog::PageSetupDialog(const Printing::PageSetup &setup, QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("dialog.pageSetup"));
    setWindowTitle(tr("Page Setup"));
    m_inches = QLocale().measurementSystem() == QLocale::ImperialUSSystem;

    // Paper
    auto *paper = new QGroupBox(tr("Paper"), this);
    m_paper = new QComboBox(paper);
    m_paper->setObjectName(QStringLiteral("pageSetup.paper"));
    const QList<QPageSize::PageSizeId> ids{QPageSize::A3,     QPageSize::A4,     QPageSize::A5,       QPageSize::B4,
                                           QPageSize::B5,     QPageSize::Letter, QPageSize::Legal,    QPageSize::Executive,
                                           QPageSize::Tabloid, QPageSize::EnvelopeDL, QPageSize::Envelope10};
    for (QPageSize::PageSizeId id : ids)
        m_paper->addItem(QPageSize::name(id), int(id));
    const QPageSize::PageSizeId current = setup.layout.pageSize().id();
    if (m_paper->findData(int(current)) < 0)
        m_paper->addItem(setup.layout.pageSize().name(), int(current));
    m_paper->setCurrentIndex(m_paper->findData(int(current)));
    m_printer = new QComboBox(paper);
    m_printer->setObjectName(QStringLiteral("pageSetup.printer"));
    m_printer->addItem(tr("(Default printer)"), QString());
    for (const QString &name : QPrinterInfo::availablePrinterNames())
        m_printer->addItem(name, name);
    if (!setup.printer.isEmpty() && m_printer->findData(setup.printer) < 0)
        m_printer->addItem(tr("%1 (not available)").arg(setup.printer), setup.printer);
    m_printer->setCurrentIndex(qMax(0, m_printer->findData(setup.printer)));
    m_printer->setToolTip(tr("The printer that File > Print starts with"));
    auto *pg = new QGridLayout(paper);
    auto *sizeLabel = new QLabel(tr("Si&ze:"), paper);
    sizeLabel->setBuddy(m_paper);
    auto *printerLabel = new QLabel(tr("&Printer:"), paper);
    printerLabel->setBuddy(m_printer);
    pg->addWidget(sizeLabel, 0, 0);
    pg->addWidget(m_paper, 0, 1);
    pg->addWidget(printerLabel, 1, 0);
    pg->addWidget(m_printer, 1, 1);
    pg->setColumnStretch(1, 1);

    // Orientation
    auto *orient = new QGroupBox(tr("Orientation"), this);
    m_portrait = new QRadioButton(tr("P&ortrait"), orient);
    m_portrait->setObjectName(QStringLiteral("pageSetup.portrait"));
    m_landscape = new QRadioButton(tr("L&andscape"), orient);
    m_landscape->setObjectName(QStringLiteral("pageSetup.landscape"));
    (setup.layout.orientation() == QPageLayout::Landscape ? m_landscape : m_portrait)->setChecked(true);
    auto *ol = new QVBoxLayout(orient);
    ol->addWidget(m_portrait);
    ol->addWidget(m_landscape);

    // Margins
    auto *margins = new QGroupBox(m_inches ? tr("Margins (inches)") : tr("Margins (millimetres)"), this);
    const QMarginsF mm = setup.layout.margins(QPageLayout::Millimeter);
    auto spin = [&](const char *name, double valueMm) {
        auto *s = new QDoubleSpinBox(margins);
        s->setObjectName(QLatin1String("pageSetup.") + QLatin1String(name));
        s->setDecimals(m_inches ? 2 : 1);
        s->setRange(0, m_inches ? 4 : 100);
        s->setSingleStep(m_inches ? 0.05 : 1);
        s->setValue(m_inches ? valueMm / 25.4 : valueMm);
        return s;
    };
    m_left = spin("left", mm.left());
    m_right = spin("right", mm.right());
    m_top = spin("top", mm.top());
    m_bottom = spin("bottom", mm.bottom());
    auto *mg = new QGridLayout(margins);
    const QList<QPair<QString, QDoubleSpinBox *>> ms{
        {tr("&Left:"), m_left}, {tr("&Right:"), m_right}, {tr("&Top:"), m_top}, {tr("&Bottom:"), m_bottom}};
    for (int i = 0; i < ms.size(); ++i) {
        auto *l = new QLabel(ms[i].first, margins);
        l->setBuddy(ms[i].second);
        mg->addWidget(l, i / 2, (i % 2) * 2);
        mg->addWidget(ms[i].second, i / 2, (i % 2) * 2 + 1);
    }

    // Header and footer, each with the field menu button (PN: ">" helper).
    auto fieldRow = [this](QLineEdit *edit, const QString &name) {
        auto *b = new QToolButton(this);
        b->setObjectName(name + QStringLiteral("Fields"));
        b->setText(QStringLiteral("›"));
        b->setToolTip(tr("Insert a field: file name, path, dates, user name, page number"));
        b->setPopupMode(QToolButton::InstantPopup);
        auto *menu = new QMenu(b);
        for (const auto &[text, code] : fields()) {
            if (text.isEmpty()) {
                menu->addSeparator();
                continue;
            }
            menu->addAction(text, edit, [edit, code = code] {
                edit->insert(code);
                edit->setFocus();
            });
        }
        b->setMenu(menu);
        return b;
    };
    m_header = new QLineEdit(setup.header, this);
    m_header->setObjectName(QStringLiteral("pageSetup.header"));
    m_footer = new QLineEdit(setup.footer, this);
    m_footer->setObjectName(QStringLiteral("pageSetup.footer"));
    for (QLineEdit *e : {m_header, m_footer})
        e->setToolTip(tr("Empty: no line. Fields: %f file name, %d path, %D/%T file date/time, %c/%t current date/time, "
                         "%u user, %p page, %P page count"));
    auto *hf = new QGridLayout;
    auto *hl = new QLabel(tr("&Header:"), this);
    hl->setBuddy(m_header);
    auto *fl = new QLabel(tr("&Footer:"), this);
    fl->setBuddy(m_footer);
    hf->addWidget(hl, 0, 0);
    hf->addWidget(m_header, 0, 1);
    hf->addWidget(fieldRow(m_header, QStringLiteral("pageSetup.header")), 0, 2);
    hf->addWidget(fl, 1, 0);
    hf->addWidget(m_footer, 1, 1);
    hf->addWidget(fieldRow(m_footer, QStringLiteral("pageSetup.footer")), 1, 2);

    // Preview
    auto *previewBox = new QGroupBox(tr("Preview"), this);
    m_preview = new PagePreview(previewBox);
    m_preview->setObjectName(QStringLiteral("pageSetup.preview"));
    auto *pl = new QVBoxLayout(previewBox);
    pl->addWidget(m_preview);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *left = new QVBoxLayout;
    left->addWidget(paper);
    auto *om = new QHBoxLayout;
    om->addWidget(orient);
    om->addWidget(margins, 1);
    left->addLayout(om);
    left->addLayout(hf);
    left->addStretch();
    auto *top = new QHBoxLayout;
    top->addLayout(left, 1);
    top->addWidget(previewBox);
    auto *main = new QVBoxLayout(this);
    main->addLayout(top);
    main->addWidget(buttons);

    connect(m_paper, &QComboBox::currentIndexChanged, this, &PageSetupDialog::updatePreview);
    connect(m_portrait, &QRadioButton::toggled, this, &PageSetupDialog::updatePreview);
    for (QDoubleSpinBox *s : {m_left, m_right, m_top, m_bottom})
        connect(s, &QDoubleSpinBox::valueChanged, this, &PageSetupDialog::updatePreview);
    for (QLineEdit *e : {m_header, m_footer})
        connect(e, &QLineEdit::textChanged, this, &PageSetupDialog::updatePreview);
    updatePreview();
}

Printing::PageSetup PageSetupDialog::setup() const
{
    Printing::PageSetup s;
    const double k = m_inches ? 25.4 : 1.0;
    const QMarginsF margins(m_left->value() * k, m_top->value() * k, m_right->value() * k, m_bottom->value() * k);
    s.layout = QPageLayout(QPageSize(QPageSize::PageSizeId(m_paper->currentData().toInt())),
                           m_landscape->isChecked() ? QPageLayout::Landscape : QPageLayout::Portrait, margins,
                           QPageLayout::Millimeter);
    s.header = m_header->text();
    s.footer = m_footer->text();
    s.printer = m_printer->currentData().toString();
    return s;
}

void PageSetupDialog::updatePreview()
{
    const Printing::PageSetup s = setup();
    m_preview->page = s.layout.fullRect(QPageLayout::Millimeter).size();
    m_preview->margins = s.layout.margins(QPageLayout::Millimeter);
    m_preview->header = !s.header.isEmpty();
    m_preview->footer = !s.footer.isEmpty();
    m_preview->update();
}
