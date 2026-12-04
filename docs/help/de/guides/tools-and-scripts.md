<!-- order: 5 -->
# Werkzeuge, Skripte und Makros

PN-Qt kann andere Programme für Sie ausführen: einen Compiler, ein Prüfprogramm, einen Formatierer, ein kleines Skript, das Zeilen sortiert. Je nach Zweck gibt es drei Wege:

| | Was es tut | Wo Sie es finden |
|---|---|---|
| **Werkzeug** | Startet ein Programm mit der aktuellen Datei, Zeile oder dem aktuellen Wort auf der Kommandozeile; seine Meldungen erscheinen im Bereich **Ausgabe** | Menü **Extras**, mit optionalem Shortcut |
| **Filterskript** | Bekommt die Auswahl (oder das ganze Dokument) als Eingabe; was es ausgibt, ersetzt die Auswahl | [Bereich Skripte](../panes/scripts.md), **Extras > Skripte** |
| **Makro** | Wiederholt aufgezeichnete Befehle und Eingaben | Bereich **Skripte**, **Extras > Skripte** |

## Werkzeuge

Werkzeuge richten Sie unter **Extras > Werkzeuge hinzufügen...** ein ([Dialog Werkzeuge](../dialogs/tools.md)). Das Feld **Schema** oben wählt die Liste, die Sie bearbeiten. Werkzeuge unter **(Keins – globale Werkzeuge)** stehen immer im Menü **Extras**. Werkzeuge unter einem Schema wie *C / C++* oder *Python* erscheinen nur, wenn das aktive Dokument dieses Schema verwendet; so können ein *Build*-Werkzeug für C++ und eines für Python denselben Namen und Shortcut haben. Werkzeuge unter **(Keins – alle Projekte)** und den Projekttypen erscheinen nur, solange ein Projekt geöffnet ist.

In **Befehl** und **Parameter** des Werkzeugs können Sie Platzhalter verwenden, die beim Ausführen ausgefüllt werden. Die Liste unter **Sondersymbole** im Dialog zeigt alle; ein Doppelklick fügt einen ein. Die wichtigsten:

| Symbol | Wird für `/home/anna/src/main.cpp` zu |
|---|---|
| `%f` | dem Dateinamen: `main.cpp` |
| `%d` | dem Ordner: `/home/anna/src/` |
| `%n` | dem Namen ohne Endung: `main` |
| `%l`, `%c` | Zeile und Spalte des Cursors |
| `%w` | dem Wort am Cursor |
| `%p`, `$(ProjectPath)` | der aktiven Projektdatei, ihrem Ordner |
| `%?` | fragt bei jedem Start des Werkzeugs nach zusätzlichen Parametern |

Auf der Registerkarte **Konsolen-E/A** wählen Sie, ob die Ausgabe aufgefangen wird und wohin: in den Hauptbereich **Ausgabe**, in die eigene Ausgabe des Fensters oder **Meine Auswahl ersetzen**. Die eingebaute Fehlererkennung versteht Compilermeldungen von GCC, Clang, Microsoft und anderen, sodass ein Doppelklick auf einen Fehler im [Bereich Ausgabe](../panes/output.md) zu Datei und Zeile springt. Für andere Programme geben Sie ein eigenes Muster an, etwa `%f:%l:`.

### Anleitung: ein „Compile“-Werkzeug für C

1. Öffnen Sie **Extras > Werkzeuge hinzufügen...**, wählen Sie das Schema *C / C++* und klicken Sie auf **Hinzufügen**.
2. Setzen Sie **Name** auf `Compile`, **Befehl** auf `gcc`, **Ordner** auf `%d` und **Parameter** auf `-Wall -o %n %f`.
3. Klicken Sie in **Shortcut** und drücken Sie Strg+F7. Setzen Sie **Speichern** auf **Aktuelle Datei**, damit die Datei vor jedem Lauf gespeichert wird.
4. Klicken Sie zweimal auf **OK**. Öffnen Sie eine `.c`-Datei und drücken Sie Strg+F7: Die Meldungen des Compilers erscheinen im Bereich **Ausgabe**, und ein Doppelklick auf einen Fehler bringt Sie dorthin.

Hängt ein Werkzeug, beendet **Extras > Werkzeuge anhalten** (Strg+Umschalt+K) es.

## Filterskripte

Ein Filterskript ist ein beliebiges kleines Programm, das Text liest und Text ausgibt. Legen Sie es in den Skriptordner (Rechtsklick in den Bereich **Skripte** und **Skriptordner öffnen** wählen), oder lassen Sie PN-Qt eines anlegen: **Neues Skript...** im selben Menü erzeugt ein Beispiel, das Sie gleich bearbeiten können. Unterordner erscheinen als Gruppen. Skripte mit der Endung `.py`, `.sh`, `.pl`, `.rb`, `.js`, `.lua` oder `.php` laufen mit dem passenden Interpreter und müssen daher nicht ausführbar sein.

Um eines zu verwenden, wählen Sie Text aus und doppelklicken das Skript im Bereich **Skripte**, oder Sie wählen es unter **Extras > Skripte**. Schlägt das Skript fehl, bleibt das Dokument unverändert, und der Fehler erscheint im Bereich **Ausgabe**. Rückgängig (Strg+Z) nimmt die Änderung eines Skripts zurück.

### Beispiel: Zeilen sortieren und Doppelte entfernen

```python
#!/usr/bin/env python3
# pnqt-name: Sort unique
import sys
lines = sys.stdin.read().splitlines()
print("\n".join(sorted(set(lines))))
```

Die optionalen Kopfzeilen ändern, was das Skript bekommt und wohin seine Ausgabe geht: `pnqt-input:` nimmt `selection`, `document` oder `none`, und `pnqt-output:` nimmt `replace`, `insert` (am Cursor), `new` (ein neues Dokument), `output` (der Bereich Ausgabe) oder `none`.

Sie können auch das Dokument, das Sie gerade bearbeiten, mit **Bearbeiten > Als Skript verwenden** zum Skript machen.

## Ein Makro aufzeichnen

1. Wählen Sie **Extras > Skript aufzeichnen**. Die Statusleiste zeigt ein rotes **● REC**.
2. Führen Sie die Bearbeitung einmal aus: tippen, den Cursor bewegen, Menübefehle wie **Zeile duplizieren** verwenden.
3. Wählen Sie **Extras > Aufzeichnung beenden** und geben Sie dem Makro einen Namen.

Das Makro erscheint im Bereich **Skripte** unter **Recorded**; ein Doppelklick spielt es im aktiven Dokument ab.

## Gut zu wissen

Werkzeuge aus Programmer's Notepad lassen sich übernehmen: PN-Qt liest und schreibt dieselbe `UserTools.xml` in seinem Einstellungsordner. Ein Werkzeug bekommt seinen Shortcut in seinem eigenen Dialog; Menübefehle bekommen ihren unter **Extras > Optionen > Allgemein > Tastatur**, siehe [Tastatur und Befehle](keyboard-and-commands.md).
