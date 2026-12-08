<!-- order: 11 -->
# Logdateien und Änderungen verfolgen

Manche Dateien ändern sich, während Sie sie ansehen: ein Serverlog, ein Build-Log, eine Datei, die ein Generator oder ein KI-Agent neu schreibt. PN-Qt zeigt solche Änderungen live und hebt hervor, was neu ist, sodass Sie auf einen Blick sehen, was passiert ist.

## Datei verfolgen

**Ansicht > Datei verfolgen** (Strg+Umschalt+F12) macht das aktive Fenster zu einer Live-Ansicht seiner Datei, wie `tail -f`: Neue Zeilen erscheinen unten, sobald sie geschrieben werden, und das Fenster scrollt mit. Sie können auch **Öffnen und verfolgen** im Kontextmenü des [Dateibrowsers](../panes/file-browser.md) und des [Projektbereichs](../panes/projects.md) wählen oder PN-Qt mit `pnqt --follow /var/log/syslog` starten.

Eine Leiste über dem Text zeigt, welche Datei verfolgt wird. Während des Verfolgens ist das Dokument schreibgeschützt, und die Statusleiste zeigt **Wird verfolgt**; **Verfolgen beenden** in der Leiste oder der Menübefehl noch einmal lädt die ganze Datei als normales Dokument, das Sie bearbeiten können. Große Dateien beginnen mit ihren letzten 1000 Zeilen; die erste Zeile sagt dann, dass frühere Zeilen nicht angezeigt werden.

## Lesen, während sie wächst

Neue Zeilen leuchten auf und verblassen wieder, sodass ein Schwall von Meldungen auffällt. Solange die Ansicht das Ende der Datei zeigt, scrollt sie weiter. Scrollen Sie nach oben, um etwas zu lesen, bleibt die Ansicht stehen; eine Markierung unten zählt die neuen Zeilen darunter (**▼ 23 neue Zeilen**). Klicken Sie darauf oder drücken Sie Ende, um nach unten zu springen und weiter zu verfolgen.

**Anhalten** in der Leiste (oder die Pause-Taste) friert die Ansicht ein, etwa um eine Meldung auszuwählen und zu kopieren. Die Datei wird weiter gelesen, und die Markierung zählt, was hereinkommt; **Fortsetzen** fügt diese Zeilen auf einmal an. Zurückgehalten werden höchstens so viele Zeilen, wie das Fenster behält (ohne Grenze 100.000); ein Hinweis sagt, wenn welche verworfen wurden.

## Sich in einem Log zurechtfinden

Logdateien erhalten das Schema **Log File**, das Zeitstempel, Stufen (INFO, WARN, ERROR, FATAL ...), IP-Adressen, URLs, Pfade und Zeichenketten in Anführungszeichen in gängigen Formaten färbt: Syslog, Journal-Text, Zugriffslogs von Apache und nginx sowie JSON-Zeilen. Das Feld **Zeilen filtern** in der Leiste zeigt nur die Zeilen, die seinen Text enthalten (Groß-/Kleinschreibung zählt nicht; mit **.\*** ist es ein regulärer Ausdruck); die anderen Zeilen werden ausgeblendet, nicht entfernt, und die Leiste zeigt, wie viele angezeigt werden, etwa **312 / 18.040 Zeilen**. Solange ein Filter gesetzt ist, zählt die Markierung nur passende neue Zeilen. **Hervorhebungen...** färbt Zeilen, die zu eigenen Mustern passen ([Hervorhebungsmuster](../dialogs/highlight-patterns.md)).

## Rotation, Kürzen und gelöschte Dateien

Logdateien werden rotiert: umbenannt und durch eine neue Datei ersetzt oder auf null gekürzt. PN-Qt bemerkt beides, setzt eine Trennzeile ins Fenster, etwa `— Datei gekürzt 15:42:07 —` oder `— Datei ersetzt 15:42:07 —`, und macht mit dem neuen Inhalt weiter. Unter Linux erscheinen zuerst noch die Zeilen, die kurz vor dem Umbenennen oder Löschen in die alte Datei geschrieben wurden. Wird die Datei gelöscht, sagt eine Trennzeile das, und PN-Qt wartet, bis sie wieder da ist.

## Geänderte Dateien leuchten auch auf

Dieselbe Hervorhebung erscheint, wenn eine geöffnete Datei von einem anderen Programm geändert und neu geladen wird: Nur die Zeilen, die sich unterscheiden, werden ersetzt, Cursor und Bildlaufposition bleiben, und die geänderten Zeilen verblassen. Die Statusleiste sagt, wie viele Änderungen hereinkamen (**Neu geladen: 4 Änderungen (+12 −3)**); ein Klick darauf zeigt den Text vorher und nachher in einem [Vergleichsfenster](../windows/diff-result.md). Mit **Extras > Optionen > Allgemein > Von anderen Programmen geänderte Dateien ohne Nachfrage neu laden** folgen Dokumente ohne ungespeicherte Änderungen ihren Dateien von selbst; siehe auch [Datei geändert](../dialogs/file-changed.md).

## Einstellungen

**Extras > Optionen > Allgemein > Visuelle Hilfen** enthält die Einstellungen: unter **Änderungen hervorheben**, ob geänderte Zeilen aufleuchten, wie lange sie zum Verblassen brauchen und wie kräftig sie beginnen (schalten Sie **Sanft verblassen** für weniger Bewegung aus); unter **Datei verfolgen**, wie oft die Datei geprüft wird (auf Netzwerk- und Container-Laufwerken kommen keine Benachrichtigungen an), mit wie vielen Zeilen begonnen wird, wie viele höchstens bleiben (ältere fallen oben weg) und ob eine gekürzte Datei das Fenster leert, statt eine Trennzeile einzufügen.
