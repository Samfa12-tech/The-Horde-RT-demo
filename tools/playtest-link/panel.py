"""Read-only desktop transcript panel for the local Horde playtest link."""
from __future__ import annotations

import ctypes
from ctypes import wintypes
import json
import os
from pathlib import Path
import re
import sys
import tkinter as tk
from tkinter import ttk
import time
import uuid

from link import process_alive


POLL_MS = 450
MAX_MESSAGES = 64
WIDTH = 460
HEIGHT = 580
_STAMP = re.compile(r"^(?:note|chat)-(\d+)-")


def atomic_json(path: Path):
    """Read one atomically replaced JSON document, tolerating a rename race."""
    try:
        with path.open("r", encoding="utf-8") as stream:
            return json.load(stream)
    except (OSError, ValueError, UnicodeError):
        return None


def windows_game_window(pid: int):
    """Return a visible game window and its monitor/work-area geometry."""
    if os.name != "nt" or not pid:
        return None
    user = ctypes.windll.user32
    found = []
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    @callback_type
    def visit(hwnd, _):
        owner = wintypes.DWORD()
        user.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid and user.IsWindowVisible(hwnd):
            rect = wintypes.RECT()
            if user.GetWindowRect(hwnd, ctypes.byref(rect)):
                found.append((hwnd, rect))
        return True

    user.EnumWindows(visit, 0)
    if not found:
        return None
    # Prefer a non-minimized top-level window; enumeration order otherwise is
    # already the native Z order.
    hwnd, rect = next(((hwnd, rect) for hwnd, rect in found if not user.IsIconic(hwnd)), found[0])
    areas = monitor_areas(hwnd)
    if not areas:
        return None
    work, monitor = areas
    is_maximized = bool(user.IsZoomed(hwnd))
    is_minimized = bool(user.IsIconic(hwnd))
    fullscreen = (rect.left <= monitor[0] and rect.top <= monitor[1] and
                  rect.right >= monitor[2] and rect.bottom >= monitor[3])
    return hwnd, rect, work, is_maximized, fullscreen, is_minimized


def monitor_areas(hwnd):
    """Return (work area, full monitor bounds) in physical screen pixels."""
    user = ctypes.windll.user32

    class MonitorInfo(ctypes.Structure):
        _fields_ = [("cbSize", wintypes.DWORD), ("rcMonitor", wintypes.RECT),
                    ("rcWork", wintypes.RECT), ("dwFlags", wintypes.DWORD)]

    info = MonitorInfo()
    info.cbSize = ctypes.sizeof(info)
    user.MonitorFromWindow.argtypes = [wintypes.HWND, wintypes.DWORD]
    user.MonitorFromWindow.restype = ctypes.c_void_p
    user.GetMonitorInfoW.argtypes = [ctypes.c_void_p, ctypes.POINTER(MonitorInfo)]
    user.GetMonitorInfoW.restype = wintypes.BOOL
    monitor = user.MonitorFromWindow(hwnd, 2)  # MONITOR_DEFAULTTONEAREST
    if monitor and user.GetMonitorInfoW(monitor, ctypes.byref(info)):
        r = info.rcWork
        m = info.rcMonitor
        return (r.left, r.top, r.right, r.bottom), (m.left, m.top, m.right, m.bottom)
    return None


def wait_game_window(pid: int, timeout: float = 12.0):
    """Handle the normal startup race without changing any user window."""
    if not pid or os.name != "nt":
        return None
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        game = windows_game_window(pid)
        if game:
            return game
        time.sleep(0.2)
    return None


def panel_position(root, game):
    """Choose adjacent placement, tiling only a normal windowed game once."""
    sw, sh = root.winfo_screenwidth(), root.winfo_screenheight()
    if not game:
        return max(8, sw - WIDTH - 24), 70
    hwnd, rect, work, maximized, fullscreen, minimized = game
    left, top, right, bottom = work
    room_right = max(0, right - rect.right)
    room_left = max(0, rect.left - left)
    panel_y = min(max(rect.top, top + 8), max(top + 8, bottom - HEIGHT - 8))
    if room_right >= WIDTH + 16:
        return rect.right + 12, panel_y
    if room_left >= WIDTH + 16:
        return rect.left - WIDTH - 12, panel_y

    if maximized or fullscreen or minimized:
        # Keep maximized, minimized, and fullscreen games untouched.
        x = right - WIDTH - 8 if room_right >= room_left else left + 8
        return x, min(max(top + 8, rect.top), max(top + 8, bottom - HEIGHT - 8))

    # A normal windowed game may be moved alongside the panel. Preserve its
    # existing size when it fits; otherwise tile it once inside the work area.
    gap = 12
    available = max(240, right - left - WIDTH - gap)
    current_w, current_h = rect.right - rect.left, rect.bottom - rect.top
    scale = min(1.0, available / max(1, current_w), (bottom - top) / max(1, current_h))
    target_w = max(240, int(current_w * scale))
    target_h = max(240, int(current_h * scale))
    game_x = left
    game_y = min(max(rect.top, top), bottom - target_h)
    user = ctypes.windll.user32
    user.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int, ctypes.c_int,
                                  ctypes.c_int, ctypes.c_int, wintypes.UINT]
    user.SetWindowPos.restype = wintypes.BOOL
    flags = 0x0004 | 0x0010 | 0x0200  # NOZORDER | NOACTIVATE | NOOWNERZORDER
    user.SetWindowPos(hwnd, None, game_x, game_y, target_w, target_h, flags)
    return game_x + target_w + gap, min(max(game_y, top), max(top, bottom - HEIGHT - 8))


