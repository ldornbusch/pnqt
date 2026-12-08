<!-- order: 9 -->
# Working with an AI assistant

PN-Qt can let an AI assistant, such as Claude Code or another coding assistant, work with what you have open in the editor. The assistant can read your documents, including changes you have not saved yet, search them, and, if you allow it, edit them while you watch. This works through the **Model Context Protocol (MCP)**, a common way for assistants to talk to programs. PN-Qt has an MCP server built in; nothing needs to be installed.

The server is **Off** until you turn it on, and it only accepts connections from your own computer.

## How much the assistant may do

Choose in **Tools > Options > [MCP Server](../options/mcp.md)**:

| Access | The assistant can |
|---|---|
| **Off** | nothing; this is the default |
| **Read only** | read documents and the selection, search, compare files, look at projects, settings, commands and the **Output** pane |
| **Full control** | also open, edit, save and close documents, run menu commands and your tools, **Replace in Files**, change settings |

With **Full control**, **Ask before each change** is ticked unless you turn it off. Then every edit, save, command or setting change waits until you click **Allow**, **Allow Until Restart** or **Deny**.

Keep in mind what the levels mean. Any program on your computer can connect while the server is on; there is no password. **Read only** lets the assistant read any file you can read, not just the open ones. **Full control** is as much as a terminal: the assistant can save files anywhere, change settings and run your tools, so give it only to an assistant you would also let type into your shell.

Whatever the setting, each edit by the assistant is one step in the editor's **Undo**, and nothing is saved to disk until the assistant asks to save. The assistant can never change the MCP settings themselves. While the server runs, the status bar shows **MCP**, which lights up briefly whenever the assistant does something.

## Tutorial: connect Claude Code

1. Open **Tools > Options > MCP Server**, choose **Read only** (you can switch to **Full control** later) and click **OK**.
2. In a terminal, register PN-Qt with the assistant once:
   ```sh
   claude mcp add --transport http pnqt http://127.0.0.1:7591/mcp
   ```
3. Start the assistant and ask something like *"Which files do I have open in PN-Qt, and what does the function under my cursor do?"*

Assistants that start a program themselves instead of connecting to an address use `pnqt --mcp`. It connects to the running editor, and starts PN-Qt first if it isn't running:

```sh
claude mcp add pnqt -- pnqt --mcp
```

Other assistants usually take the same in a settings file, along these lines:

```json
{ "mcpServers": { "pnqt": { "command": "pnqt", "args": ["--mcp"] } } }
```

If port 7591 is taken on your computer, change **Port** on the same Options page and use the new number in the address.

## What you can ask for

- *"Explain the selected code."* The assistant reads exactly what you selected.
- *"Find every place that calls `saveSettings` and list them."* It uses **Find in Files**, including unsaved text in open windows.
- *"Rename `cfg` to `config` in this file."* With **Full control** the change appears in your window, and Ctrl+Z takes it back.
- *"Show me what you changed."* It opens a [Diff Result](compare-and-overlay.md) window with its edits.
- *"Run the Build tool and fix the first error."* It runs your user tools and reads the **Output** pane.
- *"Why does this script fail with `bad interpreter`?"* It looks at the bytes of the file, finds the Windows line endings or a byte order mark, shows them to you in the [Byte View](byte-view.md) and can fix them.
- *"Watch the server log while I try this and tell me what goes wrong."* It [follows the file](follow-mode.md) and reads only the lines that are new since it last looked.

Lines the assistant changes light up briefly and fade back, like changes from outside (**Options > General > Visual Help**), so you see at a glance where it edited.

## Show Me How

You can also ask the assistant how to do something in PN-Qt itself, for example *"How do I turn on word wrap for all new windows?"*. Instead of describing the menus, it can point at them: the real menu items and Options controls are highlighted with numbered steps, and the guide moves on as you follow them. With **Full control** it can even do the steps for you while you watch. The same guide is available without an assistant in **Help > Show Me How...** (Shift+F1); see [Show Me How](../dialogs/show-me-how.md).

## Good to know

The assistant can read this help, so it can look up how a command or option works before it answers.

Start with **Read only**. Give **Full control** when you want the assistant to edit, and leave **Ask before each change** on if you want to approve each step. To stop all access at once, set **Access** to **Off**; the server closes immediately.
