<!-- ui: dialog.newProject -->
# Neues Projekt

**Datei > Neu > Projekt** legt eine Projektdatei an und fügt sie dem Bereich [Projekte](../panes/projects.md) hinzu. Was Projekte sind und wie man sie verwendet, erklärt [Projekte, Projektgruppen und magische Ordner](../guides/projects.md).

![Der Dialog Neues Projekt](../images/dialogs/new-project.png)

<!-- id: newProject.template -->
### Vorlage
Wählen Sie *Leeres Projekt* oder eine Projektvorlage. Eine Vorlage gibt dem Projekt und seinen Dateien zusätzliche Einstellungen auf ihren Seiten **Eigenschaften**, die Werkzeuge nutzen können, etwa Build-Optionen; eigene Vorlagen gehören als `.pnpt`-Dateien in den Ordner `projects` der PN-Qt-Einstellungen.

<!-- id: newProject.name, newProject.folder, newProject.magic -->
### Name, Ordner und Dateien
Das Projekt wird als `name.pnproj` im **Ordner** gespeichert, der zunächst der Ordner des aktuellen Dokuments ist (die Schaltfläche **...** wählt einen anderen); Pfade im Projekt werden relativ dazu gespeichert. **Die Dateien des Ordners anzeigen (als Magischer Ordner)** beginnt das Projekt mit einem magischen Ordner, der die Dateien dort immer zeigt, sodass Sie sie nicht einzeln hinzufügen müssen. **OK** bleibt ausgegraut, solange der **Name** leer ist, kein gültiger Dateiname ist oder in diesem Ordner schon vergeben ist.
