"""Send plain text lines to a paired local BongoCat host."""

import argparse
import asyncio
import getpass
import json
import queue
import sys
import threading
import unicodedata
import warnings

from websockets.asyncio.client import connect


def log(*args):
    print(*args, flush=True)


def read_lines(stream, lines):
    try:
        for line in stream:
            lines.put(line.rstrip("\r\n"))
    except (OSError, UnicodeError):
        lines.put(ValueError("invalid input"))
    finally:
        lines.put(None)


async def response(ws, request_id):
    while True:
        msg = json.loads(await ws.recv())
        if msg.get("event") == "model.changed":
            continue
        if msg.get("id") != request_id:
            raise ValueError("unexpected response")
        return msg


async def session(ws, token, lines, ttl):
    await ws.send(json.dumps(dict(op="hello", version=1, token=token)))
    del token
    hello = json.loads(await asyncio.wait_for(ws.recv(), 5))
    if not (hello.get("ok") and hello.get("version") == 1
            and "bubble.show" in hello.get("permissions", [])):
        log("DENIED")
        return 1
    log("READY")
    serial = 0
    while True:
        if ws.state.name == "CLOSED":
            log("DISCONNECTED")
            return 1
        try:
            text = lines.get_nowait()
        except queue.Empty:
            await asyncio.sleep(0.04)
            continue
        if isinstance(text, Exception):
            raise text
        if text is None or text == "/quit":
            return 0
        clear = text == "/clear"
        if not clear and (not text.strip() or len(text) > 120 or any(
                unicodedata.category(c) in ("Cc", "Cs") for c in text)):
            log("INVALID")
            continue
        serial += 1
        req = dict(id=str(serial), op="bubble.clear" if clear else "bubble.show")
        if not clear:
            req.update(text=text, ttl_ms=ttl)
        await ws.send(json.dumps(req))
        reply = await asyncio.wait_for(response(ws, req["id"]), 5)
        if not reply.get("ok"):
            log("REJECTED")
        else:
            log("CLEARED" if clear else "QUEUED")


async def main(port, ttl):
    lines = queue.Queue(maxsize=32)
    if sys.stdin.isatty():
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            token = getpass.getpass("Pairing code: ")
        stream = open(sys.stdin.fileno(), encoding=sys.stdin.encoding, closefd=False)
    else:
        # A private stream lets the process exit on revocation during a pipe read.
        stream = open(sys.stdin.fileno(), encoding="utf-8-sig", closefd=False)
        token = stream.readline()
    if not token.strip():
        log("DENIED")
        return 1
    async with connect(f"ws://127.0.0.1:{port}/plugin", max_size=8192,
                       open_timeout=5, close_timeout=2) as ws:
        threading.Thread(target=read_lines, args=(stream, lines), daemon=True).start()
        return await session(ws, token.strip(), lines, ttl)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", type=int)
    parser.add_argument("--ttl-ms", type=int, default=5000)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535 or not 1000 <= args.ttl_ms <= 10000:
        parser.error("Port must be 1-65535 and TTL 1000-10000 ms")
    try:
        sys.exit(asyncio.run(main(args.port, args.ttl_ms)))
    except KeyboardInterrupt:
        pass
    except Exception as exc:
        log("STOPPED", type(exc).__name__)
        sys.exit(1)
