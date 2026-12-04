<!-- order: 8 -->
# Comparing files and the window overlay

"What did I change?", "Which of these two config files is the newer one?", "What did the AI assistant do to my file?" PN-Qt answers these in two ways:

| | What you see | Best for |
|---|---|---|
| **Diff Result window** | The two texts side by side, lines lined up, changes coloured | Reading changes in detail, copying changes from one side to the other, saving a patch |
| **Window overlay** | One document window laid transparently over another | A quick visual check of two open windows, without leaving them |

## Starting a comparison

All of these are in the **Tools** menu:

- **Compare Files...** (Ctrl+Alt+D) opens the [Compare Files](../dialogs/compare.md) dialog. For the left (old) and right (new) side, pick an open document or a file on disk; **Swap** exchanges them.
- **Compare with Saved Version** shows your unsaved edits against the file on disk.
- **Compare with Clipboard** compares the document with the text you copied, handy for a snippet from a web page or a mail.

You can also select two files in the Projects pane, or results from two files in [Find Results](../panes/find-results.md), and choose **Compare** from the right-click menu.

## The Diff Result window

The [Diff Result](../windows/diff-result.md) window shows the older text on the left and the newer on the right. Rows are lined up, with empty space where one side has lines the other lacks:

- **red**: lines only on the left (removed),
- **green**: lines only on the right (added),
- **yellow**: lines that changed, with the changed words marked more strongly.

The strip at the right edge shows where the changes are in the whole file; click it to jump there. The commands are in **Tools > Diff** and on the window's own toolbar:

| Command | What it does |
|---|---|
| **Next / Previous Difference** (F7, Shift+F7) | Jumps from change to change |
| **Copy Change to Left / Right** (Alt+Left, Alt+Right) | Takes over the change under the cursor |
| **Ignore Whitespace**, **Ignore Case** | Hide changes in spaces and tabs, or in upper/lower case |
| **Overlay View** | Lays the two sides on top of each other instead of side by side |
| **Save Changed Side** | Writes your edits back to the file |
| **Export Unified Diff...**, **Copy as Unified Diff** | A `.patch` file or text for mails, reviews and `git apply` |

You can edit both sides (except a saved version, which is only there for comparison), and the colours follow as you type.

### Tutorial: what did I change?

1. You edited `config.ini` for an hour and are no longer sure what you touched.
2. **Tools > Compare with Saved Version.** The file on disk is on the left, your text on the right.
3. Press **F7** to go through the changes one by one.
4. One change was a mistake: put the cursor in it and press **Alt+Right**. The saved text from the left replaces your change on the right.
5. **Save Changed Side** puts the result back into your document and saves it. The left side, the saved file, is read only here.

## The window overlay

The overlay puts one document window exactly on top of another, the top one see-through. Size, scrolling and zoom move together, and the lines are lined up so that the same line is always on the same row:

- **green** lines exist only in your window (the one on top),
- **red** lines exist only in the other,
- changed lines show both colours blending to yellow or orange.

### Tutorial: overlay two windows

1. Open both files, for example `settings-old.json` and `settings.json`, and click into the one you consider *yours*.
2. **Window > Overlay on** and choose the other window. It moves under yours and the **Overlay** toolbar appears.
3. Drag the **Transparency** slider (or press Ctrl+Alt+Up / Ctrl+Alt+Down) until you can read both.
4. Press **F7** and **Shift+F7** to go from difference to difference. **Swap Overlay Windows** puts the other window on top; **Diff colours** turns the colouring off.
5. **Stop Overlay** moves the windows apart again.

While the overlay is on, selections are hidden so they don't confuse the picture; they come back afterwards. You can keep typing in the top window, and the colours update.

## Good to know

- Every window can be made see-through on its own, without an overlay: click the window's icon at the top left and use the **Transparency** slider there. The same menu has **Overlay on**.
- An AI assistant connected through the [MCP server](ai-assistant.md) can open a Diff Result window to show you what it changed.
