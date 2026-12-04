<!-- ui: prefs.page.editor.autocomplete -->
# Autocomplete

**Tools > Options > General > Autocomplete** sets up the list that completes words as you type, and the automatic closing of HTML and XML tags.

<!-- id: autocomplete.enabled, autocomplete.keywords, autocomplete.tags, autocomplete.when, autocomplete.chars -->
### The word list
**Enable AutoComplete** turns it on; **Edit > Autocomplete** (Ctrl+Space) then lists the matching words at the caret. The list holds the words of the document, plus the keywords of its language with **Include Scheme Keywords** and the functions, classes and other names ctags finds in the open documents with **Include Tags** ([Tags](tools.tags.md)). **AutoComplete when asked** opens the list only on Ctrl+Space, while **AutoComplete After** opens it by itself once a word has the number of characters you set.

<!-- id: autocomplete.closeTags -->
### Auto-Close HTML/XML Tags
When you type the `>` of an opening tag in HTML, XML or PHP, the matching closing tag is inserted after the caret. It works only while autocomplete is enabled.
