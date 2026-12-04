<!-- ui: prefs.page.styles.advanced -->
# Advanced

**Tools > Options > Fonts and Colours > Advanced**: settings for a single language (scheme), such as its own colours, its keywords and its indentation. Changes are saved as your own copy of the scheme; **Cancel** takes them back.

<!-- id: advanced.scheme, advanced.resetScheme -->
### Choosing and resetting the scheme
**Scheme** picks the language to change. **Reset Scheme** deletes all your changes to it and uses the built-in scheme again, after asking.

<!-- id: advanced.styles, advanced.role -->
### Styles and roles
The **Styles** tab lists the styles of the language with the style role each one is drawn in. The role decides its colours, which come from the theme ([Styles](styles.edit.md) page). **Role** gives the selected style a different one, for example to show a language's preprocessor lines like comments; "automatic" picks the role from the language's own description.

<!-- id: advanced.ownColours, advanced.light.fg -->
### Own colours for this language
Gives the selected style its own text and background colours in this language only, separately for light and night mode. Use it when the theme's colours don't suit one language. Click a colour to choose it; the arrows between light and night copy a colour to the other mode, adjusted so it reads well on the other background, and Shift+click copies it exactly.

<!-- id: advanced.keywordSet, advanced.keywords, advanced.sort, advanced.resetKeywords -->
### Keywords
Languages have several keyword lists, such as reserved words and built-in functions; choose one under **Keyword set**. Its words are separated by spaces or line breaks, highlighted in the set's style and offered by autocomplete. **Sort** puts them in alphabetical order, and **Reset** puts back the built-in words of the set.

<!-- id: advanced.indent.none -->
### Override indentation
On the **More Options** tab: use the defaults from **General > [Defaults](editor.md)**, or always indent this language with tabs or with spaces. With tabs or spaces you can also set its own tab width.
