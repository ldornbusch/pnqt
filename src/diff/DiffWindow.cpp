#include "diff/DiffWindow.h"
#include "editor/EditorStyle.h"
#include "editor/SciNumbers.h"

#include "editor/SciUtil.h"
#include "editor/ScrollWidth.h"

#include "editor/EditorChild.h"
#include "editor/EditorCommands.h"
#include "diff/OverviewBar.h"
#include "editor/EditorView.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <QCloseEvent>
#include <QCryptographicHash>
#include <QDir>
#include <QRegularExpression>
#include <QFile>
#include <QFileInfo>
#include "editor/SnapshotOpacityEffect.h"
#include <QHBoxLayout>
#include <QSettings>
#include <QSlider>
#include <QStackedLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QSaveFile>
#include <QScrollBar>
#include <QSplitter>
#include <QToolBar>
#include <QVBoxLayout>

namespace {

constexpr int kAddedMarker = SciNumbers::DiffAddedMarker;
constexpr int kRemovedMarker = SciNumbers::DiffRemovedMarker;
constexpr int kChangedMarker = SciNumbers::DiffChangedMarker;
constexpr int kInlineIndicator = SciNumbers::DiffInlineIndicator;
constexpr int kFillerStyle = 250;   // spacer rows (annotations)

using SciUtil::bgr;

using SciUtil::eolBytes;
using SciUtil::setText;

QByteArray stampOf(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha1);
}

// Start of a line; the document length for the line after the last.
sptr_t lineStart(ScintillaEditBase *sci, int line)
{
    if (line >= sci->send(SCI_GETLINECOUNT))
        return sci->send(SCI_GETLENGTH);
    return sci->send(SCI_POSITIONFROMLINE, line);
}

QByteArray textRange(ScintillaEditBase *sci, sptr_t start, sptr_t end)
{
    return SciUtil::range(sci, start, end);
}

QByteArray withEol(QByteArray text, const QByteArray &eol)
{
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    if (eol != "\n")
        text.replace("\n", eol);
    return text;
}

bool endsWithEol(const QByteArray &text)
{
    return text.endsWith('\n') || text.endsWith('\r');
}

// Replaces [start, end) as one undo step.
void replaceRange(ScintillaEditBase *sci, sptr_t start, sptr_t end, const QByteArray &text)
{
    sci->send(SCI_BEGINUNDOACTION);
    sci->send(SCI_SETTARGETRANGE, start, end);
    sci->send(SCI_REPLACETARGET, text.size(), reinterpret_cast<sptr_t>(text.constData()));
    sci->send(SCI_ENDUNDOACTION);
}

// Paints the spacer rows (annotations) in the filler colour: Scintilla fills
// a standard annotation with the default background and the annotation
// style only behind its text, which is empty here.
class FillerOverlay : public QWidget {
public:
    FillerOverlay(ScintillaEditBase *sci) : QWidget(sci->viewport()), m_sci(sci)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        sci->viewport()->installEventFilter(this);
        setGeometry(sci->viewport()->rect());
        show();
    }
    void setColour(const QColor &c)
    {
        m_colour = c;
        update();
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::Resize)
            setGeometry(m_sci->viewport()->rect());
        return false;
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const int lineHeight = int(m_sci->send(SCI_TEXTHEIGHT, 0));
        if (lineHeight <= 0)
            return;
        int x = 0;
        for (int m = 0; m < int(m_sci->send(SCI_GETMARGINS)); ++m)
            x += int(m_sci->send(SCI_GETMARGINWIDTHN, m));
        const sptr_t firstVisible = m_sci->send(SCI_GETFIRSTVISIBLELINE);
        const sptr_t onScreen = m_sci->send(SCI_LINESONSCREEN) + 2;
        const sptr_t lines = m_sci->send(SCI_GETLINECOUNT);
        // From the display line before the top (its annotation may show).
        sptr_t line = std::max<sptr_t>(0, m_sci->send(SCI_DOCLINEFROMVISIBLE, firstVisible) - 1);
        for (; line < lines; ++line) {
            const int y = int(m_sci->send(SCI_POINTYFROMPOSITION, 0, m_sci->send(SCI_POSITIONFROMLINE, line)));
            if (y > height())
                break;
            const int n = int(m_sci->send(SCI_ANNOTATIONGETLINES, line));
            if (n > 0)
                p.fillRect(QRect(x, y + lineHeight, width() - x, n * lineHeight), m_colour);
            if (line - firstVisible > onScreen + 1000)
                break;   // safety net
        }
    }

private:
    ScintillaEditBase *m_sci;
    QColor m_colour;
};

} // namespace

// ------------------------------------------------------------ sources

DiffWindow::Source DiffWindow::fromFile(const QString &path, QString *error)
{
    Source s;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("%1: %2").arg(QDir::toNativeSeparators(path), f.errorString());
        return s;
    }
    const QByteArray raw = f.readAll();
    const TextFile::Decoded d = TextFile::decode(raw, TextFile::platformEol());
    s.stamp = stampOf(raw);
    if (d.binary)
        s.readOnlyReason = tr("This file is not text: it is compared as it is and cannot be changed here");
    s.path = QFileInfo(path).absoluteFilePath();
    s.title = QFileInfo(path).fileName();
    s.utf8 = d.utf8;
    s.encoding = d.encoding;
    s.eol = d.eol;
    s.schemeName = SchemeRegistry::instance().schemeForFile(s.path)->name;
    return s;
}

