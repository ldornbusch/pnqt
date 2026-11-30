#include "editor/EditorChild.h"

#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/ThemeManager.h"

#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSaveFile>

namespace {

int s_untitledCounter = 0;

int toSciEol(TextFile::Eol eol)
{
    switch (eol) {
    case TextFile::Eol::CrLf: return SC_EOL_CRLF;
    case TextFile::Eol::Cr:   return SC_EOL_CR;
    case TextFile::Eol::Lf:   break;
    }
    return SC_EOL_LF;
}

bool isBrace(int ch)
{
    return ch == '(' || ch == ')' || ch == '[' || ch == ']' || ch == '{' || ch == '}';
}

} // namespace

EditorChild::EditorChild(QWidget *parent)
    : QMdiSubWindow(parent), m_sci(new ScintillaEditBase(this))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWidget(m_sci);
    m_untitledNumber = ++s_untitledCounter;
    setupEditor();
    setScheme(SchemeRegistry::instance().plainText()->name);
    updateTitle();

    connect(m_sci, &ScintillaEditBase::savePointChanged, this, [this](bool) {
        updateTitle();
        emit stateChanged();
    });
    connect(m_sci, &ScintillaEditBase::updateUi, this, [this](Scintilla::Update) {
        // Brace matching around the caret
        const sptr_t pos = m_sci->send(SCI_GETCURRENTPOS);
        sptr_t at = -1;
        if (isBrace(int(m_sci->send(SCI_GETCHARAT, pos))))
            at = pos;
        else if (pos > 0 && isBrace(int(m_sci->send(SCI_GETCHARAT, pos - 1))))
            at = pos - 1;
        if (at < 0) {
            m_sci->send(SCI_BRACEHIGHLIGHT, INVALID_POSITION, INVALID_POSITION);
        } else {
            const sptr_t match = m_sci->send(SCI_BRACEMATCH, at, 0);
            if (match < 0)
                m_sci->send(SCI_BRACEBADLIGHT, at);
            else
                m_sci->send(SCI_BRACEHIGHLIGHT, at, match);
        }
        emit stateChanged();
    });
    connect(m_sci, &ScintillaEditBase::linesAdded, this, [this](Scintilla::Position) {
        updateLineNumberWidth();
    });
    connect(m_sci, &ScintillaEditBase::zoom, this, [this](int) {
        m_lineNumberDigits = 0;
        updateLineNumberWidth();
    });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &EditorChild::applyStyles);
}

EditorChild::~EditorChild() = default;

void EditorChild::setupEditor()
{
    m_sci->send(SCI_SETCODEPAGE, SC_CP_UTF8);
    m_sci->send(SCI_SETEOLMODE, toSciEol(m_eol));
    m_sci->send(SCI_SETTABWIDTH, 4);
    m_sci->send(SCI_SETUSETABS, 1);
    m_sci->send(SCI_SETINDENT, 0);
    m_sci->send(SCI_SETSCROLLWIDTHTRACKING, 1);
    m_sci->send(SCI_SETSCROLLWIDTH, 1);
    m_sci->send(SCI_SETMULTIPLESELECTION, 1);
    m_sci->send(SCI_SETADDITIONALSELECTIONTYPING, 1);
    m_sci->send(SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH);
    m_sci->send(SCI_SETRECTANGULARSELECTIONMODIFIER, SCMOD_ALT);

    // Margins: 0 = line numbers, 1 = bookmarks/markers, 2 = folding.
    m_sci->send(SCI_SETMARGINS, 3);
    m_sci->send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    m_sci->send(SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
    m_sci->send(SCI_SETMARGINWIDTHN, 1, 0);   // shown once bookmarks exist (milestone 2)
    m_sci->send(SCI_SETMARGINMASKN, 1, ~SC_MASK_FOLDERS);
    m_sci->send(SCI_SETMARGINTYPEN, 2, SC_MARGIN_SYMBOL);
    m_sci->send(SCI_SETMARGINMASKN, 2, SC_MASK_FOLDERS);
    m_sci->send(SCI_SETMARGINWIDTHN, 2, 14);
    m_sci->send(SCI_SETMARGINSENSITIVEN, 2, 1);

    // PN's box-tree fold markers.
    m_sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPEN, SC_MARK_BOXMINUS);
    m_sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDER, SC_MARK_BOXPLUS);
    m_sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERSUB, SC_MARK_VLINE);
    m_sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERTAIL, SC_MARK_LCORNER);
    m_sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEREND, SC_MARK_BOXPLUSCONNECTED);
    m_sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPENMID, SC_MARK_BOXMINUSCONNECTED);
    m_sci->send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_TCORNER);
    m_sci->send(SCI_MARKERENABLEHIGHLIGHT, 1);
    m_sci->send(SCI_SETAUTOMATICFOLD,
                SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE);
    m_sci->send(SCI_SETFOLDFLAGS, SC_FOLDFLAG_LINEAFTER_CONTRACTED);

    updateLineNumberWidth();
}

void EditorChild::updateLineNumberWidth()
{
    const sptr_t lines = m_sci->send(SCI_GETLINECOUNT);
    const int digits = int(QString::number(qlonglong(lines)).size());
    if (digits == m_lineNumberDigits)
        return;
    m_lineNumberDigits = digits;
    // Exactly the digits needed, plus a little room on both sides.
    const QByteArray sample(digits, '9');
    const sptr_t digitWidth = m_sci->sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, "9");
    const sptr_t width = m_sci->sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, sample.constData());
    m_sci->send(SCI_SETMARGINWIDTHN, 0, width + std::max<sptr_t>(4, digitWidth / 2) + 2);
}

