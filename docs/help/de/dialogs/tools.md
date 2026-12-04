<!-- ui: dialog.tools, dialog.tool -->
# Werkzeuge

**Extras > Werkzeuge hinzufügen** richtet externe Werkzeuge ein: Compiler, Linter, Formatierer oder jedes andere Programm, das Sie aus dem Menü Extras auf Ihre Dateien anwenden möchten. Dieselbe Liste steht auf der Seite **Werkzeuge** unter **Extras > Optionen**, und die Anleitung [Werkzeuge und Skripte](../guides/tools-and-scripts.md) enthält Beispiele.

![Der Dialog Werkzeuge](../images/dialogs/tools.png)

<!-- id: tools.scheme, tools.list, tools.add, tools.edit, tools.remove, tools.up, tools.down -->
### Die Werkzeuglisten
**Schema** wählt, welche Liste Sie bearbeiten: *globale Werkzeuge* stehen immer im Menü Extras, die Werkzeuge eines Schemata nur bei Dokumenten dieses Schemata und Projektwerkzeuge nur, solange ein Projekt geöffnet ist. Die Liste zeigt die Werkzeuge in Menüreihenfolge mit Befehl, Parametern und Tastenkürzel. **Hinzufügen** und **Bearbeiten** (oder ein Doppelklick) öffnen den unten beschriebenen Werkzeugeditor, **Entfernen** löscht ein Werkzeug, und **Nach oben** und **Nach unten** ändern seinen Platz im Menü. **OK** speichert die Listen und aktualisiert das Menü Extras; **Abbrechen** verwirft die Änderungen.

## Der Werkzeugeditor

Beim Hinzufügen oder Bearbeiten eines Werkzeugs öffnet sich ein eigener Dialog mit zwei Seiten, **Eigenschaften** und **Konsolen-E/A**.

![Der Werkzeugeditor](../images/dialogs/tool.png)

<!-- id: tool.name, tool.command, tool.folder, tool.params, tool.symbols -->
### Was ausgeführt wird
**Name** ist der Name des Werkzeugs im Menü Extras und **Befehl** das auszuführende Programm: ein Name im Systempfad wie `make` oder `python3` oder ein vollständiger Pfad, den Sie mit **...** wählen. **Ordner** ist der Ort, an dem es läuft (neue Werkzeuge beginnen mit `%d`, dem Ordner der aktuellen Datei), und **Parameter** sind seine Befehlszeilenargumente, etwa `"%f"` für die aktuelle Datei in Anführungszeichen. **Sondersymbole** listet alles, was Sie dort verwenden können, vom Wort am Cursor bis zu Projektpfaden und Umgebungsvariablen, und fügt eines per Doppelklick ein; `%?` fragt jedes Mal nach den Parametern, und **Schrägstriche in Pfaden verwenden** schreibt Pfade mit `/` für Unix-artige Werkzeuge unter Windows.

<!-- id: tool.shortcut, tool.save -->
### Tastenkürzel und Speichern
**Tastenkürzel** startet das Werkzeug mit einer Tastenkombination: Drücken Sie die Tasten im Feld, **Leeren** entfernt sie wieder, und ein Hinweis warnt Sie, wenn ein anderer Befehl sie schon verwendet. **Speichern** bestimmt, was vor dem Start des Werkzeugs gespeichert wird; das ist wichtig für Compiler, die die Datei von der Festplatte lesen. Setzen Sie bei Werkzeugen, die die Datei umschreiben, etwa einem Formatierer, das Häkchen bei **Dieses Werkzeug ändert die aktuelle Datei.**, damit die Datei danach neu geladen wird.

<!-- id: tool.stdin, tool.capture, tool.outputTo -->
### Ein- und Ausgabe
**Meine Auswahl über die Standardeingabe an dieses Werkzeug übergeben** schickt den markierten Text oder das ganze Dokument an das Werkzeug. **Ausgabe erfassen?** zeigt, was das Werkzeug ausgibt, und **Ausgabe vor dem Ausführen leeren?** beginnt jeden Lauf mit einer leeren Ausgabe. **Ausgabe** wählt, wohin sie geht: in den Bereich [Ausgabe](../panes/output.md), in den eigenen Ausgabebereich des Fensters oder mit *Meine Auswahl ersetzen.* in den Text selbst; das Werkzeug wird so zum Textfilter, dessen Ausgabe den Text in einem Rückgängig-Schritt ersetzt (schlägt das Werkzeug fehl, ändert sich nichts).

<!-- id: tool.customParser, tool.pattern, tool.test, tool.testResult -->
### Fehler in der Ausgabe finden
**Den eingebauten Fehlerparser verwenden.** erkennt die Meldungen gängiger Compiler und Interpreter, sodass ein Klick auf einen Fehler zu seiner Zeile führt. Für andere Werkzeuge wählen Sie **Nach eigenem Muster suchen** und schreiben ein **Muster**, in dem `%f` für den Dateinamen, `%l` für die Zeile und `%c` für die Spalte steht, zum Beispiel `%f:%l: `; der Rest ist ein regulärer Ausdruck. Fügen Sie eine Zeile echter Ausgabe in **Test** ein, um zu sehen, was das Muster darin findet oder warum es nicht passt.
