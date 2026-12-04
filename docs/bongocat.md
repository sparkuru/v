# BongoCat 本地移植

本项目的 [`bongocat/`](../bongocat/) 是从 [BongoCat v1.15.0](https://github.com/vladelaina/BongoCat/releases/tag/v1.15.0) 克隆后放入当前分支的源码及本地修改，基线提交为 `29ccda67802e6b6727acae0bdf42f50277f9aade`。它让现有 `hyw` 模型的 12 路键鼠参数由 BongoCat 直接驱动，并为 Windows 鼠标穿透模式提供单独命名的采集窗口。

这里是本项目集成的上游源码副本及本地修改，并非 fork 或上游官方发布；具体来源和许可见[本地维护说明](../bongocat/LOCAL_CHANGES.md)。源码与修改都在当前项目分支中，目录内没有单独的 Git 仓库

## 已实现的内容

- 直接使用 `public/hyw/hyw/` 或 `public/hyw/hyw_mirror/` 中的 Live2D 模型，不需要重做模型。原有 `vlaina.json` 留给 Vlaina；BongoCat 的按键驱动来自本地源码修改，不读取该文件。
- Q、W、E、A、S、D、Space、Shift、Ctrl、Alt 和鼠标左右键分别驱动模型内对应的 `ParamKey*` 参数。支持同时按住，左右修饰键共用一个高亮，切换模型时同步当前状态；BongoCat 的定时自动释放不会提前清除这些模型参数。
- Windows 打开鼠标穿透时，实际显示画面的分层窗口使用 `BongoCat - Capture` 标题，不带 `WS_EX_TOOLWINDOW`，供采集软件枚举。关闭穿透时，上游的普通桌宠窗口仍可供测试。能否抓到画面与透明通道必须实测，不能仅凭窗口出现在列表里认定成功。
- 新增的按键参数映射只影响包含上述 `ParamKey*` 参数的模型。另修正两个会妨碍诊断后端启用 warnings-as-errors 的上游编译问题。

## 构建自己的版本

准备已有的 Git、CMake、兼容 MSVC v143 的 Windows C++ 工具链和适用于 Native 的 Live2D Cubism SDK。下面的 Windows 示例使用 Visual Studio 2022；SDK 需要包含 Core、Framework 和 `Samples/OpenGL/thirdParty/glew`。SDK 未包含在本仓库中，应按其许可自行取得；没有 SDK 时只能构建不渲染 Live2D 的诊断后端。

本次测试使用 `CubismSdkForNative-5-r.5.zip`。该压缩包包含 Core 和 Framework，但不包含 GLEW；按 SDK 的 OpenGL 示例说明，另行取得 [GLEW 2.2.0](https://github.com/nigels-com/glew/releases/tag/glew-2.2.0)，并将其源码目录放在 SDK 的 `Samples/OpenGL/thirdParty/glew`。SDK 和 GLEW 的来源及许可见[本地维护说明](../bongocat/LOCAL_CHANGES.md)。

下面是 Windows PowerShell 示例。先将包含本地修改的 `bongocat/` 源码复制到 Windows 上的新目录，将 `$source` 和 `$sdk` 改成实际路径；构建目录使用 `%TEMP%`。每步失败时停止，不要覆盖已有目录。CMake 默认联网取得上游固定版本的开源依赖，不会通过这些命令安装应用。

```powershell
$source = 'E:\path\to\modified-bongocat-source'
$build = Join-Path $env:TEMP 'bongocat-hyw-build'
$sdk = 'D:\path\to\CubismSdkForNative'

cmake -S $source -B $build -G 'Visual Studio 17 2022' -A x64 "-DBONGO_CAT_CUBISM_SDK=$sdk" -DBONGO_CAT_REQUIRE_CUBISM=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed: $LASTEXITCODE" }
cmake --build $build --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed: $LASTEXITCODE" }
ctest --test-dir $build -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Tests failed: $LASTEXITCODE" }
```

直接从上游重新克隆只能得到上游源码，还需要补入本项目 `bongocat/` 中的修改；构建时请使用本目录的完整源码。

## Windows 实机验收

编译成功后，使用独立的数据目录启动，以免混入已有 BongoCat 配置。下面使用 `%TEMP%`：

```powershell
$data = Join-Path $env:TEMP 'bongocat-hyw-data'
$exe = Join-Path $build 'Release\BongoCat.exe'
& $exe "--data-root=$data"
```

将完整的 `hyw/` 或 `hyw_mirror/` 复制到 Windows 上的新位置，在 BongoCat 的添加模型入口选择该模型目录。需要只翻转人物并保持按键文字正向时，选择 `hyw_mirror/`。在“显示设置 → 模型设置”中关闭“镜像模式”，避免整幅画面连文字一起翻转；如果鼠标的水平跟随方向相反，可开启独立的“鼠标镜像”。

1. 确认模型能够导入并显示；检查透明背景、缩放、眨眼、待机、鼠标跟随、物理和镜像版文字。
2. 测试每一个键及鼠标左右键的按下、长按、松开；同时按多个键，并测试左右 Shift、Ctrl、Alt 交替按下和松开。
3. 开启鼠标穿透，在 OBS 30.2.3 的窗口采集中选择 `BongoCat - Capture`，确认预览实际有画面、透明效果正确且随输入更新；再在直播姬中重复。关闭穿透后测试普通窗口，确认窗口切换时采集行为。
4. 如果画面仍黑或透明度不对，保留版本、窗口列表和测试结果，再调整采集路径；不要把“窗口可选”当成采集成功。

2026-12-04 实测使用 Cubism SDK for Native 5-r.5 和 GLEW 2.2.0：Linux 容器构建及 5 项测试通过；Windows 程序由容器内 clang-cl 19 和已有 MSVC v143 头文件、库交叉编译，6 项测试通过。Windows 上 `hyw` 和 `hyw_mirror` 均产生了非空的 Cubism 渲染帧；用户在活动桌面确认普通版模型、A 键按下与松开及采集预览画面正常，切换到 `hyw_mirror` 并开启“鼠标镜像”后确认跟随方向正确。采集预览的黑色背景不足以证明透明通道；镜像版的交互采集、其余键鼠组合和两款采集软件的完整验收仍需继续。

SSH 第 0 会话中的 Windows 图形冒烟虽然生成了模型画面，但 DirectInput 不可用，且两次测试均未在 40 秒内自动退出，由测试器结束；尚不能确定原因或将其归因于活动桌面环境。

## 验证与许可

BongoCat 程序源码及本地源码修改按 [AGPL-3.0-only](../bongocat/LICENSE) 处理，上游内置模型素材按其[单独的 MIT 许可](../bongocat/resources/assets/LICENSE-MIT)处理。Live2D Cubism SDK 的 Core、Framework、Samples，以及另行取得的 GLEW 各有许可与版权声明，详见[本地维护说明](../bongocat/LOCAL_CHANGES.md)；上游作者对可扩展应用和发行的说明见 [BongoCat 下载页](https://bongocat.pet/download)。
