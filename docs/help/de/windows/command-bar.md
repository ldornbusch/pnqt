<!-- ui: editor.commandBar -->
# Befehlszeile

Die Befehlszeile ist eine Zeile am unteren Rand eines Dokumentfensters, in die Sie Befehle tippen, statt zur Maus zu greifen, ein wenig wie die Befehlszeile von vi. **Extras > Befehlsmodus** (Alt+X) springt hinein. Mit **Befehlszeile aktivieren** unter **Extras > Optionen > Allgemein > Oberfläche** bleibt sie in jedem Fenster sichtbar; sonst erscheint sie für einen Befehl und verschwindet wieder. Mehr dazu in [Tastatur und Befehle](../guides/keyboard-and-commands.md).

<!-- id: commandBar.edit, commandBar.message -->
### Einen Befehl eingeben
Tippen Sie einen Befehl und drücken Sie Enter; Hoch und Herunter holen frühere zurück, und Esc kehrt zum Text zurück. Die Meldung neben der Zeile zeigt, was der Befehl getan hat, oder in Rot, warum er nicht geklappt hat. Sie können eingeben:

- einen Teil eines Befehlsnamens, etwa `duplicate` oder `word wrap`, und ihn aus der Liste wählen, die auch Ihre Werkzeuge und Skripte enthält; passt nur einer, führt Enter ihn sofort aus.
- `:42`, um zu Zeile 42 zu gehen, oder `:$` für die letzte Zeile.
- `/text`, um den nächsten Treffer zu finden, und `?text` für den vorherigen; `/` allein sucht dasselbe noch einmal. Der Text ist ein [regulärer Ausdruck](../guides/regular-expressions.md), und Groß-/Kleinschreibung zählt.
- `s/old/new/`, um das nächste `old` nach dem Cursor zu ersetzen. Mit angehängtem `g` werden alle in der Auswahl ersetzt, oder im ganzen Dokument, wenn nichts ausgewählt ist, und mit `i` wird die Groß-/Kleinschreibung ignoriert, wie in `s/colour/color/gi`; ein vorangestelltes `%` wirkt immer auf das ganze Dokument.
- `w` zum Speichern, `q` zum Schließen, `wq` oder `x` für beides und `e file`, um eine Datei zu öffnen, die ohne Ordnerangabe neben dem aktuellen Dokument gesucht wird.
