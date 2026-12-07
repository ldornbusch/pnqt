<!-- order: 7 -->
# Schemata, Designs und Nachtmodus

Zwei Dinge bestimmen, wie Ihr Code aussieht:

| | Was es bestimmt | Beispiel |
|---|---|---|
| **Schema** | Welche Sprache eine Datei ist und damit, was als Schlüsselwort, Kommentar oder Zeichenkette gilt | Das Schema *Python* weiß, dass `#` einen Kommentar beginnt |
| **Design** | Welche Farben und Schriften diese Dinge bekommen | Im Design *Light* sind Kommentare grün, in *Night* ein sanfteres Grün |

Ein Schema wählt selbst keine Farben. Es gibt jedem Textstück eine **Rolle**, etwa *comment*, *keyword*, *string* oder *number*, und das Design gibt jeder Rolle ihre Farbe. Deshalb sehen alle Sprachen einheitlich aus, und deshalb färbt der Nachtmodus alle Sprachen auf einmal um.

PN-Qt wählt das Schema anhand des Dateinamens; die Statusleiste zeigt es an. Um für ein Dokument ein anderes zu verwenden, wählen Sie es unter **Ansicht > Schema ändern**.

## Nachtmodus

PN-Qt hat ein helles und ein Nacht-Design (dunkel) und schaltet das ganze Fenster um, Menüs und Bereiche eingeschlossen. Unter **Ansicht > Nachtmodus** wählen Sie **System folgen**, um hell oder dunkel wie Ihr Desktop zu sein (die Voreinstellung), oder **Hell** bzw. **Nacht**, um immer dieses zu verwenden. **Nachtmodus umschalten** (Strg+Alt+N) wechselt zwischen beiden.

## Farben ändern

Öffnen Sie **Extras > Optionen > Schriftarten und Farben > [Stile](../options/styles.edit.md)**. Die Liste enthält die Rollen; zu jeder zeigt die Seite die helle und die Nacht-Fassung nebeneinander: Textfarbe, Hintergrund, fett, kursiv, Schrift. Ein halb angekreuztes Kästchen oder das Wort *geerbt* bedeutet, dass die Rolle diese Einstellung von einer allgemeineren Rolle übernimmt; `comment.doc` sieht also wie `comment` aus, bis Sie es ändern.

Die kleinen Pfeile zwischen den beiden Spalten kopieren eine Farbe von einer Seite auf die andere. PN-Qt passt sie dabei an, damit sie auf dem anderen Hintergrund lesbar bleibt; Umschalt+Klick kopiert sie genau.

Ihre Änderungen werden als eigene Kopie des Designs gespeichert. **Stil zurücksetzen** und **Design zurücksetzen** stellen das Original wieder her. **Speichern unter...** behält Ihre Farben als neues Design, das Sie dann auf der Seite [Schriftarten und Farben](../options/styles.md) wählen können.

## Eigene Farben einer Sprache

Manchmal soll eine Sprache vom Rest abweichen, etwa Markdown-Überschriften in Blau nur in Markdown. Öffnen Sie **Schriftarten und Farben > [Erweitert](../options/styles.advanced.md)**, wählen Sie das Schema und den Stil, kreuzen Sie **Eigene Farben für diese Sprache** an und legen Sie die hellen und die Nachtfarben fest. Auf derselben Seite können Sie ändern, welche Rolle ein Stil verwendet, die Schlüsselwortlisten des Schemata bearbeiten und Tabs oder Leerzeichen nur für diese Sprache einstellen.

## Ihr eigenes Schema

Schemata sind kleine Textdateien im TOML-Format. Legen Sie ein neues in den Ordner `schemes` Ihrer Einstellungen (unter Linux `~/.config/pnqt/schemes`). PN-Qt bemerkt neue und geänderte Dateien während der Laufzeit; eine Datei mit demselben Namen wie ein eingebautes Schema ersetzt dieses.

Dieses hier hebt `.env`-Dateien mit dem Lexer hervor, der auch INI-Dateien bearbeitet:

```toml
[scheme]
name = "dotenv"
title = "Environment file"
lexer = "props"
extensions = ["env"]
filenames = [".env"]

[comments]
line = "#"

[styles]
1 = "comment"
3 = "operator"
5 = "variable"
```

`lexer` nennt die eingebaute Hervorhebung, die verwendet wird (`cpp`, `python`, `props`, `xml` und viele mehr); `[styles]` legt fest, welche Rolle jeder Stil des Lexers bekommt. Stile, die Sie weglassen, bekommen von selbst eine passende Rolle. Die eingebauten Schemata sind gute Vorlagen; am einfachsten kopieren Sie das, das Ihrer Sprache am nächsten kommt.

## Schemata aus Programmer's Notepad

Alte PN-`.scheme`-Dateien lassen sich auf der Kommandozeile umwandeln:

```sh
pnqt --import-scheme mylang.scheme
```

Die neue `.toml`-Datei landet in Ihrem Ordner `schemes` und behält PNs Farben als eigene Farben der Sprache (für den Nachtmodus angepasst). Mit `--output-dir DIR` schreiben Sie sie woandershin, mit `--force` überschreiben Sie eine vorhandene Datei.

## Ligaturen

Manche Programmierschriften wie Fira Code, JetBrains Mono oder Cascadia Code zeichnen Zeichenpaare wie `->`, `!=` oder `>=` als eine verbundene Form. PN-Qt zeigt diese Ligaturen immer dann, wenn die Editorschrift sie enthält; der Text in der Datei bleibt derselbe.

Eine Option zum Ein- oder Ausschalten der Ligaturen gibt es nicht. Wenn Sie keine möchten, wählen Sie oben auf der Seite **Stile** eine Schrift ohne Ligaturen; viele dieser Schriften gibt es in einer solchen Variante, zum Beispiel JetBrains Mono NL oder Cascadia Mono.

## Gut zu wissen

Schriftart und -größe des Editors gehören zum Design; Sie ändern sie oben auf der Seite **Stile**. **Ansicht > Vergrößern** und **Verkleinern** ändern nur das aktuelle Fenster, und **Ansicht > Syntaxhervorhebung** schaltet die Farben für das aktuelle Dokument ab.

Der Hintergrund hinter den Dokumentfenstern kann ein Farbverlauf oder ein Bild sein: **Schriftarten und Farben > [Fensterhintergrund](../options/styles.background.md)**.
