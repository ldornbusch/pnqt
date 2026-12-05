<!-- order: 12 -->
# Die Bytes ansehen

Viele Probleme mit Textdateien sieht man im Text nicht: eine Byte-Order-Mark am Anfang, Windows-Zeilenenden in einem Linux-Skript, ein geschütztes Leerzeichen, das einen Befehl kaputt macht, ein Leerzeichen ohne Breite in einem Bezeichner oder Bytes, die kein gültiges UTF-8 sind. **Ansicht > Byte-Ansicht** zeigt, was unter dem Text liegt, den Sie bearbeiten, damit Sie so etwas finden und beheben können.

## Die Byte-Ansicht

Die Byte-Ansicht öffnet sich unter dem Text des aktiven Fensters. Jede Zeile zeigt den Offset in der Datei (hexadezimal), die Bytes in Hex und die Zeichen, für die sie stehen. Sie sehen die Bytes so, wie sie in der Datei stehen, in ihrer [Kodierung](encodings.md): Eine UTF-16-Datei zeigt zwei Bytes pro Buchstabe, und eine Datei mit Byte-Order-Mark beginnt mit ihr. Mit einem Rechtsklick ändern Sie, wie viele Bytes eine Zeile zeigt (8, 16 oder 32), kopieren Bytes als Hex oder schließen die Ansicht; **Extras > Optionen > Allgemein > Standardwerte** legt die Zeilenbreite fest.

Byte-Ansicht und Text sind verbunden: Setzen Sie den Cursor im Text vor `é`, steht der Cursor der Byte-Ansicht auf `C3`; wählen Sie Text aus, sind seine Bytes ausgewählt. Klicken Sie auf ein Byte oder wählen Sie Bytes mit Maus oder Tastatur aus, werden die Zeichen, zu denen sie gehören, im Text ausgewählt. Strg+C in der Byte-Ansicht kopiert die ausgewählten Bytes als Hex, etwa `C3 A9`; Esc kehrt zum Text zurück.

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
