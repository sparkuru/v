"""Forward a Bilibili room to a paired local BongoCat."""
import argparse
import asyncio
import getpass
import json
import re
import sys
import time
import warnings
from urllib.parse import urlsplit

from websockets.asyncio.client import connect
from websockets.exceptions import WebSocketException

from bilibili import Danmaku
from bubble import log, response
from direct import Direct, FixedConnect, Refused, credentials


def endpoint(value):
    url = urlsplit(value)
    local = url.hostname in ("127.0.0.1", "::1", "localhost")
    if (not url.hostname or url.username is not None or url.fragment
            or not (url.scheme == "wss" or (local and url.scheme == "ws"))):
        raise argparse.ArgumentTypeError("Use wss:// or a loopback ws:// address")
    return value


async def submit(host, request):
    await host.send(json.dumps(request))
    reply = await asyncio.wait_for(response(host, request["id"]), 5)
    if not reply.get("ok"):
        raise RuntimeError("host rejected request")


async def proxy(source, room):
    async with connect(source, open_timeout=8, close_timeout=2,
                       max_size=65536, max_queue=8) as upstream:
        await upstream.send(json.dumps(dict(cmd="enter", rid=room,
                                            events=["DANMU_MSG"])))
        log("SUBSCRIBING")
        async for raw in upstream:
            try:
                event = json.loads(raw)
            except (ValueError, RecursionError):
                continue
            yield event


async def forward(host, source, adapter):
    delay = 1
    next_send = 0
    while True:
        started = time.monotonic()
        try:
            stream = (source.stream(adapter.room_id) if isinstance(source, Direct)
                      else proxy(source, adapter.room_id))
            async for event in stream:
                if not isinstance(event, dict) or event.get("rid") != adapter.room_id:
                    continue
                if "error" in event:
                    log("ROOM_ERROR")
                    break
                if event.get("payload") == {"cmd": "authorized"}:
                    log("AUTHORIZED")
                    continue
                request = adapter.request(event, time.time())
                if request and time.monotonic() >= next_send:
                    try:
                        await submit(host, request)
                    except (OSError, WebSocketException) as error:
                        raise RuntimeError("host disconnected") from error
                    next_send = time.monotonic() + 1
                    log("QUEUED")
        except (OSError, WebSocketException, TimeoutError):
            pass
        await submit(host, dict(id=adapter.next_id(), op="bubble.clear"))
        if time.monotonic() - started >= 60:
            delay = 1
        log("RECONNECT", delay)
        await asyncio.sleep(delay)
        delay = min(delay * 2, 30)


async def run(port, source, adapter, token):
    async with FixedConnect(f"ws://127.0.0.1:{port}/plugin", max_size=8192,
                       open_timeout=5, close_timeout=2) as host:
        await host.send(json.dumps(dict(op="hello", version=1, token=token)))
        del token
        hello = json.loads(await asyncio.wait_for(host.recv(), 5))
        if not (hello.get("ok") and hello.get("version") == 1
                and "bubble.show" in hello.get("permissions", [])):
            log("DENIED")
            return 2
        log("READY")
        sender = asyncio.create_task(forward(host, source, adapter))
        closed = asyncio.create_task(host.wait_closed())
        try:
            await asyncio.wait((sender, closed), return_when=asyncio.FIRST_COMPLETED)
            if sender.done():
                sender.result()
        finally:
            for task in (sender, closed):
                task.cancel()
            await asyncio.gather(sender, closed, return_exceptions=True)
        log("DISCONNECTED")
        return 1


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("room", type=int)
    parser.add_argument("port", type=int)
    parser.add_argument("--source", type=endpoint, help="use a proxy instead of local Cookie input")
    parser.add_argument("--block", action="append", default=[])
    args = parser.parse_args()
    if not 1 <= args.port <= 65535 or not 0 < args.room < 2**53:
        parser.error("Invalid port or room ID")
    try:
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            source = args.source
            if source is None:
                if not sys.stdin.isatty():
                    raise Refused("INTERACTIVE_TERMINAL_REQUIRED")
                source = Direct(credentials(getpass.getpass("SESSDATA=...; buvid3=... (hidden): ")))
            code = getpass.getpass("Pairing code: ") if sys.stdin.isatty() else sys.stdin.readline()
        if isinstance(source, Direct) and not re.fullmatch(r"[0-9a-f]{32}", code.strip()):
            raise Refused("INVALID_PAIRING_CODE")
        if not code.strip():
            sys.exit(1)
        sys.exit(asyncio.run(run(args.port, source, Danmaku(args.room, args.block), code.strip())))
    except Refused as exc:
        log(*exc.args)
        sys.exit(1)
    except KeyboardInterrupt:
        pass
    except Exception as exc:
        log("STOPPED", type(exc).__name__)
        sys.exit(1)
