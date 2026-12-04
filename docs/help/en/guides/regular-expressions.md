<!-- order: 3 -->
# Regular expressions

A **regular expression** is a search pattern. Instead of one fixed word it describes a kind of text: "a number", "a word at the start of a line", "anything between quotes". Tick **Regular expression** in the [Find dialog](../dialogs/find.md) to use one. The same patterns work in **Find**, **Replace**, **Find in Files** and **Replace in Files**.

PN-Qt uses the Perl-style syntax (PCRE) that most programming languages and tools also understand, so a pattern you know from elsewhere usually works here unchanged.

## The basics

| Pattern | Matches | Example |
|---|---|---|
| `.` | any one character | `c.t` finds `cat`, `cut`, `c7t` |
| `*` `+` `?` | the item before it zero or more times, one or more times, at most once | `colou?r` finds `color` and `colour` |
| `{2,4}` | the item before it 2 to 4 times | `\d{4}` finds a four-digit year |
| `[abc]` `[^abc]` | one character from the set, or one not in it | `[A-F0-9]+` finds hex digits |
| `^` `$` | start and end of a line | `^#include` |
| `\d` `\w` `\s` | a digit, a word character (letter, digit, `_`), a space or tab | `\w+@\w+` |
| `\b` | the edge of a word | `\bint\b` finds `int` but not `print` |
| `\<` `\>` | the start and the end of a word (as in PN) | `\<get` finds `getName` but not `forget` |
| `a\|b` | either one | `FIXME\|HACK` |
| `(...)` | a group, to repeat it or to reuse it in the replacement | `(ab)+` |
| `\.` `\(` `\\` | the character itself, for characters that have a special meaning | `\.txt$` |

Repeats grab as much as they can. Add `?` to take as little as possible: in `<b>bold</b>`, `<.+>` matches the whole line, `<.+?>` only `<b>`.

**Match case**, **Match whole word only** and the search direction work with patterns too. A line break is matched by `\n`; to match it in every file, write `\r?\n`.

## Using what you found in the replacement

Each group `( )` in the pattern is numbered from the left. In **Replace with** you put it back with `$1` or `\1`, `$2` or `\2`, and so on; `$0` (or `$&`) is the whole match.

| Replace with | Gives |
|---|---|
| `$1`, `\1` ... `$9` | the text of group 1 to 9 |
| `${name}` | a named group, written `(?<name>...)` in the pattern |
| `\n` `\t` | a line break, a tab |
| `\x41`, `\x{20AC}` | a character by its hex code (here `A` and `€`) |
| `\U...\E`, `\L...\E` | everything between them in upper or lower case |
| `\u`, `\l` | the next character in upper or lower case |
| `$$` | a dollar sign |

## Tutorial: swap names

You have a list `Smith, Anna` and want `Anna Smith`.

1. Open **Search > Replace** (Ctrl+H) and tick **Regular expression**.
2. In **Find what**, enter `^(\w+), (\w+)$`. Group 1 is the last name, group 2 the first name.
3. In **Replace with**, enter `$2 $1`.
4. Click **Replace All**. The whole replacement is one undo step, so Ctrl+Z brings the list back.

## More examples

| Task | Find what | Replace with |
|---|---|---|
| Remove spaces at the end of lines | `[ \t]+$` | (empty) |
| Delete empty lines | `^\s*\r?\n` | (empty) |
| `get_name` to `getName` | `_(\w)` | `\u$1` |
| Constants to upper case | `const (\w+)` | `const \U$1\E` |
| Dates `2026-12-04` to `04.12.2026` | `(\d{4})-(\d\d)-(\d\d)` | `$3.$2.$1` |
| Find a call but not its definition | `(?<!def )\bsave\(` | |

## The ▸ buttons

Next to **Find what** and **Replace with** is a small **▸** button. It opens a list of the common pieces (any character, start of line, digit, group, tagged expression 1 to 9 ...) and inserts the one you pick at the cursor. It also ticks **Regular expression** for you, so you don't have to remember the syntax.

## Backslash expressions without a pattern

If you only need a tab or a line break in an otherwise plain search, tick **Allow backslash expressions** instead: then `\t`, `\n`, `\r`, `\\` and `\x41` (a character by its hex code) work in **Find** and **Replace**, and everything else is searched literally. This box is greyed out while **Regular expression** is ticked, because patterns understand these anyway.

## Good to know

If the pattern has a mistake, such as a missing `)`, the **Find** dialog says what is wrong and where, and nothing is changed.

Characters with a special meaning (`. * + ? ( ) [ ] { } ^ $ | \`) need a backslash in front when you mean the character itself: search for `1+1` as `1\+1`.

Before a big **Replace in Files**, click **Find** first and look at the results; see [Find Results](../panes/find-results.md).
