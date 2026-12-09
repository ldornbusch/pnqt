#include "app/FileDialogs.h"

#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QAbstractButton>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QToolButton>

#include <algorithm>

namespace FileDialogs {

namespace {

// Qt's file dialog grays out some buttons without saying why: Open/Save
// until there is a file name, Back/Forward until there is folder history.
void explainAcceptButton(QFileDialog &dlg, const QString &why)
{
    if (auto *box = dlg.findChild<QDialogButtonBox *>())
        for (QAbstractButton *b : box->buttons())
            if (box->buttonRole(b) == QDialogButtonBox::AcceptRole)
                b->setToolTip(why);
    // Back and Forward through the folders visited in this dialog.
    if (auto *back = dlg.findChild<QToolButton *>(QStringLiteral("backButton")))
        back->setToolTip(QFileDialog::tr("Back to the previous folder (grayed out until you have changed folders)"));
    if (auto *forward = dlg.findChild<QToolButton *>(QStringLiteral("forwardButton")))
        forward->setToolTip(QFileDialog::tr("Forward again (grayed out until you have gone back)"));
}

// Adds "label [combo]" below the file type row of Qt's file dialog.
QComboBox *addCombo(QFileDialog &dlg, const QString &label, const QString &name)
{
    auto *combo = new QComboBox(&dlg);
    combo->setObjectName(name);
    auto *text = new QLabel(label, &dlg);
    text->setBuddy(combo);
    if (auto *grid = qobject_cast<QGridLayout *>(dlg.layout())) {
        const int row = grid->rowCount();
        grid->addWidget(text, row, 0);
        grid->addWidget(combo, row, 1);
    }
    return combo;
}

} // namespace

QStringList schemeFilters()
{
    QStringList out{QFileDialog::tr("All Files (*)")};
    std::vector<const Scheme *> schemes = SchemeRegistry::instance().schemes();
    std::sort(schemes.begin(), schemes.end(), [](const Scheme *a, const Scheme *b) {
        return a->title.compare(b->title, Qt::CaseInsensitive) < 0;
    });
    for (const Scheme *s : schemes) {
        QStringList patterns;
        for (QString ext : s->extensions) {
            if (ext.startsWith(QLatin1Char('.')))
                ext.remove(0, 1);
            if (!ext.isEmpty())
                patterns << QStringLiteral("*.") + ext;
        }
        for (const QString &name : s->filenames)
            if (!name.isEmpty())
                patterns << name;
        patterns.removeDuplicates();
        if (!patterns.isEmpty())
            out << QStringLiteral("%1 (%2)").arg(s->title, patterns.join(QLatin1Char(' ')));
    }
    return out;
}

OpenResult open(QWidget *parent, const QString &dir)
{
    QFileDialog dlg(parent, QFileDialog::tr("Open"), dir);
    dlg.setObjectName(QStringLiteral("dialog.open"));
    dlg.setOption(QFileDialog::DontUseNativeDialog);
    dlg.setFileMode(QFileDialog::ExistingFiles);
    dlg.setAcceptMode(QFileDialog::AcceptOpen);
    dlg.setNameFilters(schemeFilters());
    QComboBox *enc = addCombo(dlg, QFileDialog::tr("&Encoding:"), QStringLiteral("open.encoding"));
    enc->addItem(QFileDialog::tr("Automatic"), -1);
    enc->addItem(TextFile::encodingName(TextFile::Encoding::Utf8), int(TextFile::Encoding::Utf8));
    enc->addItem(TextFile::encodingName(TextFile::Encoding::Utf8Bom), int(TextFile::Encoding::Utf8Bom));
    enc->addItem(TextFile::encodingName(TextFile::Encoding::Utf16LE), int(TextFile::Encoding::Utf16LE));
    enc->addItem(TextFile::encodingName(TextFile::Encoding::Utf16BE), int(TextFile::Encoding::Utf16BE));
    enc->addItem(TextFile::encodingName(TextFile::Encoding::Ansi), int(TextFile::Encoding::Ansi));
    enc->setToolTip(QFileDialog::tr("Automatic: from the byte order mark, else UTF-8 if valid, else ANSI"));
    OpenResult r;
    explainAcceptButton(dlg, QFileDialog::tr("Open the selected files (select a file or type its name first)"));
    if (dlg.exec() != QDialog::Accepted)
        return r;
    r.files = dlg.selectedFiles();
    if (enc->currentData().toInt() >= 0)
        r.encoding = TextFile::Encoding(enc->currentData().toInt());
    return r;
}

SaveResult saveAs(QWidget *parent, const QString &start)
{
    QFileDialog dlg(parent, QFileDialog::tr("Save As"), start);
    dlg.setObjectName(QStringLiteral("dialog.saveAs"));
    dlg.setOption(QFileDialog::DontUseNativeDialog);
    dlg.setFileMode(QFileDialog::AnyFile);
    dlg.setAcceptMode(QFileDialog::AcceptSave);
    dlg.setNameFilters(schemeFilters());
    if (!start.isEmpty())
        dlg.selectFile(start);
    QComboBox *format = addCombo(dlg, QFileDialog::tr("File &Format:"), QStringLiteral("saveAs.format"));
    format->addItem(QFileDialog::tr("No change to the file format."), -1);
    format->addItem(QFileDialog::tr("Ensure Windows Format (CR+LF)"), int(TextFile::Eol::CrLf));
    format->addItem(QFileDialog::tr("Ensure Unix Format (LF)"), int(TextFile::Eol::Lf));
    format->addItem(QFileDialog::tr("Ensure Macintosh Format (CR)"), int(TextFile::Eol::Cr));
    SaveResult r;
    explainAcceptButton(dlg, QFileDialog::tr("Save under this name (type a file name first)"));
    if (dlg.exec() != QDialog::Accepted || dlg.selectedFiles().isEmpty())
        return r;
    r.path = dlg.selectedFiles().first();
    if (format->currentData().toInt() >= 0)
        r.eol = TextFile::Eol(format->currentData().toInt());
    return r;
}

} // namespace FileDialogs
