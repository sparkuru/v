"""Bilibili web room connection. Credentials stay on fixed HTTPS origins."""
import asyncio
import hashlib
import http.client
import json
import re
import struct
import time
import zlib
from urllib.parse import urlsplit

from websockets.asyncio.client import connect

from bubble import log

API = "api.bilibili.com"
LIVE = "api.live.bilibili.com"
HEADER = struct.Struct(">IHHII")
LIMIT = 2 * 1024 * 1024


class Refused(Exception):
    """Only constant labels and numeric status codes may be printed."""


class FixedConnect(connect):
    def process_redirect(self, exc):
        return exc


def credentials(raw):
    fields = {}
    raw = raw.strip().removeprefix("Cookie:").strip()
    for part in raw.split(";"):
        name, _, value = part.strip().partition("=")
        if name in ("SESSDATA", "buvid3"):
            if name in fields or not re.fullmatch(r"[!-~]{1,4096}", value):
                raise Refused("INVALID_COOKIE")
            fields[name] = value
    if len(fields) != 2:
        raise Refused("NEED_SESSDATA_AND_BUVID3")
    return fields


def get(host, path, fields, stage):
    if host not in (API, LIVE):
        raise Refused("INVALID_HOST")
    conn = http.client.HTTPSConnection(host, timeout=8)
    try:
        headers = {"Origin": "https://live.bilibili.com", "Referer": "https://live.bilibili.com/",
                   "User-Agent": "BongoCat-Live/1.0"}
        if fields:
            headers["Cookie"] = "; ".join(f"{k}={fields[k]}" for k in ("SESSDATA", "buvid3"))
        conn.request("GET", path, headers=headers)
        response = conn.getresponse()
        if response.status >= 500:
            raise OSError("server unavailable")
        if response.status != 200:
            raise Refused(stage, response.status)
        result = json.loads(response.read(LIMIT))
        code = result.get("code")
        if type(code) is not int or code != 0:
            raise Refused(stage, code if type(code) is int else "INVALID_RESPONSE")
        return result["data"]
    finally:
        conn.close()


def query(room, images):
    # Web API request format per xfgryujk/blivedm (see LICENSE-blivedm.txt).
    indices = (46,47,18,2,53,8,23,32,15,50,10,31,58,3,45,35,
               27,43,5,49,33,9,42,19,29,28,14,39,12,38,41,13)
    keys = "".join(urlsplit(images[k]).path.split("/")[-1].split(".")[0]
                   for k in ("img_url", "sub_url"))
    if len(keys) != 64:
        raise Refused("INVALID_NAV")
    params = f"id={room}&type=0&wts={int(time.time())}"
    mix = "".join(keys[i] for i in indices)
    digest = hashlib.md5((params + mix).encode(), usedforsecurity=False).hexdigest()
    return params + "&w_rid=" + digest


def prepare(fields, requested):
    nav = get(API, "/x/web-interface/nav", fields, "LOGIN_FAILED")
    if nav.get("isLogin") is not True or not nav.get("mid"):
        raise Refused("LOGIN_FAILED")
    log("LOGIN_OK")
    info = get(LIVE, f"/room/v1/Room/room_init?id={requested}", None, "ROOM_FAILED")
    room = info["room_id"]
    if type(room) is not int or room <= 0:
        raise Refused("ROOM_FAILED")
    log("ROOM_OK" if info.get("live_status") == 1 else "ROOM_OFFLINE")
    path = "/xlive/web-room/v1/index/getDanmuInfo?" + query(room, nav["wbi_img"])
    data = get(LIVE, path, fields, "DANMU_FAILED")
    hosts = [h["host"] for h in data["host_list"] if h.get("wss_port") == 443
             and re.fullmatch(r"[a-zA-Z0-9.-]+\.bilibili\.com", h.get("host", ""))]
    if not hosts or not data.get("token"):
        raise Refused("NO_DANMU_SERVER")
    auth = dict(uid=nav["mid"], roomid=room, protover=2, buvid=fields["buvid3"],
                platform="web", type=2, key=data["token"])
    return hosts, auth


def packet(op, body=b""):
    return HEADER.pack(16 + len(body), 16, 1, op, 1) + body


def unpack(raw, nested=False):
    pos = 0
    while pos < len(raw):
        if len(raw) - pos < 16:
            raise ValueError("short header")
        size, offset, version, op, _ = HEADER.unpack_from(raw, pos)
        if not 16 <= offset <= size <= len(raw) - pos:
            raise ValueError("invalid frame")
        body = raw[pos + offset:pos + size]
        pos += size
        if version == 2:
            if nested:
                raise ValueError("nested compression")
            decoder = zlib.decompressobj()
            inner = decoder.decompress(body, LIMIT + 1)
            if len(inner) > LIMIT or not decoder.eof or decoder.unused_data:
                raise ValueError("bad compressed frame")
            yield from unpack(inner, True)
        elif version not in (0, 1):
            raise Refused("UNSUPPORTED_PROTOCOL")
        elif op in (5, 8):
            yield op, json.loads(body)
        elif op == 3:
            yield op, None


async def events(ws, auth):
    await ws.send(packet(7, json.dumps(auth).encode()))
    clock = asyncio.get_running_loop().time
    deadline = clock() + 10
    heartbeat = None
    while True:
        now = clock()
        if now >= deadline:
            raise asyncio.TimeoutError
        if heartbeat is not None and now >= heartbeat:
            await ws.send(packet(2))
            heartbeat = now + 30
        try:
            raw = await asyncio.wait_for(ws.recv(), min(heartbeat or deadline, deadline) - now)
        except asyncio.TimeoutError:
            continue
        for op, data in unpack(raw):
            if op == 8:
                if data.get("code") != 0:
                    raise Refused("ROOM_AUTH_FAILED")
                deadline = clock() + 65
                heartbeat = clock()
                yield {"cmd": "authorized"}
            elif heartbeat is not None:
                if op == 3:
                    deadline = clock() + 65
                elif op == 5 and isinstance(data, dict):
                    yield data


class Direct:
    def __init__(self, fields):
        self.fields = fields
        self.attempt = 0

    async def stream(self, room):
        hosts, auth = await asyncio.to_thread(prepare, self.fields, room)
        host = hosts[self.attempt % len(hosts)]
        self.attempt += 1
        async with FixedConnect(f"wss://{host}/sub", origin="https://live.bilibili.com",
                                open_timeout=8, close_timeout=2, max_size=LIMIT,
                                max_queue=8, compression=None) as ws:
            async for payload in events(ws, auth):
                yield {"rid": room, "payload": payload}
