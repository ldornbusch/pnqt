<!-- order: 4 -->
# Sessions: picking up where you left off

When you close PN-Qt, it remembers everything that is open: the windows and where they are, the panes, the projects, and every document with its cursor position, folds, bookmarks and zoom. On the next start it all comes back as you left it. This is the **session**.

Unsaved work is part of it. Quitting does not ask "Save changes?" for each file: a half-written note in *Untitled 3* or an edited file you have not saved yet comes back with its text, still marked as modified. You decide later whether to save it.

## What happens when

| Situation | What PN-Qt does |
|---|---|
| You quit | Stores the session, including unsaved text, and closes without questions |
| You start again | Brings back the windows and documents; files that changed on disk show their new content |
| PN-Qt or the computer crashes | The session is saved in the background every 30 seconds, so the next start restores the last saved state and says how many unsaved documents it recovered |
| You close a single modified window | Asks **Save** / **Don't Save** / **Cancel** as usual; only quitting skips the question |
| You want to throw unsaved changes away | **File > Exit and Discard Unsaved** asks once and quits; files come back as they are on disk |

## When a file changed while you were away

If you had unsaved edits in a file and someone else (a `git pull`, another editor) changed the file on disk before you came back, PN-Qt does not silently pick one. The tab gets a warning sign and a bar above the text offers three choices. **Compare** shows your text and the file on disk side by side in a [Diff Result](../windows/diff-result.md) window. **Keep Mine** keeps your text, and the next save overwrites the file on disk. **Load Disk Version** replaces your text with the file on disk; Undo (Ctrl+Z) brings your text back if you change your mind.

A file that no longer exists comes back as a greyed placeholder with **Locate...** (choose where it is now) and **Close**. If it had unsaved text, the text comes back and you can save it somewhere else. Files on a network drive that is not mounted yet load once the drive is back and you switch to the window.

## Named sessions

Besides the automatic session you can keep several named ones, for example one per project or task. They are in **File > Sessions**:

1. Open the files you need for a task, say the bug you are fixing, and arrange them.
2. Choose **File > Sessions > Save Session As...** and give it a name such as `bug-1234`.
3. Later, choose **File > Sessions > Open Session...** (or pick it from the recent sessions at the bottom of the menu). PN-Qt saves the current session first, then switches to the chosen one.
4. **Close Session** saves the session, closes all windows and goes on without one, so nothing you do afterwards changes the saved session.

## From the command line

```sh
pnqt --session bug-1234     # open a named session in its own window
pnqt --no-session notes.txt # nothing restored, nothing saved: a quick, clean start
pnqt --new-session          # start empty; this becomes the new session when you quit
```

Files you name on the command line open in addition to the session.

## Good to know

Everything can be changed in **Tools > Options > General > [Session](../options/session.md)**: turn restoring off, go back to being asked for each file when quitting, change the autosave interval, or let documents that are not found be left out. **Store undo history** on the same page keeps Undo working across a restart for documents with unsaved changes; it is off by default because it takes disk space.

Very large unsaved documents are only stored when you quit, not by the regular autosave. Changes made to files while PN-Qt is running are handled separately; see [File Changed](../dialogs/file-changed.md).
