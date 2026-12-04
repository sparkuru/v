# 使用与开发指南

## 了解项目

- [制作流程](../share/半身图转Live2D桌宠.md)：从角色半身图到可运行模型的步骤与验收。
- [hyw 案例](../share/hyw案例.md)：本例的制作经过、键鼠交互和验证范围。
- [新设备准备](new-device.md)：Docker、PSD2Live 构建和无窗口 MCP 服务。
- [PSD2Live 补丁与构建](psd2live.md)：源码版本、补丁、校验、测试和 Windows 手工步骤。
- `public/hyw/`：hyw 正向与镜像模型、可编辑工程、素材和预览；`Dockerfile`、`hako`、`dev.sh` 是制作环境的入口。

## 运行 hyw demo

`public/hyw/hyw/` 是正向模型，`public/hyw/hyw_mirror/` 是人物镜像模型；两个目录都包含模型清单、纹理、动作、物理和 `vlaina.json` 键鼠绑定。完整包为 `public/hyw/hyw.zip`，可编辑工程为 `public/hyw/project/hyw.psd2live`。

ZIP、MOC3、PSD2Live 工程和 PNG 等素材被 `.gitignore` 排除，普通 Git 副本可能只有部分 JSON 文件。先确认上述文件及纹理齐全；如果缺失，需要另行取得完整模型包，不能把残缺目录当作可运行模型。已有完整展开目录时，可在仓库根目录校验：

```bash
(cd public/hyw && sha256sum --check SHA256SUMS.txt)
```

如果只有 `public/hyw/hyw.zip`，可将其解压到新的工作目录；下面的 `mkdir` 会在目标已存在时停止，避免覆盖：

```bash
mkdir -p .devhome &&
mkdir .devhome/hyw-demo &&
unzip -q public/hyw/hyw.zip -d .devhome/hyw-demo
```

### 在 Vlaina 中查看

1. 确认当前设备已有可用的 Vlaina，找到该版本读取的模型目录。此前使用的 Windows 安装将模型放在 `<Vlaina 安装目录>/UserData/Models/`；具体位置以当前安装为准。
2. 从展开后的模型包完整复制 `hyw/` 或 `hyw_mirror/` 到模型目录，保留其中的相对路径与 `vlaina.json`；已有同名目录时先确认，避免覆盖。
3. 在 Vlaina 选择对应的模型，并关闭宿主的整体镜像。镜像版只镜像人物，按键文字仍保持正向；模型更新后若未变化，重新选择模型或重启应用。
4. 检查待机、眨眼、鼠标跟随，以及 Q、W、E、A、S、D、Space、Shift、Ctrl、Alt 和左右鼠标键的按下与释放。记录实际结果；此前的 SDK 模拟不能代替当前宿主的实测。

`public/hyw/preview/` 可查看已有截图，但截图不能证明当前环境已经成功运行。仓库不包含 Vlaina 应用；如果当前环境无法打开它，说明缺少的条件并给出手工操作步骤。

### 在 BongoCat 自维护版中查看

[BongoCat 本地移植](bongocat.md)提供基于 v1.15.0 的源码、Windows 构建和模型导入步骤。移植版接入了 `hyw` 的键鼠参数和鼠标穿透时的采集窗口；Windows 的模型渲染、真实输入及 OBS/直播姬采集尚待实测。

### 在 PSD2Live 中打开工程

按[新设备准备](new-device.md)准备已获授权的 Docker 和 PSD2Live 环境，并启动 MCP 服务。若服务已经运行，先确认其中没有未保存的工作；`./dev.sh start` 会停止本项目已有的服务容器。

在仓库根目录执行，容器中的 `/app` 对应仓库根目录：

```bash
./dev.sh status
./dev.sh call project_open '{"path":"/app/public/hyw/project/hyw.psd2live"}' --edit
```

如果工程从 ZIP 解压到了 `.devhome/hyw-demo/`，将命令里的路径改为 `/app/.devhome/hyw-demo/project/hyw.psd2live`。打开前保留现有工程；不要通过丢弃未保存修改来强行切换。

hyw 的画布为 1254 × 1254。可在新的输出目录生成静态预览：

```bash
mkdir -p .devhome/work &&
mkdir .devhome/work/hyw-preview &&
./dev.sh call view_render_model '{"viewport":{"mode":"canvas_rect","left":0,"top":0,"width":1254,"height":1254},"target_long_edge":1024,"background":"checkerboard"}' --out /app/.devhome/work/hyw-preview
```

PSD2Live 的静态预览与 Vlaina 的运行结果分别验证。`project/hyw-unverified.cmo3` 是第三方工具生成的候选，尚未在官方 Cubism Editor 中原生重开验证。

## 制作自己的模型

1. 准备有权使用的角色图或分层 PSD，确定目标宿主、动作、方向和键鼠需求；保留原图及工作副本。
2. 按[素材拆层与补绘](../share/imagegen拆层与补绘.md)准备同画布图层和遮挡底画；如果使用 imagegen，先确认当前 Agent 环境提供该工具。
3. 用 PSD2Live 导入图层，生成并调整网格、变形器、参数、动作和物理，保存并重开 `.psd2live`，再导出运行模型。完整过程见[制作流程](../share/半身图转Live2D桌宠.md)。
4. 按需配置键鼠和镜像，参考[按键与镜像制作补充](../share/按键与镜像制作补充.md)，并在实际目标宿主检查姿态、输入和释放。修改后的工程、预览和模型分别保存。

需要复现项目使用的 PSD2Live 修复时，可从仓库根目录执行下面的检查；缓存缺失时会联网下载源码并在临时目录试打补丁，不安装应用。具体版本和构建步骤见[补丁与构建](psd2live.md)。

```bash
./live2d-cubism/install-psd2live.sh --check-only
```
