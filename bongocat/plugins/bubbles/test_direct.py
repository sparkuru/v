import asyncio
import contextlib
import io
import json
import time
import unittest
import zlib
from unittest.mock import patch

from websockets.asyncio.server import serve

import direct
from bilibili import Danmaku
from live import run


class TestLogin(unittest.TestCase):
    def test_cookie(self):
        fields = direct.credentials("Cookie: ignored=third; SESSDATA=fake%2C=; buvid3=device")
        self.assertEqual(fields, {"SESSDATA": "fake%2C=", "buvid3": "device"})
        for value in ("", "SESSDATA=x", "SESSDATA=a\r\nb; buvid3=x",
                      "SESSDATA=a; SESSDATA=b; buvid3=x"):
            with self.assertRaises(direct.Refused):
                direct.credentials(value)

    def test_expired(self):
        with patch("direct.get", return_value={"isLogin": False}) as api:
            with self.assertRaisesRegex(direct.Refused, "LOGIN_FAILED"):
                direct.prepare({}, 123)
            self.assertEqual(api.call_count, 1)

    def test_redirect(self):
        with patch("direct.http.client.HTTPSConnection") as cls:
            cls.return_value.getresponse.return_value.status = 302
            with self.assertRaises(direct.Refused):
                direct.get(direct.API, "/", dict(SESSDATA="fake", buvid3="x"), "LOGIN_FAILED")
            self.assertEqual(cls.call_count, 1)

    def test_bounds(self):
        for raw in (bytes(16), direct.packet(5, b"{}")[:-1],
                    direct.HEADER.pack(17, 16, 2, 5, 1) + b"x"):
            with self.assertRaises(ValueError):
                list(direct.unpack(raw))


class TestChain(unittest.IsolatedAsyncioTestCase):
    async def test_chain(self):
        fields = dict(SESSDATA="fake-session", buvid3="device")
        api = [dict(isLogin=True, mid=77, wbi_img=dict(img_url="a"*32, sub_url="b"*32)),
               dict(room_id=456, live_status=1),
               dict(host_list=[dict(host="example.bilibili.com", wss_port=443)], token="room-token")]
        received, sent = [], []

        class Socket:
            async def __aenter__(self):
                return self

            async def __aexit__(self, *exc):
                pass

            async def send(self, raw):
                sent.append(raw)

            async def recv(self):
                if len(sent) == 1:
                    return direct.packet(8, b'{"code":0}')
                if len(sent) == 2:
                    sent.append(b"received")
                    info = [[0, 0, 0, 0, int(time.time())], "你好"]
                    msg = direct.packet(5, json.dumps(dict(cmd="DANMU_MSG", info=info)).encode())
                    body = zlib.compress(msg + msg)
                    return direct.packet(3) + direct.HEADER.pack(16+len(body), 16, 2, 5, 1) + body
                await asyncio.Future()

        async def host(ws):
            received.append(json.loads(await ws.recv()))
            await ws.send(json.dumps(dict(ok=True, version=1, permissions=["bubble.show"])))
            received.append(json.loads(await ws.recv()))
            await ws.send(json.dumps(dict(id="1", ok=True)))
            await ws.close()

        output = io.StringIO()
        async with serve(host, "127.0.0.1", 0) as server:
            with patch("direct.get", side_effect=api) as calls, patch("direct.FixedConnect", return_value=Socket()), contextlib.redirect_stdout(output):
                await asyncio.wait_for(run(server.sockets[0].getsockname()[1], direct.Direct(fields),
                                           Danmaku(123), "pair-test"), 4)
        self.assertIsNone(calls.call_args_list[1].args[2])
        self.assertIn("id=456&type=0", calls.call_args_list[2].args[1])
        self.assertEqual(json.loads(sent[0][16:])["roomid"], 456)
        self.assertEqual(sent[1], direct.packet(2))
        self.assertEqual(received[1]["text"], "你好")
        self.assertIn("AUTHORIZED", output.getvalue())
        self.assertNotIn("fake-session", str(sent) + str(received) + output.getvalue())
        self.assertNotIn("room-token", str(received) + output.getvalue())
