<!-- ui: dock.projects -->
# Bereich Projekte

**Ansicht > Fenster > Projekt** (Alt+F6) zeigt die geöffnete Projektgruppe, ihre Projekte und deren Ordner und Dateien; ein Doppelklick auf eine Datei öffnet sie. Was Projekte, Gruppen und magische Ordner sind und wie Sie sie einrichten, steht in [Projekte, Projektgruppen und magische Ordner](../guides/projects.md).

<!-- id: projects.tree -->
### Der Projektbaum
Die Gruppe steht oben, ihre Projekte darunter, und das aktive Projekt ist fett dargestellt. Sie können Dateien und Ordner innerhalb eines Projekts verschieben oder Dateien aus Ihrem Dateimanager auf einen Ordner ziehen, um sie hinzuzufügen; ein hineingezogener Ordner wird zu einem magischen Ordner. F2 benennt das ausgewählte Element um, und der Mauszeiger über einem Element zeigt, wo es auf der Festplatte liegt.

Alles Weitere geschieht in den Kontextmenüs, die sich für Gruppe, Projekt, Ordner, magischen Ordner und Datei etwas unterscheiden, wie unten beschrieben.

## Die Projektgruppe

Klicken Sie mit der rechten Maustaste auf die Gruppe ganz oben oder auf die freie Fläche unter dem Baum. **Neues Projekt hinzufügen** legt ein neues Projekt in der Gruppe an (wie **Datei > Neu > Projekt**), **Vorhandenes Projekt hinzufügen** fügt eine vorhandene `.pnproj`-Datei hinzu, und **Umbenennen** gibt der Gruppe einen neuen Namen.

## Projekte und Ordner

**Dateien hinzufügen** nimmt vorhandene Dateien in das Projekt oder den Ordner auf; nur die Liste des Projekts ändert sich, die Dateien bleiben, wo sie sind. **Neuen Ordner hinzufügen** legt einen Ordner an, der nur im Projekt existiert und dazu dient, seine Dateien zu ordnen, und **Magischen Ordner hinzufügen** (nur bei Projekten) verknüpft einen Ordner auf der Festplatte, der immer zeigt, was darin liegt. **Alle Dateien öffnen** öffnet jede Datei des Projekts oder Ordners einschließlich der Unterordner, und **Ordner sortieren** bringt die Unterordner in alphabetische Reihenfolge.

**Als aktives Projekt festlegen** macht dieses Projekt zu dem, das Projektwerkzeuge und Suchen im *aktuellen Projekt* verwenden, und **Projekt speichern** schreibt die Projektdatei, wenn sie ungespeicherte Änderungen hat. **Projekt entfernen** und **Entfernen** nehmen ein Projekt oder einen Ordner aus der Gruppe bzw. dem Projekt heraus, ohne etwas auf der Festplatte zu löschen; um ein Projekt endgültig loszuwerden, löschen Sie seine `.pnproj`-Datei selbst. **Umbenennen** ändert den Namen, und **Eigenschaften** öffnet die [Projekteigenschaften](../dialogs/project-properties.md), wo Sie eine Vorlage für ein Projekt wählen oder sehen, wie viele Dateien ein Ordner enthält.

## Magische Ordner

Ein magischer Ordner spiegelt einen Ordner auf der Festplatte, daher wirken seine Befehle auf die echten Dateien. **Neuen Ordner hinzufügen** und **Neue Datei hinzufügen** legen sie auf der Festplatte an (eine neue Datei öffnet sich sofort), **Alle Dateien öffnen** und **Ordner sortieren** funktionieren wie oben, und **Aktualisieren** liest den Ordner neu ein, etwa nachdem ein Build neue Dateien erzeugt hat. **Ordner öffnen** zeigt ihn in Ihrem Dateimanager.

**Entfernen** nimmt den magischen Ordner aus dem Projekt und lässt seine Dateien in Ruhe; die Ordner darin lassen sich nicht entfernen, nur löschen oder mit dem Filter unter **Eigenschaften** ausblenden, der festlegt, welche Dateien angezeigt und welche Dateien und Ordner übersprungen werden. **Löschen** verschiebt einen Ordner mit seinem ganzen Inhalt nach Rückfrage in den Papierkorb. **Umbenennen** benennt einen Ordner innerhalb des magischen Ordners auf der Festplatte um, beim magischen Ordner selbst ändert es aber nur den im Projekt angezeigten Namen.

Eine Projektdatei kann Dateien und magische Ordner auf einem anderen Rechner im Netzwerk nennen (`\\server\freigabe\...`). PN-Qt sieht sie sich beim Öffnen des Projekts nicht an, denn unter Windows meldet schon das Nachsehen Sie an jenem Rechner an: eine solche Datei hat ein neutrales Symbol und ein solcher magischer Ordner bleibt zu, bis Sie die Datei selbst öffnen oder den Ordner selbst aufklappen. Von da an wird dieser Rechner wie Ihre eigene Festplatte behandelt.

## Dateien

**Öffnen** öffnet die ausgewählten Dateien, **Öffnen und verfolgen** zeigt sie live, während sie wachsen ([Datei verfolgen](../guides/follow-mode.md)), und **Mit Standardprogramm öffnen** übergibt eine Datei an das Programm, das Ihr System für ihren Typ verwendet. **Vergleichen** zeigt zwei ausgewählte Dateien (die zweite mit Strg+Klick) nebeneinander in einem [Vergleichsfenster](../windows/diff-result.md).

**Dateien hinzufügen** fügt weitere Dateien neben dieser hinzu, und **Entfernen** nimmt die ausgewählten Dateien aus dem Projekt, ohne sie auf der Festplatte anzurühren; beides fehlt bei Dateien in einem magischen Ordner, denn die kommen von der Festplatte. **Löschen** verschiebt die Datei selbst nach Rückfrage in den Papierkorb, **Umbenennen** benennt sie auf der Festplatte um, und **Eigenschaften** zeigt ihren Pfad, ihre Größe und ihr Datum.