DiffWindow::Source DiffWindow::fromEditor(EditorChild *e)
{
    Source s;
    s.title = e->displayName();
    s.path = e->isUntitled() ? QString() : e->filePath();
    s.utf8 = EditorCommands::text(e->editor());
    s.stamp = stampOf(s.utf8);
    s.encoding = e->encoding();
    s.eol = e->eol();
    s.schemeName = e->scheme()->name;
    s.editor = e;
    return s;
}

DiffWindow::Source DiffWindow::fromSavedVersion(EditorChild *e, QString *error)
{
    Source s = fromFile(e->filePath(), error);
    s.title = tr("%1 (saved)").arg(e->displayName());
    s.schemeName = e->scheme()->name;
    s.readOnlyReason = tr("This is the saved file, for comparison; edit the document instead");
    return s;
}

DiffWindow::Source DiffWindow::fromText(const QString &title, const QByteArray &utf8)
{
    Source s;
    s.title = title;
    s.utf8 = utf8;
    s.eol = TextFile::detectEol(utf8, TextFile::platformEol());
    return s;
}

// ------------------------------------------------------------ window

DiffWindow::DiffWindow(const Source &left, const Source &right, QWidget *parent) : QMdiSubWindow(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName(QStringLiteral("diffWindow"));
    m_sides[Left].source = left;
    m_sides[Right].source = right;
    // A side without a scheme (e.g. the clipboard) uses the other side's.
    for (int i : {0, 1})
        if (m_sides[i].source.schemeName.isEmpty())
            m_sides[i].source.schemeName = m_sides[1 - i].source.schemeName;

    auto *body = new QWidget(this);
    m_toolbar = new QToolBar(body);
    m_toolbar->setObjectName(QStringLiteral("diff.toolbar"));
    m_toolbar->setIconSize(QSize(16, 16));
    auto *splitter = m_splitter = new QSplitter(Qt::Horizontal, body);
    splitter->setObjectName(QStringLiteral("diff.splitter"));
    splitter->setChildrenCollapsible(false);
    for (int i : {0, 1}) {
        Side &s = m_sides[i];
        s.panel = new QWidget(splitter);
        s.label = new QLabel(s.panel);
        s.label->setObjectName(i == Left ? QStringLiteral("diff.leftTitle") : QStringLiteral("diff.rightTitle"));
        s.label->setContentsMargins(4, 2, 4, 2);
        s.label->setTextFormat(Qt::RichText);
        s.view = new EditorView(s.panel);
        s.view->setObjectName(i == Left ? QStringLiteral("diff.left") : QStringLiteral("diff.right"));
        s.filler = new FillerOverlay(s.view);
        // The full path is in the tooltip: a long one must not widen its side.
        s.label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto *l = new QVBoxLayout(s.panel);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(0);
        l->addWidget(s.label);
        l->addWidget(s.view, 1);
        splitter->addWidget(s.panel);
        splitter->setStretchFactor(i, 1);
        setupView(i);
    }
    // Overlay view: both titles in one header, the views stacked.
    m_stage = new QWidget(body);
    m_stage->setObjectName(QStringLiteral("diff.overlay"));
    m_stageHeader = new QWidget(m_stage);
    auto *header = new QHBoxLayout(m_stageHeader);
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(0);
    auto *views = new QWidget(m_stage);
    m_stack = new QStackedLayout(views);
    m_stack->setStackingMode(QStackedLayout::StackAll);
    auto *stageLayout = new QVBoxLayout(m_stage);
    stageLayout->setContentsMargins(0, 0, 0, 0);
    stageLayout->setSpacing(0);
    stageLayout->addWidget(m_stageHeader);
    stageLayout->addWidget(views, 1);
    m_stage->hide();

    m_status = new QLabel(body);
    m_status->setObjectName(QStringLiteral("diff.status"));
    m_status->setContentsMargins(4, 2, 4, 2);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_toolbar);
    // Overview of all changes at the right edge (rows are aligned, so one
    // strip serves both sides).
    m_overview = new OverviewBar(body);
    connect(m_overview, &OverviewBar::rowRequested, this, [this](int row) {
        const int visible = int(view(m_active)->send(SCI_LINESONSCREEN));
        m_syncing = true;
        DiffLayout::setRow(view(Left), m_layout.leadA, std::max(0, row - visible / 2));
        DiffLayout::setRow(view(Right), m_layout.leadB, std::max(0, row - visible / 2));
        m_syncing = false;
        updateOverview();
    });
    auto *middle = new QHBoxLayout;
    middle->setContentsMargins(0, 0, 0, 0);
    middle->setSpacing(0);
    middle->addWidget(splitter, 1);
    middle->addWidget(m_stage, 1);
    middle->addWidget(m_overview);
    layout->addLayout(middle, 1);
    layout->addWidget(m_status);
    setWidget(body);
    setWindowIcon(QIcon::fromTheme(QStringLiteral("edit-copy")));

    m_rediffTimer.setSingleShot(true);
    m_rediffTimer.setInterval(300);
    connect(&m_rediffTimer, &QTimer::timeout, this, &DiffWindow::recompare);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        applyStyles();
        recompare();
    });

    QSettings &ini = Settings::ini();
    m_transparency = std::clamp(ini.value(QStringLiteral("diff/transparency"), 50).toInt(), 0, 90);
    applyStyles();
    updateLabels();
    recompare();
    DiffLayout::setRow(view(Left), m_layout.leadA, 0);
    DiffLayout::setRow(view(Right), m_layout.leadB, 0);
    if (ini.value(QStringLiteral("diff/view")).toString() == QLatin1String("overlay"))
        setViewMode(ViewMode::Overlay);
}

