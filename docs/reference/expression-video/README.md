# BongoCat 多表情对比实录

让每个表情走同一条鼠标路线，按章节比较同一方位的脸、头发和肩颈。左侧保留模型全貌，右侧放大脸部并显示实测鼠标位置。已有原片和轨迹时，直接跳到第 3 步。

基准为 dev 上的 hyw 2.1.0。原片分两批录制，本目录的脚本把两批合并为一次任务。无需新增模型编号。

## 1. 在 dev 录制

- 使用已登录、未锁屏的 dev 桌面，主屏为 2780 × 1518。录制期间会显示置顶浅色背景并移动真实鼠标，预留约 3 分钟，暂停其他输入和弹窗。正常结束时恢复鼠标位置。
- 使用本仓库支持 CI 场景参数的 BongoCat，程序位于 `%LOCALAPPDATA%\Programs\BongoCat\BongoCat.exe`。确认 `%APPDATA%\BongoCat\BongoCat` 下已有 `session.json` 和 `custom-models\hyw-2.1.0\hyw.model3.json`。
- 在 dev 用户目录下新建无空格目录，例如 `AppData/Local/Temp/hywMovie-01`。放入 [record.ps1](record.ps1)、[expressions.json](expressions.json) 和支持 gdigrab、libx264 的 Windows 版 `ffmpeg.exe`。每次重录换空目录，避免混入旧片。

在 dev 的 PowerShell 中运行以下命令。SSH 登录后也可执行，脚本会创建临时计划任务进入交互桌面，结束后注销任务。

```powershell
Set-Location "$env:LOCALAPPDATA\Temp\hywMovie-01"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\record.ps1
```

脚本复制模型和会话到独立的 `take` 目录，每章重启测试实例，避免表情残留。默认章用 `idle`，其余章按名称在模型完整的 Expressions 数组里找从零开始的索引，传入 `expression-N`。跳过 Input 开头的键鼠绑定，保留全局鼠标输入和自然眨眼。

每章录制窗口中心的 960 × 1000 区域，隐藏系统指针。起始居中 300 ms，随后每个目标分配 800 ms，前 448 ms 平滑移动，余下时间停留，最后回中保持到 8.6 秒。

**中心 → 左 → 右 → 上 → 下 → 左上 → 右下 → 右上 → 左下 → 中心**

横纵坐标分别取屏幕宽高的 6%、50%、94%。检查 `log.txt` 中有 14 条 OK，每章都有 `clipN.mp4` 和 `ptsN.csv`，N 从 0 到 13。CSV 无表头，三列依次为经过毫秒数、实际屏幕 X、实际屏幕 Y。失败时先看日志、`ff*.log` 和 `take/live2d-audit.txt`。

## 2. 把素材取回 Linux

将上述 14 对文件复制到同一个空目录。只需视频和 CSV，无需复制会话配置。若通过 dev 的 SSH 通道传大文件遇到截断，可从仓库根目录执行以下命令。先确认连接配置指向录制时的 dev 用户。

```bash
flow="$PWD/docs/reference/expression-video"
mkdir -p /tmp/hyw-review-01
cd /tmp/hyw-review-01
PROFILE=/tmp/tmp/ssh.json bash "$flow/fetch.sh" AppData/Local/Temp/hywMovie-01
```

[fetch.sh](fetch.sh) 依赖本机 remote-server-task 的 sshx 和 GNU stat。它上传 [splitfilm.ps1](splitfilm.ps1)，每 200000 字节分块，按数字顺序取回拼接并核对总字节数。验收完成后可清理两端本次生成的 chunk 文件和远端临时副本。

## 3. 合成与验收

Linux 需要 Python 3、FFmpeg、ffprobe、libx264、ASS 字幕滤镜和文泉驿正黑、DejaVu Sans 字体。Python 只用标准库。以下命令从仓库根目录开始，素材目录按实际路径替换。合成会覆盖该目录中的同名中间文件和成片。

```bash
flow="$PWD/docs/reference/expression-video"
cd /tmp/hyw-review-01
python3 "$flow/render.py"
ffprobe -v error -show_entries stream=codec_name,width,height,r_frame_rate,nb_frames,duration:chapter=start_time,end_time:chapter_tags=title -of compact hyw-expressions.mp4
```

[render.py](render.py) 在每章第 950 ms 起每隔 800 ms 检查一次停留坐标，与首章逐点比对。每段至少需要 101 个采样点，末次采样须晚于 8450 ms。轨迹图使用约 80 ms 的经验偏移，适合比较方位，不能用于测量输入延迟。每章应有 258 帧，短 1 至 3 帧时复制末帧补齐，其他异常需排查重录。

| 检查项 | hyw 2.1.0 基准 |
| --- | --- |
| 成片 | `hyw-expressions.mp4`，H.264，1600 × 1000，30 fps，无声 |
| 章节 | 默认和 13 个表情，共 14 章，每章 8.6 秒，共 120.4 秒、3612 帧 |
| 总览 | `summary.jpg`，每章取第 24 帧（从零计）的脸部放大区 |

先看总览确认表情顺序、中文字体、裁切和嘴周色差。再跳到不同章节的相同时间点，核对轨迹点确实走完十个位置。重点看 Smile 嘴角和肤色、闭眼时眼线与瞳孔、左右转头时耳后发髻与颈部接缝，以及肩膀是否随头整体拉扯。自然眨眼的时刻可能不同，需看连续帧。

## 换模型或设备

- 新增表情时保留 Neutral 在首位，其余按模型顺序更新 JSON，英文名大小写须一致。出现 `Expression order changed` 时先核对清单。
- 换模型时同步修改录制脚本中的模型目录、文件名、当前模型和启动参数，以及合成脚本中的版本文案。保留每次使用的表情清单与素材配套存档。
- 换屏幕或缩放时一并检查录制脚本的分辨率保护、初始中心、窗口位置和采集区域，以及合成脚本的轨迹换算、屏幕标注和裁切。基准脸部框为原片左上角起 (342, 236)，宽 416、高 320。脸部偏移时可只调裁切后重新合成，原片已截掉的部分需要重录。
