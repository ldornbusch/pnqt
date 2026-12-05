# Encoding View (hex view of the text)

## Why
Many encoding problems (BOMs, CRLF vs LF, UTF-8 read as Windows-1252, non-breaking spaces, zero-width characters, invalid bytes) are invisible in a normal editor, because UTF-8 text hides the bytes behind the characters. PN-Qt lets you look underneath the text you are already editing.

## Boundary (decided)
- This is **not a separate hex editor**. It is a view onto the bytes of the document that is open, linked to the text view. It passes the "one tool" test: it is still about the text in front of you.
- **Read and overwrite only.** No insert or delete of bytes: the file length and all offsets never change from the hex view.
- Out of scope: multi-GB binary editing, a data inspector for integers/floats, structure templates (Kaitai), byte insert/delete.

## The view
- Traditional layout: offset · hex bytes · characters. 16 bytes per row (8/32 selectable).
- Opened per window: View → Byte View, as a split below/beside the text or as a toggle.
- **Linked**: caret and selection are synced in both directions. Clicking `é` in the text selects `C3 A9`; selecting bytes selects the characters they belong to.
- Multi-byte characters are visually grouped; invalid bytes, BOM, CR/LF, NBSP, zero-width and other invisible characters get distinct colours (from the theme, night mode included).
- Files that can't be decoded as text (NUL bytes, mostly invalid) still open here, read-only by default.

## Character info
At the caret, in the status bar or a small pane: code point and name (`U+00E9 LATIN SMALL LETTER E WITH ACUTE`), bytes in the file's encoding, and warnings (non-breaking space, look-alike quote, zero-width, invalid UTF-8, BOM).

Option in the text view: subtly mark suspicious characters (look-alikes, invisibles, invalid bytes), or all non-ASCII.

## Overwrite editing
- Type hex digits in the hex column, or characters in the character column. Overwrite mode only; status bar shows **OVR**.
- **One buffer, one undo**: an overwrite is a normal edit of the same document, visible in the text view immediately, undone with Ctrl+Z.
- **Visible consequences**: if an overwrite creates invalid UTF-8, the text view shows the invalid bytes marked; nothing is silently fixed.
- Typing a character in the character column overwrites exactly as many bytes as it needs; if that splits or merges multi-byte characters, a short warning appears.

## Targeted actions (through the text editor, normal undo)
For fixes that change the length:
- Remove / add BOM
- Replace non-breaking spaces, zero-width characters and look-alikes with plain ASCII
- Normalize line endings
- Repair invalid bytes (replace, remove)
- **Reinterpret as…** another encoding (view the same bytes differently) and **Convert to…** (re-encode properly)

## MCP
`read_bytes(window, offset, length)`, `char_info(window, position)`, and the targeted actions as tools, so an AI can explain and fix encoding problems and point at the exact bytes with the guidance overlay.
