<!-- ui: dialog.fileChanged, dialog.saveReadOnly -->
# Geänderte und schreibgeschützte Dateien

Zwei Fragen, die PN-Qt zu Dateien auf der Festplatte stellt: wenn ein anderes Programm eine geöffnete Datei geändert hat, und wenn sich eine Datei nicht speichern lässt, weil sie schreibgeschützt ist.

## Datei geändert

PN-Qt bemerkt, wenn eine geöffnete Datei von einem anderen Programm geändert wurde, etwa von der Versionsverwaltung oder einem Werkzeug. Es prüft das, wenn Sie zu PN-Qt zurückkehren, wenn Sie zum Fenster wechseln und wenn ein Werkzeug fertig ist.

Die Frage warnt nur dann, dass Ihre Änderungen verloren gehen, wenn Sie ungespeicherte haben. **Ja** lädt die Datei neu von der Festplatte. Cursor und Bildlaufposition bleiben erhalten, und das Neuladen ist ein Rückgängig-Schritt, sodass **Bearbeiten > Rückgängig** Ihren alten Text zurückholt. **Nein** lässt Ihren Text, wie er ist; das Dokument gilt dann als geändert, weil es nicht mehr zur Datei passt, und beim Speichern werden die Änderungen des anderen Programms überschrieben.

Setzen Sie ein Häkchen bei **Diese Datei nicht auf Änderungen prüfen**, um die Frage für diese Datei bis zum Schließen abzuschalten; das ist nützlich für Protokolldateien, die sich ständig ändern.

## Eine schreibgeschützte Datei speichern

Diese Frage erscheint, wenn Sie eine Datei speichern, die auf der Festplatte schreibgeschützt ist, sodass PN-Qt nicht hineinschreiben kann. **Speichern unter** speichert Ihren Text stattdessen unter einem anderen Namen oder in einem anderen Ordner und lässt die ursprüngliche Datei unberührt. **Überschreiben** hebt den Schreibschutz auf und speichert über die Datei; ist auch das nicht erlaubt, bietet PN-Qt **Speichern unter** an. **Abbrechen** speichert nicht, und Ihre Änderungen bleiben im Editor.