// ------------------------------------------------------------ overlay view

void DiffWindow::setViewMode(ViewMode mode)
{
    if (mode == m_mode)
        return;
    const int row = DiffLayout::rowOf(view(m_active), m_active == Left ? m_layout.leadA : m_layout.leadB);
    m_mode = mode;
    Settings::ini().setValue(QStringLiteral("diff/view"),
                             mode == ViewMode::Overlay ? QStringLiteral("overlay") : QStringLiteral("sideBySide"));
    if (mode == ViewMode::Overlay) {
        for (int i : {0, 1}) {
            m_stageHeader->layout()->addWidget(m_sides[i].label);
            m_stack->addWidget(m_sides[i].view);
        }
        m_top = m_active;
        m_splitter->hide();
        m_stage->show();
    } else {
        for (int i : {0, 1}) {
            Side &s = m_sides[i];
            m_stack->removeWidget(s.view);
            s.view->setGraphicsEffect(nullptr);
            s.view->setFocusPolicy(Qt::StrongFocus);
            s.view->setAttribute(Qt::WA_TransparentForMouseEvents, false);
            auto *l = static_cast<QVBoxLayout *>(s.panel->layout());
            l->insertWidget(0, s.label);
            l->insertWidget(1, s.view, 1);
            s.view->show();
        }
        m_stage->hide();
        m_splitter->show();
    }
    if (m_sliderAction)
        m_sliderAction->setVisible(mode == ViewMode::Overlay);
    applyStyles();
    applyTransparency();
    updateLabels();
    recompare();
    m_syncing = true;
    DiffLayout::setRow(view(Left), m_layout.leadA, std::max(0, row));
    DiffLayout::setRow(view(Right), m_layout.leadB, std::max(0, row));
    m_syncing = false;
    view(m_active)->setFocus();
    emit stateChanged();
}

void DiffWindow::flipOverlay()
{
    if (m_mode != ViewMode::Overlay)
        return;
    m_top = 1 - m_top;
    m_active = m_top;
    applyTransparency();
    updateLabels();
    view(m_top)->setFocus();
    emit stateChanged();
}

void DiffWindow::setTransparency(int percent)
{
    m_transparency = std::clamp(percent, 0, 90);
    Settings::ini().setValue(QStringLiteral("diff/transparency"), m_transparency);
    applyTransparency();
    emit stateChanged();
}

void DiffWindow::applyTransparency()
{
    if (m_slider && m_slider->value() != m_transparency) {
        const QSignalBlocker block(m_slider);
        m_slider->setValue(m_transparency);
    }
    if (m_mode != ViewMode::Overlay)
        return;
    m_stack->setCurrentWidget(view(m_top));   // raises it
    for (int i : {0, 1}) {
        EditorView *v = view(i);
        if (i == m_top && m_transparency > 0) {
            auto *effect = qobject_cast<SnapshotOpacityEffect *>(v->graphicsEffect());
            if (!effect) {
                effect = new SnapshotOpacityEffect(v);
                v->setGraphicsEffect(effect);
            }
            effect->setOpacity(1.0 - m_transparency / 100.0);
        } else {
            v->setGraphicsEffect(nullptr);
        }
        // Only the top side takes input; the one underneath is just shown.
        v->setFocusPolicy(i == m_top ? Qt::StrongFocus : Qt::NoFocus);
        v->setAttribute(Qt::WA_TransparentForMouseEvents, i != m_top);
        // Scintilla's views paint opaque, static contents: repaint explicitly.
        for (QWidget *w : v->findChildren<QWidget *>())
            w->update();
        v->update();
    }
}

void DiffWindow::addTransparencyControl()
{
    m_slider = new QSlider(Qt::Horizontal, m_toolbar);
    m_slider->setObjectName(QStringLiteral("diff.transparency"));
    m_slider->setRange(0, 90);
    m_slider->setPageStep(10);
    m_slider->setFixedWidth(120);
    m_slider->setValue(m_transparency);
    m_slider->setToolTip(tr("Transparency of the top side (Ctrl+Alt+Up / Ctrl+Alt+Down)"));
    connect(m_slider, &QSlider::valueChanged, this, &DiffWindow::setTransparency);
    m_sliderAction = m_toolbar->addWidget(m_slider);
    m_sliderAction->setVisible(m_mode == ViewMode::Overlay);
}

