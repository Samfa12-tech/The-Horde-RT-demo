"""Checks the rolling note history without using a microphone or a game."""
from contextlib import nullcontext
import json
import os
import sys
import tempfile
import time
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

import link


class PlaytestComments(unittest.TestCase):
    def test_reply_is_visible_before_next_wait_and_retry_does_not_repeat_it(self):
        with tempfile.TemporaryDirectory() as root, patch.object(link, "ROOT", Path(root)):
            session={"active":True, "first":"note-100-"}
            with patch.object(link,"session_state",return_value=session), \
                    patch.object(link.subprocess,"run") as speech:
                def wait(after, seconds):
                    messages=[json.loads(p.read_bytes()) for p in Path(root).glob("chat-*.json")]
                    self.assertEqual([(m["replyTo"],m["text"]) for m in messages],[(after,"Saw the bucket.")])
                    return None,None
                with patch.object(link,"next_note",side_effect=wait):
                    for _ in range(2):
                        link.reply_and_listen("note-101-abcd",4,"Saw the bucket.")
                    with self.assertRaises(RuntimeError):
                        link.reply_and_listen("note-099-abcd",4,"Old session")
                speech.assert_not_called()

    def test_typed_note_arrives_once_even_when_its_picture_is_unavailable(self):
        with tempfile.TemporaryDirectory() as root, patch.object(link, "ROOT", Path(root)):
            session = {"first": "note-100-", "target": "windows", "active": False}
            link.set_session(session)
            inbox = Path(root) / "typed-200-20ab3d41.json"
            request = {"session": session["first"], "text": "  Is this the inn?  "}
            with patch.object(link, "observe", side_effect=RuntimeError("Window minimized")) as capture:
                for _ in range(2):
                    link.write_state(inbox, request)
                    link.deliver_typed_notes(session)
                capture.assert_called_once_with("windows")
            name, note = link.next_note("", 0)
            self.assertEqual(note["comment"], "Is this the inn?")
            self.assertEqual(note["source"], "typed")
            self.assertEqual(note["observation"]["capture"], "unavailable")
            self.assertNotIn("jpeg", note)
            self.assertEqual(link.next_note(name, 0), (None, None))

    def test_session_cursor_retains_order_and_bounds_storage(self):
        with tempfile.TemporaryDirectory() as root, patch.object(link, "ROOT", Path(root)):
            previous = link.publish({"comment": "earlier"})
            link.set_session({"active": False, "first": previous})
            recent = [link.publish({"comment": str(i)}) for i in range(link.QUEUE_LIMIT + 2)]
            self.assertEqual(len(list(Path(root).glob("note-*.json"))), link.QUEUE_LIMIT)
            name, packet = link.next_note("", 0)
            self.assertEqual((name, packet["comment"]), (recent[2], "2"))
            self.assertEqual(link.next_note(name, 0)[0], recent[3])
            self.assertEqual(link.next_note(recent[-1], 0), (None, None))

    def test_new_session_ignores_old_notes(self):
        with tempfile.TemporaryDirectory() as root, patch.object(link, "ROOT", Path(root)):
            end = link.publish({"comment": "old"})
            link.set_session({"active": False, "first": end + "z"})
            self.assertEqual(link.next_note("", 0), (None, None))


    def test_polling_reports_which_session_is_listening(self):
        with tempfile.TemporaryDirectory() as root, patch.object(link, "ROOT", Path(root)):
            session = {"active": True, "first": "note-42-", "pid": os.getpid()}
            with patch.object(link, "session_state", return_value=session):
                self.assertEqual(link.next_note("", 0), (None, None))
            heartbeat = json.loads((Path(root) / "observer.json").read_bytes())
            self.assertEqual(heartbeat["session"], session["first"])
            self.assertGreater(heartbeat["until_ns"], time.time_ns())


@unittest.skipUnless(os.name == "nt", "Windows launcher")
class WindowsLauncher(unittest.TestCase):
    def test_find_the_visible_game_for_hotkey_capture(self):
        with patch.object(link, "game_windows", return_value=[(47, 72)]), \
                patch.object(link.ct.windll.user32, "IsIconic", return_value=False):
            self.assertEqual(link.windows_target(), (47, 72))

    def test_game_before_its_first_window_is_reused(self):
        with tempfile.TemporaryDirectory() as root:
            exe = Path(root) / "HordeLanternRT.exe"
            exe.touch()
            with patch.object(link, "game_windows", return_value=[]), \
                    patch.object(link, "process_executable", return_value=exe), \
                    patch.object(link.subprocess, "Popen") as launch:
                self.assertEqual(link.start_or_reuse_game(exe, {"game_pid": 74}), 74)
                launch.assert_not_called()

    def test_repeat_launch_reuses_the_listener(self):
        session = {"active": True, "target": "windows", "game_pid": 74}
        voice = SimpleNamespace(hear=Mock(), model=Mock())
        with patch.dict(sys.modules, voice=voice), \
                patch.object(link, "launcher_guard", return_value=nullcontext(True)), \
                patch.object(link, "session_state", return_value=session), \
                patch.object(link, "start_or_reuse_game", return_value=74), \
                patch.object(link, "open_panel") as panel, \
                patch.object(link.ct.windll.user32, "RegisterHotKey") as register:
            link.listen("windows", play=True, exe=Path("HordeLanternRT.exe"))
            register.assert_not_called()
            voice.model.assert_not_called()
            panel.assert_called_once_with(session)

    def test_chat_opens_with_busy_shortcuts_without_loading_the_speech_model(self):
        voice = SimpleNamespace(hear=Mock(), model=Mock())
        for keys in ((0, 0), (0, 1), (1, 0)):
            with self.subTest(keys=keys), tempfile.TemporaryDirectory() as root, \
                    patch.object(link, "ROOT", Path(root)), patch.dict(sys.modules, voice=voice), \
                    patch.object(link, "launcher_guard", return_value=nullcontext(True)), \
                    patch.object(link, "start_or_reuse_game", return_value=74), \
                    patch.object(link, "open_panel") as panel, \
                    patch.object(link.ct.windll.user32, "RegisterHotKey", side_effect=keys), \
                    patch.object(link.ct.windll.user32, "UnregisterHotKey") as release, \
                    patch.object(link.ct.windll.user32, "GetMessageW", return_value=0):
                link.listen("windows", play=True, exe=Path("HordeLanternRT.exe"))
                session = panel.call_args.args[0]
                self.assertTrue(session["active"])
                self.assertEqual((session["voice_hotkey"], session["end_hotkey"]), keys)
                self.assertEqual(release.call_count, sum(keys))
                voice.model.assert_not_called()


if __name__ == "__main__":
    unittest.main()
