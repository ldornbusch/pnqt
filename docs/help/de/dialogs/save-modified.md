<!-- ui: dialog.saveModified -->
# Geänderte Elemente speichern

Erscheint, wenn Sie mehrere Dokumente auf einmal schließen (**Datei > Alle schließen**, **Fenster > Alle anderen Fenster schließen**) und einige ungespeicherte Änderungen haben, sodass Sie für alle zusammen nur einmal antworten. Beim Beenden behält PN-Qt ungespeicherte Änderungen normalerweise ohne Nachfrage in der Sitzung; diesen Dialog sehen Sie dann nur, wenn **Extras > Optionen > Allgemein > Sitzung > Ungespeicherte Änderungen beim Beenden ohne Nachfrage behalten** ausgeschaltet ist oder die Sitzung nicht gespeichert werden konnte. Siehe [Sitzungen](../guides/sessions.md).

![Der Dialog Geänderte Elemente speichern](../images/dialogs/save-modified.png)

<!-- id: saveModified.list -->
### Liste der Elemente
Jedes Dokument, Projekt und jede Projektgruppe mit ungespeicherten Änderungen, mit Pfad (oder *Neue Datei* bei einem, das nie gespeichert wurde) und dem Zeitpunkt, zu dem die Datei zuletzt gespeichert wurde. Entfernen Sie das Häkchen bei den Elementen, die Sie nicht speichern möchten.

**Ja** speichert die angehakten Elemente und schließt dann; ein neues Dokument fragt zuerst nach einem Namen, und wenn Sie dort abbrechen, wird das Schließen beendet. **Nein** schließt, ohne etwas zu speichern, sodass die Änderungen verloren gehen. **Abbrechen** schließt nichts und bringt Sie zu Ihren Dokumenten zurück.