void DiffWindow::setupView(int side)
{
    Side &s = m_sides[side];
    EditorView *sci = s.view;
    sci->send(SCI_SETCODEPAGE, SC_CP_UTF8);
    sci->send(SCI_SETEOLMODE, SciUtil::eolMode(s.source.eol));
    sci->send(SCI_SETTABWIDTH, 4);
    sci->send(SCI_SETSCROLLWIDTH, 1);
    ScrollWidth::attach(sci);
    sci->send(SCI_SETMARGINS, 2);
    sci->send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    sci->send(SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
    sci->send(SCI_SETMARGINWIDTHN, 1, 4);
    sci->send(SCI_ANNOTATIONSETVISIBLE, ANNOTATION_STANDARD);
    setText(sci, s.source.utf8);
    sci->send(SCI_EMPTYUNDOBUFFER);
    sci->send(SCI_SETSAVEPOINT);
    sci->send(SCI_SETREADONLY, !s.source.readOnlyReason.isEmpty());

    connectView(side);
    sci->installEventFilter(this);
}

void DiffWindow::connectView(int side)
{
    EditorView *sci = view(side);
    connect(sci, &ScintillaEditBase::modified, this,
            [this](Scintilla::ModificationFlags type, Scintilla::Position, Scintilla::Position, Scintilla::Position,
                   const QByteArray &, Scintilla::Position, Scintilla::FoldLevel, Scintilla::FoldLevel) {
                if (int(type) & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
                    m_rediffTimer.start();
            });
    connect(sci, &ScintillaEditBase::savePointChanged, this, [this](bool) {
        updateLabels();
        emit stateChanged();
    });
    connect(sci, &ScintillaEditBase::updateUi, this, [this, side](Scintilla::Update) {
        m_sides[side].filler->update();
        emit stateChanged();
    });
    connect(sci, &ScintillaEditBase::zoom, this, [this, side](int zoom) {
        EditorView *other = view(1 - side);
        if (other->send(SCI_GETZOOM) != zoom)
            other->send(SCI_SETZOOM, zoom);
    });
    for (QScrollBar *bar : {sci->verticalScrollBar(), sci->horizontalScrollBar()})
        connect(bar, &QScrollBar::valueChanged, this, [this, side] { scrolled(side); });
}

void DiffWindow::applyStyles()
{
    const Theme &theme = *ThemeManager::instance().currentTheme();
    const SchemeRegistry &reg = SchemeRegistry::instance();
    const QColor added = theme.editorColor("diff_added", theme.dark ? QColor(35, 85, 45) : QColor(205, 240, 205));
    const QColor removed = theme.editorColor("diff_removed", theme.dark ? QColor(100, 40, 40) : QColor(250, 210, 210));
    const QColor changed = theme.editorColor("diff_changed", theme.dark ? QColor(85, 75, 30) : QColor(250, 240, 190));
    const QColor inlineChange
        = theme.editorColor("diff_changed_text", theme.dark ? QColor(190, 150, 40) : QColor(240, 180, 60));
    const QColor sideFiller = theme.editorColor("diff_filler", theme.dark ? QColor(48, 48, 52) : QColor(236, 236, 236));
    // Overlaid: the window overlay's stronger colours (they are blended),
    // spacer rows in the editor background so the other side shows through.
    m_overlayAdded = theme.editorColor("overlay_added", theme.dark ? QColor(40, 110, 50) : QColor(120, 210, 120));
    m_overlayRemoved = theme.editorColor("overlay_removed", theme.dark ? QColor(125, 40, 40) : QColor(235, 110, 110));
    const bool overlay = m_mode == ViewMode::Overlay;
    for (int i : {0, 1}) {
        EditorView *sci = view(i);
        const Scheme *scheme = reg.scheme(m_sides[i].source.schemeName);
        EditorStyle::apply(sci, scheme ? *scheme : *reg.plainText(), theme);
        sci->send(SCI_SETCARETLINEVISIBLE, 0);
        const int back = int(sci->send(SCI_STYLEGETBACK, STYLE_DEFAULT));
        const QColor editorBack(back & 0xff, (back >> 8) & 0xff, (back >> 16) & 0xff);
        const QColor filler = overlay ? editorBack : sideFiller;
        for (auto [marker, colour] : {std::pair{kAddedMarker, overlay ? m_overlayAdded : added},
                                      std::pair{kRemovedMarker, overlay ? m_overlayRemoved : removed},
                                      std::pair{kChangedMarker, changed}}) {
            sci->send(SCI_MARKERDEFINE, marker, SC_MARK_BACKGROUND);
            sci->send(SCI_MARKERSETBACK, marker, bgr(colour));
        }
        sci->send(SCI_INDICSETSTYLE, kInlineIndicator, INDIC_FULLBOX);
        sci->send(SCI_INDICSETFORE, kInlineIndicator, bgr(inlineChange));
        sci->send(SCI_INDICSETALPHA, kInlineIndicator, theme.dark ? 110 : 120);
        sci->send(SCI_INDICSETUNDER, kInlineIndicator, 1);
        sci->send(SCI_STYLESETBACK, kFillerStyle, bgr(filler));
        sci->send(SCI_STYLESETFORE, kFillerStyle, bgr(filler));
        sci->send(SCI_STYLESETEOLFILLED, kFillerStyle, 1);
        // Band above line 1 (spacer rows there) in the filler colour too.
        QPalette pal = sci->palette();
        pal.setColor(QPalette::Window, filler);
        sci->setPalette(pal);
        sci->setAutoFillBackground(true);
        static_cast<FillerOverlay *>(m_sides[i].filler)->setColour(overlay ? QColor(Qt::transparent) : filler);
    }
}

QString DiffWindow::summary() const
{
    if (m_hunks.empty())
        return tr("The documents are identical");
    const QString changes = m_hunks.size() == 1 ? tr("1 change") : tr("%1 changes").arg(m_hunks.size());
    return QStringLiteral("%1: +%2 −%3").arg(changes).arg(m_added).arg(m_removed);
}

void DiffWindow::updateLabels()
{
    for (int i : {0, 1}) {
        const Side &s = m_sides[i];
        QString text = QStringLiteral("<b>%1</b>").arg(s.source.title.toHtmlEscaped());
        if (m_mode == ViewMode::Overlay) {
            // Colour swatch of the side, and which one is on top.
            const QColor c = i == Left ? m_overlayRemoved : m_overlayAdded;
            text.prepend(QStringLiteral("<span style='background-color:%1'>&nbsp;&nbsp;&nbsp;</span>&nbsp;").arg(c.name()));
            if (i == m_top)
                text += QStringLiteral(" &nbsp;<i>%1</i>").arg(tr("(on top)"));
        }
        if (isModified(i))
            text += QStringLiteral(" *");
        if (!s.source.path.isEmpty() && s.source.path != s.source.title)
            text += QStringLiteral(" &nbsp;<span style='color:gray'>%1</span>")
                        .arg(QDir::toNativeSeparators(s.source.path).toHtmlEscaped());
        if (!s.source.readOnlyReason.isEmpty())
            text += QStringLiteral(" &nbsp;<span style='color:gray'>%1</span>").arg(tr("(read-only)"));
        s.label->setText(text);
        s.label->setToolTip(s.source.readOnlyReason.isEmpty()
                                ? (s.source.path.isEmpty() ? s.source.title : QDir::toNativeSeparators(s.source.path))
                                : s.source.readOnlyReason);
    }
    updateTitle();
}

void DiffWindow::updateTitle()
{
    QString title = tr("Diff: %1 ⇄ %2").arg(m_sides[Left].source.title, m_sides[Right].source.title);
    if (isModified(Left) || isModified(Right))
        title += QStringLiteral(" *");
    setWindowTitle(title);
    setToolTip(tr("Compare %1 (left) with %2 (right)").arg(m_sides[Left].label->toolTip(), m_sides[Right].label->toolTip()));
}

QList<QByteArray> DiffWindow::lines(int side) const
{
    ScintillaEditBase *sci = view(side);
    QList<QByteArray> out;
    const sptr_t count = sci->send(SCI_GETLINECOUNT);
    out.reserve(int(count));
    for (sptr_t l = 0; l < count; ++l)
        out << textRange(sci, sci->send(SCI_POSITIONFROMLINE, l), sci->send(SCI_GETLINEENDPOSITION, l));
    return out;
}

void DiffWindow::recompare()
{
    m_rediffTimer.stop();
    const int row = DiffLayout::rowOf(view(m_active), m_active == Left ? m_layout.leadA : m_layout.leadB);
    const QList<QByteArray> a = lines(Left), b = lines(Right);
    QList<QByteArray> na = a, nb = b;
    if (m_ignoreWhitespace || m_ignoreCase) {
        for (QList<QByteArray> *list : {&na, &nb}) {
            for (QByteArray &line : *list) {
                QString s = QString::fromUtf8(line);
                if (m_ignoreWhitespace)
                    s.remove(QRegularExpression(QStringLiteral("\\s+")));
                if (m_ignoreCase)
                    s = s.toCaseFolded();
                line = s.toUtf8();
            }
        }
    }
    m_rows = LineDiff::align(na, nb);
    m_hunks = LineDiff::hunks(m_rows);

    EditorView *left = view(Left), *right = view(Right);
    m_added = m_removed = 0;
    for (EditorView *sci : {left, right}) {
        for (int m : {kAddedMarker, kRemovedMarker, kChangedMarker})
            sci->send(SCI_MARKERDELETEALL, m);
        sci->send(SCI_SETINDICATORCURRENT, kInlineIndicator);
        sci->send(SCI_INDICATORCLEARRANGE, 0, sci->send(SCI_GETLENGTH));
    }
    for (const LineDiff::Row &r : m_rows) {
        switch (r.kind) {
        case LineDiff::Row::Same:
            break;
        case LineDiff::Row::Removed:
            left->send(SCI_MARKERADD, r.a, kRemovedMarker);
            ++m_removed;
            break;
        case LineDiff::Row::Added:
            right->send(SCI_MARKERADD, r.b, kAddedMarker);
            ++m_added;
            break;
        case LineDiff::Row::Changed: {
            // Overlaid, red under green (or the reverse) blends to yellow.
            const bool overlay = m_mode == ViewMode::Overlay;
            left->send(SCI_MARKERADD, r.a, overlay ? kRemovedMarker : kChangedMarker);
            right->send(SCI_MARKERADD, r.b, overlay ? kAddedMarker : kChangedMarker);
            ++m_added;
            ++m_removed;
            const LineDiff::InlineChanges c = LineDiff::inlineChanges(a[r.a], b[r.b]);
            const sptr_t startA = left->send(SCI_POSITIONFROMLINE, r.a);
            const sptr_t startB = right->send(SCI_POSITIONFROMLINE, r.b);
            for (const auto &[start, length] : c.a)
                left->send(SCI_INDICATORFILLRANGE, startA + start, length);
            for (const auto &[start, length] : c.b)
                right->send(SCI_INDICATORFILLRANGE, startB + start, length);
            break;
        }
        }
    }
    m_layout = DiffLayout::apply(left, right, m_rows);
    for (EditorView *sci : {left, right})
        for (sptr_t line = 0; line < sci->send(SCI_GETLINECOUNT); ++line)
            if (sci->send(SCI_ANNOTATIONGETLINES, line) > 0)
                sci->send(SCI_ANNOTATIONSETSTYLE, line, kFillerStyle);

    // Same line number width on both sides, so the texts line up.
    const sptr_t lines = std::max(left->send(SCI_GETLINECOUNT), right->send(SCI_GETLINECOUNT));
    const QByteArray sample(QByteArray::number(qlonglong(lines)).size(), '9');
    const int width = int(left->send(SCI_TEXTWIDTH, STYLE_LINENUMBER, reinterpret_cast<sptr_t>(sample.constData()))) + 8;
    for (EditorView *sci : {left, right})
        sci->send(SCI_SETMARGINWIDTHN, 0, width);

    m_syncing = true;
    DiffLayout::setRow(left, m_layout.leadA, std::max(0, row));
    DiffLayout::setRow(right, m_layout.leadB, std::max(0, row));
    m_syncing = false;
    m_status->setText(summary());
    for (const Side &side : m_sides)
        side.filler->update();
    // Overview marks: one per run of rows of the same kind.
    {
        const Theme &theme = *ThemeManager::instance().currentTheme();
        const QColor added = theme.editorColor("overlay_added", theme.dark ? QColor(40, 110, 50) : QColor(120, 210, 120));
        const QColor removed
            = theme.editorColor("overlay_removed", theme.dark ? QColor(125, 40, 40) : QColor(235, 110, 110));
        const QColor changed
            = theme.editorColor("diff_changed_text", theme.dark ? QColor(190, 150, 40) : QColor(240, 180, 60));
        std::vector<OverviewBar::Mark> marks;
        for (size_t i = 0; i < m_rows.size(); ++i) {
            const LineDiff::Row::Kind kind = m_rows[i].kind;
            if (kind == LineDiff::Row::Same)
                continue;
            const QColor &c = kind == LineDiff::Row::Added ? added : kind == LineDiff::Row::Removed ? removed : changed;
            if (!marks.empty() && marks.back().first + marks.back().count == int(i) && marks.back().colour == c)
                ++marks.back().count;
            else
                marks.push_back({int(i), 1, c});
        }
        m_overview->setRows(int(m_rows.size()));
        m_overview->setMarks(std::move(marks));
    }
    updateOverview();
    emit stateChanged();
}

void DiffWindow::scrolled(int side)
{
    if (m_syncing)
        return;
    m_syncing = true;
    EditorView *source = view(side);
    const int row = DiffLayout::rowOf(source, side == Left ? m_layout.leadA : m_layout.leadB);
    DiffLayout::setRow(view(Left), m_layout.leadA, std::max(0, row));
    DiffLayout::setRow(view(Right), m_layout.leadB, std::max(0, row));
    EditorView *other = view(1 - side);
    const sptr_t x = source->send(SCI_GETXOFFSET);
    if (other->send(SCI_GETXOFFSET) != x)
        other->send(SCI_SETXOFFSET, x);
    m_syncing = false;
    updateOverview();
}

void DiffWindow::updateOverview()
{
    EditorView *v = view(m_active);
    const int row = DiffLayout::rowOf(v, m_active == Left ? m_layout.leadA : m_layout.leadB);
    m_overview->setVisibleRows(std::max(0, row), int(v->send(SCI_LINESONSCREEN)));
}

// ------------------------------------------------------------ navigation

int DiffWindow::currentChange() const
{
    EditorView *sci = view(m_active);
    const int line = int(sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS)));
    const std::vector<int> &rowOf = m_active == Left ? m_layout.rowOfA : m_layout.rowOfB;
    if (line < 0 || size_t(line) >= rowOf.size())
        return -1;
    const int row = rowOf[size_t(line)];
    for (size_t i = 0; i < m_hunks.size(); ++i) {
        const LineDiff::Hunk &h = m_hunks[i];
        if (row >= h.firstRow && row < h.endRow)
            return int(i);
        // A change with no lines on this side: the caret on the line after it.
        const bool empty = m_active == Left ? h.aStart == h.aEnd : h.bStart == h.bEnd;
        if (empty && row == h.endRow && line == (m_active == Left ? h.aStart : h.bStart))
            return int(i);
    }
    return -1;
}

