<!-- ui: prefs.page.styles.edit -->
# Styles

**Tools > Options > Fonts and Colours > Styles** edits the light and the night theme side by side: their font and the colours of every style. Your changes are saved as your own copy of the theme, and **Cancel** takes them back. See [Schemes and themes](../guides/schemes-and-themes.md).

<!-- id: styles.theme, styles.saveAs, styles.import, styles.systemFont, styles.font, styles.size -->
### Themes and their font
**Theme** picks the theme to edit in each column; which themes are actually used is set on the [Fonts and Colours](styles.md) page. **Save As** keeps the theme under a new name as your own variant, and **Load** adds a theme file (.toml) and opens it. **System fixed font** uses your system's fixed-width font, or you choose a **Font** of your own, and **Font size** sets the size for the whole theme, while **View > Zoom** changes a single window.

<!-- id: styles.roles, styles.fg, styles.bg, styles.copy.fg.toNight, styles.bold, styles.ownFont, styles.preview -->
### Changing a style
The list holds the styles of the theme, such as comments, strings or keywords, to which every language maps its highlighting; select one to change it in both columns. Tick **Text colour** or **Background** to give the style its own colour, or untick it to inherit from the more general style; the arrows copy a colour from light to night or back, adjusted for the other background (Shift+click copies it exactly). **Bold**, **Italic**, **Underline** and **Fill to end of line** set its look, with a half-ticked box meaning inherited, and **Own font** gives it a font and size of its own. The preview shows sample text in the selected style.

<!-- id: styles.resetRole, styles.resetTheme -->
### Resetting
**Reset Style** sets the selected style back to how the theme ships it, and **Reset Theme** throws away all your changes to the theme, after asking.
