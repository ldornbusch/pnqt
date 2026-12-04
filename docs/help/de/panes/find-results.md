<!-- ui: dock.findResults -->
# Bereich Suchergebnisse

**Ansicht > Fenster > Suchergebnisse** (Alt+F8) listet, was **Suchen > In Dateien suchen** gefunden hat: eine Zeile pro Treffer mit Datei, Zeilennummer und Text. Der Bereich öffnet sich von selbst, wenn eine Suche beginnt, und die Suche läuft im Hintergrund, während Sie weiterarbeiten. Ersetzen in Dateien nutzt denselben Bereich, um seine Änderungen als Vorschau zu zeigen, bevor etwas geschrieben wird ([Suchen und Ersetzen](../dialogs/find.md)).

<!-- id: findResults.list, findResults.status, findResults.stop, findResults.clear -->
### Mit den Ergebnissen arbeiten
Doppelklicken Sie auf ein Ergebnis oder drücken Sie Enter, um die Datei mit dem ausgewählten Treffer zu öffnen; der gefundene Text ist in jeder Zeile hervorgehoben. Das Kontextmenü enthält **Öffnen**, **Kopieren** und **Alles kopieren**, die die ausgewählten bzw. alle Ergebnisse als Text kopieren (auch Strg+C kopiert), sowie **Vergleichen**, das die Dateien zweier ausgewählter Ergebnisse nebeneinander in einem [Vergleichsfenster](../windows/diff-result.md) zeigt. Die Zeile oben zeigt die laufende Suche und danach, wie viele Zeilen und Dateien gefunden wurden; wurden Dateien als binär, zu groß oder unlesbar übersprungen, zeigt ein Mauszeiger darüber, welche. **Die Suche abbrechen** beendet eine laufende Suche und behält das bisher Gefundene, und **Leeren** leert die Liste.

<!-- id: findResults.header, findResults.replaceSelected -->
### Vorschau für Ersetzen in Dateien
Wenn Sie auf der Registerkarte **In Dateien ersetzen** auf **Alle finden** klicken, zeigt der Bereich jede Änderung nach Dateien gruppiert, mit der Zeile, wie sie jetzt ist (**Vorher**), und wie sie werden wird (**Nachher (Vorschau)**); noch wird nichts geschrieben. Entfernen Sie das Häkchen bei einzelnen Änderungen oder ganzen Dateien, um sie unverändert zu lassen, oder setzen bzw. entfernen Sie mit dem Kästchen im Spaltenkopf alle Häkchen auf einmal. **Ausgewählte ersetzen** schreibt dann die angehakten Änderungen und behält dabei Kodierung und Zeilenenden jeder Datei bei, und **Suchen > Ersetzen in Dateien rückgängig** nimmt den ganzen Vorgang zurück.