void DiffWindow::goToChange(int index)
{
    if (index < 0 || index >= int(m_hunks.size()))
        return;
    const LineDiff::Hunk &h = m_hunks[size_t(index)];
    for (int i : {0, 1}) {
        EditorView *sci = view(i);
        const int line = i == Left ? h.aStart : h.bStart;
        const sptr_t pos = lineStart(sci, line);
        sci->send(SCI_SETEMPTYSELECTION, pos);
    }
    // Focus a side that has lines in this change.
    if (m_mode == ViewMode::SideBySide && (m_active == Left ? h.aStart == h.aEnd : h.bStart == h.bEnd))
        m_active = 1 - m_active;
    m_syncing = true;
    const int row = std::max(0, h.firstRow - 3);
    DiffLayout::setRow(view(Left), m_layout.leadA, row);
    DiffLayout::setRow(view(Right), m_layout.leadB, row);
    m_syncing = false;
    updateOverview();
    view(m_active)->setFocus();
    emit stateChanged();
}

void DiffWindow::nextChange()
{
    if (m_hunks.empty())
        return;
    const int current = currentChange();
    int target = 0;
    if (current >= 0) {
        target = (current + 1) % int(m_hunks.size());
    } else {
        EditorView *sci = view(m_active);
        const int line = int(sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS)));
        const std::vector<int> &rowOf = m_active == Left ? m_layout.rowOfA : m_layout.rowOfB;
        const int row = size_t(line) < rowOf.size() ? rowOf[size_t(line)] : 0;
        for (size_t i = 0; i < m_hunks.size(); ++i)
            if (m_hunks[i].firstRow > row) {
                target = int(i);
                break;
            }
    }
    goToChange(target);
}

