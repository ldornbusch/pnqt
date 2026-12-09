# MCP server

PN-Qt has a built-in [Model Context Protocol](https://modelcontextprotocol.io) server, so an AI assistant can work with what is open in the editor.

It is **off by default**. Turn it on in *Tools → Options → MCP Server*:

| Access | What the assistant can do |
|---|---|
| Off | Nothing; no port is opened. |
| Read only | Read documents (with unsaved changes), selections, search documents and files, diff, list commands, tools, projects, settings, languages, symbols, read the Output pane. |
| Full control | Also: open, create, edit, save and close documents, apply patches, run commands and user tools, Replace in Files, change settings, open Options or the Diff window, add files to projects. |

With full control, **Ask before each change** (on unless you turn it off) makes every write wait for your answer. The question shows the tool and its arguments; *Deny* is the default button, *Allow* runs this one call, and *Allow "…" Until Restart* stops asking for that one tool until PN-Qt restarts or the access level changes. Each edit is one undo step in the editor, and edits are not saved until the assistant calls `save_document`. The assistant cannot change the MCP settings.

### What the access levels mean for your files

- **Every program you run on this computer can use the server** while it is on, with the access you chose. Programs of other users cannot: a client must know the token in the file `mcp-token` in your settings folder, which only you can read.
- **Every tool call is logged** in `mcp.log` in the settings folder (readable by you only): time, tool, arguments and outcome. Short argument values are written as they are (paths, patterns, names); long or multi-line ones, which is where document text travels, only as their length. The file is kept under 1 MB; the part before that is `mcp.log.1`.
- **Read only** is not limited to open documents: `find_in_files`, `diff` and `get_new_lines` read any file that you can read.
- **Full control is as much as a terminal.** The assistant can save a document under any path, change settings (among them which program runs as ctags) and run your tools and scripts. Use it with an assistant you would also let type into your shell, and keep **Ask before each change** on if you want to see each step first.

While the server runs, an **MCP** label sits in the status bar. Its tooltip shows the address, and it lights up briefly on every tool call.

## Connecting a client

The server listens on `http://127.0.0.1:7591/mcp` (the port is an option) and accepts connections from this computer only. Requests must name `127.0.0.1`, `localhost` or `[::1]` as their `Host` (and as their `Origin`, if a browser sends one) and must be `application/json`; everything else is refused, so a web page cannot reach the server.

- **Clients that start a program (stdio)**, the simple way: run `pnqt --mcp`, for example
  `claude mcp add pnqt -- pnqt --mcp`.
  The bridge forwards stdio to the running editor's HTTP endpoint and handles the token. If nothing answers, it starts PN-Qt first. `--mcp-port N` overrides the port.
- **HTTP clients** send the token as a header, for example Claude Code:
  `claude mcp add --transport http pnqt http://127.0.0.1:7591/mcp --header "Authorization: Bearer $(cat ~/.config/pnqt/mcp-token)"`

### The token

The first time the server is turned on, PN-Qt writes 64 random hex digits to `mcp-token` in the settings folder (`~/.config/pnqt`, `%LOCALAPPDATA%\pnqt`), readable by you only. It stays the same until you delete the file. A request without it gets `401`.

- `Authorization: Bearer <token>` is what ordinary HTTP clients send.
- `pnqt --mcp` does not send the token. It sends `Authorization: PNQt <nonce> <HMAC-SHA256(token, nonce + "\n" + body)>`, and the server answers with `X-PNQt-Proof: <HMAC-SHA256(token, "reply\n" + nonce)>`. So a program that took the port before PN-Qt did learns nothing and is not believed: the bridge passes on nothing from a server that cannot prove it knows the token.

A plain HTTP client cannot tell who answers on the port. On a computer you share with people you do not trust, use `pnqt --mcp`.

Tool calls are checked against the tool's input schema before anything runs: a call with an argument the tool does not declare, without a required one, or with a value of another type than declared (a string where an integer is expected, also inside arrays and objects) is refused, and the message names the argument. `null` counts as not given.

## Tools (read only)

| Tool | Purpose |
|---|---|
| `get_editor_info` | Version, access level, active document, night/focus mode, config folder |
| `get_session` | The current session's name, saved and recent sessions, the open windows (kind, title, path, modified, state, active; `pending` = text not loaded yet). No text |
| `list_documents` | Open windows: id, title, path, language, modified, read-only, size, encoding, line endings, window position and size |
| `read_document` | Text as edited, optionally a line range, optionally with line numbers |
| `get_selection` | Caret, selections (text, 1-based line/column), visible lines |
| `search_document` | Text or PCRE regex in a document |
| `find_in_files` | Like Search → Find in Files; open documents are searched as edited. One search runs at a time (a second one is refused until the first has answered), and a search whose client disconnects is stopped |
| `diff` | Unified diff of two documents or files, optionally ignoring whitespace or case |
| `list_commands` | Command ids, texts, shortcuts, enabled state and the reason when disabled |
| `read_output` | Output pane text |
| `list_projects` | Project group tree, including magic folders |
| `list_settings`, `get_setting` | Options by id, with values, defaults and choices |
| `list_languages` | Schemes and their extensions |
| `list_symbols` | ctags symbols of a document |
| `list_tools` | User tools of the Tools menu for the active document |
| `get_new_lines` | Read a file from a byte offset on, in whole lines (e.g. a growing log); pass the returned `offset` next time to get only what came since. `truncated` = the file got shorter and was read from its start |
| `read_bytes` | The bytes of a document as stored in its file (encoding, byte order mark, unsaved edits included) as hex, with the characters they make up and their kind (`bom`, `invalid`, `noBreakSpace`, `invisible`, `lineEnd`, ...) |
| `char_info` | One character by line/column or file offset: code point, Unicode name, bytes, offset, kind, the ASCII it looks like, warning |
| `find_suspicious_characters` | Invalid bytes, unusual and non-breaking spaces, zero-width and direction characters, control characters and look-alikes of a document, with positions; or every non-ASCII character |
| `highlight_changes` | Light up line ranges that fade back (the change highlight), optionally for `duration` seconds |

## Help

The built-in help (`docs/help`, in the language of *Options → Interface → Language*), also in read-only mode.

| Tool | Purpose |
|---|---|
| `help_search` | Find words in every help page; returns pages and entries with a snippet |
| `help_page` | A page as Markdown, by path (`menus/edit`) or by the id of a command, option or control; without arguments the list of pages |
| `help_for_ui` | The entry for one command, option, control, dialog or pane id |

## Show me how

| Tool | Purpose |
|---|---|
| `list_ui_elements` | What can be pointed at: `command:<id>` (with its menu path), `setting:<id>` (with its Options page), `pane:<name>`; also `menu:View/Windows` and `widget:<objectName>` |
| `highlight_ui` | Highlight one target with a numbered callout. A command in a submenu becomes the steps to reach it; a setting becomes *Tools → Options* and then its control |
| `show_steps` | A walk-through of several targets with your own texts. The guide moves on when the user does each step (or clicks *Next*) |
| `clear_guidance` | Remove the highlight |

With `perform: true` (needs full control), the editor runs the steps itself while the user watches: it opens the menus, runs the command, or opens Options at the setting. These tools draw only inside PN-Qt's own windows. The callout of a guide that a client started carries the line *Shown by the AI assistant*, so the user can tell your words from PN-Qt's own, and the options of *Tools → Options → MCP Server* cannot be a target (as `setting:`, `option:` or `widget:`): they decide what a client may do, and pointing the user at them is not for the client. The same guide is available without an assistant: *Help → Show Me How…* (Shift+F1).

## Tools (full control)

| Tool | Purpose |
|---|---|
| `open_file`, `new_document`, `activate_document` | Open (at a line, with a language, write-protected), create, bring to front |
| `set_window_geometry` | Move or resize a document window (pixels or "30%" of the window area), maximize or minimize it; without sizes it only reports the geometry. For a whole layout use `run_command` with `window.arrangeNaturally` |
| `save_session`, `open_session` | Save the current state as a named session (and continue in it); save the current session, close everything and open another |
| `save_document`, `close_document` | Save (or save as); closing a modified document needs `discardChanges` |
| `replace_text` | Find and replace in a document (plain or regex with groups); the match must be unique unless `all` is set |
| `replace_lines`, `insert_text`, `set_text` | Line-based and position-based edits |
| `apply_patch` | Apply a unified diff to a document; hunks are found near their stated line numbers, so small offsets do not matter; all or nothing |
| `select`, `undo` | Show a place to the user; undo the last change |
| `show_bytes` | Open *View → Byte View* and select bytes there (and their characters in the text), to point the user at them. Full control because it brings a window to the front and selects in it: what the user types next would go there |
| `fix_characters` | *Tools → Fix Characters* on a whole document: `spaces`, `invisible`, `lookAlikes`, `invalidReplace`, `invalidRemove`, `invalidAnsi`, `lineEndings`; one undo step |
| `reinterpret_encoding` | *File → Encoding → Reinterpret As*: the same bytes read as `utf8`, `utf16le`, `utf16be` or `ansi` (fixes mojibake) |
| `follow_file` | Follow a file like `tail -f` (*View → Follow File*), or stop with `on: false` |
| `run_command` | Any menu command by id (a disabled one says why) |
| `run_tool` | Run a user tool and return its exit code and output. If it has not ended after `timeout` seconds (default 60) the reply has `running: true` and the output so far; the tool keeps running, `read_output` shows the rest and `run_command` with `tools.stopTools` ends it |
| `replace_in_files` | Preview, then apply with `apply: true`; *Search → Undo Replace in Files* restores everything |
| `set_setting`, `open_options` | Change an option (`null` resets it), open *Tools → Options* at an option |
| `show_diff` | Open the Diff Result window for two files |
| `add_to_project`, `remove_from_project` | Change project files (into folders such as `src/ui`); the project is saved |

Every edit lights up the changed lines briefly (when *Options → General → Visual Help → Highlight lines changed from outside* is on); `set_text` changes only the lines that differ.

Documents are addressed by the `id` from `list_documents`, a file path or a title; the default is the active document. Lines and columns are 1-based, and columns count characters.
