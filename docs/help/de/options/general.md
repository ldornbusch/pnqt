<!-- ui: prefs.page.general -->
# Allgemein

**Extras > Optionen > Allgemein** entscheidet, wie PN-Qt startet, wie es Dateien öffnet und speichert und wie sich die Dokumentfenster und ihre Registerkarten verhalten. Die Unterseiten behandeln die Oberfläche, Sitzungen, Bestätigungen, die Tastatur und den Editor selbst.

<!-- id: general.multipleInstances, general.newFileOnStart, general.mruSize, general.checkUpdates, general.testingReleases -->
### PN-Qt starten
Ist **Mehrere Instanzen von Programmer's Notepad erlauben** aus, wird eine Datei, die Sie bei laufendem PN-Qt öffnen, an das laufende Fenster geschickt; schalten Sie die Option ein, um jedes Mal ein eigenes Fenster zu bekommen, oder starten Sie einmalig mit `pnqt --allowmulti`. **Mit einem neuen, leeren Dokument starten** öffnet ein leeres Dokument, wenn keine Dateien zu öffnen und keine Sitzung wiederherzustellen sind, und **Anzeigen** legt fest, wie viele Dateien sich **Datei > Zuletzt geöffnete Dateien** merkt. **Nach Updates suchen** und **Auch nach Testversionen suchen** bleiben ausgegraut: PN-Qt sucht nicht selbst nach Updates, neue Versionen stehen auf seiner Releases-Seite bei GitHub.

<!-- id: general.maximizeNew, general.fullPath, general.tabOrderRecent -->
### Dokumentfenster
**Neue Dokumentfenster maximieren** öffnet neue Fenster maximiert; sobald ein Fenster offen ist, richten sich neue nach ihm, maximiert oder nicht; ein neues, nicht maximiertes Fenster bekommt die Größe des aktiven, etwas nach rechts unten versetzt, oder drei Viertel des Platzes, wenn keines da ist. **Vollständigen Dateipfad in Dokumentfenstern anzeigen** zeigt den ganzen Pfad in den Fenstertiteln, was hilft, wenn mehrere Dateien gleich heißen. Mit **Reihenfolge der Registerkarten nach letzter Verwendung** wechseln Strg+Tab und Strg+F6 zum zuletzt benutzten Fenster, wie beim Wechseln zwischen Programmen; ohne die Option gehen sie die Fenster in der Reihenfolge durch, in der sie geöffnet wurden.

<!-- id: general.backups, general.editReadOnly, general.autoReload -->
### Sicherungen, schreibgeschützte und geänderte Dateien
**Beim Speichern Sicherungsdateien anlegen** behält bei jedem Speichern die vorige Version einer Datei als *name.bak* daneben. Ist **Bearbeiten schreibgeschützter Dateien erlauben** aus, öffnen sich Dateien, für die Sie keine Schreibrechte haben, schreibgeschützt, damit Sie sie nicht versehentlich ändern; ist die Option an, können Sie sie bearbeiten, und beim Speichern wird dann ein anderer Ort oder das Aufheben des Schutzes angeboten. **Von anderen Programmen geänderte Dateien ohne Nachfrage neu laden** lädt ein Dokument ohne ungespeicherte Änderungen neu, sobald sich seine Datei auf der Festplatte ändert (ein Generator, `git pull`, ein KI-Agent), und die geänderten Zeilen leuchten auf; bei ungespeicherten Änderungen wird weiterhin gefragt.

<!-- id: general.tabs, general.tabsOnlyMaximized, general.tabsBottom -->
### Registerkarten
**Registerkarten anzeigen** zeigt über den Fenstern eine Registerkarte für jedes geöffnete Dokument. **Nur bei maximierten Dokumentfenstern anzeigen** blendet sie aus, solange die Fenster nebeneinander oder überlappend angeordnet sind und Sie sie ohnehin sehen, und **Am unteren Rand des Hauptfensters** setzt die Registerkarten unter die Fenster.