void DiffWindow::previousChange()
{
    if (m_hunks.empty())
        return;
    const int current = currentChange();
    int target = int(m_hunks.size()) - 1;
    if (current >= 0) {
        target = (current + int(m_hunks.size()) - 1) % int(m_hunks.size());
    } else {
        EditorView *sci = view(m_active);
        const int line = int(sci->send(SCI_LINEFROMPOSITION, sci->send(SCI_GETCURRENTPOS)));
        const std::vector<int> &rowOf = m_active == Left ? m_layout.rowOfA : m_layout.rowOfB;
        const int row = size_t(line) < rowOf.size() ? rowOf[size_t(line)] : 0;
        for (int i = int(m_hunks.size()) - 1; i >= 0; --i)
            if (m_hunks[size_t(i)].endRow <= row) {
                target = i;
                break;
            }
    }
    goToChange(target);
}

// ------------------------------------------------------------ merging

bool DiffWindow::canCopyTo(int side, QString *reason) const
{
    if (!m_sides[side].source.readOnlyReason.isEmpty()) {
        if (reason)
            *reason = m_sides[side].source.readOnlyReason;
        return false;
    }
    if (currentChange() < 0) {
        if (reason)
            *reason = m_hunks.empty() ? tr("The documents are identical")
                                      : tr("Put the caret in a change first (F7 goes to the next one)");
        return false;
    }
    return true;
}

