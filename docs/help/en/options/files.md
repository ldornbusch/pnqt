<!-- ui: prefs.page.files -->
# Files

**Tools > Options > Files** tidies up files when you save them and decides which scheme a file gets from its name. Its sub-pages set up new files and the files that belong together, such as a header and its source.

<!-- id: files.stripTrailing, files.ensureNewline -->
### File Save Options
**Strip trailing spaces before saving** removes spaces and tabs at the ends of lines each time you save, as an edit you can undo. **Ensure file ends with a blank line** adds a line break at the end of the file if it doesn't have one, as many tools expect.

<!-- id: prefs.fileTypes.list, prefs.fileTypes.add -->
### File Types
This list decides which scheme a file gets from its name, before the schemes' own extensions are looked at. An entry can be an extension (.inc), a whole file name (SConstruct) or a wildcard (*.conf); **Add** one and choose its scheme, or **Edit** (or double-click) and **Remove** an existing one.
