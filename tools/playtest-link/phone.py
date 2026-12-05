"""Read an opted-in private app's own game frame via its existing ADB connection."""
import base64
import hashlib
import json
import shutil
import subprocess
import time
import uuid

PACKAGE = "com.samfa12.hordelanternrt.debug.bellwether.playtest"


def connected_phone():
    adb = shutil.which("adb")
    if not adb:
        raise RuntimeError("ADB is unavailable.")
    listing = subprocess.check_output([adb, "devices"], timeout=8).decode()
    devices = [row.split()[0] for row in listing.splitlines() if row.endswith("\tdevice")]
    if len(devices) != 1:
        raise RuntimeError(f"Expected one authorized handset, found {len(devices)}.")
    return [adb, "-s", devices[0]]


def start_phone_session():
    subprocess.run([*connected_phone(), "shell", "am", "start", "-W", "--activity-single-top", "-n",
                    f"{PACKAGE}/com.samfa12.hordelanternrt.MainActivity",
                    "--ez", "horde.playtest.link", "true"], timeout=25, check=True)


def phone_observation():
    prefix = [*connected_phone(), "exec-out", "run-as", PACKAGE]
    def app(*args, check=True):
        p = subprocess.run([*prefix, *args], capture_output=True, timeout=5)
        if check and p.returncode:
            raise RuntimeError("The private app is unavailable. Start its live playtest session.")
        return p.stdout if p.returncode == 0 else b""

    nonce = uuid.uuid4().hex
    root = "cache/live-playtest/"
    app("touch", root + "request-" + nonce)
    try:
        deadline = time.monotonic() + 6
        while time.monotonic() < deadline:
            raw = app("cat", root + "frame.json", check=False)
            if raw:
                data = json.loads(raw)
                if data.get("request") == nonce:
                    if data.get("error"):
                        raise RuntimeError(data["error"])
                    frame = app("cat", root + "frame.jpg")
                    digest = base64.b64encode(hashlib.sha256(frame).digest()).decode("ascii")
                    if not frame.startswith(b"\xff\xd8") or digest != data["jpeg_digest"]:
                        raise RuntimeError("Observation changed during readback. Retry.")
                    return {"target": "android", **data}, frame
            time.sleep(.12)
        raise RuntimeError("No response from the game. Check that the opted-in private app is open.")
    finally:
        app("rm", "-f", root + "request-" + nonce, check=False)
