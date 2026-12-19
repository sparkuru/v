# BongoCat

A Windows desktop pet that reacts to keyboard and mouse activity and displays Bilibili chat in speech bubbles.

Based on [vladelaina/BongoCat v1.15.0](https://github.com/vladelaina/BongoCat/releases/tag/v1.15.0). See the [original README](BongoCat-README.md) and [local changes](LOCAL_CHANGES.md).

## features

- fixes
  - [x] Settings window rendering and crashes when switching models
- extensions
  - [x] Background input and 15 key and mouse parameters for compatible models
  - [x] Local WebSocket server with two independently paired plugins
  - [x] Activity-based expressions and native speech bubbles
  - [x] Bilibili chat client with filtering, deduplication and reconnects
  - [ ] Verify live chat and bubble capture together in Bilibili Livehime (直播姬)
  - [ ] Start paired plugins automatically with the pet

## architecture

```text
BongoCat.exe · local WebSocket server
├── Slot 1 · activity plugin     input rates → expressions
└── Slot 2 · Bilibili plugin     live chat → speech bubbles

Livehime preview
├── BongoCat - Capture           pet
└── BongoCat - Bubble            current message
```

Either plugin can run alone. The pet and bubble use separate windows. Check that both appear in the stream preview before going live.

## usage

1. Start `BongoCat.exe` from this build and choose a model. See the [Windows build guide](../docs/bongocat.md) to build from source.
2. Open **通用设置 → 本地插件** and enable **允许插件读取模型信息**. Note the port in `ws://127.0.0.1:54096/plugin`. Replace `54096` below with your port.
3. Run each plugin in its own terminal from `bongocat/`. The scripts require Python 3.10+ and `python -m pip install websockets==13.1`.

### pairing token

Select the permission for an empty slot, then click **配对 → 复制配对码**. Paste the code at the plugin's **Pairing code** prompt. Each code works once and expires after 60 seconds. `READY` confirms pairing.

After restarting BongoCat, enable plugins again, check the port and pair each plugin again.

### plugin 1 · activity feedback

Choose **速率与表情**. The pet looks focused during rapid input, idle after 10 seconds and sleepy after 60 seconds. [Model profiles and thresholds](plugins/activity/README.md)

```powershell
python plugins/activity/activity.py 54096
```

### plugin 2 · Bilibili chat

Choose **文字气泡**. Run the launcher below or double-click `Start.cmd` in the portable plugin package. Enter the room ID, port and optional blocked words when prompted.

```powershell
python plugins/bubbles/start.py
```

**Bilibili login** — Sign in to your own live room in Chrome or Edge. Press **F12 → Application → Storage → Cookies**, select `https://live.bilibili.com` and find `SESSDATA` and `buvid3`. At the hidden Cookie prompt, enter `SESSDATA=<value>; buvid3=<value>`. Use the separate BongoCat pairing code when prompted next.

For repeat use, copy [config.example.json](plugins/bubbles/config.example.json) to `config.json` beside `start.py`. Fill in the two cookie values separately and leave `pairing_code` blank. **The file stores credentials in plain text.** Keep it private or leave the values blank for hidden input.

`LOGIN_OK` confirms login, `AUTHORIZED` confirms the chat connection and `QUEUED` means the pet accepted a message. [Configuration and troubleshooting](plugins/bubbles/README.md)

## license

Code follows upstream [AGPL-3.0-only](LICENSE). [Upstream artwork](resources/assets/LICENSE-MIT), personal models and the Cubism SDK have [separate terms](LOCAL_CHANGES.md).
