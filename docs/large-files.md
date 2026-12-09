# Large files

Status: draft, started 9 Dec 2026. To be built after 0.1.0 (PN issues #105, #134). The sections marked *open* are still to be decided with the owner.

## Why
PN-Qt reads a whole file into memory, checks it, hands it to Scintilla and then walks over it again for the scroll bar. That is fine for source files and normal logs, but not for a movie dropped by accident or a log of several GB. It is slow, it costs several times the file size in memory, and some features have no meaning for such files (the minimap of a movie, syntax colors in 600 MB of log).

## Boundary (decided)
- PN-Qt stays a **text editor**. A huge file is shown so that you can look at it, search it and copy from it, not to make PN-Qt a log analyzer or a hex editor.
- **Files that are not text** are shown as bytes only. Overwriting bytes stays possible (as in the Byte View today); inserting or deleting bytes does not.
- **Huge text files** are read-only in the first version.
- **Nothing silently cut off:** the whole file is always reachable, never "the first 100 MB".

## What we know (measured 9 Dec 2026)
Release build, file in memory (`/dev/shm`, so no disk wait), empty config, X11. Times in ms from starting the program.

| Step | 640 MB random bytes | 640 MB log text |
|---|---|---|
| Read the file (`readAll`) | 319 | 305 |
| Check whether it is text, decode, line endings | 0 | 592 |
| Checksum (SHA-1, to notice changes on disk later) | 1,782 | 1,795 |
| Hand it to Scintilla (`addText`) | 1,878 | 1,922 |
| Scheme, first-line guess, undo history, info bar | 10 | 1 |
| **Window shown, first paint** | **~4,350** | **~4,940** |
| Scroll bar width scan (after the first paint, window frozen) | 2,719 | 1,188 |
| **Window usable** | **~7,800** | **~6,350** |
| Peak memory | 2.7 GB | 2.7 GB |

What this says:
- The file is walked over **five times**: read, text check, checksum, Scintilla, scroll bar scan. Only reading and Scintilla are really needed for the normal editor.
- The **checksum** alone costs as much as Scintilla's own work.
- The **scroll bar scan** freezes the window for 1 to 3 seconds *after* it appeared, which is worse than a slower start.
- Memory is about **4 times the file size** at the peak: the bytes read, Scintilla's text, Scintilla's style bytes and its line index.

## Already done before 0.1.0
- The crash on lines over 2,000 characters (it hit the movie) is fixed (`3e68053`).
- Files over 32 MB open without syntax highlighting; files over 1 GB are refused with a message.
- Files that are not text and files over 32 MB open without the minimap (`3f8e89e`).
- The scroll bar scan is 3 to 5 times faster with the same result: line ends found with `memchr`, characters counted eight bytes at a time. On 640 MB: log 1,188 → 353 ms, random bytes 2,719 → 575 ms. A test compares it with the old byte-by-byte count on thousands of random texts.
- Ideas from PN 2.4's `CTextView::OpenFile`, measured: loading without undo collection (PN did the same; Scintilla kept a second copy of the whole file in its undo history), `f519086`. Reserving Scintilla's memory up front (`SCI_ALLOCATE`, as PN did) gained nothing measurable; reading in 1 MB blocks saves memory, not time.
- An outside change with another size no longer reads the file for its checksum (`c5f62fe`).
- The checksum of files from 4 MB on is computed in a background thread while Scintilla takes the text; it is waited for only when needed (an outside change with the same size, saving the session).
- No lexing of the whole document when a scheme is set (PN did that; PN-Qt copied it): Scintilla lexes what is shown and the rest while idle (`SCI_SETIDLESTYLING`). A 30 MB C++ file: window shown after 0.4 s instead of 2.8 s; the same saving on every theme switch.
- Result for 640 MB of random bytes: window shown after 2.0 s (was 4.3 s), usable after about 2.6 s (was 7 s), peak memory 2.07 GB (was 2.7 GB).

## Part 1: cheaper loading for the normal editor (*open*, to discuss with the timings)
Candidates, each to be measured again:
- **Scroll bar scan** (made faster before 0.1.0, see above). Next: after an edit, look only at the changed lines, unless the widest line itself was changed or deleted; today every deleted line or Enter in a large file starts a full scan 300 ms later. A background thread for the first scan after loading only if a freeze is still noticeable after that (decided 9 Dec: no thread for now). Leaving the scan out and relying on Scintilla's own width tracking was rejected: the horizontal scroll bar would be too short until the longest line has been seen.
- **Text check and decode**: one pass instead of the UTF-8 check and the line-ending check separately.
- **Read straight into Scintilla** where the file is valid UTF-8, without the extra copy.

## Part 2: files that are not text: bytes only (decided in principle)
- A file that is not text opens **only in the Byte View**, with no Scintilla document and no text view behind it.
- The bytes are **read from the file on demand**: what is on screen plus about a page above and below. The scroll bar comes from the file size. Nothing else is in memory, so any size opens at once.
- **Overwritten bytes** are kept in a small list (offset → new bytes) until Save; Save writes only those bytes into the file. Undo works on that list.
- Character info, Go To (offset), Find of byte sequences and text work on the file in chunks, in the background with a progress bar.
- Small non-text files could stay as they are today, or use the same path for one way of working everywhere (*open*).

## Part 3: huge text files: a window onto the file (proposal)
- Above a size limit (proposal: around 256 MB, an option), a text file opens **read-only in large-file mode**.
- Scintilla holds only a **slice** of the file (proposal: 8 to 16 MB) around what is on screen. Scrolling near the edge of the slice loads the next one. Scrolling, selection, copy, the keyboard and the look stay as in any other window; highlighting can stay on, because the slice is small.
- The **scroll bar** and the **line numbers** belong to the whole file. A background pass counts the lines (a few hundred MB per second); until it is finished, the scroll bar goes by bytes and line numbers are shown once known.
- **Find** searches the whole file in chunks in the background and lists the hits in Find Results; jumping to a hit loads its slice.
- **Go To line** works once the line count has reached that line.
- **Follow Mode** (logs that grow) and large-file mode should work together: a growing huge log is the common case.
- The 1 GB limit goes away.

## Reading the file: memory map or reads (*open*)
A memory map (`QFile::map`) looks simplest, but has two problems:
- **Linux**: if another program shortens the file while it is mapped (log rotation, truncation), touching the lost part kills the program with SIGBUS.
- **Windows**: a mapped file cannot be deleted or truncated by other programs, so it would block log rotation.

Reading the needed pieces with normal file reads (seek + read, with a small cache of recent pieces) costs about the same for what is on screen, has neither problem, and notices a shorter file as a short read. **Proposal: reads with a cache, not a memory map.**

## Other places that touch the whole document (to check)
Session restore (unsaved buffers), autosave, MCP `read_document` and the editing tools, Replace in Files, compare, Navigate Backward/Forward, bookmarks, the Tags pane, autocomplete. Each needs a clear rule for large-file mode (refuse with a message, or work on ranges).

## Open questions
1. The size limits: when large-file mode starts, and whether small non-text files stay as today.
2. Editing in large-file mode: never, or later for the slice only.
3. What happens when the file changes on disk while it is open in large-file mode (grows: Follow; shrinks or is replaced: reload with a message).
4. MCP: which tools work on huge files, and with which limits.
