<!-- ui: menu.window -->
<!-- order: 6 -->
# Menü Fenster

Das Menü Fenster ordnet die Dokumentfenster im Hauptfenster an, teilt ein Fenster in mehrere Ansichten desselben Dokuments und wechselt zwischen Fenstern und Bereichen. Es kann außerdem ein Fenster über ein anderes legen, um sie Zeile für Zeile zu vergleichen. Die offenen Fenster stehen unten im Menü; wählen Sie eines, um es nach vorn zu holen.

![Das Menü Fenster](../images/menus/window.png)

<!-- id: window.cascade, window.tileHorizontal, window.tileVertical, window.arrangeIcons, window.arrangeNaturally -->
### Fenster anordnen
**Überlappend** stapelt die Fenster schräg versetzt, sodass jede Titelleiste sichtbar bleibt, **Untereinander anordnen** legt sie übereinander und **Nebeneinander anordnen** nebeneinander, und **Symbole anordnen** reiht die minimierten Fenster am unteren Rand auf. **Natürlich anordnen** bemisst die Fenster stattdessen nach ihrem Inhalt: Kurze Dateien bekommen kleine Fenster, damit möglichst viele vollständig zu sehen sind, und der Rest teilt sich den übrigen Platz. Wählen Sie es erneut, um eine andere Anordnung zu probieren; die Statusleiste nennt die, die Sie sehen.

<!-- id: window.splitHorizontal, window.splitVertical, window.closeView -->
### Geteilte Ansichten
Ein Fenster kann sein Dokument in mehreren Ansichten gleichzeitig zeigen, zum Beispiel Anfang und Ende einer langen Datei, und eine Änderung in einer Ansicht ändert alle. **Horizontal teilen** teilt die aktive Ansicht in zwei übereinander, **Vertikal teilen** in zwei nebeneinander. **Ansicht schließen** schließt die Ansicht mit dem Cursor; das Fenster und seine anderen Ansichten bleiben.

<!-- id: window.next, window.previous, window.nextPane, window.previousPane, window.closeAllOther -->
### Wechseln und Schließen
**Nächstes Fenster** (Strg+F6) und **Vorheriges Fenster** (Strg+Umschalt+F6) wechseln zwischen den Dokumentfenstern. **Nächster Bereich** (F6) und **Vorheriger Bereich** (Umschalt+F6) bewegen den Tastaturfokus durch die Teile des Hauptfensters: die Ansichten des Dokuments, seine Ausgabe und jeden sichtbaren Bereich. **Alle anderen Fenster schließen** schließt jedes Fenster außer dem aktiven und fragt vorher nach ungespeicherten Änderungen.

<!-- ui: menu.window.overlayon -->
<!-- id: diff.next, diff.previous, window.overlay.swap, window.overlay.diffColours, window.stopOverlay -->
### Überlagerung
**Überlagern mit** legt das aktive Fenster genau und durchscheinend über ein anderes offenes Fenster, sodass Sie beide Dateien gleichzeitig sehen, während Scrollen und Zoom gemeinsam mitgehen. Zeilen, die nur in Ihrer (der aktiven) Datei stehen, sind grün, Zeilen nur in der anderen rot, und geänderte Zeilen zeigen eine Mischung aus beiden. **Nächster Unterschied** (F7) und **Vorheriger Unterschied** (Umschalt+F7) springen zwischen den Unterschieden, **Überlagerte Fenster tauschen** bringt das andere Fenster nach oben, und **Diff-Farben** schaltet die Färbung aus, während die Zeilen ausgerichtet bleiben. **Überlagerung stoppen** beendet sie und schiebt die beiden Fenster ein Stück auseinander. Mehr unter [Die Überlagerung](../windows/overlay.md) und [Vergleichen und Überlagern](../guides/compare-and-overlay.md).
