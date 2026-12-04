<!-- ui: prefs.page.editor.autocomplete -->
# Autocomplete

Tools > Options > General > Autocomplete: the word list that completes what you type, and automatic closing of HTML and XML tags.

## AutoComplete Settings

<!-- id: autocomplete.enabled -->
### Enable AutoComplete
Turns autocomplete on. Edit > Autocomplete (Ctrl+Space) then shows the list of matching words at the caret.

<!-- id: autocomplete.keywords -->
### Include Scheme Keywords
Adds the keywords of the document's language to the list. When off, the list only has words from the document itself.

<!-- id: autocomplete.tags -->
### Include Tags
Adds the names of functions, classes and other symbols found by ctags in the open documents. See [Tags](tools.tags.md).

<!-- id: autocomplete.when -->
### When to show the list
Shows the list only when you ask for it with Ctrl+Space, or by itself as you type.

<!-- id: autocomplete.chars -->
### After
How many characters of a word you type before the list opens by itself.

<!-- id: autocomplete.closeTags -->
### Auto-Close HTML/XML Tags
When you type the `>` of an opening tag in HTML, XML or PHP, inserts the matching closing tag after the caret. It works only while autocomplete is enabled.
