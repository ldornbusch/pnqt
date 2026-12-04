<!-- ui: diffWindow, diff.toolbar -->
# Vergleichsfenster

Das Vergleichsfenster zeigt zwei Texte nebeneinander mit markierten Unterschieden: Zeilen, die nur links stehen, in Rot, Zeilen nur rechts in Grün und geänderte Zeilen in Gelb, mit hervorgehobenen geänderten Wörtern. **Extras > Dateien vergleichen** (Strg+Alt+D), **Mit gespeicherter Version vergleichen** und **Mit Zwischenablage vergleichen** öffnen eines, ebenso **Vergleichen** in den Bereichen Projekte und Suchergebnisse. Beide Seiten scrollen und zoomen gemeinsam, mit leeren Zeilen, wo eine Seite nichts hat, sodass passende Zeilen auf gleicher Höhe bleiben. Mehr dazu in [Vergleichen und Überlagern](../guides/compare-and-overlay.md).

<!-- id: diff.leftTitle, diff.rightTitle, diff.left, diff.right -->
### Die beiden Seiten
Über jeder Seite nennt ihr Titel den Namen des Textes und woher er stammt; `*` steht für ungespeicherte Änderungen, und „(schreibgeschützt)“ kennzeichnet eine Seite, die Sie nicht bearbeiten können, etwa die gespeicherte Version einer Datei. Beide Seiten sind Editoren, und die Unterschiede werden beim Tippen neu ermittelt. **Geänderte Seite speichern** schreibt eine Seite zurück in ihre Datei oder ihr Dokument, und beim Schließen des Fensters mit ungespeicherten Änderungen werden Sie gefragt, ob Sie sie speichern möchten.

<!-- id: diff.toolbar, overviewBar, diff.status, diff.transparency -->
### Symbolleiste und Übersicht
Die Symbolleiste springt zwischen den Änderungen (F7 und Umschalt+F7), kopiert die Änderung am Cursor auf die andere Seite, ignoriert Leerzeichen oder Groß-/Kleinschreibung, tauscht die Seiten, speichert, exportiert einen Unified Diff und schaltet auf die **Überlagerte Ansicht** um, die beide Seiten übereinanderlegt, sodass ein Unterschied als farbiger Fleck hervortritt; dort stellt der Schieberegler ein, wie durchsichtig die obere Seite ist (Strg+Alt+Hoch und Strg+Alt+Herunter). Dieselben Befehle stehen unter **Extras > Vergleich** ([Menü Extras](../menus/tools.md)). Der Streifen am rechten Rand zeigt, wo im ganzen Text die Änderungen liegen (Klicken oder Ziehen springt dorthin), und die Zusammenfassung zählt die Änderungen sowie die hinzugefügten und entfernten Zeilen oder meldet, dass die Dokumente gleich sind.
