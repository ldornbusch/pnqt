<!-- ui: toolbar.standard -->
# Symbolleiste und Statusleiste

Die Symbolleiste unter den Menüs enthält die meistgenutzten Befehle, und die Statusleiste unten informiert über das aktive Dokument. **Ansicht > Symbolleiste** und **Ansicht > Statusleiste** blenden sie ein oder aus, und der Mauszeiger über einer Schaltfläche oder einem Feld zeigt, wozu es dient.

<!-- id: toolbar.new, toolbar.scheme, toolbar.find, toolbar.findGo, search.web -->
### Symbolleiste
Die Symbolleiste beginnt mit **Neu**, **Öffnen**, **Speichern**, **Alles speichern**, **Schließen**, **Rückgängig**, **Wiederholen**, **Ausschneiden**, **Kopieren** und **Einfügen**; der Pfeil neben **Neu** legt ein Dokument an, das schon zum Beispiel Python oder HTML ist. Das Schema-Feld zeigt und ändert die Sprache, als die das aktive Dokument hervorgehoben wird. Tippen Sie im Suchfeld ein Wort und drücken Sie Enter oder klicken Sie auf **Suchen**, um seinen nächsten Treffer zu finden; der Pfeil neben **Suchen** bietet **Im Web suchen (Google)** für den Text im Feld oder das Wort am Cursor. **Extras > Symbolleiste anpassen** ändert die Schaltflächen und ihre Reihenfolge ([Symbolleiste anpassen](../dialogs/customize-toolbar.md)).

<!-- id: status.selection, status.recording, status.modified, status.scheme -->
### Meldungen und Dokumentzustand
Das breite Feld links zeigt kurze Meldungen von Befehlen und wie viele Zeichen ausgewählt sind, daneben ein rotes **REC**, während ein Makro aufgezeichnet wird. **Geändert** erscheint, solange das Dokument ungespeicherte Änderungen hat, und das Schema-Feld nennt die Sprache, als die es hervorgehoben wird.

<!-- id: status.character, status.position, status.encoding, status.lineEndings, status.overtype -->
### Position und Dateiformat
Das Zeichenfeld zeigt den Codepunkt des Zeichens am Cursor, etwa `U+00E9`, mit ⚠ bei einem, das einen genaueren Blick verdient; der Mauszeiger darüber zeigt Name und Bytes, ein Doppelklick öffnet die [Byte-Ansicht](../guides/byte-view.md). Das Positionsfeld zeigt Zeile und Spalte des Cursors und die Zeilenzahl als `[line:column] : lines`; ein Doppelklick darauf springt zu einer anderen Zeile. Danach folgen die Kodierung, etwa UTF-8 oder ANSI (**Datei > Kodierung**, siehe [Kodierungen](../guides/encodings.md)), und die Zeilenenden, CR+LF, LF oder CR (**Extras > Zeilenenden**). **EINF** oder **ÜB** zeigt, ob Tippen einfügt oder die Zeichen rechts überschreibt; die Insert-Taste oder ein Doppelklick schaltet um.

### MCP
**MCP** wird angezeigt, solange der eingebaute MCP-Server läuft, sodass KI-Assistenten mit PN-Qt arbeiten können. Es leuchtet kurz auf, sobald ein Assistent etwas tut, und der Mauszeiger darüber zeigt seine Adresse ([KI-Assistent](../guides/ai-assistant.md)).