const Scheme *EditorChild::scheme() const
{
    const SchemeRegistry &reg = SchemeRegistry::instance();
    const Scheme *s = reg.scheme(m_schemeName);
    return s ? s : reg.plainText();
}

void EditorChild::setScheme(const QString &name)
{
    m_schemeName = name;
    applyStyles();
    emit stateChanged();
}

void EditorChild::applyStyles()
{
    StyleApplier::apply(m_sci, *scheme(), *ThemeManager::instance().currentTheme());
    m_lineNumberDigits = 0;   // font may have changed
    updateLineNumberWidth();
}

bool EditorChild::load(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = f.errorString();
        return false;
    }
    const TextFile::Decoded d = TextFile::decode(f.readAll(), TextFile::platformEol());

    m_path = QFileInfo(path).absoluteFilePath();
    m_encoding = d.encoding;
    m_eol = d.eol;
    m_sci->send(SCI_SETEOLMODE, toSciEol(m_eol));
    m_sci->send(SCI_CLEARALL);
    m_sci->send(SCI_ADDTEXT, d.utf8.size(), reinterpret_cast<sptr_t>(d.utf8.constData()));
    m_sci->send(SCI_EMPTYUNDOBUFFER);
    m_sci->send(SCI_SETSAVEPOINT);
    m_sci->send(SCI_GOTOPOS, 0);

    setScheme(SchemeRegistry::instance().schemeForFile(m_path)->name);
    updateTitle();
    return true;
}

bool EditorChild::saveTo(const QString &path, QString *error)
{
    const sptr_t len = m_sci->send(SCI_GETLENGTH);
    const char *text = reinterpret_cast<const char *>(m_sci->send(SCI_GETCHARACTERPOINTER));
    const QByteArray bytes = TextFile::encode(QByteArray(text, int(len)), m_encoding);

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) {
        *error = f.errorString();
        return false;
    }

    const bool wasPlain = isUntitled() || m_schemeName == SchemeRegistry::instance().plainText()->name;
    m_path = QFileInfo(path).absoluteFilePath();
    m_sci->send(SCI_SETSAVEPOINT);
    if (wasPlain)
        setScheme(SchemeRegistry::instance().schemeForFile(m_path)->name);
    updateTitle();
    emit saved(m_path);
    return true;
}

bool EditorChild::save()
{
    if (isUntitled())
        return saveAs();

    if (m_encoding == TextFile::Encoding::Ansi) {
        const sptr_t len = m_sci->send(SCI_GETLENGTH);
        const char *text = reinterpret_cast<const char *>(m_sci->send(SCI_GETCHARACTERPOINTER));
        if (!TextFile::canEncode(QByteArray(text, int(len)), m_encoding)) {
            const auto answer = QMessageBox::warning(
                this, tr("Save"),
                tr("%1 contains characters that cannot be saved as ANSI.\n\n"
                   "Save it as UTF-8 instead?").arg(displayName()),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
            if (answer == QMessageBox::Cancel)
                return false;
            if (answer == QMessageBox::Yes)
                setEncoding(TextFile::Encoding::Utf8);
        }
    }

    QString error;
    if (!saveTo(m_path, &error)) {
        QMessageBox::critical(this, tr("Save"),
                              tr("Could not save %1:\n%2").arg(QDir::toNativeSeparators(m_path), error));
        return false;
    }
    return true;
}

bool EditorChild::saveAs()
{
    const QString start = isUntitled() ? QString() : m_path;
    const QString path = QFileDialog::getSaveFileName(this, tr("Save As"), start);
    if (path.isEmpty())
        return false;
    const QString old = m_path;
    m_path = path;
    if (save())
        return true;
    m_path = old;
    return false;
}

QString EditorChild::displayName() const
{
    return isUntitled() ? tr("<new %1>").arg(m_untitledNumber) : QFileInfo(m_path).fileName();
}

bool EditorChild::isModified() const
{
    return m_sci->send(SCI_GETMODIFY) != 0;
}

void EditorChild::setEncoding(TextFile::Encoding enc)
{
    m_encoding = enc;
    emit stateChanged();
}

int EditorChild::caretLine() const
{
    return int(m_sci->send(SCI_LINEFROMPOSITION, m_sci->send(SCI_GETCURRENTPOS))) + 1;
}

int EditorChild::caretColumn() const
{
    return int(m_sci->send(SCI_GETCOLUMN, m_sci->send(SCI_GETCURRENTPOS))) + 1;
}

bool EditorChild::maybeSave()
{
    if (!isModified())
        return true;
    const auto answer = QMessageBox::question(
        this, tr("Programmer's Notepad"), tr("Do you want to save the changes to %1?").arg(displayName()),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
    if (answer == QMessageBox::Cancel)
        return false;
    if (answer == QMessageBox::No)
        return true;
    return save();
}

void EditorChild::updateTitle()
{
    setWindowTitle(displayName() + (isModified() ? QStringLiteral(" *") : QString()));
    setWindowFilePath(m_path);
    setToolTip(isUntitled() ? displayName() : QDir::toNativeSeparators(m_path));
}

void EditorChild::closeEvent(QCloseEvent *event)
{
    if (maybeSave())
        QMdiSubWindow::closeEvent(event);   // detaches from the MDI area
    else
        event->ignore();
}
