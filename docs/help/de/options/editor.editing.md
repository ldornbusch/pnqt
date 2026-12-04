<!-- ui: prefs.page.editor.editing -->
# Bearbeiten

**Extras > Optionen > Allgemein > Bearbeiten** legt fest, wie sich der Cursor bewegt und scrollt, ob Sie mit mehreren Auswahlen gleichzeitig bearbeiten können und wie neue Zeilen eingerückt werden. Änderungen wirken sofort in allen geöffneten Fenstern.

<!-- id: editor.caretSlopX, editor.caretSlopY, editor.caretStrict -->
### Grenzen für automatisches Scrollen zum Cursor
**Horizontal** legt fest, wie nah (in Pixeln) der Cursor dem linken oder rechten Rand kommen darf, bevor die Ansicht seitwärts scrollt, und **Vertikal**, wie viele Zeilen er von oben und unten Abstand hält; größere Werte zeigen immer mehr Text um den Cursor. **Scrollgrenzen strikt einhalten** hält den Cursor stets aus diesen Rändern heraus; ohne diese Option gelten die Grenzen nur, wenn die Ansicht ohnehin scrollen muss.

<!-- id: editor.blockCaret, editor.multipleSelection, editor.multipleTyping, editor.virtualSpace -->
### Cursor und Auswahlen
**Blockcursor statt Strich anzeigen** zeigt den Cursor als Block über dem Zeichen. **Mehrfachauswahl erlauben** fügt mit Strg+Klick oder Strg+Ziehen weitere Auswahlen hinzu, und mit **Eingabe an mehreren Cursorpositionen erlauben** geht Ihre Eingabe an alle. **Cursor außerhalb des Textendes erlauben** lässt den Cursor über das Zeilenende hinaus, füllt die Lücke beim Tippen mit Leerzeichen und lässt rechteckige Auswahlen über kurze Zeilen hinausreichen.

<!-- id: editor.autoIndent -->
### Automatische Einrückung
Legt fest, was Enter mit der Einrückung der neuen Zeile macht: nichts, die Einrückung der Zeile darüber übernehmen oder die intelligente Variante, die zusätzlich nach einer öffnenden Klammer (oder in Python nach einem Doppelpunkt) eine Stufe einrückt und eine schließende Klammer an ihrer öffnenden Zeile ausrichtet.
