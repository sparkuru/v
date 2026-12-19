# BongoCat

Windows 桌宠。角色会随键鼠操作切换表情，也能用气泡显示 B 站直播间的文字弹幕。

基于 [vladelaina/BongoCat v1.15.0](https://github.com/vladelaina/BongoCat/releases/tag/v1.15.0) 修改。另见[上游 README](BongoCat-README.md) 和[本地修改说明](LOCAL_CHANGES.md)。

## 功能与进度

- [x] 修复设置窗口白屏和切换模型时崩溃的问题
- [x] 支持后台键鼠输入，为兼容模型提供 15 路键鼠参数
- [x] 通过本地 WebSocket 服务独立配对两个插件
- [x] 根据操作速度切换表情，使用原生窗口显示文字气泡
- [x] 接收 B 站普通文字弹幕，支持屏蔽词、去重、限流和断线重连
- [ ] 用真实账号验证弹幕接收和直播姬同时采集桌宠与气泡的效果
- [ ] 随桌宠自动启动已授权的插件

## 整体架构

```text
BongoCat.exe · 本地 WebSocket 服务
├── 插件 1 · 操作速度反馈    键鼠速率 → 角色表情
└── 插件 2 · B 站弹幕       直播间消息 → 文字气泡

直播姬预览
├── BongoCat - Capture      桌宠画面
└── BongoCat - Bubble       当前气泡
```

两个插件可单独使用，也可同时运行。桌宠和气泡是两个独立窗口，开播前请在直播姬预览中确认两者都能看到。

## 快速使用

1. 启动本项目构建的 `BongoCat.exe`，选择模型。自行编译请看 [Windows 构建指南](../docs/bongocat.md)。
2. 打开「通用设置 → 本地插件」，开启「允许插件读取模型信息」。记下页面显示的端口号，例如 `ws://127.0.0.1:54096/plugin` 中的 `54096`。
3. 按需启动下方插件。从源码运行时，需要 Python 3.10 或更高版本，先执行 `python -m pip install websockets==13.1`。在 `bongocat/` 目录下为每个插件分别打开一个终端。

### 获取桌宠配对码

在空闲插件槽位选择对应权限，点击「配对 → 复制配对码」。当插件提示 `Pairing code` 时粘贴，看到 `READY` 即配对成功。

配对码 **60 秒内有效，只能使用一次**。重启桌宠后，需要重新开启插件服务、核对端口并分别配对。

### 插件 1 · 操作速度反馈

选择「速率与表情」权限。把下面的端口换成实际值。

```powershell
python plugins/activity/activity.py 54096
```

快速操作时角色进入专注状态，空闲 10 秒后发呆，60 秒后犯困。详见[表情映射与触发条件](plugins/activity/README.md)。

### 插件 2 · B 站直播弹幕

选择「文字气泡」权限。使用便携包时双击 `Start.cmd`，从源码启动则运行以下命令。

```powershell
python plugins/bubbles/start.py
```

按提示输入直播间号、桌宠端口和可选的屏蔽词。

**获取 B 站登录信息**

1. 用 Chrome 或 Edge 登录 B 站，打开直播间。按 F12，进入「应用程序 → 存储 → Cookies」。
2. 选择 `https://live.bilibili.com`，找到 `SESSDATA` 和 `buvid3` 的值。
3. 在插件的隐藏输入提示下填写 `SESSDATA=登录值; buvid3=设备值`。下一步提示 `Pairing code` 时，再粘贴桌宠配对码。

经常使用时，可将[配置模板](plugins/bubbles/config.example.json)复制为 `start.py` 同目录下的 `config.json`。在 `cookie` 中分别填写两个值，建议将 `pairing_code` 留空。**配置文件会明文保存登录信息，请勿分享。** 不想保存时将两个值留空，启动时再输入。

看到 `LOGIN_OK` 表示登录有效，`AUTHORIZED` 表示弹幕连接成功，`QUEUED` 表示桌宠已接收一条消息。详见[配置与排障](plugins/bubbles/README.md)。

## 许可

程序源码沿用上游的 [AGPL-3.0-only](LICENSE)。[上游内置素材](resources/assets/LICENSE-MIT)、个人模型和 Cubism SDK 的许可范围见[许可说明](LOCAL_CHANGES.md)。
