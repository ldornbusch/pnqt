<!-- ui: prefs.page.editor.autocomplete -->
# Autovervollständigen

**Extras > Optionen > Allgemein > Autovervollständigen** richtet die Liste ein, die Wörter beim Tippen vervollständigt, sowie das automatische Schließen von HTML- und XML-Tags.

<!-- id: autocomplete.enabled, autocomplete.keywords, autocomplete.tags, autocomplete.when, autocomplete.chars -->
### Die Wortliste
**Autovervollständigung aktivieren** schaltet sie ein; **Bearbeiten > Autovervollständigen** (Strg+Leertaste) listet dann die passenden Wörter am Cursor auf. Die Liste enthält die Wörter des Dokuments, mit **Schlüsselwörter des Schemata einbeziehen** auch die Schlüsselwörter seiner Sprache und mit **Tags einbeziehen** die Funktionen, Klassen und anderen Namen, die ctags in den geöffneten Dokumenten findet ([Tags](tools.tags.md)). **Autovervollständigung auf Anforderung** öffnet die Liste nur mit Strg+Leertaste, **Autovervollständigung nach** dagegen von selbst, sobald ein Wort die eingestellte Anzahl Zeichen hat.

<!-- id: autocomplete.closeTags -->
### HTML/XML-Tags automatisch schließen
Wenn Sie in HTML, XML oder PHP das `>` eines öffnenden Tags tippen, wird das passende schließende Tag hinter dem Cursor eingefügt. Das funktioniert nur, solange die Autovervollständigung aktiviert ist.
