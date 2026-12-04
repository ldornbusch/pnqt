<!-- ui: prefs.page.styles.edit -->
# Styles

**Tools > Options > Fonts and Colours > Styles**: edit the light and the night theme side by side, with their font and the colours of every style. Your changes are saved as your own copy of the theme; **Cancel** takes them back. See [Schemes and themes](../guides/schemes-and-themes.md).

<!-- id: styles.theme, styles.saveAs, styles.import -->
### Choosing, saving and loading themes
**Theme** picks the theme to edit in each column; which themes are actually used is set on the [Fonts and Colours](styles.md) page. **Save As** saves the theme with all its styles under a new name, so you can keep your own variant, and **Load** adds a theme file (.toml) to your themes and opens it for editing.

<!-- id: styles.systemFont, styles.font, styles.size -->
### The theme's font
**System fixed font** uses your system's fixed-width font for the theme; turn it off to choose a **Font** of your own. **Font size** sets the size for the whole theme, while **View > Zoom** makes a single window larger or smaller.

<!-- id: styles.roles -->
### Style list
The styles of the theme, such as comments, strings or keywords; every language maps its highlighting to these. Select one to change it in both columns.

<!-- id: styles.fg, styles.bg, styles.copy.fg.toNight -->
### Text colour and background
**Text colour** and **Background** are the colours of the selected style. Tick the box in front to give the style its own colour, or untick it to inherit the colour from the more general style. The arrows between the columns copy a colour from light to night or back, adjusted so it reads well on the other background; Shift+click copies it exactly.

<!-- id: styles.bold, styles.ownFont, styles.preview -->
### Font style and own font
**Bold**, **Italic**, **Underline** and **Fill to end of line** set the look of the selected style; a half-ticked box means the setting is inherited. **Own font** gives the style its own font and size; when it is off, the style uses the font of the more general style, and in the end the theme's. The preview below shows sample text in the selected style.

<!-- id: styles.resetRole, styles.resetTheme -->
### Resetting styles and themes
**Reset Style** sets the selected style back to how the theme ships it. **Reset Theme** deletes all your changes to the theme and uses the built-in one again, after asking.
