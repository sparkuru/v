import asyncio
import json
import time
import unittest
from websockets.asyncio.server import serve

from bilibili import Danmaku
from live import run


def message(text="你好🌈", key="a", room=123, cmd="DANMU_MSG", age=0):
    meta = [0] * 16
    meta[4] = int(time.time() * 1000) - age * 1000
    meta[15] = dict(extra=json.dumps(dict(id_str=key)))
    return dict(rid=room, payload=dict(cmd=cmd, info=[meta, text, [42, "private"]]))


class TestDanmaku(unittest.TestCase):
    def test_replay(self):
        adapter = Danmaku(123)
        event = message(cmd="DANMU_MSG:4:0")
        self.assertEqual(adapter.request(event, time.time()),
                         dict(id="1", op="bubble.show", text="你好🌈", ttl_ms=5000))
        self.assertIsNone(adapter.request(message(), time.time()))
        self.assertIsNotNone(adapter.request(message(key="b"), time.time()))

    def test_filter(self):
        for event in [message(room=321), message(age=11), message(cmd="SEND_GIFT"),
                      message("SPAM"), message(" "), message("a\nb"), message("猫"*121),
                      dict(rid=123, payload=dict(cmd="DANMU_MSG", info=[[], "x"]))]:
            with self.subTest(event=event):
                self.assertIsNone(Danmaku(123, ["spam"]).request(event, time.time()))

    def test_legacy(self):
        adapter = Danmaku(123)
        event = message()
        event["payload"]["info"][0] = [0, 0, 0, 0, int(time.time()), 987]
        self.assertTrue(adapter.request(event, time.time()))
        self.assertIsNone(adapter.request(event, time.time()))


class TestBridge(unittest.IsolatedAsyncioTestCase):
    async def test_reconnect(self):
        subscriptions, received = [], []

        async def source(ws):
            subscriptions.append(json.loads(await ws.recv()))
            await ws.send(json.dumps(dict(rid=123, payload=dict(cmd="authorized"))))
            await ws.send(json.dumps(message("/clear")))
            if len(subscriptions) == 1:
                await ws.send(json.dumps(message("burst", "b")))
                return
            await ws.send(json.dumps(message("/quit", "c")))
            await ws.wait_closed()

        async def host(ws):
            received.append(json.loads(await ws.recv()))
            await ws.send(json.dumps(dict(ok=True, version=1, permissions=["bubble.show"])))
            async for raw in ws:
                req = json.loads(raw)
                received.append(req)
                await ws.send(json.dumps(dict(id=req["id"], ok=True)))
                if len(received) == 4:
                    await ws.close()

        async with serve(source, "127.0.0.1", 0) as upstream, serve(host, "127.0.0.1", 0) as local:
            url = "ws://127.0.0.1:%d" % upstream.sockets[0].getsockname()[1]
            port = local.sockets[0].getsockname()[1]
            await asyncio.wait_for(run(port, url, Danmaku(123), "test-only"), 5)
        self.assertEqual(subscriptions, [dict(cmd="enter", rid=123, events=["DANMU_MSG"])] * 2)
        self.assertEqual(received[0], dict(op="hello", version=1, token="test-only"))
        self.assertEqual([r["op"] for r in received[1:]], ["bubble.show", "bubble.clear", "bubble.show"])
        self.assertEqual([received[i]["text"] for i in (1, 3)], ["/clear", "/quit"])
        ids = [int(r["id"]) for r in received[1:]]
        self.assertTrue(ids[0] < ids[1] < ids[2])
