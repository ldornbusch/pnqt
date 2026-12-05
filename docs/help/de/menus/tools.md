<!-- ui: menu.tools -->
<!-- order: 5 -->
# Menü Extras

Das Menü Extras verbindet den Editor mit der Außenwelt: mit Ihren eigenen Werkzeugen wie einem Compiler oder einem Formatierer, mit Skripten und aufgezeichneten Makros und mit dem Dateivergleich. Außerdem legt es Zeilenenden und Einrückung des aktiven Dokuments fest und öffnet die Einstellungen. Die Werkzeuge, die Sie selbst hinzufügen, erscheinen ebenfalls in diesem Menü; siehe [Werkzeuge und Skripte](../guides/tools-and-scripts.md).

![Das Menü Extras](../images/menus/tools.png)

<!-- ui: menu.tools.lineendings -->
<!-- id: tools.lineEndings.crlf, tools.lineEndings.lf, tools.lineEndings.cr, tools.lineEndings.convert, tools.useTabs -->
### Zeilenenden und Tabulatoren
Das Häkchen unter **Zeilenenden** zeigt, welche Art Zeilenumbruch das aktive Dokument verwendet, und genau diese fügt auch Enter ein: **Windows (CRLF)**, **Unix (LF)** wie unter Linux und macOS oder **Macintosh (CR)** von alten Macs. Ist **Automatisch konvertieren** angehakt, wandelt die Wahl einer anderen Art auch die vorhandenen Zeilenumbrüche des Dokuments um; sonst bekommen nur neue Zeilen das neue Ende. **Tabulatoren verwenden** legt fest, ob die Tab-Taste und die automatische Einrückung Tabulatorzeichen oder Leerzeichen einfügen.

<!-- id: tools.fix.spaces, tools.fix.invisible, tools.fix.lookAlikes, tools.fix.invalidReplace, tools.fix.invalidRemove, tools.fix.invalidAnsi, tools.fix.lineEndings -->
### Zeichen reparieren
**Zeichen reparieren** behebt, was man im Text nicht sieht, in der Auswahl oder ohne Auswahl im ganzen Dokument, als ein Schritt, den Strg+Z rückgängig macht: **Ungewöhnliche Leerzeichen ersetzen** macht geschützte Leerzeichen zu normalen, **Unsichtbare Zeichen entfernen** entfernt Zeichen ohne Breite, bedingte Trennstriche und Richtungssteuerzeichen, und **Doppelgänger durch ASCII ersetzen** macht typografische Anführungszeichen, Striche und kyrillische Buchstaben in lateinischen Wörtern zu reinem ASCII. Die nächsten drei behandeln Bytes, die kein gültiges UTF-8 sind: durch `�` ersetzen, entfernen oder als ANSI lesen, der übliche Fall, wenn ein Latin-1-`é` in einer UTF-8-Datei gelandet ist. **Zeilenenden vereinheitlichen** gibt jeder Zeile das Zeilenende des Dokuments. Siehe [Die Bytes ansehen](../guides/byte-view.md).

<!-- ui: menu.scripts -->
<!-- id: tools.addTools, tools.stopTools, tools.recordScript, tools.stopRecording -->
### Werkzeuge, Skripte und Makros
**Werkzeuge hinzufügen** öffnet den Dialog [Werkzeuge](../dialogs/tools.md), in dem Sie externe Werkzeuge einrichten; sie erscheinen in diesem Menü darüber, die globalen und die für das Schema des aktiven Dokuments, und **Werkzeuge anhalten** (Strg+Umschalt+K) hält alle an, die noch laufen. **Skript aufzeichnen** zeichnet auf, was Sie tippen und welche Befehle Sie verwenden, und **Aufzeichnung beenden** beendet die Aufzeichnung und fragt nach einem Namen (Abbrechen verwirft sie). Aufgezeichnete Makros und Ihre Skripte stehen unter **Skripte**, bereit zur Ausführung auf dem aktiven Dokument, und im [Bereich Skripte](../panes/scripts.md).

