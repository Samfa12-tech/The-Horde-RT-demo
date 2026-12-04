# /// script
# requires-python = ">=3.11"
# dependencies = ["mcp==1.30.0", "pywhispercpp==1.5.1", "sounddevice==0.5.3", "pillow==12.3.0", "windows-capture==2.0.1; sys_platform == 'win32'"]
# ///
"""Local Codex tools for observing an opted-in Horde playtest."""
import argparse
import base64
import ctypes as ct
from ctypes import wintypes as wt
from contextlib import ExitStack, contextmanager
import io
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import sys
import time
import uuid

from PIL import Image as PillowImage
from PIL import ImageGrab

ROOT = Path(os.environ.get("LOCALAPPDATA", Path.home())) / "HordePlaytestLink"
HERE = Path(__file__).resolve().parent
QUEUE_LIMIT = 16


def library_call(dll, name, result, *args):
    function = getattr(dll, name)
    function.restype = result
    function.argtypes = args
    return function


def game_windows():
    user = ct.windll.user32
    windows = []
    callback = ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)

    @callback
    def visit(hwnd, _):
        name = ct.create_unicode_buffer(96)
        user.GetClassNameW(wt.HWND(hwnd), name, len(name))
        if name.value == "HordeRtDiagnosticWindowClass" and user.IsWindowVisible(wt.HWND(hwnd)):
            pid = wt.DWORD()
            user.GetWindowThreadProcessId(wt.HWND(hwnd), ct.byref(pid))
            windows.append((hwnd, pid.value))
        return True

    user.EnumWindows(visit, 0)
    return windows


def windows_target():
    windows = game_windows()
    if len(windows) != 1:
        raise RuntimeError(f"Expected one open Horde game window, found {len(windows)}.")
    if ct.windll.user32.IsIconic(wt.HWND(windows[0][0])):
        raise RuntimeError("The game is minimized.")
    return windows[0]


def process_executable(pid):
    kernel = ct.windll.kernel32
    handle = library_call(kernel, "OpenProcess", wt.HANDLE, wt.DWORD, wt.BOOL, wt.DWORD)(0x1000, False, pid)
    if not handle:
        return None
    try:
        path = ct.create_unicode_buffer(32768)
        size = wt.DWORD(len(path))
        query = library_call(kernel, "QueryFullProcessImageNameW", wt.BOOL, wt.HANDLE, wt.DWORD,
                             wt.LPWSTR, ct.POINTER(wt.DWORD))
        if query(handle, 0, path, ct.byref(size)):
            return Path(path.value)
    finally:
        library_call(kernel, "CloseHandle", wt.BOOL, wt.HANDLE)(handle)


def start_or_reuse_game(exe, session):
    exe = exe.resolve(strict=True)
    if exe.name.lower() != "hordelanternrt.exe":
        raise ValueError("Choose the packaged HordeLanternRT.exe.")
    windows = game_windows()
    if windows:
        hwnd, pid = windows[0]
        if len(windows) != 1 or process_executable(pid) != exe:
            raise RuntimeError("Another Horde build is open. Close it before opening this playtest.")
        if pid != session.get("game_pid"):
            kernel = ct.windll.kernel32
            open_map = library_call(kernel, "OpenFileMappingW", wt.HANDLE, wt.DWORD, wt.BOOL, wt.LPCWSTR)
            telemetry = open_map(4, False, f"Local\\HordeLanternRT.Playtest.{pid}")
            if not telemetry:
                raise RuntimeError("This game has no playtest link yet. If it has finished opening, close it and use the desktop lantern.")
            library_call(kernel, "CloseHandle", wt.BOOL, wt.HANDLE)(telemetry)
        if ct.windll.user32.IsIconic(wt.HWND(hwnd)):
            ct.windll.user32.ShowWindow(wt.HWND(hwnd), 9)  # SW_RESTORE
        ct.windll.user32.SetForegroundWindow(wt.HWND(hwnd))
        return pid
    # A rapid second launch can arrive before the new process has a window.
    pid = session.get("game_pid")
    if pid and process_executable(pid) == exe:
        return pid
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 1  # SW_SHOWNORMAL, even when the launch console is minimized
    return subprocess.Popen([str(exe)], cwd=exe.parent, env={**os.environ, "HORDE_RT_PLAYTEST_LINK": "1"},
                            startupinfo=startup).pid


