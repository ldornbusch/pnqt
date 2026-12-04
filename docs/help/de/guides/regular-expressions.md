<!-- order: 3 -->
# Reguläre Ausdrücke

Ein **regulärer Ausdruck** ist ein Suchmuster. Statt eines festen Worts beschreibt er eine Art von Text: „eine Zahl“, „ein Wort am Zeilenanfang“, „alles zwischen Anführungszeichen“. Kreuzen Sie im [Suchen-Dialog](../dialogs/find.md) **Regulärer Ausdruck** an, um einen zu verwenden. Dieselben Muster funktionieren in **Suchen**, **Ersetzen**, **In Dateien suchen** und **In Dateien ersetzen**.

PN-Qt verwendet die Perl-Syntax (PCRE), die auch die meisten Programmiersprachen und Werkzeuge verstehen. Ein Muster, das Sie von anderswo kennen, funktioniert hier daher meist unverändert.

## Die Grundlagen

| Muster | Findet | Beispiel |
|---|---|---|
| `.` | ein beliebiges Zeichen | `c.t` findet `cat`, `cut`, `c7t` |
| `*` `+` `?` | das Element davor null- oder mehrmals, ein- oder mehrmals, höchstens einmal | `colou?r` findet `color` und `colour` |
| `{2,4}` | das Element davor 2- bis 4-mal | `\d{4}` findet eine vierstellige Jahreszahl |
| `[abc]` `[^abc]` | ein Zeichen aus der Menge oder eines, das nicht darin ist | `[A-F0-9]+` findet Hexziffern |
| `^` `$` | Anfang und Ende einer Zeile | `^#include` |
| `\d` `\w` `\s` | eine Ziffer, ein Wortzeichen (Buchstabe, Ziffer, `_`), ein Leerzeichen oder Tab | `\w+@\w+` |
| `\b` | die Grenze eines Worts | `\bint\b` findet `int`, aber nicht `print` |
| `\<` `\>` | Anfang und Ende eines Worts (wie in PN) | `\<get` findet `getName`, aber nicht `forget` |
| `a\|b` | das eine oder das andere | `FIXME\|HACK` |
| `(...)` | eine Gruppe, um sie zu wiederholen oder in der Ersetzung wiederzuverwenden | `(ab)+` |
| `\.` `\(` `\\` | das Zeichen selbst, bei Zeichen mit besonderer Bedeutung | `\.txt$` |

Wiederholungen nehmen so viel wie möglich. Hängen Sie `?` an, um so wenig wie möglich zu nehmen: In `<b>bold</b>` findet `<.+>` die ganze Zeile, `<.+?>` nur `<b>`.

**Groß-/Kleinschreibung beachten**, **Nur ganze Wörter** und die Suchrichtung gelten auch für Muster. Ein Zeilenumbruch wird mit `\n` gefunden; damit es in jeder Datei klappt, schreiben Sie `\r?\n`.

## Gefundenes in der Ersetzung verwenden

Jede Gruppe `( )` im Muster wird von links nummeriert. In **Ersetzen durch** setzen Sie sie mit `$1` oder `\1`, `$2` oder `\2` usw. wieder ein; `$0` (oder `$&`) ist der ganze Treffer.

| Ersetzen durch | Ergibt |
|---|---|
| `$1`, `\1` ... `$9` | den Text der Gruppe 1 bis 9 |
| `${name}` | eine benannte Gruppe, im Muster als `(?<name>...)` geschrieben |
| `\n` `\t` | einen Zeilenumbruch, einen Tab |
| `\x41`, `\x{20AC}` | ein Zeichen über seinen Hexcode (hier `A` und `€`) |
| `\U...\E`, `\L...\E` | alles dazwischen in Groß- bzw. Kleinbuchstaben |
| `\u`, `\l` | das nächste Zeichen groß bzw. klein |
| `$$` | ein Dollarzeichen |

## Anleitung: Namen vertauschen

Sie haben eine Liste `Smith, Anna` und möchten `Anna Smith`.

1. Öffnen Sie **Suchen > Ersetzen** (Strg+H) und kreuzen Sie **Regulärer Ausdruck** an.
2. Geben Sie in **Suchen nach** `^(\w+), (\w+)$` ein. Gruppe 1 ist der Nachname, Gruppe 2 der Vorname.
3. Geben Sie in **Ersetzen durch** `$2 $1` ein.
4. Klicken Sie auf **Alle ersetzen**. Die ganze Ersetzung ist ein Rückgängig-Schritt, Strg+Z holt die Liste also zurück.

## Weitere Beispiele

| Aufgabe | Suchen nach | Ersetzen durch |
|---|---|---|
| Leerzeichen am Zeilenende entfernen | `[ \t]+$` | (leer) |
| Leere Zeilen löschen | `^\s*\r?\n` | (leer) |
| `get_name` zu `getName` | `_(\w)` | `\u$1` |
| Konstanten in Großbuchstaben | `const (\w+)` | `const \U$1\E` |
| Datum `2026-12-04` zu `04.12.2026` | `(\d{4})-(\d\d)-(\d\d)` | `$3.$2.$1` |
| Einen Aufruf finden, aber nicht seine Definition | `(?<!def )\bsave\(` | |

## Die ▸-Schaltflächen

Neben **Suchen nach** und **Ersetzen durch** gibt es eine kleine **▸**-Schaltfläche. Sie öffnet eine Liste der gängigen Bausteine (beliebiges Zeichen, Zeilenanfang, Ziffer, Gruppe, markierter Ausdruck 1 bis 9 ...) und fügt den gewählten am Cursor ein. Dabei kreuzt sie auch **Regulärer Ausdruck** an, sodass Sie sich die Syntax nicht merken müssen.

## Backslash-Ausdrücke ohne Muster

Wenn Sie in einer sonst normalen Suche nur einen Tab oder Zeilenumbruch brauchen, kreuzen Sie stattdessen **Backslash-Ausdrücke erlauben** an: Dann funktionieren `\t`, `\n`, `\r`, `\\` und `\x41` (ein Zeichen über seinen Hexcode) in **Suchen** und **Ersetzen**, alles andere wird wörtlich gesucht. Dieses Kästchen ist ausgegraut, solange **Regulärer Ausdruck** angekreuzt ist, denn Muster verstehen diese Ausdrücke ohnehin.

## Gut zu wissen

Enthält das Muster einen Fehler, etwa eine fehlende `)`, sagt der **Suchen**-Dialog, was falsch ist und wo, und nichts wird geändert.

Zeichen mit besonderer Bedeutung (`. * + ? ( ) [ ] { } ^ $ | \`) brauchen einen Backslash davor, wenn Sie das Zeichen selbst meinen: Suchen Sie `1+1` als `1\+1`.

Klicken Sie vor einem großen **In Dateien ersetzen** zuerst auf **Suchen** und sehen Sie sich die Ergebnisse an; siehe [Suchergebnisse](../panes/find-results.md).