<!-- id: tools.commandMode -->
### Befehlsmodus
**Befehlsmodus** (Alt+X) öffnet unter dem Dokument die [Befehlszeile](../windows/command-bar.md), in die Sie einen Befehl mit Namen eingeben, eine Zeilennummer wie `:42`, eine Suche wie `/text` oder eine Ersetzung wie `s/old/new/g`.

<!-- id: tools.compareFiles, tools.compareSaved, tools.compareClipboard -->
### Vergleichen
**Dateien vergleichen** (Strg+Alt+D) öffnet den Dialog [Vergleichen](../dialogs/compare.md), um zwei Dateien oder offene Fenster nebeneinander zu vergleichen. **Mit gespeicherter Version vergleichen** zeigt, was Sie seit dem letzten Speichern geändert haben, mit der Datei auf der Festplatte links, und **Mit Zwischenablage vergleichen** vergleicht das aktive Dokument mit dem Text in der Zwischenablage. Die Anleitung [Vergleichen und Überlagern](../guides/compare-and-overlay.md) führt durch all das.

<!-- ui: menu.tools.diff -->
<!-- id: diff.next, diff.previous, diff.copyToLeft, diff.copyToRight, diff.copyAllToLeft, diff.copyAllToRight -->
### Durch Änderungen gehen und Änderungen kopieren
Die Befehle unter **Vergleich** wirken im aktiven [Vergleichsfenster](../windows/diff-result.md). **Nächster Unterschied** (F7) und **Vorheriger Unterschied** (Umschalt+F7) springen von einer Änderung zur nächsten, auch in einer Fensterüberlagerung. **Änderung nach links kopieren** (Alt+Links) ersetzt die Änderung am Cursor links durch die Fassung der rechten Seite, und **Änderung nach rechts kopieren** (Alt+Rechts) macht es umgekehrt; **Alles nach links kopieren** und **Alles nach rechts kopieren** ersetzen eine Seite vollständig durch die andere.

<!-- id: diff.ignoreWhitespace, diff.ignoreCase, diff.swap, diff.viewOverlay, diff.overlayFlip, window.overlay.lessTransparent, window.overlay.moreTransparent -->
### Anders vergleichen
**Leerraum ignorieren** und **Groß-/Kleinschreibung ignorieren** blenden Unterschiede bei Leerzeichen und Tabulatoren oder bei Groß- und Kleinschreibung aus, und **Seiten tauschen** vertauscht links und rechts. **Überlagerte Ansicht** legt die beiden Seiten übereinander statt nebeneinander, die obere durchscheinend; **Überlagerung umdrehen** bringt die andere Seite nach oben, und **Weniger transparent** (Strg+Alt+Hoch) und **Transparenter** (Strg+Alt+Herunter) ändern, wie viel durchscheint, auch in einer Fensterüberlagerung.

<!-- id: diff.save, diff.exportPatch, diff.copyPatch -->
### Speichern und Exportieren
**Geänderte Seite speichern** schreibt Ihre Änderungen im Vergleichsfenster zurück in die Datei; könnten beide Seiten gespeichert werden, wird die Seite mit dem Cursor gespeichert. **Unified Diff exportieren** speichert die Unterschiede als `.patch`-Datei, die `patch` und `git apply` lesen, und **Als Unified Diff kopieren** legt sie für eine Mail oder ein Review in die Zwischenablage.

<!-- id: tools.customizeToolbar, tools.options -->
### Symbolleiste anpassen und Optionen
**Symbolleiste anpassen** wählt die Schaltflächen der Symbolleiste und ihre Reihenfolge ([Symbolleiste anpassen](../dialogs/customize-toolbar.md)). **Optionen** öffnet den Dialog [Optionen](../dialogs/options.md) mit allen Einstellungen; tippen Sie in sein Suchfeld, um eine nach Namen zu finden.
