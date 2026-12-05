<!-- ui: prefs.page.editor -->
# Standardwerte

**Extras > Optionen > Allgemein > Standardwerte** legt fest, womit neue Dokumente und Fenster beginnen. Geöffnete Dateien behalten ihre eigenen Zeilenenden und ihre Kodierung, und das Menü **Ansicht** ändert das meiste davon nur für das aktive Fenster.

<!-- id: editor.lineNumbers, editor.wordWrap, editor.eolMarkers, editor.whitespace, view.minimap, view.minimapWidth, byteView.rowBytes -->
### Was neue Fenster zeigen
**Zeilennummern anzeigen** und **Zeilenumbruch** schalten Zeilennummern und das Umbrechen langer Zeilen ein, **Zeilenenden sichtbar** zeigt die Zeichen CR und LF, und **Leerzeichen sichtbar** zeigt Leerzeichen als Punkte und Tabulatoren als Pfeile. **Minimap in neuen Fenstern anzeigen** fügt am rechten Rand die kleine Übersicht über das ganze Dokument hinzu, und **Breite** legt ihre Breite in Pixeln fest. **Bytes pro Zeile** gibt an, wie viele Bytes eine Zeile der **Ansicht > Byte-Ansicht** zeigt.

<!-- id: editor.useTabs, editor.tabWidth -->
### Tabulatoren und Einrückung
**Tabulatorzeichen zum Einrücken verwenden** rückt mit Tabulatoren statt Leerzeichen ein, und **Tabulatorbreite** legt fest, wie viele Spalten ein Tabulator einnimmt und wie weit eine Einrückungsstufe reicht. Eine Sprache kann unter **Schriftarten und Farben > [Erweitert](styles.advanced.md)** eine eigene Einstellung haben.

<!-- id: editor.lineEndings, editor.encoding, editor.ansiCharset -->
### Neue Dateien und ANSI
Neue Dateien erhalten die hier gewählten **Zeilenenden**, standardmäßig die Ihres Systems, und die **Kodierung**, UTF-8, sofern Sie nichts anderes wählen ([Kodierungen](../guides/encodings.md)). **Multibyte-Zeichenunterstützung für ANSI-Dateien** legt die Codepage für Dateien fest, die kein Unicode sind: unter Windows die des Systems, sonst Windows-1252, oder Shift-JIS, GBK, Big5 bzw. eine koreanische Codepage für Dateien in einer ostasiatischen Sprache.
