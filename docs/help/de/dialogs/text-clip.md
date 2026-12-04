<!-- ui: dialog.textClip -->
# Textbaustein-Editor

Legt einen neuen Textbaustein an oder ändert einen: mit **Clip hinzufügen** oder **Bearbeiten** im Bereich [Textbausteine](../panes/text-clips.md). Der Baustein wird in dem Clip-Satz gespeichert, der im Bereich ausgewählt ist. Wie Bausteine und ihre Felder funktionieren, steht unter [Textbausteine](../guides/text-clips.md).

![Der Textbaustein-Editor](../images/dialogs/text-clip.png)

<!-- id: clip.shortcut, clip.hint -->
### Shortcut und Hinweis
Der **Shortcut** ist ein Wort, das den Baustein einfügt: Tippen Sie es im Editor und drücken Sie Tab oder Strg+Alt+Leertaste. Er muss ein einzelnes Wort sein; lassen Sie ihn leer, wenn Sie den Baustein nur aus dem Bereich einfügen möchten. Der **Hinweis** ist der Name des Bausteins, angezeigt im Bereich Textbausteine und in der Liste der Bausteine, und jeder Baustein braucht einen.

<!-- id: clip.text -->
### Bausteintext
Der Text, der eingefügt wird, hervorgehoben im Schema des aktuellen Dokuments. Schreiben Sie `$1`, `$2` oder `${1:default}` für Felder, zwischen denen Tab wechselt, `$0` für die Stelle, an der der Cursor am Ende steht, und `\$` für ein einfaches Dollarzeichen. Variablen wie `${PN_FileName}` oder `${PN_SelectedText}` werden beim Einfügen des Bausteins ausgefüllt.
