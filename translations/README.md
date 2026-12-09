# Translating PN-Qt

Every text of the interface (menus, dialogs, options, tooltips, messages) is
collected in one file per language, such as `pnqt_de.ts` for German. You
translate in that file; the build compiles it into the program.

## Translating

1. Collect the current texts from the source code (new and changed texts are
   added, texts that no longer exist are removed):

   ```sh
   cmake --build build --target update_translations
   ```

2. Open the file in Qt Linguist (in the distrobox):

   ```sh
   linguist translations/pnqt_de.ts
   ```

   On the left are the contexts, usually one per window or dialog
   (`MainWindow` holds the menus, `Prefs` the options). Each text shows where
   it is used. Type the translation, then press Ctrl+Enter to mark it done and
   move on. Unfinished drafts are used too, until you confirm or correct them.

3. Build and try it: `cmake --build build`, then choose the language in
   **Tools > Options > General > Interface > Language** and restart PN-Qt.

To try a translation without building, compile it yourself and point PN-Qt at
it:

```sh
/usr/lib/qt6/bin/lrelease translations/pnqt_de.ts -qm /tmp/pnqt_de.qm
PNQT_TRANSLATION=/tmp/pnqt_de.qm ./build/pnqt
```

## The German translation

All German texts are reviewed (December 2026). New interface texts get a
machine-made German draft, marked unfinished (a question mark in Linguist);
drafts are used by the program like finished texts, so nothing shows in
English in the meantime. Go through them in Linguist: correct what reads
wrong and press Ctrl+Enter to confirm. **Ctrl+J** jumps to the next
unfinished text.

## Things to keep

- **`&` marks the Alt shortcut** of a menu item or button (`&File` shows as
  **File** with the F underlined). Keep one `&` in the translation and pick a
  letter that is not already taken in the same menu or dialog.
- **`%1`, `%2` ...** are filled in by the program (a file name, a number).
  Keep them; their order in the sentence may change.
- **`...` at the end of a menu item** means it opens a dialog. Keep it.
- **Key names:** shortcuts next to menu items are shown by Qt in the user's
  language (Strg+Umschalt+F). Where a text names a key itself, write it the
  same way: Strg, Umschalt, Leertaste, Hoch, Herunter, Links, Rechts, Entf,
  Einfg (Alt, Enter, Esc, Tab stay).
- A language is only used once its file has translated texts. Until then a
  German system gets the English interface, not a mix.

## A new language

Add `translations/pnqt_<code>.ts` to `qt_add_translations` in
`CMakeLists.txt`, the language to the **Language** option in
`src/prefs/Options.cpp`, then run `update_translations` as above. The help is
translated separately, as Markdown in `docs/help/<code>/`.

## For developers

`tst_mnemonics_de` fails when two items of one menu, dialog or options page
have the same Alt letter in German and names them (`tst_mnemonics_en` does
the same for English).

`tst_i18n` opens every menu, dialog, pane and options page with a test
translator and fails on any visible text that cannot be translated. A text is
translatable when it goes through `tr()` in a class with `Q_OBJECT`, or
through `QCoreApplication::translate("Context", "text")`. Files with a small
`tr()` helper outside a class (`Options.cpp`, `McpTools.cpp` ...) may use it
only in free functions; inside a member function of a class without
`Q_OBJECT`, call `QCoreApplication::translate` with the helper's context, or
`lupdate` files the text under the class name and the translation is never
found.