@contextmanager
def launcher_guard():
    # The named handle covers just startup. Windows drops it even on a crash.
    kernel = ct.WinDLL("kernel32", use_last_error=True)
    create = library_call(kernel, "CreateMutexW", wt.HANDLE, wt.LPVOID, wt.BOOL, wt.LPCWSTR)
    handle = create(None, False, r"Local\HordeLanternRT.PlaytestLauncher")
    if not handle:
        raise ct.WinError(ct.get_last_error())
    try:
        yield ct.get_last_error() != 183  # ERROR_ALREADY_EXISTS
    finally:
        library_call(kernel, "CloseHandle", wt.BOOL, wt.HANDLE)(handle)


def live_sample(pid, *, allow_paused=False):
    kernel = ct.windll.kernel32
    open_map = library_call(kernel, "OpenFileMappingW", wt.HANDLE, wt.DWORD, wt.BOOL, wt.LPCWSTR)
    view_map = library_call(kernel, "MapViewOfFile", ct.c_void_p, wt.HANDLE, wt.DWORD, wt.DWORD, wt.DWORD, ct.c_size_t)
    close = library_call(kernel, "CloseHandle", wt.BOOL, wt.HANDLE)
    unmap = library_call(kernel, "UnmapViewOfFile", wt.BOOL, ct.c_void_p)
    handle = open_map(4, False, f"Local\\HordeLanternRT.Playtest.{pid}")
    if not handle:
        raise RuntimeError("Live telemetry is closed. Start this build using Play with Codex.")
    address = view_map(handle, 4, 0, 0, 2056)
    try:
        if not address:
            raise RuntimeError("Could not open the game's telemetry page.")
        for _ in range(10):
            stamp = ct.c_uint32.from_address(address).value
            length = ct.c_uint32.from_address(address + 4).value
            if stamp and not stamp % 2 and 0 < length < 2048:
                raw = ct.string_at(address + 8, length)
                if ct.c_uint32.from_address(address).value == stamp:
                    sample = json.loads(raw)
                    now = library_call(kernel, "GetTickCount64", ct.c_uint64)()
                    sample["age_ms"] = now - sample["sample_ms"]
                    if sample["age_ms"] > 1500:
                        if not (allow_paused and sample.get("paused")):
                            raise RuntimeError("The game stopped updating its telemetry.")
                        sample["telemetry_state"] = "last sample while paused"
                    return sample
            time.sleep(.01)
        raise RuntimeError("Waiting for a coherent game sample.")
    finally:
        if address:
            unmap(address)
        close(handle)


def jpeg(image):
    image.thumbnail((1280, 900), PillowImage.Resampling.LANCZOS)
    stream = io.BytesIO()
    image.convert("RGB").save(stream, format="JPEG", quality=88)
    return stream.getvalue()


def unobscured_client(hwnd):
    """Physical client bounds only while no other visible window overlaps them."""
    user = ct.windll.user32
    foreground = library_call(user, "GetForegroundWindow", wt.HWND)
    if foreground() != hwnd:
        return None
    rect = wt.RECT()
    origin = wt.POINT()
    if not user.GetClientRect(wt.HWND(hwnd), ct.byref(rect)) or not user.ClientToScreen(wt.HWND(hwnd), ct.byref(origin)):
        return None
    left, top = origin.x, origin.y
    right, bottom = left + rect.right, top + rect.bottom
    vx, vy, vw, vh = (user.GetSystemMetrics(i) for i in (76, 77, 78, 79))
    if right <= left or bottom <= top or left < vx or top < vy or right > vx + vw or bottom > vy + vh:
        return None
    previous = library_call(user, "GetWindow", wt.HWND, wt.HWND, wt.UINT)
    other = previous(hwnd, 3)  # GW_HWNDPREV, toward the top of the Z order
    while other:
        if user.IsWindowVisible(wt.HWND(other)):
            cloaked = wt.DWORD()
            ct.windll.dwmapi.DwmGetWindowAttribute(wt.HWND(other), 14, ct.byref(cloaked), 4)
            bounds = wt.RECT()
            if not cloaked.value and user.GetWindowRect(wt.HWND(other), ct.byref(bounds)):
                if left < bounds.right and right > bounds.left and top < bounds.bottom and bottom > bounds.top:
                    return None
        other = previous(other, 3)
    return left, top, right, bottom


