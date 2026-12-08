<!-- order: 9 -->
# Mit einem KI-Assistenten arbeiten

PN-Qt kann einen KI-Assistenten, etwa Claude Code oder einen anderen Programmierassistenten, mit dem arbeiten lassen, was Sie im Editor geöffnet haben. Der Assistent kann Ihre Dokumente lesen, auch noch nicht gespeicherte Änderungen, darin suchen und, wenn Sie es erlauben, sie bearbeiten, während Sie zusehen. Das geschieht über das **Model Context Protocol (MCP)**, einen verbreiteten Weg, über den Assistenten mit Programmen sprechen. PN-Qt bringt einen MCP-Server mit; Sie müssen nichts installieren.

Der Server ist **Aus**, bis Sie ihn einschalten, und er nimmt nur Verbindungen von Ihrem eigenen Rechner an.

## Was der Assistent darf

Wählen Sie es unter **Extras > Optionen > [MCP-Server](../options/mcp.md)**:

| Zugriff | Der Assistent kann |
|---|---|
| **Aus** | nichts; das ist die Voreinstellung |
| **Nur lesen** | Dokumente und die Auswahl lesen, suchen, Dateien vergleichen, Projekte, Einstellungen, Befehle und den Bereich **Ausgabe** ansehen |
| **Volle Kontrolle** | außerdem Dokumente öffnen, bearbeiten, speichern und schließen, Menübefehle und Ihre Werkzeuge ausführen, **In Dateien ersetzen**, Einstellungen ändern |

Bei **Volle Kontrolle** ist **Vor jeder Änderung fragen** angekreuzt, solange Sie es nicht ausschalten. Dann wartet jede Bearbeitung, jedes Speichern, jeder Befehl und jede Einstellungsänderung, bis Sie eine Frage beantworten, die zeigt, was der Assistent tun will: **Zulassen**, **Ablehnen**, oder diese eine Art von Änderung bis zum Neustart von PN-Qt zulassen. **Ablehnen** ist, was die Eingabetaste auslöst, damit eine Frage, die beim Tippen erscheint, nicht versehentlich erlaubt wird.

Bedenken Sie, was die Stufen bedeuten. Solange der Server läuft, kann sich jedes Programm verbinden, das Sie auf diesem Rechner ausführen, nicht nur der Assistent, an den Sie denken. Sie brauchen dazu ein Token, das PN-Qt in einer Datei ablegt, die nur Sie lesen können; andere Benutzer des Rechners können sich also nicht verbinden. Mit **Nur lesen** kann der Assistent jede Datei lesen, die Sie lesen können, nicht nur die geöffneten. **Volle Kontrolle** ist so viel wie ein Terminal: Der Assistent kann Dateien überall speichern, Einstellungen ändern und Ihre Werkzeuge starten. Geben Sie sie also nur einem Assistenten, den Sie auch in Ihre Shell tippen ließen.

Unabhängig von der Einstellung ist jede Bearbeitung des Assistenten ein Schritt im **Rückgängig** des Editors, und nichts wird auf die Festplatte geschrieben, bevor der Assistent das Speichern verlangt. Die MCP-Einstellungen selbst kann der Assistent nie ändern. Solange der Server läuft, zeigt die Statusleiste **MCP**, das kurz aufleuchtet, wenn der Assistent etwas tut.

## Anleitung: Claude Code verbinden

1. Öffnen Sie **Extras > Optionen > MCP-Server**, wählen Sie **Nur lesen** (zu **Volle Kontrolle** können Sie später wechseln) und klicken Sie auf **OK**.
2. Melden Sie PN-Qt einmalig in einem Terminal beim Assistenten an:
   ```sh
   claude mcp add pnqt -- pnqt --mcp
   ```
3. Starten Sie den Assistenten und fragen Sie etwa *„Welche Dateien habe ich in PN-Qt geöffnet, und was macht die Funktion unter meinem Cursor?“*

`pnqt --mcp` ist ein kleines Hilfsprogramm, das der Assistent startet. Es verbindet sich mit dem laufenden Editor, startet PN-Qt vorher, falls es nicht läuft, und kümmert sich um das Token. Andere Assistenten erwarten dasselbe meist in einer Einstellungsdatei, ungefähr so:

```json
{ "mcpServers": { "pnqt": { "command": "pnqt", "args": ["--mcp"] } } }
```

