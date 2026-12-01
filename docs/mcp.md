# MCP server

PN-Qt has a built-in [Model Context Protocol](https://modelcontextprotocol.io) server, so an AI assistant can work with what is open in the editor.

It is **off by default**. Turn it on in *Tools → Options → MCP Server*:

| Access | What the assistant can do |
|---|---|
| Off | Nothing; no port is opened. |
| Read only | Read documents (with unsaved changes), selections, search documents and files, diff, list commands, projects, settings, languages, symbols, read the Output pane. |

While the server runs, an **MCP** label sits in the status bar. Its tooltip shows the address, and it lights up briefly on every tool call.

## Connecting a client

The server listens on `http://127.0.0.1:7591/mcp` (the port is an option) and accepts connections from this computer only. Requests whose `Host` or browser `Origin` is not a local address are refused.

- **HTTP clients**, for example Claude Code:
  `claude mcp add --transport http pnqt http://127.0.0.1:7591/mcp`
- **Clients that start a program (stdio)**: run `pnqt --mcp`, for example
  `claude mcp add pnqt -- pnqt --mcp`.
  The bridge forwards stdio to the running editor's HTTP endpoint. If nothing answers, it starts PN-Qt first. `--mcp-port N` overrides the port.

## Tools (read only)

| Tool | Purpose |
|---|---|
| `get_editor_info` | Version, access level, active document, night/focus mode, config folder |
| `list_documents` | Open windows: id, title, path, language, modified, read-only, size, encoding, line endings |
| `read_document` | Text as edited, optionally a line range, optionally with line numbers |
| `get_selection` | Caret, selections (text, 1-based line/column), visible lines |
| `search_document` | Text or PCRE regex in a document |
| `find_in_files` | Like Search → Find in Files; open documents are searched as edited |
| `diff` | Unified diff of two documents or files, optionally ignoring whitespace or case |
| `list_commands` | Command ids, texts, shortcuts, enabled state and the reason when disabled |
| `read_output` | Output pane text |
| `list_projects` | Project group tree, including magic folders |
| `list_settings`, `get_setting` | Options by id, with values, defaults and choices |
| `list_languages` | Schemes and their extensions |
| `list_symbols` | ctags symbols of a document |

Documents are addressed by the `id` from `list_documents`, a file path or a title; the default is the active document. Lines and columns are 1-based, and columns count characters.
