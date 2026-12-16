"""Exercise the actual loopback listener independently of SDL and Cubism."""
import asyncio
import sys

from websockets.asyncio.client import connect
from websockets.exceptions import ConnectionClosed, InvalidHandshake


async def expect_disconnect(client):
    try:
        await asyncio.wait_for(client.recv(), 7)
    except ConnectionClosed:
        return
    raise AssertionError("unexpected application data")


async def exercise(url):
    for target, options in [(url + "?query", {}), (url, {"origin": "null"})]:
        try:
            async with connect(target, **options):
                raise AssertionError("unexpected upgrade")
        except (InvalidHandshake, EOFError, OSError):
            pass

    async with connect(url) as good:
        for invalid in ["revoke", "overflow", b"binary", ["a" * 8192, "b"]]:
            async with connect(url) as other:
                await other.send(invalid)
                await expect_disconnect(other)
            await good.send(["a" * 4096, "b" * 4096])
            assert await good.recv() == "a" * 4096 + "b" * 4096

        async with connect(url) as idle:
            await expect_disconnect(idle)


async def main():
    process = await asyncio.create_subprocess_exec(
        sys.argv[1], stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE
    )
    try:
        port = int(await process.stdout.readline())
        url = f"ws://127.0.0.1:{port}/plugin"
        await exercise(url)
        async with connect(url) as active:
            await active.send("ready")
            assert await active.recv() == "ready"
            process.stdin.close()
            assert await asyncio.wait_for(process.wait(), 2) == 0
            await expect_disconnect(active)
    finally:
        if process.returncode is None:
            process.kill()
            await process.wait()


if __name__ == "__main__":
    asyncio.run(main())