void DiffWindow::copyChangeTo(int side)
{
    const int index = currentChange();
    if (index < 0 || !m_sides[side].source.readOnlyReason.isEmpty())
        return;
    const LineDiff::Hunk h = m_hunks[size_t(index)];
    ScintillaEditBase *src = view(1 - side), *dst = view(side);
    const int s0 = side == Left ? h.bStart : h.aStart, s1 = side == Left ? h.bEnd : h.aEnd;
    const int d0 = side == Left ? h.aStart : h.bStart, d1 = side == Left ? h.aEnd : h.bEnd;
    const QByteArray eol = eolBytes(dst);
    const int dstCount = int(dst->send(SCI_GETLINECOUNT));
    const QByteArray dstText = textRange(dst, 0, dst->send(SCI_GETLENGTH));
    QByteArray text = withEol(textRange(src, lineStart(src, s0), lineStart(src, s1)), eol);

    // Keep the line structure where one side ends without a line break.
    const bool dstToEnd = d1 >= dstCount;
    if (!text.isEmpty() && !endsWithEol(text) && !dstToEnd)
        text += eol;
    if (dstToEnd && !endsWithEol(dstText) && endsWithEol(text))
        text.chop(eol.size());
    if (d0 >= dstCount && !dstText.isEmpty() && !endsWithEol(dstText) && !text.isEmpty())
        text.prepend(eol);
    sptr_t start = lineStart(dst, d0);
    const sptr_t end = lineStart(dst, d1);
    // Removing the last lines of a text without a final line break: also
    // remove the line break before them ("a\nb\nc" minus "c" is "a\nb").
    if (text.isEmpty() && dstToEnd && d0 > 0 && start < end && !endsWithEol(dstText))
        start -= eol.size();
    replaceRange(dst, start, end, text);
    recompare();
}

void DiffWindow::copyAllTo(int side)
{
    if (!m_sides[side].source.readOnlyReason.isEmpty())
        return;
    ScintillaEditBase *src = view(1 - side), *dst = view(side);
    replaceRange(dst, 0, dst->send(SCI_GETLENGTH), withEol(textRange(src, 0, src->send(SCI_GETLENGTH)), eolBytes(dst)));
    recompare();
}

void DiffWindow::setIgnoreWhitespace(bool on)
{
    m_ignoreWhitespace = on;
    recompare();
}

void DiffWindow::setIgnoreCase(bool on)
{
    m_ignoreCase = on;
    recompare();
}

