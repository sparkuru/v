"""Convert blive-ws room events into BongoCat bubble requests."""
from collections import OrderedDict
import json
import unicodedata


class Danmaku:
    """Keep one instance per authorized room across transport reconnects."""

    def __init__(self, room_id, blocked=()):
        if type(room_id) is not int or room_id <= 0:
            raise ValueError("expected a positive room ID")
        self.room_id = room_id
        self.blocked = tuple(word.casefold() for word in blocked if word)
        self.seen = OrderedDict()
        self.serial = 0

    def next_id(self):
        self.serial += 1
        return str(self.serial)

    def request(self, event, now):
        """Return a request or None. now is Unix time in seconds."""
        if not isinstance(event, dict) or type(event.get("rid")) is not int:
            return None
        if event["rid"] != self.room_id:
            return None
        data = event.get("payload")
        if not isinstance(data, dict):
            return None
        cmd = data.get("cmd")
        if not isinstance(cmd, str) or cmd.partition(":")[0] != "DANMU_MSG":
            return None
        info = data.get("info")
        if not isinstance(info, list) or len(info) < 2:
            return None
        meta, text = info[:2]
        if not isinstance(meta, list) or len(meta) < 5:
            return None
        timestamp = meta[4]
        if type(timestamp) is not int:
            return None
        if timestamp > 10**12:
            timestamp //= 1000
        if not now - 10 <= timestamp <= now + 5:
            return None
        if not isinstance(text, str) or not text.strip() or len(text) > 120:
            return None
        if any(unicodedata.category(c) in ("Cc", "Cs") for c in text):
            return None
        folded = text.casefold()
        if any(word in folded for word in self.blocked):
            return None
        # Modern clients include a unique id in the serialized extra object.
        extra = meta[15].get("extra") if len(meta) > 15 and isinstance(meta[15], dict) else None
        if isinstance(extra, str):
            try:
                extra = json.loads(extra)
            except (ValueError, RecursionError):
                extra = None
        mid = extra.get("id_str") if isinstance(extra, dict) else None
        if isinstance(mid, str) and 0 < len(mid) <= 128 and mid != "0":
            key = mid
        else:
            nonce = meta[5] if len(meta) > 5 and type(meta[5]) is int else None
            key = (meta[4], nonce, hash(text))
        if key in self.seen:
            return None
        self.seen[key] = None
        if len(self.seen) > 4096:
            self.seen.popitem(last=False)
        # Never pass audience input through the interactive /clear or /quit parser.
        return dict(id=self.next_id(), op="bubble.show", text=text, ttl_ms=5000)
