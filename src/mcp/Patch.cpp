#include "mcp/Patch.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QStringList>

namespace Patch {

namespace {

struct Hunk {
    int oldStart = -1;   // 1-based, -1 = unknown
    QStringList oldLines;
    QStringList newLines;
    QString ops;         // per diff line: ' ' context, '-' removed, '+' added
};

QString tr(const char *s)
{
    return QCoreApplication::translate("Patch", s);
}

QString rstrip(const QString &s)
{
    int n = int(s.size());
    while (n > 0 && s.at(n - 1).isSpace())
        --n;
    return s.left(n);
}

bool matchesAt(const QStringList &lines, int at, const QStringList &block, bool loose)
{
    if (at < 0 || at + block.size() > lines.size())
        return false;
    for (int i = 0; i < block.size(); ++i) {
        if (loose ? rstrip(lines[at + i]) != rstrip(block[i]) : lines[at + i] != block[i])
            return false;
    }
    return true;
}

// Where `block` is: nearest to `expected`, not before `from`.
int find(const QStringList &lines, const QStringList &block, int expected, int from, bool loose)
{
    const int last = int(lines.size() - block.size());
    if (last < from)
        return -1;
    expected = std::clamp(expected, from, last);   // stated line numbers may be far off
    if (matchesAt(lines, expected, block, loose))
        return expected;
    for (int d = 1; d <= int(lines.size()); ++d) {
        const int down = expected + d, up = expected - d;
        if (down >= from && down <= last && matchesAt(lines, down, block, loose))
            return down;
        if (up >= from && up <= last && matchesAt(lines, up, block, loose))
            return up;
        if (down > last && up < from)
            break;
    }
    return -1;
}

} // namespace

Result apply(const QString &text, const QString &diff)
{
    Result r;
    // The text as lines; remember the line ending and the final newline.
    const QString eol = text.contains(QLatin1String("\r\n")) ? QStringLiteral("\r\n")
                        : (text.contains(QLatin1Char('\r')) && !text.contains(QLatin1Char('\n'))) ? QStringLiteral("\r")
                                                                                                  : QStringLiteral("\n");
    QStringList lines = text.split(eol);
    bool finalNewline = false;
    if (!lines.isEmpty() && lines.last().isEmpty() && lines.size() > 1) {
        lines.removeLast();
        finalNewline = true;
    } else if (text.isEmpty()) {
        lines.clear();
        finalNewline = true;
    }

    // Parse the hunks.
    static const QRegularExpression header(QStringLiteral("^@@\\s*(?:-(\\d+)(?:,(\\d+))?)?\\s*(?:\\+(\\d+)(?:,(\\d+))?)?\\s*@@"));
    QList<Hunk> hunks;
    Hunk *cur = nullptr;
    // Old lines the current hunk's header still announces (-1: it gave no
    // count). While some are due, a line is content whatever it looks like.
    int oldDue = -1;
    const QStringList diffLines = QString(diff).replace(QLatin1String("\r\n"), QLatin1String("\n")).split(QLatin1Char('\n'));
    for (int i = 0; i < diffLines.size(); ++i) {
        const QString &l = diffLines[i];
        if (l.startsWith(QLatin1String("@@"))) {
            hunks.append(Hunk());
            cur = &hunks.last();
            const QRegularExpressionMatch m = header.match(l);
            if (m.hasMatch() && !m.captured(1).isEmpty())
                cur->oldStart = m.captured(1).toInt();
            oldDue = !m.hasMatch() || m.captured(1).isEmpty() ? -1 : m.captured(2).isEmpty() ? 1 : m.captured(2).toInt();
            continue;
        }
        if (!cur) {
            continue;   // file headers, prose
        }
        // A second file's header ("--- a", then "+++ b") ends this hunk
        // (only one file is supported). A removed line that starts with
        // "-- " (an SQL or Lua comment) looks like its first half: it is a
        // header only with the second half behind it, and not while the
        // hunk still expects old lines.
        if (l.startsWith(QLatin1String("--- ")) && oldDue <= 0 && i + 1 < diffLines.size()
            && diffLines[i + 1].startsWith(QLatin1String("+++ "))) {
            break;   // what follows is for another file
        }
        if (l.startsWith(QLatin1Char('\\')))
            continue;   // "\ No newline at end of file"
        if (l.startsWith(QLatin1Char('+'))) {
            cur->newLines << l.mid(1);
            cur->ops += QLatin1Char('+');
        } else if (l.startsWith(QLatin1Char('-'))) {
            cur->oldLines << l.mid(1);
            cur->ops += QLatin1Char('-');
            --oldDue;
        } else if (l.startsWith(QLatin1Char(' '))) {
            cur->oldLines << l.mid(1);
            cur->newLines << l.mid(1);
            cur->ops += QLatin1Char(' ');
            --oldDue;
        } else if (l.isEmpty()) {
            // An empty context line without its space, or the end of the diff.
            if (i == diffLines.size() - 1)
                continue;
            cur->oldLines << QString();
            cur->newLines << QString();
            cur->ops += QLatin1Char(' ');
            --oldDue;
        } else {
            cur = nullptr;   // prose after the diff
        }
    }
    if (hunks.isEmpty()) {
        r.error = tr("The diff has no hunks (lines starting with @@).");
        return r;
    }

    int delta = 0, from = 0;
    for (int n = 0; n < hunks.size(); ++n) {
        const Hunk &h = hunks[n];
        int at = -1;
        if (h.oldLines.isEmpty()) {
            // Pure insertion: at the stated line (after it for "-N,0").
            at = h.oldStart < 0 ? int(lines.size()) : std::clamp(h.oldStart + delta, 0, int(lines.size()));
        } else {
            const int expected = h.oldStart < 0 ? from : std::max(0, h.oldStart - 1 + delta);
            at = find(lines, h.oldLines, expected, from, false);
            if (at < 0)
                at = find(lines, h.oldLines, expected, from, true);
            if (at < 0) {
                // Same without trailing empty context lines (often added by accident).
                QStringList oldTrim = h.oldLines;
                while (oldTrim.size() > 1 && oldTrim.last().isEmpty())
                    oldTrim.removeLast();
                if (oldTrim.size() != h.oldLines.size())
                    at = find(lines, oldTrim, expected, from, true);
                if (at >= 0) {
                    // Drop those trailing context lines from the hunk.
                    Hunk trimmed = h;
                    int drop = int(h.oldLines.size() - oldTrim.size());
                    trimmed.oldLines = oldTrim;
                    while (drop > 0 && trimmed.ops.endsWith(QLatin1Char(' '))) {
                        trimmed.ops.chop(1);
                        trimmed.newLines.removeLast();
                        --drop;
                    }
                    hunks[n] = trimmed;
                }
            }
            if (at < 0) {
                r.error = tr("Hunk %1 does not match the text%2. Its first line: \"%3\". Read the document again "
                             "and make the diff against its current text.")
                              .arg(n + 1)
                              .arg(h.oldStart > 0 ? tr(" (expected near line %1)").arg(h.oldStart + delta) : QString())
                              .arg(h.oldLines.first().left(80));
                return r;
            }
        }
        // Context lines keep the document's text (it may differ in
        // trailing blanks); removed lines go, added lines come in.
        const Hunk &use = hunks[n];
        int pos = at, added = 0;
        for (const QChar op : use.ops) {
            if (op == QLatin1Char(' ')) {
                ++pos;
            } else if (op == QLatin1Char('-')) {
                lines.removeAt(pos);
            } else {
                lines.insert(pos++, use.newLines.value(added));
            }
            if (op != QLatin1Char('-'))
                ++added;
        }
        delta += int(use.newLines.size() - use.oldLines.size());
        from = at + int(use.newLines.size());
        ++r.hunks;
    }
    r.text = lines.join(eol);
    if (finalNewline && !lines.isEmpty())
        r.text += eol;
    r.ok = true;
    return r;
}

} // namespace Patch
