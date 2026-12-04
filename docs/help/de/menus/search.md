<!-- ui: menu.search -->
<!-- order: 3 -->
# Menü Suchen

Das Menü Suchen findet und ersetzt Text, im aktiven Dokument oder in vielen Dateien auf einmal. Die meisten Befehle öffnen den Dialog [Suchen und Ersetzen](../dialogs/find.md) auf der passenden Registerkarte; die übrigen wiederholen die letzte Suche ohne Dialog oder suchen schon während der Eingabe.

![Das Menü Suchen](../images/menus/search.png)

<!-- id: search.find, search.findNext, search.findPrevious, search.findNextCurrentWord, search.findPreviousCurrentWord -->
### Suchen
**Suchen** (Strg+F) öffnet die Registerkarte **Suchen** des Dialogs. Nach einer Suche wiederholen **Weitersuchen** (F3) und **Rückwärts suchen** (Umschalt+F3) sie vorwärts oder rückwärts, auch bei geschlossenem Dialog; vor der ersten Suche öffnet **Weitersuchen** den Dialog. **Aktuelles Wort weitersuchen** (Strg+F3) und **Aktuelles Wort rückwärts suchen** (Strg+Umschalt+F3) suchen nach dem Wort am Cursor oder dem markierten Text, praktisch, um einer Variablen durch eine Datei zu folgen, ohne ihren Namen einzutippen.

<!-- id: search.replace, search.findInFiles, search.replaceInFiles, search.undoReplaceInFiles -->
### Ersetzen und Suchen in Dateien
**Ersetzen** (Strg+R oder Strg+H) öffnet die Registerkarte **Ersetzen** für das aktive Dokument. **In Dateien suchen** (Strg+Umschalt+F) durchsucht einen Ordner, die offenen Dateien oder das aktive Projekt und listet die Treffer im Bereich [Suchergebnisse](../panes/find-results.md) auf, wo ein Doppelklick die Datei an der Fundstelle öffnet. **In Dateien ersetzen** (Strg+Umschalt+R) ersetzt in vielen Dateien auf einmal: Sie können jede Änderung vorher in den **Suchergebnissen** ansehen und das Häkchen bei denen entfernen, die bleiben sollen, wie sie sind. **Ersetzen in Dateien rückgängig** stellt die Dateien wieder her, wie sie vor dem letzten Ersetzen waren; Dateien, die sich seitdem geändert haben, bleiben unangetastet, und die **Suchergebnisse** sagen Ihnen, welche.

<!-- id: search.quickFind -->
### Schnellsuche
**Schnellsuche** (Strg+/) zeigt unten im Fenster eine kleine Leiste, die schon während der Eingabe sucht. Enter springt zum nächsten Treffer, Umschalt+Enter zum vorherigen, und Esc schließt die Leiste ([Schnellsuche](../windows/quick-find.md)).
