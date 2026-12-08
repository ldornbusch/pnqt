<!-- order: 2 -->
# Kodierungen und Zeilenenden

Eine Textdatei ist nur eine Reihe von Bytes. Die **Kodierung** legt fest, welche Bytes für welche Buchstaben stehen. Bei einfachem englischem Text stimmen fast alle Kodierungen überein, doch sobald eine Datei `ä`, `€`, `ñ` oder `日本` enthält, werden die Buchstaben zu Zeichensalat, wenn man sie mit der falschen Kodierung öffnet. PN-Qt ermittelt die Kodierung beim Öffnen und speichert die Datei in derselben zurück, sodass sich eine Datei, die Sie nur an einer Stelle bearbeiten, nirgends sonst ändert.

## Die Kodierungen

| Name in PN-Qt | Was es ist | Wo Sie ihr begegnen |
|---|---|---|
| **UTF-8** | Unicode, jedes Zeichen jeder Sprache | Die übliche Wahl heute: Quelltext, Webseiten, Dateien unter Linux und macOS |
| **UTF-8 mit BOM** | Dasselbe, aber die Datei beginnt mit einer kurzen unsichtbaren Markierung, der *Byte-Order-Mark* (BOM) | Dateien von Windows-Programmen wie Notepad |
| **UTF-16 Little Endian** / **Big Endian** | Unicode mit zwei Bytes pro Zeichen, immer mit Markierung | Manche Windows-Dateien, Ressourcen- und Logdateien |
| **ANSI** | Ein Byte pro Zeichen, nur einige hundert Zeichen (Windows-1252 für westliche Sprachen) | Ältere Dateien, besonders von Windows |

Die Statusleiste zeigt die Kodierung des aktiven Dokuments.

## Wie PN-Qt die Kodierung wählt

Beim Öffnen einer Datei prüft PN-Qt in dieser Reihenfolge:

1. Eine Markierung am Dateianfang entscheidet: UTF-8 oder UTF-16.
2. Sonst ist die Datei UTF-8, wenn die Bytes gültiges UTF-8 sind. Auch eine Datei mit nur einfachen englischen Buchstaben landet hier.
3. Sonst wird sie als ANSI gelesen.

Bytes, die nicht zur Kodierung passen, bleiben, wie sie sind, und werden nie stillschweigend ersetzt: Der Editor zeigt sie als Bytes, und beim Speichern werden sie zurückgeschrieben. Die einzige Ausnahme ist eine UTF-16-Datei mit einer ungeraden Zahl von Bytes: Ihr letztes Byte lässt sich nicht anzeigen, deshalb sagt es eine Leiste beim Öffnen, und PN-Qt fragt, bevor es beim Speichern wegfällt.

Das trifft fast immer zu. Wenn nicht, sagen Sie es PN-Qt selbst: Wählen Sie unter **Datei > Öffnen** im Feld **Kodierung** unter der Dateiliste die Kodierung statt **Automatisch**. Siehe [Öffnen und Speichern unter](../dialogs/open-save.md).

Neue Dateien erhalten die Kodierung aus **Extras > Optionen > Allgemein > [Standardwerte](../options/editor.md)**, also **UTF-8**, solange Sie nichts ändern.

## Beispiel: verstümmelter Text (Mojibake)

Eine UTF-8-Datei enthält das Wort `Grüße`. Wird sie als ANSI gelesen, wird jeder Sonderbuchstabe zu zwei seltsamen Zeichen:

```
Grüße      read as UTF-8   (correct)
GrÃ¼ÃŸe    read as ANSI    (wrong)
```

Sehen Sie in einer Datei überall `Ã` gefolgt von einem weiteren Zeichen, ist es UTF-8, das als ANSI angezeigt wird. Wählen Sie **Datei > Kodierung > Neu interpretieren als > Als UTF-8 neu interpretieren**, oder schließen Sie die Datei ohne zu speichern und öffnen Sie sie erneut, mit **Kodierung** auf **UTF-8** im Dialog **Öffnen**. Der umgekehrte Fall (eine ANSI-Datei als UTF-8 gelesen) kann bei der automatischen Erkennung nicht auftreten, weil eine solche Datei kein gültiges UTF-8 ist.

## Eine Datei umwandeln

Um eine Datei in einer anderen Kodierung zu speichern, öffnen Sie sie, wählen die neue unter **Datei > Kodierung** und speichern. Der Text im Editor ändert sich nicht, nur die Bytes auf der Festplatte; bis Sie speichern, gilt das Dokument als geändert, sodass **Alles speichern** und das Schließen es berücksichtigen. Sie können die Kodierung auch unter **Datei > Eigenschaften** ändern ([Dateieigenschaften](../dialogs/file-properties.md)).

ANSI kann nicht jedes Zeichen aufnehmen. Wandeln Sie eine Datei, die etwa `€` zusammen mit griechischem oder chinesischem Text enthält, in ANSI um, warnt PN-Qt vorher, weil diese Zeichen als `?` gespeichert würden. Speichern Sie eine ANSI-Datei, in die solche Zeichen geraten sind, bietet PN-Qt an, sie stattdessen als UTF-8 zu speichern.

## Zeilenenden

Auch das Ende einer Zeile wird je nach Herkunft einer Datei unterschiedlich gespeichert:

| Name | Bytes | Verwendet von |
|---|---|---|
| **Windows (CRLF)** | Wagenrücklauf + Zeilenvorschub | Windows |
| **Unix (LF)** | Zeilenvorschub | Linux, macOS, den meisten Quelltexten |
| **Macintosh (CR)** | Wagenrücklauf | nur sehr alten Macs |

PN-Qt übernimmt das Zeilenende vom ersten Zeilenumbruch der Datei und behält es bei; die Statusleiste zeigt es an. Ändern können Sie es unter **Extras > Zeilenenden**. Ist **Automatisch konvertieren** angekreuzt (die Voreinstellung), wandelt die Wahl eines Zeilenendes auch alle vorhandenen Zeilenumbrüche der Datei um; ohne diese Option erhalten nur die Zeilen, die Sie ab jetzt tippen, das neue Ende. **Speichern unter** hat ein Feld **Dateiformat**, das dasselbe beim Speichern erledigt, und **Ansicht > Zeilenende-Markierungen** zeigt die Zeilenenden als kleine Zeichen an.

## Gut zu wissen

Beschwert sich ein Werkzeug, Compiler oder Webserver über seltsame Zeichen am Dateianfang, mag er vielleicht die Byte-Order-Mark nicht: Stellen Sie die Datei von **UTF-8 mit BOM** auf **UTF-8** um. Shell-Skripte mit Windows-Zeilenenden scheitern unter Linux oft mit Fehlern wie `bad interpreter`; stellen Sie sie auf **Unix (LF)** um.

Für ANSI-Dateien auf Japanisch, Chinesisch oder Koreanisch wählen Sie die passende Codepage unter **Multibyte-Zeichenunterstützung für ANSI-Dateien** in den Optionen [Standardwerte](../options/editor.md).

Kodierung und Zeilenenden geöffneter Dokumente werden mit der Sitzung gespeichert.
