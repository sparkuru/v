"""Pair two clients through the real SDL host adapter and diagnostic model."""
import asyncio
import json
import sys

from websockets.asyncio.client import connect
from plugin_transport import expect_disconnect


async def exercise(host):
    port = int(await host.stdout.readline())
    url = f"ws://127.0.0.1:{port}/plugin"
    async with connect(url) as first, connect(url) as second:
        for client in (first, second):
            code = (await host.stdout.readline()).decode().strip()
            await client.send(json.dumps(dict(op="hello", version=1, token=code)))
            assert json.loads(await client.recv())["permissions"] == ["model.read"]
            host.stdin.write(b"p")

        await first.send('{"id":"1","op":"model.info"}')
        host.stdin.write(b"p")
        assert json.loads(await first.recv())["error"] == "no_model"
        host.stdin.write(b"m")
        for client in (first, second):
            event = json.loads(await client.recv())
            assert event["event"] == "model.changed"
        host.stdin.write(b"r")
        await expect_disconnect(first)
        host.stdin.write(b"p")
        await second.send('{"id":"1","op":"model.info"}')
        host.stdin.write(b"p")
        data = json.loads(await second.recv())["data"]
        assert data["generation"] == event["generation"]
        assert len(data["expressions"]) == 3
        assert data["motions"] and all(x.startswith("CAT_motion ") for x in data["motions"])
        host.stdin.close()
        assert await asyncio.wait_for(host.wait(), 2) == 0
        await expect_disconnect(second)
    try:
        await asyncio.open_connection("127.0.0.1", port)
    except ConnectionRefusedError:
        return
    raise AssertionError("listener remained open")


async def main():
    host = await asyncio.create_subprocess_exec(
        sys.argv[1], stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE
    )
    try:
        await asyncio.wait_for(exercise(host), 10)
    finally:
        if host.returncode is None:
            host.kill()
            await host.wait()


if __name__ == "__main__":
    asyncio.run(main())
