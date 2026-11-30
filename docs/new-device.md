# 在新设备上准备制作环境

本流程使用 Docker 构建 PSD2Live 3.8.4 的本地修正版，并通过无窗口 MCP 让 Agent 操作工作区。宿主机需要 Bash、可用的 Docker 及其使用权限，无须另行安装 JDK、Gradle 或 Python；首次构建需要访问 Docker 镜像仓库、Ubuntu 软件仓库、GitHub 和 Gradle 依赖仓库。本流程已在 Linux x86-64 验证，其他架构及 Docker Desktop 尚未验证。

工作区中的 hyw 模型素材默认不会作为完整模型提交到 Git。实际制作需自行准备有权使用的角色图；下面的可选环境验证使用上游 CC0 的 tml 示例。需要在 Vlaina 中验收时，还须自行准备目标宿主及适用的系统环境。

已有 hyw 模型或工程时，可按[使用与开发指南](guide.md#运行-hyw-demo)在 Vlaina 中查看或用 PSD2Live 打开；宿主机手工准备工具与补丁的步骤见 [PSD2Live 补丁与构建](psd2live.md)。

## 1. 准备仓库和镜像

在支持 Linux 容器的 Docker 环境中，把本仓库放到本机工作目录，并在仓库根目录执行：

```bash
docker build --progress=plain -t vlaina-model-hako:21 .
./hako javac -version
```

`hako` 每次运行一个临时容器，按宿主用户 ID 写文件；源码、Gradle 缓存、构建产物和个人工作文件保存在本地 `.devhome/`，不会随容器退出而删除，也不会被 Git 默认跟踪。Docker 构建上下文只包含构建控制文件，不会将工作目录或素材发送给构建器。

默认容器网络关闭、未发布宿主端口，根文件系统只读。需要下载时显式使用 `HAKO_NETWORK=bridge`。默认限制为 8 GB 内存和 4 个 CPU，可通过 `HAKO_MEMORY`、`HAKO_CPUS` 调整。Docker 镜像基础版本固定，但系统软件仓库和构建依赖仍需要可用的网络服务，不能保证任意时间的构建字节完全一致。

## 2. 下载、测试和构建 PSD2Live

首次在仓库根目录运行：

```bash
HAKO_NETWORK=bridge ./hako ./live2d-cubism/install-psd2live.sh \
  --test --build --allow-non-jbr \
  --dest /app/.devhome/sources \
  --cache /app/.devhome/downloads \
  --runtime-out /app/.devhome/runtime
```

命令会校验源码 SHA-256、应用仓库中的补丁、运行两个模块的测试，并构建当前容器平台的应用镜像。`--allow-non-jbr` 是允许使用本镜像的 Temurin JDK 打包；它不把构建结果标记为 JetBrains Runtime 发行版。

镜像不含 Rust 编译器；上游构建在 Linux 上会尝试下载与源码匹配并校验过的预构建运行库，无法取得时退回编辑器的计算路径。源码、构建缓存及运行时可能占用数 GB 磁盘空间。

构建中断后，可在同一命令中增加 `--reuse-existing`。脚本会检查现有源码是否保有该补丁，不会检查补丁之外的修改，也不会覆盖已有运行时输出。确认旧数据后再选择其他输出目录或手动处理；不要为重试而盲目使用 `--force`。

完成首次下载后，可以离线检查安装器在嵌套 Git 目录中确实应用补丁、保留现有文件并拒绝未打补丁的源码：

```bash
./hako ./tests/test-installer.sh
```

## 3. 启动并连接制作服务

在一个终端启动服务，保持该终端运行：

```bash
./dev.sh start
```

在另一个终端确认服务就绪并列出工具：

```bash
./dev.sh status
./dev.sh operations
```

服务监听容器内的回环地址，不映射宿主端口。`./dev.sh mcp` 使用 Docker exec 提供 MCP stdio 接口；访问令牌只保存在 `.devhome/mcp/server.log`，文件权限为 0600，不要分享该文件。完成后在另一个终端运行 `./dev.sh down`，只会停止带本项目标签的服务容器；`.devhome/` 中的工程和缓存会保留。

如需调整容器内部端口，可在启动时设置 `MCP_CONTAINER_PORT`，例如 `MCP_CONTAINER_PORT=23872 ./dev.sh start`；这不会发布宿主端口。

`./dev.sh status` 会报告可选能力。当前容器不包含官方 Cubism Native Core 和原生渲染桥，因此 `view_sample_motion=no`；工作区静态预览和导出可以单独使用。若要验证官方 Native 运行时，需要自行取得 Cubism SDK for Native 5-r.5、构建配套桥接库并提供 X11/GLX 环境，参见[上游原生预览说明](https://github.com/tsunehimatoi/psd2live/blob/v3.8.4/docs/zh/guide/CUBISM_SDK_SETUP.md)。本容器尚未配置该原生预览路径。

支持 stdio MCP 的 Agent 可将仓库的绝对路径 `dev.sh mcp` 作为启动命令。例如，支持 `codex mcp add` 的 Codex CLI 可由用户自行执行：

```bash
codex mcp add psd2live -- "$PWD/dev.sh" mcp
```

此命令会修改执行者自己的 Codex 配置；本仓库不会自动修改 Agent 配置或放宽 Docker、网络和审批权限。Docker 访问仍受当前用户及 Agent 执行环境的权限限制。

如果 Codex 在另一台机器、服务在可免交互认证的 SSH 目标上，也可在 Codex 所在机器配置 SSH stdio 通道，将下面的别名与绝对路径替换成自己的值：

```bash
codex mcp add psd2live -- ssh -T SSH-ALIAS /absolute/path/to/repo/dev.sh mcp
```

该方法通过 SSH 传输 MCP 消息，不需要发布容器端口；调用者仍需有 SSH 和目标机 Docker 的访问权限。

## 4. 用上游示例验证，再开始自己的项目

从上游的版本化清单取得并校验 CC0 示例，文件保存在被忽略的本地工作目录：

```bash
HAKO_NETWORK=bridge ./hako python3 \
  /app/.devhome/sources/psd2live-3.8.4/tools/examples/fetch.py \
  --case tml --destination /app/.devhome/fixtures --cache /app/.devhome/fixture-cache
```

校验成功应显示 `Verified tml@1.0.0: 12 files`。启动服务后，可在新的工作区用下面的命令验证导入、保存、重开及导出；示例目录已存在时，先选择一个新的路径：

```bash
mkdir -p .devhome/work
mkdir .devhome/work/tml-smoke
mkdir .devhome/work/tml-smoke/export
./dev.sh call project_import_psd '{"path":"/app/.devhome/fixtures/tml/psd-input/tml.psd"}' --edit
./dev.sh call project_save_as '{"path":"/app/.devhome/work/tml-smoke/tml.psd2live"}' --edit
./dev.sh call project_open '{"path":"/app/.devhome/work/tml-smoke/tml.psd2live"}' --edit
./dev.sh call project_export_model '{"output_directory":"/app/.devhome/work/tml-smoke/export"}' --edit
```

`--edit` 让上游代理自动读取当前工作区状态；执行结果里的 `warnings` 需要逐项检查。此次 tml 示例确实产生过参数 ID、重导入比对和中性姿态等警告，文件导出成功不表示模型已经可交付。

示例画布为 2048 × 2048，可用下列命令生成工作区静态预览；其他素材应先用 `workspace_inspect` 查看其画布和状态，再调整视图范围：

```bash
./dev.sh call view_render_model '{"viewport":{"mode":"canvas_rect","left":0,"top":0,"width":2048,"height":2048},"target_long_edge":1024,"background":"checkerboard"}' --out /app/.devhome/work/tml-smoke
```

自己的素材应先放入 `.devhome/` 中，再向 Agent 提供对应的 `/app/.devhome/...` 容器路径。工作区静态预览不等于使用官方 Native Core 加载导出的模型。

详细制作步骤与验收范围见[完整流程](../share/半身图转Live2D桌宠.md)和[按键与镜像补充](../share/按键与镜像制作补充.md)。MCP 无窗口模式不能替代目标桌宠软件中的真实键鼠测试，也不能证明第三方生成的 `.cmo3` 已在官方 Editor 原生重开。

临时目录不适合保存唯一工作副本。例如，若把仓库放在 `/tmp`，系统重启或清理临时目录后，`.devhome/` 中的工程、素材和缓存可能一起消失；正式制作应使用持久目录并自行备份。
