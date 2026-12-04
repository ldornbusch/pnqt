<!-- order: 10 -->
# Tastenkürzel und Befehle

Alles, was Sie in PN-Qt über ein Menü tun können, ist ein **Befehl**: **Zeile duplizieren**, **Alles speichern**, **Nachtmodus umschalten**. Sie können jedem Befehl ein beliebiges Tastenkürzel geben, ihn in die Symbolleiste legen oder seinen Namen in die Befehlszeile tippen.

## Befehls-IDs

Neben seinem Namen hat jeder Befehl eine feste **ID**, etwa `edit.line.duplicate` für **Zeile duplizieren** oder `file.saveAll` für **Alles speichern**. Der Name kann sich ändern (oder übersetzt werden), die ID nie. IDs begegnen Ihnen in der Befehlszeile, in aufgezeichneten Makros und wenn ein [KI-Assistent](ai-assistant.md) Befehle für Sie ausführt. Um die ID eines Befehls zu finden, zeigen Sie auf der Seite **Tastatur** mit der Maus darauf: Der Tooltip zeigt sie unter der Beschreibung.

## Ein Tastenkürzel ändern

Die Tastenkürzel finden Sie unter **Extras > Optionen > Allgemein > [Tastatur](../options/general.keyboard.md)**. Die Liste zeigt jeden Befehl nach Menüs gruppiert mit seinen aktuellen Tastenkürzeln; Befehle, die Sie geändert haben, sind fett.

### Anleitung: Zeile duplizieren auf Strg+Umschalt+D

1. Öffnen Sie **Extras > Optionen** und tippen Sie oben ins Suchfeld `duplizieren`. Wählen Sie **Zeile duplizieren** aus den Ergebnissen; die Seite **Tastatur** öffnet sich mit dem ausgewählten Befehl.
2. Klicken Sie in das Feld **Tastenkürzel zuweisen** und drücken Sie Strg+Umschalt+D.
3. Verwendet bereits ein anderer Befehl diese Taste, nennt die Seite ihn. Ein Klick auf **Hinzufügen** überträgt das Tastenkürzel auf Ihren Befehl.
4. Klicken Sie auf **Hinzufügen** und dann auf **OK**.

Um ein Tastenkürzel zu entfernen, wählen Sie es unter **Aktuelle Tastenkürzel** aus und klicken auf **Entfernen**. **Befehl zurücksetzen** gibt einem Befehl seine ursprünglichen Tastenkürzel zurück, **Alle Tastenkürzel zurücksetzen** allen Befehlen. Das Suchfeld der Optionen findet Befehle auch über ihr Tastenkürzel: Tippen Sie `Strg+D`, um zu sehen, was es tut.

## Die Befehlszeile

Die Befehlszeile ist ein einzeiliges Feld am unteren Rand des Dokumentfensters, in das Sie tippen, statt Menüs zu durchsuchen. Alt+X (**Extras > Befehlsmodus**) springt hinein; soll sie immer sichtbar sein, kreuzen Sie **Befehlszeile aktivieren** unter **Extras > Optionen > Allgemein > [Oberfläche](../options/general.interface.md)** an. Siehe [Befehlszeile](../windows/command-bar.md).

| Eingabe | Wirkung |
|---|---|
| `duplizieren` | Zeigt beim Tippen passende Befehle; Enter führt den gewählten aus |
| `:42`, `:$` | Springt zu Zeile 42 oder zur letzten Zeile |
| `/FIXME`, `?FIXME` | Sucht das nächste oder vorherige `FIXME` (ein [regulärer Ausdruck](regular-expressions.md)) |
| `s/colour/color/g` | Ersetzt jedes `colour` durch `color` in der Auswahl oder, wenn nichts ausgewählt ist, im ganzen Dokument. Ohne `g` nur das nächste; mit `i` ohne Rücksicht auf Groß- und Kleinschreibung |
| `w`, `q`, `wq` | Speichert, schließt oder speichert und schließt das Dokument |
| `e notes.txt` | Öffnet eine Datei, relativ zum Ordner des aktuellen Dokuments |

Hoch und Herunter holen frühere Eingaben zurück; Esc kehrt zum Text zurück. Auch Ihre Werkzeuge und Skripte lassen sich hier über ihren Namen ausführen.

## Die Symbolleiste

**Extras > Symbolleiste anpassen...** ([Symbolleiste anpassen](../dialogs/customize-toolbar.md)) legt fest, welche Befehle eine Schaltfläche haben. Wählen Sie links einen aus (das Filterfeld hilft) und klicken Sie auf **Hinzufügen**; **Nach oben** und **Nach unten** bestimmen die Reihenfolge, und Trennlinien gruppieren die Schaltflächen. **Zurücksetzen** stellt die Standardsymbolleiste wieder her. Zeigen Sie mit der Maus auf eine Schaltfläche, sehen Sie, was sie tut, und ihr Tastenkürzel.

## Eine Folge von Befehlen aufzeichnen

Wiederholen Sie oft dieselben paar Schritte, zeichnen Sie sie einmal auf: Wählen Sie **Extras > Skript aufzeichnen**, führen Sie die Schritte aus, wählen Sie **Extras > Aufzeichnung beenden** und geben Sie dem Makro einen Namen. Es erscheint dann im Bereich **Skripte** und läuft per Doppelklick erneut ab. Siehe [Werkzeuge, Skripte und Makros](tools-and-scripts.md).

## Gut zu wissen

Ihre Tastenkürzel liegen in Ihrem Einstellungsordner und bleiben bei Updates erhalten. Die Tastenkürzel Ihrer eigenen Werkzeuge legen Sie im Werkzeug selbst fest (**Extras > Werkzeuge hinzufügen...**), nicht auf der Seite **Tastatur**. Jeder Menüeintrag zeigt sein Tastenkürzel daneben, deshalb lernen Sie sie am schnellsten über die Menüs.
