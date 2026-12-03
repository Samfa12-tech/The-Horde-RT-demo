# Live playtesting with Codex

## Start a playtest

1. On Sam's Windows desktop, double-click the glowing lantern named **Play Horde with Codex**. You can also double-click **Play with Codex.cmd** in the private Bellwether playtest folder. For the connected USB phone, use **Phone playtest with Codex.cmd** in that folder.
2. Open this project in Codex and tell the chat **“join my playtest”**. Say which device you are playing on.
3. While playing, press **Ctrl + Alt + F8** on the laptop to mark what you see. Speak into the laptop microphone after the tone. Codex gets your transcribed remark with the game view and telemetry from the moment you pressed the keys. Repeat for each observation.
4. Press **Ctrl + Alt + F9** to end the voice session. The game stays open.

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

When the player asks you to join, use `observe_game` for a fresh view of the requested device. Wait for marked observations with `next_playtest_comment` and pass the last returned note ID as `after` on the next call. Use `speak_to_player` for short replies through the laptop speakers. Stop listening when the session ends or the player asks.

```powershell
uv run --script tools/playtest-link/link.py snapshot --target windows "$env:TEMP\horde-view.jpg"
uv run --script tools/playtest-link/link.py next --image "$env:TEMP\horde-note.jpg" --timeout 45
```

Windows captures the visible game client when it is unobscured, and uses Windows Graphics Capture for a covered game window. The two telemetry samples bracket the observation and carry their own simulation tick, completed RT submission, render dimensions, CPU frame duration, and GPU duration when available. Android captures the actual SurfaceView and visible app HUD. It returns the capture interval, app viewport, latest GPU time and separately identified frame data from the periodic capability report. A screenshot can fall between two engine samples. Taking a screenshot or speaking can perturb that moment. Use the sealed benchmark receipts for performance comparisons.
