# Live playtesting with Codex

## Start a playtest

1. On Sam's Windows desktop, double-click the glowing lantern named **Play Horde with Codex**. You can also double-click **Play with Codex.cmd** in the private Bellwether playtest folder. For the connected USB phone, use **Phone playtest with Codex.cmd** in that folder.
2. The **Horde Playtest · Codex chat** window opens beside the game. In this project's Codex chat, say **“join my playtest on Windows”** (or **“on Android”**). The window shows when that chat is listening. Opening the launcher again reuses the game and listener.
3. Type in the side window and press **Enter** or click **Send**. For voice, press **Ctrl + Alt + F8** on the laptop and speak after the tone. Both kinds of notes appear under **You** and go to the same chat. The link includes the game view and telemetry when capture succeeds. Replies appear under **Codex** and can also be read aloud.
4. Click **End chat** or press **Ctrl + Alt + F9** to end the conversation and keep playing. The panel keeps the transcript. Double-click the lantern again to open a fresh chat. If another app owns the voice shortcut, you can still type and send notes.

The side window displays this playtest's typed notes, transcriptions and replies. The Codex chat you asked to join supplies those replies. Ordinary messages in the project chat stay there.

### Starting from PowerShell on the playtest laptop

Paste this one line at any PowerShell prompt and press Enter. The leading `&` runs the launcher and the quotes keep its path together. If a file preview shows `@echo off`, close the preview and use the line below.

```powershell
& 'C:\Dev\playtests\horde-bellwether-current\reconstruction-playtest\Play with Codex.cmd'
```

Codex can inspect a fresh frame while you keep playing or read a short answer through the laptop speakers. Use headphones if game audio is getting picked up. The last 16 marked views and transcripts are retained in `%LOCALAPPDATA%\HordePlaytestLink`. A new session starts with a fresh note cursor. Audio stays in memory on the laptop. A single 59.7 MB English Whisper model is cached outside the game and shared between checkouts.

## Running from the checkout

The companion runs on Windows with Python, `uv`, a microphone and a Windows playback voice. Android also requires ADB and the private Bellwether playtest app. Run from the checkout root.

```powershell
uv run --script tools/playtest-link/link.py play --game 'C:\path\to\HordeLanternRT.exe'
uv run --script tools/playtest-link/link.py play --target android
```

The Windows launch sets `HORDE_RT_PLAYTEST_LINK=1` for the game. Android enables the link for the private activity with the `horde.playtest.link` intent extra. ADB requests each picture through the app's own cache. The phone microphone and the desktop outside the game are excluded.

## Connecting and checking

The trusted project's [.codex/config.toml](../../.codex/config.toml) registers a local stdio server called `horde_playtest`. An already-open desktop session may need its MCP connection restarted to load newly registered tools. The command-line equivalents below work in the existing chat without a restart. [Codex MCP configuration](https://developers.openai.com/codex/mcp/)

When the player asks you to join, use `observe_game` for a fresh view of the requested device. Wait for marked observations with `next_playtest_comment` and pass the last returned note ID as `after` on the next call. Send playtest replies with `speak_to_player` so they appear in the side window. Set `aloud` to false when the player prefers text. Stop listening when the session ends or the player asks.

Sam requested a dedicated Terra 6.1 responder during live play. When joining a session that also involves build or investigation work, give one responder the note cursor and responsibility for replies from the outset. Acknowledge the specific observation as soon as it arrives, pass the note ID to the agent doing the investigation, and immediately listen for the next note. The player can move on once the panel shows their marked note under **You**. If a view was unavailable, say so before asking them to revisit it. If a dedicated responder is unavailable, keep the joining chat on live replies and defer build work until a break.

For the fastest written response, pass both the last note ID as `after` and your short acknowledgement as `reply` to `next_playtest_comment`. The panel shows the reply before the same call waits for the next observation. The CLI accepts the same pair as `next --after <note-id> --reply "I see the loose board."`. Use the marked view to fix issues during play where possible. If the fix requires replacing the running game, validate it on an isolated copy and switch the launcher after the player exits.

If the side window still says it is awaiting Codex after a chat has started polling, the chat may have an older MCP server loaded. Use the checkout's `next` command below for that session. It updates the listening indicator and returns the same marked note and image. Use `speak` to reply through the side window.

```powershell
uv run --script tools/playtest-link/link.py snapshot --target windows "$env:TEMP\horde-view.jpg"
uv run --script tools/playtest-link/link.py next --image "$env:TEMP\horde-note.jpg" --timeout 45
```

Windows captures the visible game client when it is unobscured, and uses Windows Graphics Capture for a covered game window. The two telemetry samples bracket the observation and carry their own simulation tick, completed RT submission, render dimensions, CPU frame duration, and GPU duration when available. Android captures the actual SurfaceView and visible app HUD. It returns the capture interval, app viewport, latest GPU time and separately identified frame data from the periodic capability report. A screenshot can fall between two engine samples. Taking a screenshot or speaking can perturb that moment. Use the sealed benchmark receipts for performance comparisons.