void DiffWindow::swapSides()
{
    // Overlaid: swap side by side, then overlay again (same view on top).
    const bool overlaid = m_mode == ViewMode::Overlay;
    if (overlaid)
        setViewMode(ViewMode::SideBySide);
    auto *splitter = qobject_cast<QSplitter *>(m_sides[Left].panel->parentWidget());
    std::swap(m_sides[Left], m_sides[Right]);
    splitter->insertWidget(0, m_sides[Left].panel);
    for (int i : {0, 1}) {
        m_sides[i].label->setObjectName(i == Left ? QStringLiteral("diff.leftTitle") : QStringLiteral("diff.rightTitle"));
        m_sides[i].view->setObjectName(i == Left ? QStringLiteral("diff.left") : QStringLiteral("diff.right"));
    }
    // The handlers are bound to the side's position: rebind.
    for (int i : {0, 1}) {
        disconnect(m_sides[i].view, nullptr, this, nullptr);
        disconnect(m_sides[i].view->verticalScrollBar(), nullptr, this, nullptr);
        disconnect(m_sides[i].view->horizontalScrollBar(), nullptr, this, nullptr);
    }
    for (int i : {0, 1})
        connectView(i);
    m_active = 1 - m_active;
    updateLabels();
    recompare();
    if (overlaid)
        setViewMode(ViewMode::Overlay);
}

QByteArray DiffWindow::unifiedDiff() const
{
    auto name = [](const Source &s, const char *prefix) {
        return QString::fromLatin1(prefix) + (s.path.isEmpty() ? s.title : QDir::fromNativeSeparators(s.path));
    };
    return LineDiff::unified(lines(Left), lines(Right), m_rows, name(m_sides[Left].source, "a/"),
                             name(m_sides[Right].source, "b/"));
}

// ------------------------------------------------------------ saving

bool DiffWindow::isModified(int side) const
{
    return view(side) && view(side)->send(SCI_GETMODIFY) != 0;
}

bool DiffWindow::canSave(int side, QString *reason) const
{
    const Source &s = m_sides[side].source;
    QString why;
    if (!s.readOnlyReason.isEmpty())
        why = s.readOnlyReason;
    else if (s.path.isEmpty() && !s.editor)
        why = tr("%1 has no file to save to").arg(s.title);
    else if (!isModified(side))
        why = tr("No changes to save in %1").arg(s.title);
    if (reason)
        *reason = why;
    return why.isEmpty();
}

int DiffWindow::saveTarget() const
{
    if (!canSave(m_active, nullptr) && canSave(1 - m_active, nullptr))
        return 1 - m_active;
    return m_active;
}

bool DiffWindow::save(int side, QString *error)
{
    QString reason;
    if (!canSave(side, &reason)) {
        if (error)
            *error = reason;
        return false;
    }
    Side &s = m_sides[side];
    const QByteArray utf8 = textRange(s.view, 0, s.view->send(SCI_GETLENGTH));
    const auto stale = [&] {
        if (error)
            *error = tr("%1 has changed since it was compared. Compare again, so that those changes are not lost.")
                         .arg(s.source.title);
        return false;
    };
    if (EditorChild *e = s.source.editor) {
        // Into the document window (undoable there), then its normal save.
        ScintillaEditBase *target = e->editor();
        if (!s.source.stamp.isEmpty() && stampOf(SciUtil::text(target)) != s.source.stamp)
            return stale();
        replaceRange(target, 0, target->send(SCI_GETLENGTH), utf8);
        s.source.stamp = stampOf(utf8);
        if (!e->save()) {
            if (error)
                *error = tr("%1 was not saved").arg(e->displayName());
            return false;
        }
        s.source.stamp = stampOf(SciUtil::text(target));
    } else {
        if (!s.source.stamp.isEmpty()) {
            QFile disk(s.source.path);
            if (disk.open(QIODevice::ReadOnly) && stampOf(disk.readAll()) != s.source.stamp)
                return stale();
        }
        if (!TextFile::canEncode(utf8, s.source.encoding)) {
            if (error)
                *error = tr("%1 contains characters that %2 cannot store")
                             .arg(s.source.title, TextFile::encodingName(s.source.encoding));
            return false;
        }
        const QByteArray bytes = TextFile::encode(utf8, s.source.encoding);
        if (!TextFile::writeAtomic(s.source.path, bytes, error))
            return false;
        s.source.stamp = stampOf(bytes);
    }
    s.view->send(SCI_SETSAVEPOINT);
    updateLabels();
    emit stateChanged();
    return true;
}

void DiffWindow::closeEvent(QCloseEvent *event)
{
    QStringList modified;
    for (int i : {0, 1})
        if (isModified(i))
            modified << m_sides[i].source.title;
    if (!modified.isEmpty()) {
        const auto answer = QMessageBox::question(
            this, tr("Diff"), tr("Save the changes to %1?").arg(modified.join(tr(" and "))),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (answer == QMessageBox::Cancel) {
            event->ignore();
            return;
        }
        if (answer == QMessageBox::Save) {
            for (int i : {0, 1}) {
                QString error, reason;
                if (isModified(i) && canSave(i, &reason) && !save(i, &error)) {
                    QMessageBox::warning(this, tr("Diff"), error);
                    event->ignore();
                    return;
                }
            }
        }
    }
    QMdiSubWindow::closeEvent(event);
}

bool DiffWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::FocusIn) {
        for (int i : {0, 1})
            if (watched == m_sides[i].view && m_active != i) {
                m_active = i;
                emit stateChanged();
            }
    }
    return QMdiSubWindow::eventFilter(watched, event);
}
