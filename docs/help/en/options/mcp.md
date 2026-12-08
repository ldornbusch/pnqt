<!-- ui: prefs.page.mcp -->
# MCP Server

**Tools > Options > MCP Server** lets an AI assistant work with PN-Qt through the Model Context Protocol. It is off by default. While it is on, every program you run on this computer can connect, and programs of other users cannot; the [AI assistant](../guides/ai-assistant.md) guide shows how to connect one.

<!-- id: mcp.access, mcp.confirmWrites, mcp.port -->
### Access and port
**Read only** lets a connected assistant read the open documents and the selection, search and compare any file that you can read (not only the open ones), and look at projects and settings; **Full control** also lets it edit, save under any path, run commands and tools, and change settings, which is as much as a terminal. With Full control, **Ask before each change** makes every change wait until you allow it, so you can follow the assistant step by step; it is on until you turn it off. **Port** is the local port the assistant connects to; change it only if another program already uses it, since assistants that start `pnqt --mcp` pick it up by themselves.
