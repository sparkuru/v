"""Portable launcher. Read optional settings beside this file, never from cwd."""
import asyncio
import getpass
import json
from pathlib import Path
import re
import sys
import warnings

from bilibili import Danmaku
from bubble import log
from direct import Direct, Refused, credentials
from live import run

CONFIG = Path(__file__).with_name("config.json")
KEYS = {"room", "port", "blocked", "cookie", "pairing_code"}


def load(path):
    try:
        with path.open(encoding="utf-8-sig") as stream:
            data = json.load(stream)
    except FileNotFoundError:
        return {}
    except (OSError, ValueError, RecursionError):
        raise Refused("CONFIG_READ_ERROR") from None
    if not isinstance(data, dict) or data.keys() - KEYS:
        raise Refused("INVALID_CONFIG_KEYS")
    if "blocked" in data and (not isinstance(data["blocked"], list)
                              or any(not isinstance(s, str) for s in data["blocked"])):
        raise Refused("INVALID_BLOCKED")
    cookie = data.get("cookie", {})
    if (not isinstance(cookie, dict) or cookie.keys() - {"SESSDATA", "buvid3"}
            or any(not isinstance(value, str) for value in cookie.values())):
        raise Refused("INVALID_COOKIE_CONFIG")
    if not isinstance(data.get("pairing_code", ""), str):
        raise Refused("INVALID_PAIRING_CODE")
    data.setdefault("blocked", [])
    return data


def number(data, key, prompt, maximum):
    value = data[key] if key in data else input(prompt).strip()
    if isinstance(value, str) and re.fullmatch(r"[0-9]{1,16}", value):
        value = int(value)
    if type(value) is not int or not 1 <= value <= maximum:
        raise Refused("INVALID_" + key.upper())
    return value


def hidden(prompt):
    if not sys.stdin.isatty():
        raise Refused("INTERACTIVE_TERMINAL_REQUIRED")
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        return getpass.getpass(prompt).strip()


def main(path=CONFIG):
    data = load(path)
    room = number(data, "room", "Bilibili room ID: ", 2**53 - 1)
    port = number(data, "port", "BongoCat plugin port: ", 65535)
    words = data.get("blocked")
    if words is None:
        words = input("Blocked words (comma-separated, optional): ").split(",")
    adapter = Danmaku(room, [word.strip() for word in words if word.strip()])
    if data:
        cookie = data.pop("cookie", {})
        fields = {}
        for key in ("SESSDATA", "buvid3"):
            value = cookie.get(key, "").strip() or hidden(f"{key} (hidden): ")
            if not re.fullmatch(r"[!-~]{1,4096}", value) or ";" in value:
                raise Refused("INVALID_COOKIE")
            fields[key] = value
        source = Direct(fields)
    else:
        source = Direct(credentials(hidden("SESSDATA=...; buvid3=... (hidden): ")))
    code = data.pop("pairing_code", "").strip()
    for _ in range(2):
        configured = bool(code)
        code = code or hidden("Pairing code: ")
        if not re.fullmatch(r"[0-9a-f]{32}", code):
            raise Refused("INVALID_PAIRING_CODE")
        result = asyncio.run(run(port, source, adapter, code))
        if result != 2 or not configured or not sys.stdin.isatty():
            return result
        log("NEW_PAIRING_CODE_REQUIRED")
        code = ""


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Refused as exc:
        log(*exc.args)
        sys.exit(1)
    except KeyboardInterrupt:
        pass
    except Exception as exc:
        log("STOPPED", type(exc).__name__)
        sys.exit(1)