Ein Assistent, der sich stattdessen mit einer Adresse verbindet, verwendet `http://127.0.0.1:7591/mcp` und muss das Token bei jeder Anfrage mitschicken. Das Token ist der Inhalt der Datei `mcp-token` im Einstellungsordner (`~/.config/pnqt` unter Linux, `%LOCALAPPDATA%\pnqt` unter Windows):

```sh
claude mcp add --transport http pnqt http://127.0.0.1:7591/mcp \
  --header "Authorization: Bearer $(cat ~/.config/pnqt/mcp-token)"
```

Ist Port 7591 auf Ihrem Rechner belegt, ändern Sie **Port** auf derselben Optionsseite; `pnqt --mcp` braucht dann `--mcp-port` mit der neuen Nummer, eine Adresse die neue Nummer.

## Was Sie fragen können

- *„Erkläre den ausgewählten Code.“* Der Assistent liest genau das, was Sie ausgewählt haben.
- *„Finde alle Stellen, die `saveSettings` aufrufen, und liste sie auf.“* Er verwendet **In Dateien suchen**, auch für ungespeicherten Text in geöffneten Fenstern.
- *„Benenne in dieser Datei `cfg` in `config` um.“* Mit **Volle Kontrolle** erscheint die Änderung in Ihrem Fenster, und Strg+Z nimmt sie zurück.
- *„Zeig mir, was du geändert hast.“* Er öffnet ein [Vergleichsfenster](compare-and-overlay.md) mit seinen Änderungen.
- *„Führe das Build-Werkzeug aus und behebe den ersten Fehler.“* Er führt Ihre Benutzerwerkzeuge aus und liest den Bereich **Ausgabe**.
- *„Warum scheitert dieses Skript mit `bad interpreter`?“* Er sieht sich die Bytes der Datei an, findet die Windows-Zeilenenden oder eine Byte-Order-Mark, und zeigt sie Ihnen mit **Volle Kontrolle** in der [Byte-Ansicht](byte-view.md) und behebt sie.
- *„Beobachte das Server-Log, während ich das ausprobiere, und sag mir, was schiefgeht.“* Er [verfolgt die Datei](follow-mode.md) und liest nur die Zeilen, die seit seinem letzten Blick neu sind.

Zeilen, die der Assistent ändert, leuchten kurz auf und verblassen wieder, wie Änderungen von außen (**Extras > Optionen > Allgemein > Visuelle Hilfen**), sodass Sie auf einen Blick sehen, wo er bearbeitet hat.

## Zeig mir, wie

Sie können den Assistenten auch fragen, wie etwas in PN-Qt selbst geht, zum Beispiel *„Wie schalte ich den Zeilenumbruch für alle neuen Fenster ein?“*. Statt die Menüs zu beschreiben, kann er darauf zeigen: Die echten Menüeinträge und Optionen werden mit nummerierten Schritten hervorgehoben, und die Anleitung geht weiter, sobald Sie ihnen folgen. Mit **Volle Kontrolle** kann er die Schritte sogar für Sie ausführen, während Sie zusehen. Eine Anleitung, die der Assistent gestartet hat, sagt das über ihrem Text (*Vom KI-Assistenten gezeigt*), und auf die Optionen unter **MCP-Server**, die festlegen, was er darf, kann er nicht zeigen. Dieselbe Anleitung gibt es auch ohne Assistent unter **Hilfe > Zeig mir, wie...** (Umschalt+F1); siehe [Zeig mir, wie](../dialogs/show-me-how.md).

## Gut zu wissen

Der Assistent kann diese Hilfe lesen und so nachschlagen, wie ein Befehl oder eine Option funktioniert, bevor er antwortet.

Alles, was ein Assistent von PN-Qt verlangt, wird in der Datei `mcp.log` im Einstellungsordner festgehalten: die Zeit, das Werkzeug, was verlangt wurde (Dateinamen und Suchmuster, nie der Text eines Dokuments) und ob es erlaubt wurde. Dort sehen Sie nachträglich, was gelesen oder geändert wurde.

Beginnen Sie mit **Nur lesen**. Geben Sie **Volle Kontrolle**, wenn der Assistent bearbeiten soll, und lassen Sie **Vor jeder Änderung fragen** an, wenn Sie jeden Schritt genehmigen möchten. Um jeden Zugriff sofort zu beenden, stellen Sie **Zugriff** auf **Aus**; der Server schließt sich sofort.