def move_panel_native(root, x, y):
    """Use absolute physical coordinates so negative monitor origins work."""
    if os.name != "nt":
        root.geometry(f"{WIDTH}x{HEIGHT}+{x}+{y}")
        return
    root.update_idletasks()
    user = ctypes.windll.user32
    user.GetAncestor.argtypes = [wintypes.HWND, wintypes.UINT]
    user.GetAncestor.restype = wintypes.HWND
    user.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int, ctypes.c_int,
                                  ctypes.c_int, ctypes.c_int, wintypes.UINT]
    user.SetWindowPos.restype = wintypes.BOOL
    hwnd = user.GetAncestor(wintypes.HWND(root.winfo_id()), 2)  # GA_ROOT
    if hwnd:
        flags = 0x0001 | 0x0004 | 0x0010 | 0x0200  # NOSIZE | NOZORDER | NOACTIVATE | NOOWNERZORDER
        user.SetWindowPos(hwnd, None, int(x), int(y), 0, 0, flags)
    else:
        root.geometry(f"{WIDTH}x{HEIGHT}{x:+d}{y:+d}")


class Panel:
    def __init__(self, session_first: str, root_dir: Path):
        self.session_first = session_first
        self.root_dir = root_dir
        self.session_path = root_dir / "session.json"
        self.seen = set()
        self.messages = []
        self.status_event = ""
        self.last_reply_ns = 0

        self.root = tk.Tk()
        self.root.title("Horde Playtest · Codex chat")
        icon = Path(__file__).resolve().parents[2] / "assets/branding/horde_lantern_rt.ico"
        if os.name == "nt" and icon.is_file():
            self.root.iconbitmap(str(icon))
        self.root.geometry(f"{WIDTH}x{HEIGHT}")
        self.root.minsize(370, 360)
        self.root.configure(bg="#101419")
        self.root.protocol("WM_DELETE_WINDOW", self.root.destroy)
        self.root.bind("<Control-Shift-q>", lambda _event: self.root.destroy())
        self.root.bind("<Escape>", lambda _event: self.root.destroy())

        style = ttk.Style(self.root)
        style.theme_use("clam")
        style.configure("Panel.TFrame", background="#101419")
        style.configure("Title.TLabel", background="#101419", foreground="#f5f7fa",
                        font=("Segoe UI", 12, "bold"))
        style.configure("Hint.TLabel", background="#101419", foreground="#a7b5c3",
                        font=("Segoe UI", 9))
        style.configure("Status.TLabel", background="#19212a", foreground="#78d8bc",
                        font=("Segoe UI", 9, "bold"), padding=(10, 7))

        outer = ttk.Frame(self.root, style="Panel.TFrame", padding=12)
        outer.pack(fill="both", expand=True)
        heading = ttk.Frame(outer, style="Panel.TFrame")
        heading.pack(fill="x")
        ttk.Label(heading, text="PLAYTEST CHAT", style="Title.TLabel").pack(side="left")
        self.end_button = ttk.Button(heading, text="End chat", command=self.end_chat)
        self.end_button.pack(side="right")
        self.instruction = ttk.Label(outer, text="", style="Hint.TLabel", wraplength=420)
        self.instruction.pack(anchor="w", pady=(5, 10))

        transcript_frame = tk.Frame(outer, bg="#0b0e12", highlightbackground="#34404c",
                                    highlightthickness=1)
        transcript_frame.pack(fill="both", expand=True)
        self.transcript = tk.Text(transcript_frame, wrap="word", state="disabled", width=1, height=1,
                                  bg="#0b0e12", fg="#ecf1f5", insertbackground="#ecf1f5",
                                  relief="flat", borderwidth=0, padx=12, pady=10,
                                  font=("Consolas", 10), spacing1=2, spacing3=7,
                                  selectbackground="#31536a")
        scrollbar = ttk.Scrollbar(transcript_frame, orient="vertical", command=self.transcript.yview)
        self.transcript.configure(yscrollcommand=scrollbar.set)
        self.transcript.pack(side="left", fill="both", expand=True)
        scrollbar.pack(side="right", fill="y")
        self.transcript.tag_configure("You", foreground="#72d6fa", font=("Consolas", 10, "bold"))
        self.transcript.tag_configure("Codex", foreground="#93e6b8", font=("Consolas", 10, "bold"))
        self.transcript.tag_configure("Body", foreground="#ecf1f5")
        self.transcript.tag_configure("System", foreground="#b6c0ca", font=("Consolas", 9, "italic"))

        self.status = ttk.Label(outer, text="Connecting to local session…", style="Status.TLabel", wraplength=375)
        self.status.pack(fill="x", pady=(9, 0))
        compose = ttk.Frame(outer, style="Panel.TFrame")
        compose.pack(fill="x", pady=(8, 0))
        self.entry_value = tk.StringVar()
        self.entry = ttk.Entry(compose, textvariable=self.entry_value)
        self.entry.pack(side="left", fill="x", expand=True)
        self.entry.bind("<Return>", self.send_entry)
        self.send_button = ttk.Button(compose, text="Send", command=self.send_text)
        self.send_button.pack(side="left", padx=(8, 0))
        self.send_feedback = ttk.Label(outer, text="", style="Hint.TLabel", wraplength=420)
        self.send_feedback.pack(anchor="w", pady=(4, 0))
        session = atomic_json(self.session_path) or {}
        hints = ["Enter to send"]
        hints.append("Ctrl+Alt+F8 for voice" if session.get("voice_hotkey", True)
                     else "Voice shortcut is busy. Typing is available.")
        if session.get("end_hotkey", True):
            hints.append("Ctrl+Alt+F9 ends chat")
        ttk.Label(outer, text=" · ".join(hints), style="Hint.TLabel",
                  wraplength=420).pack(anchor="w", pady=(7, 0))
        game_pid = int(session.get("game_pid") or 0)
        game = wait_game_window(game_pid)
        x, y = panel_position(self.root, game)
        move_panel_native(self.root, x, y)
        self.poll()

    def session_is_active(self, session):
        if not isinstance(session, dict) or session.get("active") is not True:
            return False
        if str(session.get("first", "")) != self.session_first:
            return False
        if os.name == "nt":
            try:
                return process_alive(int(session.get("pid") or 0))
            except (TypeError, ValueError, OSError):
                return False
        return True

    def send_entry(self, _event=None):
        self.send_text()
        return "break"

    def end_chat(self):
        if self.session_is_active(atomic_json(self.session_path)):
            try:
                (self.root_dir / f"end-{self.session_first}").touch()
            except OSError as exc:
                self.send_feedback.configure(text=f"Could not end chat: {exc}")

    def send_text(self):
        message = self.entry_value.get().strip()
        if not message:
            self.send_feedback.configure(text="Type a message first.", foreground="#ffd27a")
            return
        if len(message) > 2000:
            self.send_feedback.configure(text="Keep messages to 2,000 characters. Your text is still here.",
                                         foreground="#ff9f91")
            return

        session = atomic_json(self.session_path)
        if not self.session_is_active(session):
            self.set_input_enabled(False)
            self.send_feedback.configure(text="This playtest session has ended. Your text is still here.",
                                         foreground="#ff9f91")
            return
        self.send_feedback.configure(text="Sending…", foreground="#a7b5c3")
        self.root.update_idletasks()
        stamp = time.time_ns()
        request_id = uuid.uuid4().hex
        name = f"typed-{stamp}-{request_id}.json"
        final_path = self.root_dir / name
        temp_path = self.root_dir / f".{name}.{uuid.uuid4().hex}.tmp"
        try:
            with temp_path.open("x", encoding="utf-8", newline="\n") as stream:
                json.dump({"session": self.session_first, "text": message}, stream,
                          ensure_ascii=False, separators=(",", ":"))
                stream.flush()
                os.fsync(stream.fileno())
            temp_path.replace(final_path)
        except (OSError, ValueError, TypeError) as exc:
            try:
                temp_path.unlink(missing_ok=True)
            except OSError:
                pass
            self.send_feedback.configure(
                text=f"Could not send. Check access to the local session folder. Your text is still here. ({exc})",
                foreground="#ff9f91")
            return
        self.entry_value.set("")
        self.send_feedback.configure(text="Sent. Waiting for Codex…", foreground="#93e6b8")

    def set_input_enabled(self, enabled):
        state = "normal" if enabled else "disabled"
        self.entry.configure(state=state)
        self.send_button.configure(state=state)
        self.end_button.configure(state=state)

    def render(self):
        self.transcript.configure(state="normal")
        self.transcript.delete("1.0", "end")
        for speaker, body in self.messages:
            self.transcript.insert("end", f"{speaker}\n", speaker if speaker in ("You", "Codex") else "System")
            self.transcript.insert("end", body + "\n\n", "Body" if speaker in ("You", "Codex") else "System")
        self.transcript.configure(state="disabled")
        self.transcript.see("end")

    def discover_events(self):
        session = atomic_json(self.session_path) or {}
        if session.get("first") and str(session["first"]) != self.session_first:
            self.root.destroy()
            return
        candidates = []
        try:
            for path in (*self.root_dir.glob("note-*.json"), *self.root_dir.glob("chat-*.json")):
                if path.name in self.seen:
                    continue
                match = _STAMP.match(path.name)
                if not match:
                    continue
                stamp = int(match.group(1))
                if path.name.startswith("note-") and path.stem <= self.session_first:
                    self.seen.add(path.name)
                    continue
                candidates.append((stamp, path.name, path))
        except OSError:
            return
        for stamp, name, path in sorted(candidates):
            data = atomic_json(path)
            if data is None:
                continue
            # Older notes have no session field; the first-note timestamp is
            # their cursor. Newer notes may include an explicit session token.
            if name.startswith("note-"):
                if "session" in data and str(data.get("session")) != self.session_first:
                    self.seen.add(name)
                    continue
            elif str(data.get("session", "")) != self.session_first:
                self.seen.add(name)
                continue
            self.seen.add(name)
            if name.startswith("note-"):
                comment = data.get("comment")
                if isinstance(comment, str) and comment.strip():
                    self.messages.append(("You", comment.strip()))
            else:
                kind, body = data.get("kind"), data.get("text")
                if not isinstance(body, str) or not body.strip():
                    continue
                if kind == "reply":
                    self.messages.append(("Codex", body.strip()))
                    self.last_reply_ns = stamp
                elif kind == "status":
                    self.status_event = body.strip()
        if len(self.messages) > MAX_MESSAGES:
            self.messages = self.messages[-MAX_MESSAGES:]
        if candidates:
            self.render()

    def poll(self):
        try:
            self.discover_events()
            if not self.root.winfo_exists():
                return
            session = atomic_json(self.session_path) or {}
            heartbeat = atomic_json(self.root_dir / "observer.json") or {}
            now_ns = time.time_ns()
            active = self.session_is_active(session)
            self.set_input_enabled(active)
            live = (active and str(heartbeat.get("session", "")) == self.session_first and
                    int(heartbeat.get("until_ns") or 0) > now_ns)
            if active and 0 <= now_ns - self.last_reply_ns < 5_000_000_000:
                self.status.configure(text="●  Codex replied")
                self.instruction.configure(text="Type another observation and press Enter.")
            elif live:
                phase = heartbeat.get("phase")
                activity = "Note reached Codex" if phase == "read" else "Codex is listening"
                self.status.configure(text="●  " + activity +
                                      (f"  ·  {self.status_event}" if self.status_event else ""))
                self.instruction.configure(text="Type what you notice and press Enter, or use the voice shortcut.")
            elif active:
                self.status.configure(text="○  Awaiting Codex to join" +
                                      (f"  ·  {self.status_event}" if self.status_event else ""))
                self.instruction.configure(text="Tell this Codex chat “join my playtest”.")
            else:
                self.status.configure(text="Session ended · transcript retained" +
                                      (f"  ·  {self.status_event}" if self.status_event else ""))
                self.instruction.configure(text="Double-click the desktop lantern to start another chat.")
        except tk.TclError:
            return
        self.root.after(POLL_MS, self.poll)

    def run(self):
        self.root.mainloop()


def main():
    if os.name == "nt":
        # Use physical coordinates across mixed-DPI monitors, before Tk creates HWNDs.
        try:
            ctypes.windll.user32.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
        except (AttributeError, OSError):
            pass
    if len(sys.argv) != 3:
        print("Usage: python panel.py SESSION_FIRST ROOT", file=sys.stderr)
        return 2
    Panel(sys.argv[1], Path(sys.argv[2])).run()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
