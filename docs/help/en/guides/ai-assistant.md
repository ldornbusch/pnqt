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

With **Full control**, **Ask before each change** is ticked unless you turn it off. Then every edit, save, command or setting change waits until you answer a question that shows what the assistant wants to do: **Allow**, **Deny**, or allow that one kind of change until you restart PN-Qt. **Deny** is what the Enter key does, so a question that pops up while you type is not allowed by accident.

Keep in mind what the levels mean. While the server is on, every program you run on this computer can connect, not only the assistant you have in mind. They need a token that PN-Qt keeps in a file only you can read, so other users of the computer cannot. **Read only** lets the assistant read any file you can read, not just the open ones. **Full control** is as much as a terminal: the assistant can save files anywhere, change settings and run your tools, so give it only to an assistant you would also let type into your shell.

Whatever the setting, each edit by the assistant is one step in the editor's **Undo**, and nothing is saved to disk until the assistant asks to save. The assistant can never change the MCP settings themselves. While the server runs, the status bar shows **MCP**, which lights up briefly whenever the assistant does something.

## Tutorial: connect Claude Code

1. Open **Tools > Options > MCP Server**, choose **Read only** (you can switch to **Full control** later) and click **OK**.
2. In a terminal, register PN-Qt with the assistant once:
   ```sh
   claude mcp add pnqt -- pnqt --mcp
   ```
3. Start the assistant and ask something like *"Which files do I have open in PN-Qt, and what does the function under my cursor do?"*

`pnqt --mcp` is a small helper the assistant starts. It connects to the running editor, starts PN-Qt first if it isn't running, and takes care of the token. Other assistants usually take the same in a settings file, along these lines:

```json
{ "mcpServers": { "pnqt": { "command": "pnqt", "args": ["--mcp"] } } }
```

An assistant that connects to an address instead uses `http://127.0.0.1:7591/mcp` and must send the token with every request. The token is the content of the file `mcp-token` in the settings folder (`~/.config/pnqt` on Linux, `%LOCALAPPDATA%\pnqt` on Windows):

```sh
claude mcp add --transport http pnqt http://127.0.0.1:7591/mcp \
  --header "Authorization: Bearer $(cat ~/.config/pnqt/mcp-token)"
```

If port 7591 is taken on your computer, change **Port** on the same Options page; `pnqt --mcp` then needs `--mcp-port` with the new number, and an address the new number in it.

## What you can ask for

- *"Explain the selected code."* The assistant reads exactly what you selected.
- *"Find every place that calls `saveSettings` and list them."* It uses **Find in Files**, including unsaved text in open windows.
- *"Rename `cfg` to `config` in this file."* With **Full control** the change appears in your window, and Ctrl+Z takes it back.
- *"Show me what you changed."* It opens a [Diff Result](compare-and-overlay.md) window with its edits.
- *"Run the Build tool and fix the first error."* It runs your user tools and reads the **Output** pane.
- *"Why does this script fail with `bad interpreter`?"* It looks at the bytes of the file, finds the Windows line endings or a byte order mark, and, with **Full control**, shows them to you in the [Byte View](byte-view.md) and fixes them.
- *"Watch the server log while I try this and tell me what goes wrong."* It [follows the file](follow-mode.md) and reads only the lines that are new since it last looked.

Lines the assistant changes light up briefly and fade back, like changes from outside (**Options > General > Visual Help**), so you see at a glance where it edited.

## Show Me How

You can also ask the assistant how to do something in PN-Qt itself, for example *"How do I turn on word wrap for all new windows?"*. Instead of describing the menus, it can point at them: the real menu items and Options controls are highlighted with numbered steps, and the guide moves on as you follow them. With **Full control** it can even do the steps for you while you watch. A guide the assistant started says so above its text (*Shown by the AI assistant*), and it cannot point at the **MCP Server** options, which decide what it may do. The same guide is available without an assistant in **Help > Show Me How...** (Shift+F1); see [Show Me How](../dialogs/show-me-how.md).

## Good to know

The assistant can read this help, so it can look up how a command or option works before it answers.

Everything an assistant asks of PN-Qt is written down in the file `mcp.log` in the settings folder: the time, the tool, what it asked for (file names and search patterns, never the text of a document) and whether it was allowed. Look there to see afterwards what was read or changed.

Start with **Read only**. Give **Full control** when you want the assistant to edit, and leave **Ask before each change** on if you want to approve each step. To stop all access at once, set **Access** to **Off**; the server closes immediately.
