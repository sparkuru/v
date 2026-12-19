import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import start


class Launcher(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "config.json"
        self.config = dict(room=123, port=54096, cookie=dict(SESSDATA="example", buvid3="device"),
                           pairing_code="a" * 32, blocked=["屏蔽词"])

    def save(self):
        self.path.write_text(json.dumps(self.config, ensure_ascii=False), encoding="utf-8-sig")

    @patch("start.run", return_value=0)
    def test_manual(self, run):
        with patch("builtins.input", side_effect=["123", "54096", "a, b"]), patch(
                "start.hidden", side_effect=["SESSDATA=example; buvid3=device", "a"*32]):
            self.assertEqual(start.main(self.path), 0)
        self.assertEqual(run.call_args.args[2].blocked, ("a", "b"))
        self.assertFalse(self.path.exists())

    @patch("start.run", return_value=0)
    def test_no_prompts(self, run):
        self.save()
        original = self.path.read_bytes()
        with patch("builtins.input", side_effect=AssertionError), patch(
                "start.hidden", side_effect=AssertionError):
            self.assertEqual(start.main(self.path), 0)
        port, source, adapter, code = run.call_args.args
        self.assertEqual((port, adapter.room_id, adapter.blocked), (54096, 123, ("屏蔽词",)))
        self.assertEqual(source.fields["SESSDATA"], "example")
        self.assertEqual(code, "a"*32)
        self.assertEqual(original, self.path.read_bytes())

    @patch("start.run", return_value=0)
    def test_partial(self, run):
        del self.config["blocked"]
        del self.config["pairing_code"]
        self.save()
        with patch("builtins.input", side_effect=AssertionError), patch(
                "start.hidden", return_value="b"*32) as prompt:
            self.assertEqual(start.main(self.path), 0)
        prompt.assert_called_once_with("Pairing code: ")

    @patch("start.run", return_value=0)
    def test_partial_cookie(self, run):
        self.config["cookie"]["buvid3"] = ""
        self.save()
        with patch("start.hidden", return_value="device") as prompt:
            self.assertEqual(start.main(self.path), 0)
        prompt.assert_called_once_with("buvid3 (hidden): ")
        self.assertEqual(run.call_args.args[1].fields, dict(SESSDATA="example", buvid3="device"))

    @patch("start.run", side_effect=[2, 0])
    def test_expired(self, run):
        self.save()
        with patch("start.sys.stdin.isatty", return_value=True), patch(
                "start.hidden", return_value="b"*32) as prompt:
            self.assertEqual(start.main(self.path), 0)
        prompt.assert_called_once_with("Pairing code: ")
        self.assertEqual([c.args[-1] for c in run.call_args_list], ["a"*32, "b"*32])

    def test_invalid(self):
        for raw in ['{"cookie":"private"}', '{"cookie":"private"', '{"private":123}', '{"room":false}', '{"blocked":1}']:
            self.path.write_text(raw, encoding="utf-8")
            with self.assertRaises(start.Refused) as caught:
                start.main(self.path)
            self.assertNotIn("private", str(caught.exception))
