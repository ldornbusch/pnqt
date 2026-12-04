#pragma once

#include <QByteArray>
#include <QString>

class ScintillaEditBase;

// File > Export > As RTF / As HTML and Edit > Copy as RTF (PN: exporters/).
// Both read the styles (font, size, colours, bold, italic, underline) of a
// styled Scintilla view, normally Printing::styledCopy (light theme), and
// write [start, end) of its text.
namespace Exporter {

// A complete HTML page: a <pre> with one CSS class per style used.
QString toHtml(ScintillaEditBase *sci, qint64 start, qint64 end, const QString &title);

// Only the <pre> with inline styles (for the clipboard next to RTF).
QString toHtmlFragment(ScintillaEditBase *sci, qint64 start, qint64 end);

// An RTF document (ASCII; other characters as \uN escapes).
QByteArray toRtf(ScintillaEditBase *sci, qint64 start, qint64 end);

} // namespace Exporter
