# Projects and settings

## Projects and saving

There are two ways your work is kept:

1. **Inside the host project (plugin).** When SuperPattern runs as a plugin, the host saves the complete rack (devices, patterns, routing) with its own song. Reopening the song restores it, and no files are needed.
2. **`.superpattern` project files.** These work in the standalone app and in plugins:
   - **PROJECT ▾ → Save / Save as…** writes the rack, patterns, timeline, BPM, SYNC state and preview settings. MIDI port choices are not saved in project files, because they belong to each computer.
   - **Open…** or a **recent project** replaces the rack with the file's contents.
   - **New project** empties the rack, after asking.
   - The project name in the toolbar shows **•** when something changed since it was opened or saved. **New** and **Open** ask before they drop those changes.
   - The **recent list** keeps the last **20** projects, newest first, and is shared by all SuperPattern windows. A missing file is removed from the list when you click it.

**↶ Undo** and **Redo ↷** (under the logo) step back and forth through your edits: every click that changes the project, every AI change, up to 100 steps. In the standalone app, Cmd+Z and Cmd+Shift+Z (Ctrl on Windows and Linux) do the same; in a DAW, use the buttons (the host keeps its own shortcuts). Opening or starting a project starts a new history. Selecting a pattern, collapsing a device and zooming are not steps.

The standalone app also remembers its last state when you quit and restores it on the next launch. The window size is remembered too, in the standalone app and in plugin hosts.

> **Tip (standalone + MPC):** name the `.superpattern` file after your MPC song and keep it in the song's folder. Then the recent list shows which one belongs where.

## Settings

**⚙ Settings** in the toolbar:

| Option | Default |
|---|---|
| Play note when a Select button is clicked | On |
| Play note when the Note value changes | On |
| AI assistants (MCP)… | On (this computer only; see below) |

Previews last about 300 ms, go to the device's channel, and work even while stopped. Both preview options are saved with the project.

### AI assistants

**AI assistants (MCP)…** opens this panel:

![AI assistants settings](../images/ai-settings.png)

| | |
|---|---|
| **Let AI assistants play and edit this** | On: AI apps on this computer can use SuperPattern (port 7437, or the next free one). |
| The command | What to add to Claude Desktop, Claude Code, Codex (ChatGPT) or Cursor as an MCP server. **Copy** puts it on the clipboard. |
| The URL | For apps that take a URL instead (`http://127.0.0.1:7437/mcp`). |

**Claude Desktop, the easy way:** double-click `SuperPattern.mcpb` (download it beside the app) and press **Install**. It finds SuperPattern in Applications; if it is somewhere else, pick the program in the extension's settings. Nothing leaves this computer.

These are app settings, shared by every SuperPattern on this computer. The setup of each AI app is in [AI control](../ai-control.md#connecting-an-ai-app).

In the **standalone app**, the menu also has **Audio / MIDI device settings…** (the audio device drives SuperPattern's timing).

**About and credits…** shows the version and the sources Karvan Melody's learned melodies were measured from (also on the [Credits](../credits.md) page).

## The window

- **Standalone app:** a normal window of your operating system. Resize it from any edge or corner, and use the title bar buttons to maximise it (on macOS the green button goes full screen, and Option-click on it zooms).
- **Plugin:** drag the grip in the bottom-right corner. Hosts that resize plugin windows from their edges (for example Logic) also work.
- The smallest size is 1240 × 420. The rack scrolls when it does not fit.
