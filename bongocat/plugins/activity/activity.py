"""Local BongoCat activity feedback. Requires Python 3.10+ and websockets 13.1."""

import argparse
import asyncio
import getpass
import json
import sys
import warnings
from pathlib import Path

from websockets.asyncio.client import connect


class Policy:
    def __init__(self):
        self.focus = False
        self.streak = 0

    def sample(self, keyboard_kps, mouse_cps, idle_ms):
        if idle_ms >= 10000:
            self.streak = 0
            self.focus = False
            return "sleep" if idle_ms >= 60000 else "idle"
        rate = keyboard_kps + mouse_cps
        change = rate < 4 if self.focus else rate >= 6
        self.streak = self.streak + 1 if change else 0
        if self.streak == 2:
            self.focus = not self.focus
            self.streak = 0
        return "focus" if self.focus else "normal"


def mapping(profiles, names):
    names = set(names)
    matches = [profile for profile in profiles.values()
               if profile["requires"] and names.issuperset(profile["requires"])]
    if len(matches) != 1:
        return {}
    return {state: matches[0][state] for state in ("focus", "idle", "sleep")
            if matches[0].get(state) in names}


def log(*args):
    print(*args, flush=True)


async def run(ws, profiles):
    pending = {}
    serial = 0

    async def send(op, state=None, **fields):
        nonlocal serial
        serial += 1
        request_id = str(serial)
        pending[request_id] = (op, state, fields.get("generation"))
        await ws.send(json.dumps(dict(id=request_id, op=op, **fields)))

    policy = Policy()
    generation = None
    available = {}
    last_state = applied = None
    active = False
    await send("model.info")
    await send("subscribe", event="input.stats")
    while True:
        msg = json.loads(await asyncio.wait_for(ws.recv(), 5))
        event = msg.get("event")
        if event == "model.changed":
            generation = None
            active = False
            applied = None
            await send("model.info")
        elif event == "input.stats":
            state = policy.sample(msg["keyboard_kps"], msg["mouse_cps"], msg["idle_ms"])
            if state != last_state:
                log("STATE", state)
                last_state = state
            if generation is None:
                continue
            if state in available:
                await send("expression.set", state, generation=generation,
                           name=available[state], ttl_ms=1500)
                active = True
            elif active:
                await send("expression.clear", state, generation=generation)
                active = False
        elif event is None:
            op, state, target = pending.pop(msg["id"])
            if not msg.get("ok"):
                if msg.get("error") == "stale_model":
                    # The host broadcasts model.changed for every replacement.
                    continue
                if op == "model.info" and msg.get("error") == "no_model":
                    log("NO_MODEL")
                    continue
                if op == "expression.set" and msg.get("error") == "unsupported":
                    if target == generation and available.pop(state, None) is not None:
                        log("UNMAPPED", state)
                    continue
                raise ValueError("request rejected")
            if op == "model.info":
                if any(item[0] == op for item in pending.values()):
                    continue
                data = msg["data"]
                generation = data["generation"]
                available = mapping(profiles, data["expressions"])
                log("MODEL", generation)
                missing = sorted({"focus", "idle", "sleep"} - available.keys())
                if missing:
                    log("UNMAPPED", *missing)
            elif op == "subscribe":
                log("READY")
            elif target == generation and applied != state:
                log("APPLIED" if op == "expression.set" else "CLEARED", state)
                applied = state


async def main(port):
    profiles = json.loads(Path(__file__).with_name("profiles.json").read_text(encoding="utf-8"))
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        token = getpass.getpass("Pairing code: ") if sys.stdin.isatty() else sys.stdin.readline()
    token = token.strip()
    if not token:
        raise ValueError("empty code")
    async with connect(f"ws://127.0.0.1:{port}/plugin", max_size=8192,
                       open_timeout=5, close_timeout=2) as ws:
        await ws.send(json.dumps(dict(op="hello", version=1, token=token)))
        del token
        hello = json.loads(await asyncio.wait_for(ws.recv(), 5))
        needed = {"model.read", "input.stats", "expression.set"}
        if not hello.get("ok") or hello.get("version") != 1 or not needed.issubset(hello["permissions"]):
            log("Check pairing and grant model.read, input.stats and expression.set.")
            return 1
        await run(ws, profiles)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", type=int)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("Invalid port")
    try:
        sys.exit(asyncio.run(main(args.port)))
    except KeyboardInterrupt:
        pass
    except Exception as error:
        log("STOPPED", type(error).__name__)
        sys.exit(1)
