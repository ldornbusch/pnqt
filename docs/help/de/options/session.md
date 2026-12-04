<!-- ui: prefs.page.session -->
# Sitzung

**Extras > Optionen > Allgemein > Sitzung** entscheidet, was sich PN-Qt beim Schließen merkt und beim nächsten Start zurückbringt: geöffnete Dateien, Projekte, Fensteranordnung und Bereiche, sogar ungespeicherten Text. Die Anleitung [Sitzungen](../guides/sessions.md) erklärt benannte Sitzungen und wie das funktioniert.

<!-- id: general.rememberSession, general.keepUnsaved, general.storeUndo -->
### Was zurückkommt
**Vorherige Sitzung beim Start wiederherstellen** bringt Ihre geöffneten Dateien, Projekte, Fensteranordnung und Bereiche so zurück, wie Sie sie verlassen haben; schalten Sie die Option aus, um jedes Mal neu zu beginnen. **Ungespeicherte Änderungen beim Beenden ohne Nachfrage behalten** schließt PN-Qt sofort und behält ungespeicherte und neue Dokumente samt Änderungen; ohne die Option werden Sie beim Beenden zu jeder geänderten Datei gefragt. **Rückgängig-Verlauf speichern** behält auch den Rückgängig-Verlauf dieser Dokumente, sodass **Rückgängig** nach einem Neustart noch funktioniert, auf Kosten von zusätzlichem Speicherplatz.

<!-- id: general.autosaveSeconds, general.maxBufferMB -->
### Automatisch speichern
**Sitzung automatisch speichern alle** speichert die Sitzung in diesem Abstand im Hintergrund, sodass wenig verloren geht, wenn PN-Qt oder der Computer abstürzt; 0 speichert nur beim Beenden. Ungespeicherte Dokumente, die größer sind als **Ungespeicherte Dokumente automatisch sichern bis**, werden nur beim Beenden behalten, damit das automatische Speichern schnell bleibt.

<!-- id: general.restoreFindResults, general.missingFiles -->
### Suchergebnisse und fehlende Dateien
**Suchergebnisse wiederherstellen** bringt die Ergebnisse Ihrer letzten Suche mit **In Dateien suchen** zurück. Für Dateien, die seit der letzten Sitzung verschoben oder gelöscht wurden, wählen Sie zwischen einem Platzhalterfenster, in dem Sie die Datei suchen oder schließen können, und dem Weglassen; eine fehlende Datei mit ungespeicherten Änderungen kommt immer mit ihrem Text zurück.
