<!-- order: 6 -->
# Textbausteine

Ein **Textbaustein** ist ein Stück Text, das Sie oft einfügen: ein Dateikopf, eine `for`-Schleife, eine HTML-Tabelle, ein Lizenzblock. Statt ihn jedes Mal zu tippen, geben Sie ein kurzes Wort ein und drücken Tab, oder Sie doppelklicken den Baustein im [Bereich Textbausteine](../panes/text-clips.md) (**Ansicht > Fenster > Textbausteine**, Alt+F7). PN-Qt bringt Bausteine für C/C++, C#, HTML, Java, Perl, Python, XML und reinen Text mit, und Sie können für jede Sprache eigene hinzufügen.

## Bausteine und Clip-Sätze

Bausteine gehören zu einem **Schema** (einer Sprache): `cl` + Tab ergibt in einer `.py`-Datei eine Python-Klasse, während dasselbe Wort in einer `.c`-Datei etwas ganz anderes bedeuten kann. Innerhalb eines Schemata sind die Bausteine in **Clip-Sätze** gruppiert, zum Beispiel *C Standard* für die Grundlagen und ein eigener Satz für die Standardtexte Ihres Projekts. Der Bereich zeigt die Bausteine des Schemata des aktiven Dokuments; mit dem Feld oben sehen Sie sich ein anderes Schema an.

## Drei Wege, einen Baustein einzufügen

| Wie | Was passiert |
|---|---|
| Den **Shortcut** des Bausteins eingeben und Tab drücken | `main` + Tab wird durch eine vollständige `main`-Funktion ersetzt |
| **Bearbeiten > Textbaustein einfügen** (Strg+Alt+Leertaste) | Erweitert den Shortcut links vom Cursor; gibt es keinen, erscheint eine Liste aller Shortcuts zur Auswahl |
| Den Baustein im Bereich **Textbausteine** doppelklicken | Fügt ihn am Cursor ein oder anstelle der Auswahl |

## Felder: die Lücken füllen

Viele Bausteine haben **Felder**, Stellen, die Sie ausfüllen sollen. Nach dem Einfügen ist das erste Feld ausgewählt; überschreiben Sie es und drücken Sie Tab, um zum nächsten zu springen, oder Umschalt+Tab, um zurückzugehen. Tab nach dem letzten Feld setzt den Cursor dorthin, wo der Baustein enden soll; Esc beendet das Ausfüllen und lässt den Cursor, wo er ist. Kommt ein Feld mehrmals vor, füllt die Eingabe im ersten auch die anderen.

So ist der eingebaute Baustein *Include Guard* (Shortcut `once`) geschrieben:

```
#ifndef ${1:FILE_INCLUDED}
#define $1

$0

#endif // #ifndef $1
```

`${1:FILE_INCLUDED}` ist Feld 1 mit einem Vorschlagswert; `$1` ohne Wert ist ein leeres Feld. Spätere `$1` wiederholen, was Sie in Feld 1 eingeben: Einmal `MY_HEADER_H` getippt, steht es in allen drei Zeilen. `$0` ist die Stelle, an der der Cursor landet, und `\$` schreibt ein Dollarzeichen.

## Variablen

Bausteine können auch Angaben zum Dokument einsetzen, geschrieben wie `${PN_FileName}`:

| Variable | Ergibt |
|---|---|
| `${PN_FileName}`, `${PN_FilePath}`, `${PN_FileNameNoExt}` | den Dateinamen, den vollständigen Pfad, den Namen ohne Endung |
| `${PN_Date}`, `${PN_Time}` | das heutige Datum und die aktuelle Uhrzeit |
| `${PN_SelectedText}` | den Text, der vor dem Einfügen ausgewählt war |
| `${PN_CurrentWord}`, `${PN_CurrentLine}` | das Wort am Cursor, die Zeilennummer |
| `${PN_ProjectName}`, `${PN_ProjectPath}` | das aktive Projekt und seinen Ordner |

Die TextMate-Namen (`${TM_FILENAME}`, `${TM_SELECTED_TEXT}` ...) funktionieren auch, sodass Bausteine aus anderen Editoren oft keine Änderung brauchen.

`${PN_SelectedText}` ermöglicht Bausteine, die etwas umschließen. Wählen Sie ein paar Zeilen aus, doppelklicken Sie im Bereich einen Baustein wie diesen, und die Zeilen landen im `try`-Block:

```
try {
	${PN_SelectedText}
} catch (${1:...}) {
	$0
}
```

## Anleitung: Ihr eigener Dateikopf

1. Öffnen Sie eine Datei der gewünschten Sprache, etwa eine `.py`-Datei, und zeigen Sie den Bereich **Textbausteine** an (Alt+F7).
2. Klicken Sie im Bereich auf **Clip hinzufügen**. Geben Sie ihm den Shortcut `hdr` und den Hinweis *Dateikopf*.
3. Geben Sie als Text ein:
   ```
   # ${PN_FileName}
   # Created ${PN_Date} by ${1:your name}
   $0
   ```
4. Klicken Sie auf **OK**. Geben Sie in einer beliebigen Python-Datei `hdr` ein und drücken Sie Tab: Der Kopf erscheint mit Dateiname und Datum, und *your name* ist zum Überschreiben ausgewählt.

## Gut zu wissen

Um einen Baustein zu ändern, wählen Sie ihn aus und klicken auf **Clip bearbeiten**, oder Sie klicken ihn mit der rechten Maustaste an und wählen **Bearbeiten**. **Clip-Satz hinzufügen** legt eine neue Gruppe für das Schema an.

Ihre Änderungen werden sofort im Ordner `clips` Ihrer Einstellungen gespeichert. Wenn Sie einen eingebauten Baustein bearbeiten, wird eine eigene Kopie gespeichert; eingebaute Sätze lassen sich nicht entfernen, aber wenn Sie Ihre bearbeitete Kopie entfernen, kommt das Original zurück. Die Dateien verwenden PNs `.clips`-Format, sodass Clip-Sätze aus Programmer's Notepad in diesen Ordner kopiert werden können.
