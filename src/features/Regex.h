#pragma once

#include <QRegularExpression>
#include <QString>

// The regular expression dialect of PN-Qt: PCRE2 (QRegularExpression), the
// same in the editor (Find, Replace, Quick Find, Mark All) and in Find /
// Replace in Files. Look-behind, named groups, \d \w \s \b, lazy and
// possessive quantifiers, Unicode properties (\p{L}), plus PN's word
// boundaries \< and \> (start and end of a word).
//
// Replacements: \0..\9 and $0..$9 groups, ${name} named groups, $& the
// whole match, $$ a dollar, \n \t \r \\, and case conversion \U..\E
// (upper case), \L..\E (lower case), \u / \l (next character).
namespace Regex {

// Rewrites PN syntax PCRE does not know (\< and \>) into PCRE.
QString translate(const QString &pattern);

// ^ and $ match at line starts and ends; whole word wraps the pattern in \b.
QRegularExpression compile(const QString &pattern, bool matchCase, bool wholeWord);

// Expands a replacement template for one match. `cr` is what \r becomes
// (Find in Files searches text whose line endings are all "\n").
QString expand(const QRegularExpressionMatch &m, const QString &tmpl, const QString &cr = QStringLiteral("\r"));

// Human-readable error with the position, for status bars and dialogs.
QString errorText(const QRegularExpression &re);

} // namespace Regex
