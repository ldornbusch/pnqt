<!-- ui: dialog.find, find.tabs -->
# Find and Replace (Suchen und Ersetzen)

Ein Dialog mit vier Reitern: **Find** (Strg+F), **Replace** (Strg+R oder Strg+H), **Find in Files** (Strg+Umschalt+F) und **Replace in Files**. Er bleibt beim Arbeiten offen und wird durchscheinend, wenn er den Fokus verliert (Options > Interface > Find Dialog). F3 wiederholt die letzte Suche auch bei geschlossenem Dialog.

<!-- id: find.what -->
### Find what (Suchen nach)
Der Text oder reguläre Ausdruck, der gesucht wird. Die Liste merkt sich die letzten Suchen; die Schaltfläche ▸ daneben fügt Bausteine regulärer Ausdrücke ein.

<!-- id: find.replaceWith -->
### Replace with (Ersetzen durch)
Der Ersatztext (Reiter Replace). Bei regulären Ausdrücken fügt `$1` oder `\1` die erste Gruppe ein; die Schaltfläche ▸ listet die Platzhalter.

<!-- id: find.where -->
### Find where (Suchen in)
Wo Find in Files sucht: ein Ordner, den Sie eintippen oder auswählen, der Ordner der aktuellen Datei, die offenen Dateien oder das aktive Projekt.

<!-- id: find.browse -->
### Browse (Durchsuchen)
Wählt den Ordner für Find where.

<!-- id: find.fileTypes -->
### File types (Dateitypen)
Dateinamenmuster, getrennt durch `;`, zum Beispiel `*.cpp;*.h`. `*.*` durchsucht alle Dateien.

## Optionen

<!-- id: find.wholeWord -->
### Match whole word only (Nur ganzes Wort)
Findet den Text nur als ganzes Wort, nicht innerhalb eines längeren.

<!-- id: find.matchCase -->
### Match case (Groß-/Kleinschreibung beachten)
Groß- und Kleinbuchstaben müssen genau passen.

<!-- id: find.regex -->
### Regular expression (Regulärer Ausdruck)
Liest Find what als Perl-kompatiblen regulären Ausdruck (`\d`, `\w`, Gruppen, Look-ahead und Look-behind).

<!-- id: find.backslashes -->
### Allow backslash expressions (Backslash-Ausdrücke erlauben)
Erlaubt in normalem Text `\n`, `\t`, `\r`, `\\` und `\xHH` in beiden Feldern.

<!-- id: find.searchUp -->
### Search up (Nach oben suchen)
Sucht in Richtung Dokumentanfang.

<!-- id: find.subfolders -->
### Search subdirectories (Unterordner durchsuchen)
Find in Files sucht auch in den Ordnern innerhalb des Ordners.

<!-- id: find.includeHidden -->
### Include hidden (Versteckte einschließen)
Durchsucht auch versteckte Dateien und Ordner (Namen mit Punkt am Anfang, etwa `.git`).

<!-- id: find.backups -->
### Keep backup copies (Sicherungskopien behalten)
Replace in Files speichert das Original jeder geänderten Datei daneben als `<name>.bak`.

## Search (Suchbereich)

<!-- id: find.scope.document -->
### Current document (Aktuelles Dokument)
Durchsucht das aktive Dokument.

<!-- id: find.scope.allDocuments -->
### All open documents (Alle offenen Dokumente)
Durchsucht alle offenen Dokumente nacheinander.

<!-- id: find.scope.project -->
### Current project (Aktuelles Projekt)
Durchsucht die offenen Dokumente, die zum aktiven Projekt gehören. Ohne offenes Projekt ausgegraut.

<!-- id: find.scope.selection -->
### In selection (In der Auswahl)
Replace All und Mark All wirken nur innerhalb der Auswahl.

## Schaltflächen

<!-- id: find.findNext -->
### Find Next (Weitersuchen)
Wählt den nächsten Treffer aus (Enter). Im Reiter Find in Files startet es die Suche; die Ergebnisse erscheinen im Fenster Find Results.

<!-- id: find.markAll -->
### Mark All (Alle markieren)
Hebt jeden Treffer im Dokument hervor, mit In selection nur in der Auswahl.

<!-- id: find.replace -->
### Replace (Ersetzen)
Ersetzt den ausgewählten Treffer und wählt den nächsten aus.

<!-- id: find.replaceAll -->
### Replace All (Alle ersetzen)
Ersetzt alle Treffer auf einmal, als ein Rückgängig-Schritt. Im Reiter Replace in Files ändert es die Dateien ohne Vorschau; Find Next zeigt dort zuerst eine Vorschau mit einem Häkchen pro Treffer.

<!-- id: find.status -->
### Statuszeile
Zeigt, was passiert ist: „Passed the end of the document“, die Zahl der Ersetzungen oder warum nichts gefunden wurde.
