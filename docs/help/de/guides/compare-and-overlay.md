<!-- order: 8 -->
# Dateien vergleichen und Fenster überlagern

„Was habe ich geändert?“, „Welche dieser beiden Konfigurationsdateien ist die neuere?“, „Was hat der KI-Assistent mit meiner Datei gemacht?“ PN-Qt beantwortet solche Fragen auf zwei Arten:

| | Was Sie sehen | Am besten für |
|---|---|---|
| **Vergleichsfenster** | Die beiden Texte nebeneinander, Zeilen aufeinander ausgerichtet, Änderungen farbig | Änderungen genau lesen, Änderungen von einer Seite auf die andere übernehmen, einen Patch speichern |
| **Fensterüberlagerung** | Ein Dokumentfenster durchsichtig über einem anderen | Eine schnelle Sichtprüfung zweier geöffneter Fenster, ohne sie zu verlassen |

## Einen Vergleich starten

All das finden Sie im Menü **Extras**. **Dateien vergleichen...** (Strg+Alt+D) öffnet den Dialog [Dateien vergleichen](../dialogs/compare.md), in dem Sie für die linke (alte) und die rechte (neue) Seite ein geöffnetes Dokument oder eine Datei auf der Festplatte wählen; **Tauschen** vertauscht die Seiten. **Mit gespeicherter Version vergleichen** zeigt Ihre ungespeicherten Änderungen gegenüber der Datei auf der Festplatte, und **Mit Zwischenablage vergleichen** vergleicht das Dokument mit dem kopierten Text, praktisch für einen Ausschnitt aus einer Webseite oder einer Mail.

Sie können auch zwei Dateien im Bereich **Projekte** oder Treffer aus zwei Dateien in den [Suchergebnissen](../panes/find-results.md) auswählen und im Kontextmenü **Vergleichen** wählen.

## Das Vergleichsfenster

Das [Vergleichsfenster](../windows/diff-result.md) zeigt links den älteren und rechts den neueren Text. Die Zeilen sind aufeinander ausgerichtet, mit Leerraum, wo eine Seite Zeilen hat, die der anderen fehlen. Rot markiert Zeilen, die nur links stehen (entfernt), Grün Zeilen, die nur rechts stehen (hinzugefügt), und Gelb geänderte Zeilen, in denen die geänderten Wörter kräftiger hervorgehoben sind.

Der Streifen am rechten Rand zeigt, wo in der ganzen Datei die Änderungen liegen; ein Klick darauf springt dorthin. Die Befehle stehen unter **Extras > Vergleich** und in der eigenen Symbolleiste des Fensters:

| Befehl | Was er tut |
|---|---|
| **Nächster / Vorheriger Unterschied** (F7, Umschalt+F7) | Springt von Änderung zu Änderung |
| **Änderung nach links / rechts kopieren** (Alt+Links, Alt+Rechts) | Übernimmt die Änderung unter dem Cursor |
| **Leerraum ignorieren**, **Groß-/Kleinschreibung ignorieren** | Blendet Änderungen bei Leerzeichen und Tabulatoren oder bei Groß- und Kleinschreibung aus |
| **Überlagerte Ansicht** | Legt die beiden Seiten übereinander statt nebeneinander |
| **Geänderte Seite speichern** | Schreibt Ihre Änderungen in die Datei zurück |
| **Unified Diff exportieren...**, **Als Unified Diff kopieren** | Eine `.patch`-Datei oder Text für Mails, Reviews und `git apply` |

Sie können beide Seiten bearbeiten (außer einer gespeicherten Version, die nur zum Vergleich da ist), und die Farben passen sich beim Tippen an.

### Anleitung: Was habe ich geändert?

1. Sie haben eine Stunde lang `config.ini` bearbeitet und wissen nicht mehr genau, was Sie angefasst haben.
2. Wählen Sie **Extras > Mit gespeicherter Version vergleichen**. Links steht die Datei auf der Festplatte, rechts Ihr Text.
3. Drücken Sie F7, um die Änderungen nacheinander durchzugehen.
4. Eine Änderung war ein Versehen: Setzen Sie den Cursor hinein und drücken Sie Alt+Rechts. Der gespeicherte Text von links ersetzt Ihre Änderung rechts.
5. **Geänderte Seite speichern** überträgt das Ergebnis in Ihr Dokument und speichert es. Die linke Seite, die gespeicherte Datei, ist hier schreibgeschützt.

## Die Fensterüberlagerung

Die Überlagerung legt ein Dokumentfenster genau über ein anderes, das obere durchsichtig. Größe, Bildlauf und Zoom bewegen sich gemeinsam, und die Zeilen sind so ausgerichtet, dass dieselbe Zeile immer in derselben Reihe steht. Grüne Zeilen gibt es nur in Ihrem Fenster (dem oberen), rote nur im anderen, und in geänderten Zeilen mischen sich beide Farben zu Gelb oder Orange.

### Anleitung: zwei Fenster überlagern

1. Öffnen Sie beide Dateien, zum Beispiel `settings-old.json` und `settings.json`, und klicken Sie in die, die Sie als *Ihre* betrachten.
2. Wählen Sie **Fenster > Überlagern mit** und dann das andere Fenster. Es rückt unter Ihres, und die Symbolleiste **Überlagerung** erscheint.
3. Ziehen Sie den Regler **Transparenz** (oder drücken Sie Strg+Alt+Hoch / Strg+Alt+Herunter), bis Sie beide lesen können.
4. Mit F7 und Umschalt+F7 gehen Sie von Unterschied zu Unterschied. **Überlagerte Fenster tauschen** legt das andere Fenster nach oben; **Diff-Farben** schaltet die Färbung aus.
5. **Überlagerung stoppen** schiebt die Fenster wieder auseinander.

Während der Überlagerung sind Auswahlen ausgeblendet, damit sie das Bild nicht stören; danach kommen sie zurück. Sie können im oberen Fenster weiterschreiben, und die Farben passen sich an.

## Gut zu wissen

Jedes Fenster lässt sich auch ohne Überlagerung durchsichtig machen: Klicken Sie oben links auf das Symbol des Fensters und verwenden Sie dort den Regler **Transparenz**. Im selben Menü steht auch **Überlagern mit**.

Ein KI-Assistent, der über den [MCP-Server](ai-assistant.md) verbunden ist, kann ein **Vergleichsfenster** öffnen, um Ihnen zu zeigen, was er geändert hat.
