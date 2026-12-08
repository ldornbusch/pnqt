<!-- order: 12 -->
<!-- ui: byteView, byteView.menu -->
# Die Bytes ansehen

Viele Probleme mit Textdateien sieht man im Text nicht: eine Byte-Order-Mark am Anfang, Windows-Zeilenenden in einem Linux-Skript, ein geschütztes Leerzeichen, das einen Befehl kaputt macht, ein Leerzeichen ohne Breite in einem Bezeichner oder Bytes, die kein gültiges UTF-8 sind. **Ansicht > Byte-Ansicht** zeigt, was unter dem Text liegt, den Sie bearbeiten, damit Sie so etwas finden und beheben können.

## Die Byte-Ansicht

Die Byte-Ansicht öffnet sich unter dem Text des aktiven Fensters. Jede Zeile zeigt den Offset in der Datei (hexadezimal), die Bytes in Hex und die Zeichen, für die sie stehen. Sie sehen die Bytes so, wie sie in der Datei stehen, in ihrer [Kodierung](encodings.md): Eine UTF-16-Datei zeigt zwei Bytes pro Buchstabe, und eine Datei mit Byte-Order-Mark beginnt mit ihr. Mit einem Rechtsklick ändern Sie, wie viele Bytes eine Zeile zeigt (8, 16 oder 32), kopieren Bytes als Hex oder schließen die Ansicht; **Extras > Optionen > Allgemein > Standardwerte** legt die Zeilenbreite fest.

Byte-Ansicht und Text sind verbunden: Setzen Sie den Cursor im Text vor `é`, steht der Cursor der Byte-Ansicht auf `C3`; wählen Sie Text aus, sind seine Bytes ausgewählt. Klicken Sie auf ein Byte oder wählen Sie Bytes mit Maus oder Tastatur aus, werden die Zeichen, zu denen sie gehören, im Text ausgewählt. Strg+C in der Byte-Ansicht kopiert die ausgewählten Bytes als Hex, etwa `C3 A9`; Esc kehrt zum Text zurück.

## Bytes überschreiben

Sie können Bytes direkt in der Byte-Ansicht ändern: Sie überschreibt immer (die Statusleiste zeigt **ÜB**, solange sie den Fokus hat) und fügt nie ein oder löscht, sodass die Datei ihre Länge behält. Tippen Sie zwei Hex-Ziffern, um das Byte am Cursor zu ersetzen, oder wechseln Sie mit Tab in die Zeichenspalte und tippen Sie dort Zeichen; jedes nimmt so viele Bytes ein, wie es in der Kodierung der Datei braucht. Jede Änderung ist eine normale Bearbeitung des Dokuments: Der Text zeigt sie sofort, und Strg+Z macht sie rückgängig.

Nichts wird heimlich repariert. Schneidet ein Überschreiben ein Zeichen aus mehreren Bytes entzwei, sind die übrigen Bytes ungültig und erscheinen rot, und die Zeile unter den Bytes sagt es. Die Byte-Order-Mark lässt sich nicht überschreiben (ändern Sie sie mit **Datei > Kodierung**). In einer UTF-16-Datei bleibt eine Code-Einheit, die kein gültiges UTF-16 ist, ebenfalls erhalten und erscheint rot. Um Bytes zu entfernen oder einzufügen, bearbeiten Sie den Text.

## Dateien, die kein Text sind

Eine Datei mit NUL-Bytes oder vielen Steuerbytes, etwa ein Bild oder ein Programm, ist kein Text. PN-Qt öffnet sie trotzdem, mit ihren Bytes genau so, wie sie sind: Die Byte-Ansicht ist offen, das Dokument ist schreibgeschützt, und eine Leiste über dem Text sagt es. **Überschreiben erlauben** in der Leiste schaltet den Schutz aus, sodass Sie Bytes überschreiben können; beim Speichern ändern sich dann nur diese Bytes. Eine UTF-16-Datei ohne Byte-Order-Mark sieht genauso aus: Erlauben Sie das Überschreiben und wählen Sie **Datei > Kodierung > Neu interpretieren als > Als UTF-16 Little Endian neu interpretieren**.

## Beheben, was Sie gefunden haben

Die meisten Korrekturen ändern die Länge des Texts, deshalb geschehen sie im Text, nicht in der Byte-Ansicht: **Extras > [Zeichen reparieren](../menus/tools.md)** ersetzt ungewöhnliche Leerzeichen, entfernt unsichtbare Zeichen, macht Doppelgänger zu ASCII, repariert ungültige Bytes und vereinheitlicht Zeilenenden, in der Auswahl oder im ganzen Dokument. **Datei > Kodierung** fügt die Byte-Order-Mark hinzu oder entfernt sie (**UTF-8** oder **UTF-8 mit BOM**) und wandelt die Datei beim Speichern in eine andere Kodierung um; **Datei > Kodierung > [Neu interpretieren als](../menus/file.md)** liest dieselben Bytes noch einmal in einer anderen Kodierung, was Text wie `Ã©` repariert, der mit der falschen gelesen wurde.

## Mit einem KI-Assistenten

Ein [KI-Assistent](ai-assistant.md), der über MCP verbunden ist, kann die Bytes und die Zeicheninformationen ebenfalls lesen, alle verdächtigen Zeichen eines Dokuments auflisten, Ihnen Bytes in der Byte-Ansicht zeigen und mit **Volle Kontrolle** die Korrekturen ausführen. Fragen Sie ihn zum Beispiel, warum eine Datei in einem anderen Programm falsch aussieht.

## Was die Farben bedeuten

Zeichen aus mehreren Bytes haben einen Rahmen um ihre Bytes. Farbige Bytes verdienen einen genaueren Blick; zeigen Sie mit der Maus darauf, um zu sehen, was es ist:

| Farbe | Was es ist |
|---|---|
| Lila | Die Byte-Order-Mark (BOM) am Anfang der Datei |
| Blau | Zeilenenden (CR, LF) und Tabulatoren |
| Gelb | Geschützte Leerzeichen: Sie sehen aus wie Leerzeichen, aber Programme behandeln sie nicht so |
| Orange | Zeichen ohne Breite und andere unsichtbare Zeichen, Steuerzeichen |
| Rot | Ungültige Bytes: Teil keines UTF-8-Zeichens |
| Grün | Andere Zeichen aus mehreren Bytes (Buchstaben wie `é`, `€`, Emoji) |

Die Farben kommen aus dem Design und passen auch zum Nachtmodus.

## Was ein Zeichen ist

Die Zeile unter den Bytes beschreibt das Zeichen am Cursor der Byte-Ansicht: seinen Offset, seinen Codepunkt und Unicode-Namen, seine Bytes und eine Warnung, wenn es einen genaueren Blick verdient, etwa `U+00A0 NO-BREAK SPACE · C2 A0 ⚠ Geschütztes Leerzeichen`. Die Statusleiste zeigt den Codepunkt des Zeichens am Cursor im Text; der Mauszeiger darüber zeigt dieselbe Beschreibung, ein Doppelklick öffnet die Byte-Ansicht.

Um solche Zeichen ohne Byte-Ansicht zu finden, stellen Sie **Extras > Optionen > Allgemein > Visuelle Hilfen > [Zeichen markieren](../options/editor.visualHelp.md)** auf **Verdächtige**: Geschützte Leerzeichen, typografische Anführungszeichen im Code, ein kyrillisches `а` in einem lateinischen Wort und ungültige Bytes erhalten einen farbigen Kasten, und unsichtbare Zeichen erscheinen als kleine Beschriftung wie **ZWSP**.
