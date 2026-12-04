<!-- ui: dialog.find, find.tabs -->
# Suchen und Ersetzen

Ein Dialog mit vier Registerkarten: **Suchen** (Strg+F), **Ersetzen** (Strg+R oder Strg+H), **In Dateien suchen** (Strg+Umschalt+F) und **In Dateien ersetzen**. Er bleibt offen, während Sie arbeiten, und wird durchscheinend, wenn er den Fokus verliert (**Extras > Optionen > Allgemein > Oberfläche**); F3 wiederholt die letzte Suche auch nach dem Schließen.

<!-- id: find.what, find.replaceWith -->
### Suchen nach und Ersetzen durch
**Suchen nach** ist der Text oder reguläre Ausdruck, der gesucht wird, und **Ersetzen durch** auf den beiden Ersetzen-Registerkarten das, was an seine Stelle tritt. Beide Listen merken sich Ihre letzten Eingaben, und die Schaltfläche **▸** daneben fügt Bausteine für reguläre Ausdrücke ein oder, beim Ersetzen, Platzhalter wie `$1` für die erste Gruppe.

<!-- id: find.wholeWord, find.matchCase, find.searchUp, find.regex, find.backslashes -->
### Suchoptionen
**Nur ganze Wörter** findet den Text nur als ganzes Wort, **Groß-/Kleinschreibung beachten** unterscheidet Groß- und Kleinbuchstaben, und **Nach oben suchen** sucht zum Anfang des Dokuments hin. **Regulärer Ausdruck** behandelt **Suchen nach** als Perl-kompatibles Muster mit `\d`, `\w`, Gruppen und Look-around; die Anleitung [Reguläre Ausdrücke](../guides/regular-expressions.md) erklärt sie. **Backslash-Ausdrücke erlauben** lässt einfachen Text `\n`, `\t`, `\r`, `\\` und `\xHH` enthalten.

<!-- id: find.scope.document, find.scope.allDocuments, find.scope.project, find.scope.selection -->
### Wo gesucht wird
Auf den Registerkarten **Suchen** und **Ersetzen** legt das Feld **Suchen** fest, was durchsucht wird: **Aktuelles Dokument**, **Alle geöffneten Dokumente** nacheinander oder mit **Aktuelles Projekt** die geöffneten Dokumente des aktiven Projekts (ausgegraut, wenn kein Projekt geöffnet ist). **In der Auswahl** lässt **Alle ersetzen** und **Alle markieren** nur innerhalb der Auswahl arbeiten.

<!-- id: find.where, find.browse, find.fileTypes, find.subfolders, find.includeHidden, find.backups -->
### In Dateien suchen
Auf den beiden Dateien-Registerkarten ist **Suchen in** ein Ordner, den Sie eintippen oder mit der Schaltfläche **...** wählen, der Ordner der aktuellen Datei, die geöffneten Dateien oder das aktive Projekt, und **Dateitypen** nimmt Masken wie `*.cpp;*.h` auf (`*.*` für alle Dateien). **Unterordner durchsuchen** bezieht die Ordner darin ein, und **Versteckte einbeziehen** durchsucht auch versteckte Dateien und Ordner wie `.git`. Mit **Sicherungskopien (.bak) behalten** legt In Dateien ersetzen das Original jeder geänderten Datei als `<name>.bak` daneben ab.

<!-- id: find.findNext, find.markAll, find.replace, find.replaceAll, find.status -->
### Die Schaltflächen
**Weitersuchen** (Enter) markiert den nächsten Treffer, und **Alle markieren** hebt alle Treffer hervor. **Ersetzen** ersetzt den markierten Treffer und geht zum nächsten, und **Alle ersetzen** ersetzt alle Treffer auf einmal, als ein einziger Rückgängig-Schritt. Auf den Dateien-Registerkarten heißt die erste Schaltfläche **Alle finden**: Sie listet die Treffer im Bereich [Suchergebnisse](../panes/find-results.md) auf, und bei In Dateien ersetzen zeigt sie dort eine Vorschau mit einem Häkchen je Treffer, während **Alle ersetzen** die Dateien sofort ändert. Die Zeile unten sagt, was passiert ist, etwa „Ende des Dokuments überschritten“ oder die Zahl der Ersetzungen.
