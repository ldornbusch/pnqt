#pragma once

#include <QString>

// Applies a unified diff ("diff -u", as written by tools and AI assistants)
// to a text. Tolerant where assistants are sloppy:
// - hunk line numbers may be off or missing ("@@ @@"): each hunk is looked
//   for near its stated line, then anywhere after the previous hunk;
// - empty context lines may lack their leading space;
// - if no exact match exists, lines are compared ignoring trailing blanks.
// File headers (---, +++, diff, index) are skipped; only one file.
namespace Patch {

struct Result {
    bool ok = false;
    QString text;      // the patched text (line endings as in the input)
    QString error;     // which hunk failed and why
    int hunks = 0;
};

Result apply(const QString &text, const QString &diff);

} // namespace Patch
