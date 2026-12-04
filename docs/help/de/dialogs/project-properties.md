<!-- ui: dialog.projectProperties -->
# Projekteigenschaften

Klicken Sie im Bereich [Projekte](../panes/projects.md) mit der rechten Maustaste auf ein Projekt, einen Ordner, einen magischen Ordner oder eine Datei und wählen Sie **Eigenschaften**, um zu sehen, was das Element ist und wo es liegt. Hier benennen Sie Projekte und Ordner um, wählen die Vorlage eines Projekts und legen fest, welche Dateien ein magischer Ordner zeigt; der Dialog öffnet sich auch von selbst, wenn Sie einen magischen Ordner hinzufügen.

![Der Dialog Projekteigenschaften](../images/dialogs/project-properties.png)

<!-- id: props.pages, props.name, props.template -->
### Die Seite Allgemein
Jedes Element hat eine Seite **Allgemein**, die mit Angaben zum Lesen beginnt: die Art des Elements, seine Datei oder sein Pfad und wie viele Dateien es enthält (bei einer Datei ihre Größe und ihr Datum), oder warum ein Projekt nicht geladen werden konnte. **Name** ist der Name, der im Bereich Projekte angezeigt wird; Dateien und die Ordner in einem magischen Ordner übernehmen ihren Namen von der Festplatte. Bei einem Projekt wählt **Vorlage** die Projektvorlage, und ein Projekt mit Vorlage sowie die Dateien, die Sie ihm hinzugefügt haben, bekommen weitere Seiten in der Liste links.

<!-- id: props.filter, props.excludeFiles, props.excludeFolders -->
### Filter für magische Ordner
Bei einem magischen Ordner legt die Seite Allgemein außerdem fest, welche Dateien erscheinen:

![Eigenschaften eines magischen Ordners](../images/dialogs/magic-folder-properties.png)

**Dateien einschließen** nimmt durch `;` getrennte Masken auf, zum Beispiel `*.cpp;*.h`, oder bleibt leer, um alle Dateien zu zeigen. **Dateien ausschließen** lässt Dateien weg, auch wenn sie passen, etwa `*.o;*.tmp`, und **Ordner ausschließen** nennt Ordner, die übersprungen werden, etwa `.git` oder `.svn`.

### Vorlagenseiten
Jede Einstellung einer Vorlage ist ein Bedienelement auf ihrer eigenen Seite. Fahren Sie mit der Maus darüber, um den Namen zu sehen, unter dem ein Werkzeug sie liest, etwa `$(ProjectProp:Build.Options.Target)` ([Werkzeuge und Skripte](../guides/tools-and-scripts.md)); gespeichert werden nur die Werte, die Sie ändern, die übrigen behalten die Standardwerte der Vorlage. Vorlagen sind `.pnpt`-Dateien im Ordner `projects` der PN-Qt-Einstellungen.
