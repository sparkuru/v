import io
import json
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import AsyncMock

from activity import Policy, mapping, run


PROFILES = json.loads(Path(__file__).with_name("profiles.json").read_text(encoding="utf-8"))
NAMES = PROFILES["hyw_mirror"]["requires"]


class ActivityTests(unittest.TestCase):
    def test_focus_needs_consecutive_samples_on_both_edges(self):
        policy = Policy()
        rates = [6, 5.8, 6, 6, 5, 3.8, 4, 3.8, 3.8]
        self.assertEqual([policy.sample(rate - 1, 1, 0) for rate in rates],
                         ["normal"] * 3 + ["focus"] * 5 + ["normal"])

    def test_idle_resets_streak_and_wakes_on_press(self):
        policy = Policy()
        self.assertEqual(policy.sample(6, 0, 0), "normal")
        for idle, expected in [(10000, "idle"), (59999, "idle"), (60000, "sleep")]:
            self.assertEqual(policy.sample(0, 0, idle), expected)
        self.assertEqual(policy.sample(6, 0, 0), "normal")
        self.assertEqual(policy.sample(6, 0, 0), "focus")

    def test_unknown_or_ambiguous_profiles(self):
        self.assertFalse(mapping(PROFILES, ["Angry"]))
        self.assertFalse(mapping(PROFILES, NAMES + PROFILES["standard"]["requires"]))
        self.assertFalse(mapping(PROFILES, PROFILES["standard"]["requires"]))
        self.assertEqual(mapping(PROFILES, NAMES)["sleep"], "Sad")


class SessionTests(unittest.IsolatedAsyncioTestCase):
    async def test_rejected_expression_is_not_retried(self):
        ws = AsyncMock()
        stats = json.dumps(dict(event="input.stats", keyboard_kps=0, mouse_cps=0, idle_ms=12000))
        ws.recv.side_effect = [
            json.dumps(dict(id="1", ok=True, data=dict(generation=1, expressions=NAMES))),
            json.dumps(dict(id="2", ok=True)), stats,
            json.dumps(dict(id="3", ok=False, error="unsupported")), stats, EOFError()]
        out = io.StringIO()
        with redirect_stdout(out), self.assertRaises(EOFError):
            await run(ws, PROFILES)
        self.assertEqual(out.getvalue().count("UNMAPPED idle"), 1)
        commands = [json.loads(call.args[0])["op"] for call in ws.send.await_args_list]
        self.assertEqual(commands, ["model.info", "subscribe", "expression.set", "expression.clear"])

    async def test_renew_clear_and_switch(self):
        ws = AsyncMock()

        def stats(idle):
            return dict(event="input.stats", keyboard_kps=0, mouse_cps=0, idle_ms=idle)

        def model(number, generation):
            return dict(id=str(number), ok=True, data=dict(generation=generation, expressions=NAMES))

        messages = [
            model(1, 4), dict(id="2", ok=True), stats(10000), stats(10500),
            stats(0), dict(event="model.changed", generation=5),
            dict(id="5", ok=False, error="stale_model"), stats(60000), model(6, 5),
            stats(60500),
        ]
        ws.recv.side_effect = [json.dumps(m) for m in messages] + [EOFError()]
        with redirect_stdout(io.StringIO()), self.assertRaises(EOFError):
            await run(ws, PROFILES)
        commands = [json.loads(call.args[0]) for call in ws.send.await_args_list]
        self.assertEqual([c["op"] for c in commands], [
            "model.info", "subscribe", "expression.set", "expression.set",
            "expression.clear", "model.info", "expression.set"])
        self.assertEqual(commands[3]["ttl_ms"], 1500)
        self.assertEqual(commands[4]["generation"], 4)
        self.assertEqual(commands[6]["generation"], 5)
        self.assertEqual(commands[6]["name"], "Sad")


if __name__ == "__main__":
    unittest.main()
