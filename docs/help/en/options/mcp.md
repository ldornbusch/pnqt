<!-- ui: prefs.page.mcp -->
# MCP Server

**Tools > Options > MCP Server**: lets an AI assistant work with PN-Qt through the Model Context Protocol. It is off by default and only accepts connections from this computer; see [AI assistant](../guides/ai-assistant.md).

## AI assistants (Model Context Protocol)

<!-- id: mcp.access, mcp.confirmWrites -->
### Access
What a connected assistant may do. **Read only** lets it see documents, the selection, searches, diffs, projects and settings; **Full control** also lets it edit, save, run commands and tools, and change settings. With Full control, **Ask before each change** makes every edit, save, command or settings change wait until you allow it, so you can watch what the assistant does step by step.

<!-- id: mcp.port -->
### Port
The local port the assistant connects to. Change it only if another program already uses it; assistants that start `pnqt --mcp` use this port automatically.
