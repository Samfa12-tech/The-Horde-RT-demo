"""Checks the rolling note history without using a microphone or a game."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import link


class PlaytestComments(unittest.TestCase):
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


if __name__ == "__main__":
    unittest.main()
