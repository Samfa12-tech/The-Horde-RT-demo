# Live playtesting with Codex

Open this checkout in Codex and ask it to join your live playtest. On the Windows machine, launch **Play with Codex.cmd** for the Windows build or **Phone playtest with Codex.cmd** for the USB handset. The game keeps the controls. The companion listens for two shortcuts.

| Shortcut | What happens |
| --- | --- |
| Ctrl + Alt + F8 | Captures the game view and telemetry. Speak after the short tone. Local Whisper transcribes one remark on the laptop microphone and sends the text with the view you marked. |
| Ctrl + Alt + F9 | Ends the voice session. The game stays open. |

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

```powershell
uv run --script tools/playtest-link/link.py snapshot --target windows "$env:TEMP\horde-view.jpg"
uv run --script tools/playtest-link/link.py next --image "$env:TEMP\horde-note.jpg" --timeout 45
```

Windows captures the visible game client when it is unobscured, and uses Windows Graphics Capture for a covered game window. The two telemetry samples bracket the observation and carry their own simulation tick, completed RT submission, render dimensions, CPU frame duration, and GPU duration when available. Android captures the actual SurfaceView and visible app HUD. It returns the capture interval, app viewport, latest GPU time and separately identified frame data from the periodic capability report. A screenshot can fall between two engine samples. Taking a screenshot or speaking can perturb that moment. Use the sealed benchmark receipts for performance comparisons.
