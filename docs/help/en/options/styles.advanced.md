<!-- ui: prefs.page.styles.advanced -->
# Advanced

**Tools > Options > Fonts and Colours > Advanced** changes a single language (scheme): its colours, its keywords and its indentation. Changes are saved as your own copy of the scheme, and **Cancel** takes them back.

<!-- id: advanced.scheme, advanced.resetScheme -->
### Choosing the language
**Scheme** picks the language to change. **Reset Scheme** throws away all your changes to it and uses the built-in scheme again, after asking.

<!-- id: advanced.styles, advanced.role, advanced.ownColours, advanced.light.fg -->
### Styles and colours
The **Styles** tab lists the styles of the language, each with the role whose theme colours it is drawn in ([Styles](styles.edit.md)). **Role** gives a style a different one, for example to show preprocessor lines like comments; "automatic" picks it from the language's own description. **Own colours** gives a style its own text and background colours in this language only, separately for light and night mode, for when the theme's colours don't suit it; the arrows copy a colour to the other mode, adjusted for the other background (Shift+click copies it exactly).

<!-- id: advanced.keywordSet, advanced.keywords, advanced.sort, advanced.resetKeywords, advanced.indent.none -->
### Keywords and indentation
A language has several keyword lists, such as reserved words and built-in functions; pick one under **Keyword set** and edit its words, separated by spaces or line breaks. They are highlighted in the set's style and offered by autocomplete; **Sort** puts them in alphabetical order and **Reset** brings back the built-in words. On the **More Options** tab, the language either follows **General > [Defaults](editor.md)** or always indents with tabs or with spaces, with a tab width of its own.
