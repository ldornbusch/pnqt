<!-- ui: dialog.open, dialog.saveAs -->
# Öffnen und Speichern unter

**Datei > Öffnen** (Strg+O) und **Datei > Speichern unter** verwenden die üblichen Dateidialoge mit je einer zusätzlichen Liste: der Kodierung beim Öffnen und den Zeilenenden beim Speichern.

## Öffnen

Wählen Sie eine oder mehrere Dateien und klicken Sie auf **Öffnen**; jede öffnet sich in einem eigenen Fenster. **Dateien des Typs** zeigt *Alle Dateien* oder nur die Dateien einer Sprache, etwa `C / C++ (*.c *.cpp *.h ...)`; es gibt einen Eintrag für jedes Schema, gebildet aus den Dateitypen, die das Schema kennt.

![Der Dialog Öffnen](../images/dialogs/open.png)

<!-- id: open.encoding -->
### Kodierung
*Automatisch* ermittelt die Kodierung für Sie: aus der Bytereihenfolge-Markierung (BOM), wenn die Datei eine hat, sonst UTF-8, wenn der Text gültiges UTF-8 ist, sonst ANSI. Zeigt eine Datei seltsame Zeichen, öffnen Sie sie erneut und wählen hier die richtige Kodierung. Siehe [Kodierungen](../guides/encodings.md).

## Speichern unter

Speichert das Dokument unter einem neuen Namen oder in einem anderen Ordner; ein neues, noch nie gespeichertes Dokument bekommt diesen Dialog beim ersten Speichern. **Dateien des Typs** ist dieselbe Liste wie im Dialog Öffnen und filtert, welche Dateien Sie im Ordner sehen.

![Der Dialog Speichern unter](../images/dialogs/save-as.png)

<!-- id: saveAs.format -->
### Dateiformat
*Dateiformat nicht ändern.* behält die Zeilenenden des Dokuments. Die anderen Einträge wandeln sie vor dem Speichern in Windows (CR+LF), Unix (LF) oder Macintosh (CR) um, zum Beispiel wenn eine Datei auf ein anderes System geht.
