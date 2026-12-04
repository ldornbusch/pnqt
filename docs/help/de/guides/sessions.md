<!-- order: 4 -->
# Sitzungen: dort weitermachen, wo Sie aufgehört haben

Wenn Sie PN-Qt schließen, merkt es sich alles, was offen ist: die Fenster und ihre Position, die Bereiche, die Projekte und jedes Dokument mit Cursorposition, Faltungen, Lesezeichen und Zoom. Beim nächsten Start kommt alles so zurück, wie Sie es verlassen haben. Das ist die **Sitzung**.

Ungespeicherte Arbeit gehört dazu. Beim Beenden fragt PN-Qt nicht für jede Datei „Änderungen speichern?“: Eine halb geschriebene Notiz in *Unbenannt 3* oder eine bearbeitete, noch nicht gespeicherte Datei kommt mit ihrem Text zurück und ist weiter als geändert markiert. Ob Sie sie speichern, entscheiden Sie später.

## Was wann passiert

| Situation | Was PN-Qt tut |
|---|---|
| Sie beenden das Programm | Speichert die Sitzung samt ungespeichertem Text und schließt ohne Rückfragen |
| Sie starten erneut | Stellt Fenster und Dokumente wieder her; Dateien, die sich auf dem Datenträger geändert haben, zeigen ihren neuen Inhalt |
| PN-Qt oder der Rechner stürzt ab | Die Sitzung wird alle 30 Sekunden im Hintergrund gesichert; der nächste Start stellt den zuletzt gesicherten Stand wieder her und sagt, wie viele ungespeicherte Dokumente er gerettet hat |
| Sie schließen ein einzelnes geändertes Fenster | Fragt wie gewohnt **Speichern** / **Verwerfen** / **Abbrechen**; nur beim Beenden entfällt die Frage |
| Sie möchten ungespeicherte Änderungen verwerfen | **Datei > Beenden und Ungespeichertes verwerfen** fragt einmal und beendet; die Dateien kommen so zurück, wie sie auf dem Datenträger sind |

## Wenn sich eine Datei in Ihrer Abwesenheit geändert hat

Hatten Sie ungespeicherte Änderungen in einer Datei und hat jemand anderes (ein `git pull`, ein anderer Editor) die Datei auf dem Datenträger geändert, bevor Sie zurückkamen, wählt PN-Qt nicht stillschweigend eine Fassung. Die Registerkarte bekommt ein Warnzeichen, und eine Leiste über dem Text bietet drei Möglichkeiten. **Vergleichen** zeigt Ihren Text und die Datei auf dem Datenträger nebeneinander in einem [Vergleichsfenster](../windows/diff-result.md). **Meine behalten** behält Ihren Text, und das nächste Speichern überschreibt die Datei auf dem Datenträger. **Version vom Datenträger laden** ersetzt Ihren Text durch die Datei vom Datenträger; Rückgängig (Strg+Z) holt Ihren Text zurück, falls Sie es sich anders überlegen.

Eine Datei, die es nicht mehr gibt, kommt als ausgegrauter Platzhalter mit **Suchen...** (wählen, wo sie jetzt liegt) und **Schließen** zurück. Hatte sie ungespeicherten Text, kommt der Text zurück, und Sie können ihn anderswo speichern. Dateien auf einem noch nicht eingebundenen Netzlaufwerk werden geladen, sobald das Laufwerk wieder da ist und Sie zu dem Fenster wechseln.

## Benannte Sitzungen

Neben der automatischen Sitzung können Sie mehrere benannte führen, etwa eine pro Projekt oder Aufgabe. Sie finden sie unter **Datei > Sitzungen**:

1. Öffnen Sie die Dateien, die Sie für eine Aufgabe brauchen, etwa den Fehler, den Sie gerade beheben, und ordnen Sie sie an.
2. Wählen Sie **Datei > Sitzungen > Sitzung speichern unter...** und geben Sie einen Namen wie `bug-1234` ein.
3. Wählen Sie später **Datei > Sitzungen > Sitzung öffnen...** (oder die Sitzung aus der Liste der letzten Sitzungen unten im Menü). PN-Qt speichert zuerst die aktuelle Sitzung und wechselt dann zur gewählten.
4. **Sitzung schließen** speichert die Sitzung, schließt alle Fenster und arbeitet ohne Sitzung weiter, sodass nichts, was Sie danach tun, die gespeicherte Sitzung ändert.

## Von der Kommandozeile

```sh
pnqt --session bug-1234     # open a named session in its own window
pnqt --no-session notes.txt # nothing restored, nothing saved: a quick, clean start
pnqt --new-session          # start empty; this becomes the new session when you quit
```

Dateien, die Sie auf der Kommandozeile angeben, werden zusätzlich zur Sitzung geöffnet.

## Gut zu wissen

Alles lässt sich unter **Extras > Optionen > Allgemein > [Sitzung](../options/session.md)** ändern: die Wiederherstellung abschalten, beim Beenden wieder für jede Datei gefragt werden, das Intervall der automatischen Sicherung ändern oder nicht gefundene Dokumente weglassen. **Rückgängig-Verlauf speichern** auf derselben Seite erhält Rückgängig über einen Neustart hinweg für Dokumente mit ungespeicherten Änderungen; es ist anfangs aus, weil es Speicherplatz kostet.

Sehr große ungespeicherte Dokumente werden nur beim Beenden gesichert, nicht von der regelmäßigen automatischen Sicherung. Änderungen an Dateien, während PN-Qt läuft, werden gesondert behandelt; siehe [Datei geändert](../dialogs/file-changed.md).
