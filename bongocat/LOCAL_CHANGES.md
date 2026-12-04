# 本地维护说明

本目录的代码来自 [vladelaina/BongoCat](https://github.com/vladelaina/BongoCat)，基于 v1.15.0、提交 `29ccda67802e6b6727acae0bdf42f50277f9aade`。源码先从上游克隆，再作为普通目录放入本项目的当前分支；这里没有嵌套 Git 仓库或单独分支，也没有创建 fork。本目录是本项目集成的上游源码副本及本地修改，不代表上游官方发布或认可。

本地修改为 `hyw` 模型增加 12 路键鼠参数驱动，并调整 Windows 穿透模式的呈现窗口，方便直播软件枚举；还包含两处诊断后端编译兼容修正和相应测试。主要修改在 `include/bongo_cat/app.h`、`src/core/app_state.c`、`src/runtime/app.c`、`src/runtime/model_files.c` 和 `src/platform/windows_capture.*`、`src/platform/windows_layered.c`。使用、构建和尚待实测的项目见[本项目的 BongoCat 说明](../docs/bongocat.md)。

本目录的程序源码及本地源码修改按上游 [AGPL-3.0-only](LICENSE) 处理；上游内置模型和画作按其[单独的 MIT 许可](resources/assets/LICENSE-MIT)处理。Live2D Cubism SDK 和 Core 不包含在本目录中，须另行取得并遵循各自许可。
