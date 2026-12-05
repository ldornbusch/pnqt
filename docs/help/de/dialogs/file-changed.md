<!-- ui: dialog.fileChanged, dialog.saveReadOnly -->
# Geänderte und schreibgeschützte Dateien

Zwei Fragen, die PN-Qt zu Dateien auf der Festplatte stellt: wenn ein anderes Programm eine geöffnete Datei geändert hat, und wenn sich eine Datei nicht speichern lässt, weil sie schreibgeschützt ist.

## Datei geändert

PN-Qt bemerkt, wenn eine geöffnete Datei von einem anderen Programm geändert wurde, etwa von der Versionsverwaltung oder einem Werkzeug. Das aktive Fenster fragt, sobald sich seine Datei ändert, die anderen, wenn Sie zu ihnen wechseln. Mit **Extras > Optionen > Allgemein > Von anderen Programmen geänderte Dateien ohne Nachfrage neu laden** laden sich Dokumente ohne ungespeicherte Änderungen von selbst neu.

Die Frage warnt nur dann, dass Ihre Änderungen verloren gehen, wenn Sie ungespeicherte haben. **Ja** lädt die Datei neu von der Festplatte und ändert dabei nur die Zeilen, die sich unterscheiden: Cursor, Bildlaufposition, Faltungen und Lesezeichen bleiben, die geänderten Zeilen leuchten auf und verblassen, und die Statusleiste sagt, wie viele Änderungen hereinkamen (ein Klick vergleicht den Text vor und nach dem Neuladen). Das Neuladen ist ein Rückgängig-Schritt, sodass **Bearbeiten > Rückgängig** Ihren alten Text zurückholt. **Nein** lässt Ihren Text, wie er ist; das Dokument gilt dann als geändert, weil es nicht mehr zur Datei passt, und beim Speichern werden die Änderungen des anderen Programms überschrieben. **Vergleichen** zeigt zuerst die Datei auf der Festplatte und Ihren Text nebeneinander in einem Vergleichsfenster, ohne etwas zu ändern; die Frage kommt wieder, sobald Sie zum Fenster des Dokuments zurückkehren.

Setzen Sie ein Häkchen bei **Diese Datei nicht auf Änderungen prüfen**, um die Frage für diese Datei bis zum Schließen abzuschalten; das ist nützlich für Protokolldateien, die sich ständig ändern.

## Eine schreibgeschützte Datei speichern

Diese Frage erscheint, wenn Sie eine Datei speichern, die auf der Festplatte schreibgeschützt ist, sodass PN-Qt nicht hineinschreiben kann. **Speichern unter** speichert Ihren Text stattdessen unter einem anderen Namen oder in einem anderen Ordner und lässt die ursprüngliche Datei unberührt. **Überschreiben** hebt den Schreibschutz auf und speichert über die Datei; ist auch das nicht erlaubt, bietet PN-Qt **Speichern unter** an. **Abbrechen** speichert nicht, und Ihre Änderungen bleiben im Editor.
