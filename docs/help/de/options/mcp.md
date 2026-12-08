<!-- ui: prefs.page.mcp -->
# MCP-Server

**Extras > Optionen > MCP-Server** lässt einen KI-Assistenten über das Model Context Protocol mit PN-Qt arbeiten. Der Server ist standardmäßig aus. Solange er läuft, kann sich jedes Programm verbinden, das Sie auf diesem Computer ausführen, Programme anderer Benutzer können es nicht; die Anleitung [KI-Assistent](../guides/ai-assistant.md) zeigt, wie Sie einen verbinden.

<!-- id: mcp.access, mcp.confirmWrites, mcp.port -->
### Zugriff und Port
**Nur lesen** lässt einen verbundenen Assistenten die geöffneten Dokumente und die Auswahl lesen, jede Datei durchsuchen und vergleichen, die Sie lesen können (nicht nur die geöffneten), und Projekte und Einstellungen ansehen; **Volle Kontrolle** lässt ihn außerdem bearbeiten, unter jedem Pfad speichern, Befehle und Werkzeuge ausführen und Einstellungen ändern, also so viel wie ein Terminal. Mit Volle Kontrolle lässt **Vor jeder Änderung fragen** jede Änderung warten, bis Sie sie erlauben, sodass Sie dem Assistenten Schritt für Schritt folgen können; die Option ist an, bis Sie sie ausschalten. **Port** ist der lokale Port, mit dem sich der Assistent verbindet; ändern Sie ihn nur, wenn ein anderes Programm ihn schon belegt, denn Assistenten, die `pnqt --mcp` starten, übernehmen ihn von selbst.
