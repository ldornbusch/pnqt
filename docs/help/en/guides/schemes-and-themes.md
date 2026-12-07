<!-- order: 7 -->
# Schemes, themes and night mode

Two things decide how your code looks:

| | What it decides | Example |
|---|---|---|
| **Scheme** | Which language a file is, and so what counts as a keyword, a comment, a string | The *Python* scheme knows that `#` starts a comment |
| **Theme** | Which colours and fonts those things get | In the *Light* theme comments are green, in *Night* a softer green |

A scheme does not pick colours itself. It gives each piece of text a **role**, such as *comment*, *keyword*, *string* or *number*, and the theme gives each role its colour. That is why all languages look consistent, and why switching to night mode recolours every language at once.

PN-Qt picks the scheme from the file name; the status bar shows it. To use another one for a document, choose it in **View > Change Scheme**.

## Night mode

PN-Qt has a light and a night (dark) theme, and switches the whole window, menus and panes included. In **View > Night Mode** you choose **Follow System** to be light or dark as your desktop is set, which is the default, or **Light** or **Night** to always use that one. **Toggle Night Mode** (Ctrl+Alt+N) switches between the two.

## Changing colours

Open **Tools > Options > Fonts and Colours > [Styles](../options/styles.edit.md)**. The list holds the roles; for each one the page shows the light and the night version side by side: text colour, background, bold, italic, font. A half-ticked box or the word *inherited* means the role takes that setting from a more general role, so `comment.doc` looks like `comment` until you change it.

The small arrows between the two columns copy a colour from one side to the other. PN-Qt adjusts it so it stays readable on the other background; Shift+click copies it exactly.

Your changes are saved as your own copy of the theme. **Reset Style** and **Reset Theme** bring back the original. **Save As...** keeps your colours as a new theme, which you can then choose on the [Fonts and Colours](../options/styles.md) page.

## A language's own colours

Sometimes one language should differ from the rest, say Markdown headings in blue only in Markdown. Open **Fonts and Colours > [Advanced](../options/styles.advanced.md)**, choose the scheme, pick the style, tick **Own colours for this language** and set the light and night colours. The same page lets you change which role a style uses, edit the scheme's keyword lists and set tabs or spaces just for this language.

## Your own scheme

Schemes are small text files in TOML format. Put a new one in the `schemes` folder of your settings (on Linux `~/.config/pnqt/schemes`). PN-Qt notices new and changed files while it runs; a file with the same name as a built-in scheme replaces it.

This one highlights `.env` files with the lexer that also does INI files:

```toml
[scheme]
name = "dotenv"
title = "Environment file"
lexer = "props"
extensions = ["env"]
filenames = [".env"]

[comments]
line = "#"

[styles]
1 = "comment"
3 = "operator"
5 = "variable"
```

`lexer` names the built-in highlighter to use (`cpp`, `python`, `props`, `xml` and many more); `[styles]` says which role each of the lexer's styles gets. Styles you leave out get a sensible role on their own. The built-in schemes are good models; the easiest start is to copy the one closest to your language.

## Schemes from Programmer's Notepad

Old PN `.scheme` files can be converted from the command line:

```sh
pnqt --import-scheme mylang.scheme
```

The new `.toml` file goes into your `schemes` folder, keeping PN's colours as the language's own colours (adjusted for night mode). Add `--output-dir DIR` to write it somewhere else, and `--force` to overwrite an existing file.

## Font ligatures

Some programming fonts, such as Fira Code, JetBrains Mono or Cascadia Code, draw character pairs like `->`, `!=` or `>=` as one joined shape. PN-Qt shows these ligatures whenever the editor font has them; the text in the file stays the same.

There is no option to turn ligatures on or off. If you do not want them, choose a font without ligatures at the top of the **Styles** page; many of these fonts come in such a variant, for example JetBrains Mono NL or Cascadia Mono.

## Good to know

The editor font and size are part of the theme; change them at the top of the **Styles** page. **View > Zoom In** and **Zoom Out** change only the current window, and **View > Syntax Highlighting** turns colours off for the current document.

The background behind the document windows can be a gradient or a picture: **Fonts and Colours > [Window Background](../options/styles.background.md)**.
