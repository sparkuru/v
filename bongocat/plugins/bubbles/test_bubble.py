import asyncio
import json
import sys
import unittest
from pathlib import Path

from websockets.asyncio.server import serve


class BubbleTests(unittest.IsolatedAsyncioTestCase):
    async def exercise(self, grant):
        received = []

        async def host(ws):
            received.append(json.loads(await ws.recv()))
            permissions = ["model.read"] + (["bubble.show"] if grant else [])
            await ws.send(json.dumps(dict(ok=True, version=1, permissions=permissions)))
            async for msg in ws:
                req = json.loads(msg)
                received.append(req)
                await ws.send(json.dumps(dict(event="model.changed", generation=4)))
                await ws.send(json.dumps(dict(id=req["id"], ok=True)))
                if req["op"] == "bubble.clear":
                    await ws.close()

        async with serve(host, "127.0.0.1", 0) as server:
            port = server.sockets[0].getsockname()[1]
            proc = await asyncio.create_subprocess_exec(
                sys.executable, str(Path(__file__).with_name("bubble.py")),
                str(port), "--ttl-ms", "1700", stdin=-1, stdout=-1, stderr=-1)
            try:
                text = "中文🌈" * 40
                proc.stdin.write(("test-only\n\nfoo\tbar\n" + text + "!\n" + text
                                  + "\n/clear\n").encode())
                await proc.stdin.drain()
                await asyncio.wait_for(proc.wait(), 6)
                self.assertEqual(await proc.stderr.read(), b"")
                self.assertEqual(received[0], dict(op="hello", version=1, token="test-only"))
                return received[1:], (await proc.stdout.read()).decode().splitlines()
            finally:
                proc.stdin.close()
                if proc.returncode is None:
                    proc.kill()
                    await proc.wait()

    async def test_permissions(self):
        self.assertEqual(await self.exercise(False), ([], ["DENIED"]))

    async def test_utf8_clear_and_revocation_while_waiting(self):
        requests, output = await self.exercise(True)
        self.assertEqual(requests, [
            dict(id="1", op="bubble.show", text="中文🌈" * 40, ttl_ms=1700),
            dict(id="2", op="bubble.clear")])
        self.assertEqual(output, ["READY", "INVALID", "INVALID", "INVALID",
                                  "QUEUED", "CLEARED", "DISCONNECTED"])


if __name__ == "__main__":
    unittest.main()
