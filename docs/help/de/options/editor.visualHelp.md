<!-- ui: prefs.page.editor.visualHelp -->
# Visuelle Hilfen

**Extras > Optionen > Allgemein > Visuelle Hilfen** schaltet die Hilfen ein, die der Editor um Ihren Text zeichnet: Hilfslinien, Faltung, Hervorhebungen und Markierungen für lange Zeilen. Änderungen wirken sofort in allen geöffneten Fenstern.

<!-- id: editor.indentGuides, editor.folding, editor.highlightWord -->
### Hilfslinien, Faltung und Wort-Hervorhebung
**Einrückungshilfslinien anzeigen** zeichnet dünne gepunktete Linien auf jeder Einrückungsebene, und **Faltung für unterstützende Schemata aktivieren** zeigt den Faltungsrand, an dem Sie Funktionen, Blöcke und Kommentare zuklappen. **Alle Vorkommen des ausgewählten Worts hervorheben** markiert die anderen Stellen, an denen ein ausgewähltes ganzes Wort im Dokument vorkommt.

<!-- id: editor.highlightLine, editor.highlightLineBlend, editor.highlightLineAlpha -->
### Aktuelle Zeile
**Aktuelle Zeile hervorheben** gibt der Zeile mit dem Cursor eine Hintergrundfarbe, die Sie unter **Schriftarten und Farben > Basisstil-Einstellungen > Aktuelle Zeile** einstellen. **Hervorhebungsfarbe überblenden** zeichnet sie durchscheinend, sodass eine Auswahl sichtbar bleibt, und **Alpha** legt ihre Stärke fest, von 0 (unsichtbar) bis 255 (deckend).

<!-- id: editor.markCharacters -->
### Zeichen markieren
**Zeichen markieren** markiert Zeichen, die man nicht von anderen unterscheiden oder gar nicht sehen kann: Mit **Verdächtige** erhalten geschützte Leerzeichen, typografische Anführungszeichen und Striche im Code, kyrillische oder griechische Buchstaben in lateinischen Wörtern, Steuerzeichen und ungültige Bytes einen farbigen Kasten, und unsichtbare wie ein Leerzeichen ohne Breite erscheinen als kleine Beschriftung (**ZWSP**). **Alle Nicht-ASCII-Zeichen** markiert jedes Zeichen außerhalb von reinem ASCII. Siehe [Die Bytes ansehen](../guides/byte-view.md).

<!-- id: editor.paddingTop, editor.paddingBottom, editor.longLines, editor.longLineColumn -->
### Zeilenabstand und lange Zeilen
**Zeilenabstand** fügt über (**Oben**) und unter (**Unten**) jeder Zeile Platz in Pixeln hinzu. **Hilfen für lange Zeilen** markieren Zeilen, die über die **Rechteste Spalte** (standardmäßig 76) hinausgehen, entweder mit einer senkrechten Linie an dieser Spalte oder mit einem anderen Hintergrund für den Text dahinter.

<!-- id: editor.fade, editor.fadeSeconds, editor.fadeIntensity, editor.fadeSmooth -->
### Änderungen hervorheben
Ist **Von außen geänderte Zeilen hervorheben** an, leuchten Zeilen, die sich ändern, ohne dass Sie sie tippen (das Neuladen einer auf der Festplatte geänderten Datei, neue Zeilen in einem verfolgten Log, eine Änderung durch den KI-Assistenten), auf und verblassen wieder, sodass Sie auf einen Blick sehen, was neu ist; eine dünne rote Linie markiert, wo Zeilen entfernt wurden. **Dauer des Verblassens** legt fest, wie lange das dauert (1 bis 30 Sekunden), und **Anfangsstärke**, wie kräftig die Hervorhebung beginnt. Schalten Sie **Sanft verblassen** für weniger Bewegung aus: Die Hervorhebung bleibt dann gleich und verschwindet am Ende.

<!-- id: follow.pollMs, follow.startLines, follow.maxLines, follow.clearOnTruncate -->
### Datei verfolgen
Diese Einstellungen gelten für **Ansicht > Datei verfolgen**. **Datei prüfen alle** legt fest, wie oft die Datei zusätzlich zu den Änderungsbenachrichtigungen angesehen wird, die auf Netzwerk- und Container-Laufwerken nicht ankommen. **Beginnen mit den letzten** legt fest, wie viele Zeilen am Anfang gezeigt werden (0: die ganze Datei), **Höchstens behalten** lässt darüber hinaus die ältesten Zeilen oben wegfallen (0: keine Grenze), und **Fenster leeren, wenn die Datei gekürzt wird** beginnt mit einem leeren Fenster, statt eine Trennzeile einzufügen. Siehe [Logdateien und Änderungen verfolgen](../guides/follow-mode.md).
