#pragma once

#include <QPageLayout>
#include <QString>

#include <memory>

class EditorChild;
class QPrinter;
class ScintillaEditBase;

// File > Print and Page Setup (PN: ScintillaImpl::PrintDocument, SPrintOptions).
// The document is drawn by Scintilla (SCI_FORMATRANGEFULL) from a hidden,
// styled copy in the light theme, so night mode does not print white text
// on black; colours are printed on white. Header and footer lines as in PN:
// small text above/below the page body with a rule, fields expanded by
// expandFields().
namespace Printing {

struct PageSetup {
    QPageLayout layout;   // paper, orientation, margins (mm)
    QString header;       // PN default "Programmer's Notepad - %f"
    QString footer;       // PN default "Page %p, %c - %t"
    QString printer;      // empty: the system's default printer

    static PageSetup load();   // [print] in the settings file
    void save() const;
};

// PN's header/footer fields: %f file name, %d file path (folder), %D file
// date, %T file time, %c current date, %t current time, %u user name,
// %p page, %P page count, %% a percent sign.
QString expandFields(const QString &format, const QString &filePath, int page, int pages);

// A hidden copy of the child's document, styled with its scheme in the
// light theme, tabs as in the editor, the line number margin if `lineNumbers`.
// Used for printing and for the RTF/HTML exporters.
std::unique_ptr<ScintillaEditBase> styledCopy(EditorChild *child, bool lineNumbers);

// Prints [start, end) of `copy` on `printer` (already set up: page layout,
// page range via fromPage/toPage, 0 = all). Returns the number of pages
// printed, -1 if the printer could not be started.
int print(QPrinter *printer, ScintillaEditBase *copy, qint64 start, qint64 end, const PageSetup &setup,
          const QString &filePath);

} // namespace Printing
