<!-- order: 6 -->
# Text clips

A **text clip** is a piece of text you insert often: a file header, a `for` loop, an HTML table, a licence block. Instead of typing it each time you type a short word and press Tab, or double-click the clip in the [Text Clips pane](../panes/text-clips.md) (**View > Windows > Text Clips**, Alt+F7). PN-Qt comes with the clips of Programmer's Notepad for C/C++, C#, HTML, Java, Perl, Python, XML and plain text, and you can add your own for any language.

## Clips and clip sets

Clips belong to a **scheme** (a language), so `cl` + Tab gives a Python class in a `.py` file, while in a `.c` file the same word could mean something else entirely. Within a scheme, clips are grouped into **clip sets**, for example *C Standard* for the basics and a set of your own for your project's boilerplate. The pane shows the clips of the active document's scheme; the box at the top lets you look at another scheme.

## Three ways to insert a clip

| How | What happens |
|---|---|
| Type the clip's **shortcut** and press Tab | `main` + Tab is replaced by a complete `main` function |
| **Edit > Insert Text Clip** (Ctrl+Alt+Space) | Expands the shortcut left of the cursor; if there is none, shows a list of all shortcuts to pick from |
| Double-click the clip in the **Text Clips** pane | Inserts it at the cursor, or in place of the selection |

## Fields: filling in the blanks

Many clips have **fields**, places you are meant to fill in. After inserting, the first field is selected; type over it, then press Tab to jump to the next one and Shift+Tab to go back. Tab after the last field puts the cursor where the clip says it should end; Esc stops filling in and leaves the cursor where it is. If a field appears more than once, typing in the first fills in the others too.

This is how the built-in *Include Guard* clip (shortcut `once`) is written:

```
#ifndef ${1:FILE_INCLUDED}
#define $1

$0

#endif // #ifndef $1
```

`${1:FILE_INCLUDED}` is field 1 with a suggested value; `$1` without a value is an empty field. Later `$1`s repeat whatever you type in field 1, so typing `MY_HEADER_H` once gives it to all three lines. `$0` is where the cursor ends up, and `\$` writes a dollar sign.

## Variables

Clips can also fill in facts about the document, written like `${PN_FileName}`:

| Variable | Gives |
|---|---|
| `${PN_FileName}`, `${PN_FilePath}`, `${PN_FileNameNoExt}` | the file's name, full path, name without extension |
| `${PN_Date}`, `${PN_Time}` | today's date and the current time |
| `${PN_SelectedText}` | the text that was selected before the clip was inserted |
| `${PN_CurrentWord}`, `${PN_CurrentLine}` | the word at the cursor, the line number |
| `${PN_ProjectName}`, `${PN_ProjectPath}` | the active project and its folder |

The TextMate names (`${TM_FILENAME}`, `${TM_SELECTED_TEXT}` ...) work too, so clips from other editors often need no changes.

`${PN_SelectedText}` makes "wrap" clips possible. Select a few lines, double-click a clip like this one in the pane, and the lines end up inside the `try` block:

```
try {
	${PN_SelectedText}
} catch (${1:...}) {
	$0
}
```

## Tutorial: your own file header

1. Open a file of the language you want, say a `.py` file, and show the **Text Clips** pane (Alt+F7).
2. Click **Add Clip** in the pane. Give it the shortcut `hdr` and the hint *File header*.
3. As the text, type:
   ```
   # ${PN_FileName}
   # Created ${PN_Date} by ${1:your name}
   $0
   ```
4. Click **OK**. In any Python file, type `hdr` and press Tab: the header appears with the file name and date filled in, and *your name* selected for typing.

## Good to know

To change a clip, select it and click **Edit Clip**, or right-click it and choose **Edit**. **Add Clip Set** makes a new group for the scheme.

Your changes are saved immediately in the `clips` folder of your settings. Editing a built-in clip saves your own copy; built-in sets cannot be removed, but if you remove your edited copy, the original comes back. The files use PN's `.clips` format, so clip sets from Programmer's Notepad can be copied into that folder.