def capture_window(hwnd, directory):
    from windows_capture import WindowsCapture
    directory = Path(directory)
    capture = WindowsCapture(window_hwnd=hwnd, cursor_capture=False, secondary_window=False)

    @capture.event
    def on_frame_arrived(frame, control):
        # A paused native menu may produce just the initial compositor frame.
        stamp = time.time_ns()
        frame.save_as_image(str(directory / "frame.jpg"))
        signal = directory / "ready.tmp"
        signal.write_text(str(stamp), encoding="ascii")
        signal.replace(directory / "ready")
        control.stop()

    @capture.event
    def on_closed():
        pass

    capture.start()


def windows_observation():
    ct.windll.user32.SetThreadDpiAwarenessContext(ct.c_void_p(-4))
    hwnd, pid = windows_target()
    first = live_sample(pid, allow_paused=True)
    bounds = unobscured_client(hwnd)
    if bounds:
        stamp = time.time_ns()
        image = ImageGrab.grab(bbox=bounds, all_screens=True, include_layered_windows=True)
        if unobscured_client(hwnd) == bounds:
            return {"target": "windows", "pid": pid, "capture": "foreground client", "capture_unix_ns": stamp,
                    "before": first, "after": live_sample(pid, allow_paused=True)}, jpeg(image)
    # Run the capture loop on its own thread of execution, as in the game's
    # video recorder. The SDK can wait for another frame during shutdown.
    with tempfile.TemporaryDirectory(prefix="horde-window-") as temp:
        directory = Path(temp)
        ready = directory / "ready"
        worker = subprocess.Popen([sys.executable, str(HERE / "link.py"), "_window", str(hwnd), temp],
                                  stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
        try:
            deadline = time.monotonic() + 12
            while not ready.exists() and worker.poll() is None and time.monotonic() < deadline:
                time.sleep(.025)
            if not ready.exists():
                raise RuntimeError("Windows Graphics Capture did not return a game frame.")
            stamp = int(ready.read_text(encoding="ascii"))
            with PillowImage.open(directory / "frame.jpg") as image:
                picture = jpeg(image)
            last = live_sample(pid, allow_paused=True)
        finally:
            try:
                worker.wait(timeout=1)
            except subprocess.TimeoutExpired:
                worker.kill()
                worker.wait()
    if windows_target() != (hwnd, pid):
        raise RuntimeError("Game window changed during capture.")
    return {"target": "windows", "pid": pid, "capture": "Windows Graphics Capture", "capture_unix_ns": stamp,
            "before": first, "after": last}, picture

def observe(target):
    if target == "android":
        from phone import phone_observation
        return phone_observation()
    return windows_observation()


def next_note_stamp():
    # Windows can return the same wall-clock tick for successive writes.
    latest = max((p.stem for p in ROOT.glob("note-*.json")), default=None)
    return max(time.time_ns(), int(latest.split("-")[1]) + 1) if latest else time.time_ns()


def publish(packet, suffix=None):
    ROOT.mkdir(parents=True, exist_ok=True)
    stem = f"note-{next_note_stamp()}-{suffix or uuid.uuid4().hex[:8]}"
    temporary = ROOT / (stem + ".tmp")
    temporary.write_text(json.dumps(packet, ensure_ascii=False), encoding="utf-8")
    temporary.replace(ROOT / (stem + ".json"))
    for old in sorted(ROOT.glob("note-*.json"))[:-QUEUE_LIMIT]:
        old.unlink(missing_ok=True)
    return stem


def write_state(path, value):
    temp = ROOT / (uuid.uuid4().hex + ".tmp")
    temp.write_text(json.dumps(value, ensure_ascii=False), encoding="utf-8")
    temp.replace(path)


def set_session(session):
    write_state(ROOT / "session.json", session)


def chat_event(session, kind, message, **fields):
    write_state(ROOT / f"chat-{time.time_ns()}-{uuid.uuid4().hex[:8]}.json",
                {"session": session["first"], "kind": kind, "text": message, **fields})
    for old in sorted(ROOT.glob("chat-*.json"))[:-64]:
        old.unlink(missing_ok=True)


def update_status(session, message):
    chat_event(session, "status", message)


def marked_view(target):
    try:
        info, picture = observe(target)
        return {"observation": info, "jpeg": base64.b64encode(picture).decode("ascii")}
    except Exception as exc:
        # Keep the player's words even if this frame cannot be captured.
        return {"observation": {"target": target, "capture": "unavailable", "reason": str(exc)}}


def deliver_typed_notes(session):
    for path in sorted(ROOT.glob("typed-*.json")):
        request = json.loads(path.read_bytes())
        if request.get("session") == session["first"]:
            text = request.get("text")
            suffix = path.stem.rsplit("-", 1)[-1]
            if (isinstance(text, str) and 0 < len(text.strip()) <= 2000
                    and not next(ROOT.glob(f"note-*-{suffix}.json"), None)):
                update_status(session, "Sending your typed note…")
                view = marked_view(session["target"])
                publish({"session": session["first"], "source": "typed", "comment": text.strip(), **view}, suffix)
                update_status(session, "Note sent." if "jpeg" in view else "Note sent without a game image.")
        path.unlink(missing_ok=True)


def open_panel(session):
    pid = session.get("panel_pid")
    if pid and process_executable(pid) == Path(session.get("panel_exe", sys.executable)):
        return
    # Use the active environment's interpreter so its Tk installation matches.
    with (ROOT / "panel.log").open("w", encoding="utf-8") as log:
        panel = subprocess.Popen([str(sys.executable), str(HERE / "panel.py"), session["first"], str(ROOT)],
                                 stdout=log, stderr=log, creationflags=subprocess.CREATE_NO_WINDOW)
    session["panel_pid"] = panel.pid
    session["panel_exe"] = sys.executable
    set_session(session)


def process_alive(pid):
    kernel = ct.windll.kernel32
    handle = library_call(kernel, "OpenProcess", wt.HANDLE, wt.DWORD, wt.BOOL, wt.DWORD)(0x100000, False, pid)
    if not handle:
        return False
    try:
        return kernel.WaitForSingleObject(wt.HANDLE(handle), 0) == 258
    finally:
        library_call(kernel, "CloseHandle", wt.BOOL, wt.HANDLE)(handle)


def session_state():
    try:
        session = json.loads((ROOT / "session.json").read_bytes())
    except FileNotFoundError:
        return {}
    if session.get("active"):
        session["active"] = process_alive(session["pid"])
    return session


def next_note(after, seconds):
    seconds = max(0, min(seconds, 60))
    until = time.monotonic() + seconds
    observing = None
    while True:
        session = session_state()
        if session.get("active") and session["first"] != observing:
            observing = session["first"]
            write_state(ROOT / "observer.json", {"session": observing, "until_ns": time.time_ns() +
                                                int((seconds + 5) * 1_000_000_000)})
        entries = [p for p in sorted(ROOT.glob("note-*.json")) if p.stem > max(after, session.get("first", ""))]
        if entries:
            try:
                packet = json.loads(entries[0].read_bytes())
            except FileNotFoundError:
                continue
            if session.get("active"):
                write_state(ROOT / "observer.json", {"session": session["first"], "phase": "read",
                                                    "until_ns": time.time_ns() + 15_000_000_000})
            return entries[0].stem, packet
        if session.get("active") is False or time.monotonic() >= until:
            return None, None
        time.sleep(.15)


def speak(text, aloud=True):
    session = session_state()
    if not session.get("active"):
        raise RuntimeError("Open the desktop lantern to start a voice session.")
    if not aloud:
        chat_event(session, "reply", text)
        return "Reply shown."
    command = ["powershell.exe", "-NoLogo", "-NoProfile", "-NonInteractive", "-File",
               str(HERE / "speech.ps1"), "-SessionRoot", str(ROOT), "-SessionToken", session["first"]]
    result = subprocess.run(command, input=text.encode("utf-8"), capture_output=True,
                            timeout=22, creationflags=subprocess.CREATE_NO_WINDOW)
    if result.returncode:
        raise RuntimeError(result.stderr.decode("utf-8", errors="replace")[-800:])
    return result.stdout.decode("utf-8-sig").strip()


def reply_and_listen(after, seconds, reply=""):
    if reply:
        if not reply.strip() or len(reply)>400 or not re.fullmatch(r"note-\d+-[a-fA-F0-9]+", after):
            raise ValueError("Pass the previous note ID and a reply of 1 to 400 characters.")
        session = session_state()
        if not session.get("active") or after < session["first"]:
            raise RuntimeError("That playtest has ended.")
        # The session has a single responder. A retried wait may carry the
        # same reply after a timeout, so acknowledge a given note only once.
        existing = False
        for path in ROOT.glob("chat-*.json"):
            try:
                event = json.loads(path.read_bytes())
            except FileNotFoundError:
                continue
            if event.get("replyTo") == after and event.get("session") == session["first"]:
                existing = True
                break
        if not existing:
            chat_event(session, "reply", reply.strip(), replyTo=after)
    return next_note(after, seconds)


def listen(target, *, play=False, exe=None):
    user = ct.windll.user32
    hotkey, stop = 0x127, 0x128
    recognizer = None
    with ExitStack() as cleanup:
        with launcher_guard() as first:
            if not first:
                print("The playtest launcher is already opening.", flush=True)
                return
            session = session_state()
            active = session.get("active", False)
            if active and session["target"] != target:
                raise RuntimeError(f"Voice is connected to {session['target']}. Press Ctrl+Alt+F9 to switch devices.")
            if not active:
                shortcuts = {}
                for number, key, label in ((hotkey, 0x77, "voice_hotkey"), (stop, 0x78, "end_hotkey")):
                    shortcuts[label] = bool(user.RegisterHotKey(None, number, 0x4003, key))
                    if shortcuts[label]:
                        cleanup.callback(user.UnregisterHotKey, None, number)
            game_pid = None
            if play and target == "windows":
                game_pid = start_or_reuse_game(exe, session)
            elif play and not active:
                from phone import start_phone_session
                start_phone_session()
            if active:
                if game_pid and game_pid != session.get("game_pid"):
                    session["game_pid"] = game_pid
                    set_session(session)
                open_panel(session)
                print("Playtest chat is connected. Type in the side window and press Enter.", flush=True)
                return
            ROOT.mkdir(parents=True, exist_ok=True)
            session = {"active": True, "target": target, "first": f"note-{next_note_stamp()}-", "pid": os.getpid(),
                       "game_pid": game_pid, **shortcuts}
            set_session(session)
            cleanup.callback(set_session, {**session, "active": False})
            end_request = ROOT / f"end-{session['first']}"
            cleanup.callback(end_request.unlink, missing_ok=True)
            open_panel(session)
        timer = library_call(user, "SetTimer", ct.c_size_t, wt.HWND, ct.c_size_t, wt.UINT, wt.LPVOID)(
            None, 0, 400, None)
        if not timer:
            raise ct.WinError()
        cleanup.callback(library_call(user, "KillTimer", wt.BOOL, wt.HWND, ct.c_size_t), None, timer)
        print("Type in the side window and press Enter. Choose End chat when finished.", flush=True)
        msg = wt.MSG()
        while user.GetMessageW(ct.byref(msg), None, 0, 0) > 0:
            if msg.message == 0x113:  # WM_TIMER
                if end_request.exists():
                    deliver_typed_notes(session)
                    break
                current_game = session_state().get("game_pid")
                if current_game and not process_alive(current_game):
                    update_status(session, "Game closed. Voice session ended.")
                    break
                deliver_typed_notes(session)
                continue
            if msg.message != 0x312:
                continue
            if msg.wParam == stop:
                deliver_typed_notes(session)
                break
            if msg.wParam != hotkey:
                continue
            try:
                from voice import hear, model
                if recognizer is None:
                    update_status(session, "Preparing the microphone…")
                    recognizer = model(ROOT / "speech")
                update_status(session, "Capturing your game view…")
                view = marked_view(target)
                remark = hear(recognizer, lambda message: update_status(session, message))
                if remark:
                    publish({"session": session["first"], "source": "voice", "comment": remark, **view})
                    print("You:", remark, flush=True)
                    update_status(session, "Note saved." if "jpeg" in view else "Note saved without a game image.")
                else:
                    update_status(session, "No words heard. Press Ctrl+Alt+F8 to try again.")
                    print("No words recognized. Press the hotkey to try again.", flush=True)
            except (ImportError, RuntimeError, ValueError, OSError, subprocess.SubprocessError) as exc:
                update_status(session, str(exc))
                print(str(exc), file=sys.stderr, flush=True)


def serve():
    from typing import Literal
    from mcp.server.fastmcp import FastMCP, Image
    server = FastMCP("Horde live playtest", instructions=(
        "When the player asks you to join an active live playtest, use next_playtest_comment in a loop. "
        "It returns the player's words and the game view recorded when they pressed the hotkey. "
        "Use observe_game for a fresh view. Deliver replies with speak_to_player so the player sees them "
        "in the playtest chat window and hears them through the laptop. "
        "Use the returned note ID as the next cursor. Stop when the session ends or the player asks."))

    @server.tool()
    def observe_game(target: Literal["windows", "android"] = "windows"):
        """See the opted-in game window and its live telemetry without taking controls."""
        report, image = observe(target)
        return [json.dumps(report), Image(data=image, format="jpeg")]

    @server.tool()
    def next_playtest_comment(after: str = "", timeout_seconds: int = 30, reply: str = ""):
        """Read the next marked note. With after and reply, show the short text reply immediately before waiting."""
        name, packet = reply_and_listen(after, timeout_seconds, reply)
        if packet is None:
            if session_state().get("active") is False:
                return "The player ended the voice session."
            return "No new comment."
        image = packet.pop("jpeg", None)
        message = json.dumps({"id": name, **packet}, ensure_ascii=False)
        return [message, Image(data=base64.b64decode(image), format="jpeg")] if image else [message]

    @server.tool()
    def speak_to_player(reply: str, aloud: bool = True):
        """Show a reply in playtest chat. Set aloud false for a text-only reply."""
        if not reply.strip() or len(reply) > 400:
            raise ValueError("Supply a reply of 1 to 400 characters.")
        if not session_state().get("active"):
            raise RuntimeError("The player has not started a live voice session.")
        speak(reply, aloud)
        return "Reply shown and spoken." if aloud else "Reply shown."

    server.run()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("serve")
    play = sub.add_parser("play")
    play.add_argument("--target", choices=["windows", "android"], default="windows")
    play.add_argument("--game", type=Path, default=Path("HordeLanternRT.exe"))
    for command in ["listen", "snapshot"]:
        p = sub.add_parser(command)
        p.add_argument("--target", choices=["windows", "android"], default="windows")
        if command == "snapshot":
            p.add_argument("image", type=Path)
    p = sub.add_parser("next")
    p.add_argument("--after", default="")
    p.add_argument("--reply", default="", help="Reply to --after in the side panel before waiting for the next note")
    p.add_argument("--timeout", type=int, default=30)
    p.add_argument("--image", type=Path, required=True)
    p = sub.add_parser("speak")
    p.add_argument("reply")
    p.add_argument("--text-only", action="store_true")
    args = parser.parse_args()
    if args.action == "serve":
        serve()
    elif args.action in ("play", "listen"):
        try:
            listen(args.target, play=args.action == "play", exe=getattr(args, "game", None))
        except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
            if args.action == "play" and os.environ.get("HORDE_PLAYTEST_DESKTOP") == "1":
                ct.windll.user32.MessageBoxW(None, str(exc), "Play Horde with Codex", 0x30)
            parser.exit(1, f"Play with Codex: {exc}\n")
    elif args.action == "snapshot":
        report, image = observe(args.target)
        args.image.write_bytes(image)
        print(json.dumps(report))
    elif args.action == "next":
        name, packet = reply_and_listen(args.after, args.timeout, args.reply)
        if packet:
            image = packet.pop("jpeg", None)
            if image:
                args.image.write_bytes(base64.b64decode(image))
            print(json.dumps({"id": name, **packet}, ensure_ascii=False))
        else:
            print("No new comment.")
    elif args.action == "speak":
        speak(args.reply[:400], not args.text_only)


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "_window":
        hwnd, pid = windows_target()
        if hwnd != int(sys.argv[2]):
            raise RuntimeError("The requested game window changed.")
        live_sample(pid, allow_paused=True)
        capture_window(hwnd, sys.argv[3])
    else:
        main()
