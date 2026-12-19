# 实施与验证

1. 核对选定库的许可、源码摘要、Windows VS 2022 x64 构建、离线依赖和回调寿命。验证只监听回环、消息上限及阻塞写取消。无法满足时停在依赖评审，保留原构建入口。
2. 独立验证协议解析与调度。使用可控时钟覆盖过期、重复凭据、第 21 条限流、跨秒积压第 33 条拒绝、两连接公平性和每轮 8 条上限。
3. 接入主循环与模型快照。分别检查诊断后端、实际模型、切换时未完成查询及空闲唤醒。核对资源列表不含锁定动作。
4. 接入设置页、配对和撤销。两个本地客户端复现设计示例，补测 Origin、版本错误、超时、8193 字节、无效 JSON、停读、断线重连和退出。核查日志无凭据。关闭后确认端口释放，原键鼠反馈正常。
5. 在已配置的 Windows 构建目录执行以下检查。按实际测试名调整过滤器，涉及共享模块时运行全套。记录通过项和未测项。若联调失败，关闭监听并撤回运行时接入，保留可独立验证的协议层。

```powershell
cmake --build $build --config Release --parallel
ctest --test-dir $build -C Release -N
ctest --test-dir $build -C Release --output-on-failure -R 'plugin|app-state'
```

## 2026-12-14 本地记录

- Linux GCC 12.2 Release，SDL3 静态库，诊断后端。临时目录解压 X11、OpenGL 开发依赖与 SHA-256 已核对的 Boost 1.88.0。执行 CMake 构建及全套 CTest，8/8 通过。行数限制与 Git 差异检查通过。
- plugin_protocol 覆盖配对过期、权限、速率和队列边界、跨代请求、断线。plugin_transport 验证真实回环、分片、Origin、握手超时及关闭。plugin_host 使用 SDL 事件和两个客户端，验证无模型、加载 standard、代次通知、撤销隔离、锁定动作过滤及端口释放。其余为 core、i18n、ui、app-state、model-import-unit。
- 两项网络联调依赖 Python 的 websockets.asyncio.client，本次版本 13.1。plugin_host 仅在诊断后端注册。核对 CTest 列表以免误把缺少依赖当作通过。
- Windows SSH 首次连接超时，重试无路由。尚未验证 MSVC、Cubism、真实窗口和持续慢读时的帧率。恢复连接后用 VS 2022 x64 构建，打开常规设置的本地插件区，检查缩放、复制与倒计时。按设计示例配对两端，切换真实模型，撤销一端并让另一端停读，观察手部反馈和退出。重启后应无监听。未安装应用或部署。

## 2026-12-16 Windows 诊断验收

- Windows 工作目录 E:/tmp/ws1216。VS 2026、MSVC v143 14.44、x64 Release、CMake 4.1.1、websockets 13.1。将含原始字符串的请求拼接移出 CHECK 宏，并为 plugin_host.c 沿用逐源文件的 C11 原子选项，解决 C2017 和 C1189。
- 核对 CTest 列表后执行全套，10/10 通过（8.33 秒），含 Linux 记录的八项及 windows-restart、windows-capture。
- 已解压 GLEW 2.2.0 和 SHA-256 与发布记录一致的 hyw-bongocat-1.1.1.zip。诊断版仅供测试。

## 2026-12-16 Cubism 构建与部署

- 用户下载的 CubismSdkForNative-5-r.5.zip 通过 ZIP 校验。使用上述 v143 工具集、GLEW 2.2.0 和发布包 hyw_mirror，强制开启 Cubism。全套 CTest 9/9 通过（5.82 秒），plugin_host 仅在诊断版注册。
- 交互桌面隔离数据目录启动，指定 hyw_mirror 和中文设置页，150% 缩放、1350×1020，UI valid=1，模型和 UI gl_error=0。部署后再次以独立目录启动并带设置页模型选择参数。两次均退出码 0，运行时抽查均无 TCP 监听。
- D:/software/bongocat/BongoCat.exe SHA-256 为 3fb32fcb659dbd139379401fb58cd9ebe250baae03a0f1a514fee6523171336d。旧程序和清单备份在 E:/tmp/ws1216/before-deploy。保留 data，新增 Boost 许可。未实测界面复制与倒计时、双端配对后切换真实模型、撤销和慢读时手部反馈、开启后重启。暂不归档。

## 2026-12-19 慢读隔离

使用已有 plugin_transport_server 回显程序，一个客户端将 SO_RCVBUF 设为 4096、max_queue 设为 1，关闭压缩，持续发送 8192 字节文本且不读取。另一个客户端每隔 8 帧检查一次回显，前者断开后再确认一次回显，关闭宿主标准输入并要求 2 秒内正常退出。

| 平台 | 慢端断开前发送帧数 | 正常端采样次数 | 最长往返 ms | 退出 ms |
| --- | ---: | ---: | ---: | ---: |
| Windows 诊断版 | 50 | 7 | 0.13 | 0.93 |
| Linux 本地 | 345 | 44 | 0.20 | 0.53 |

Windows 工作目录 E:/tmp/ws1216，transport.cpp 与本地 SHA-256 一致，部署程序哈希与 12 月 16 日记录一致。以上仅验证传输层，未覆盖渲染与手部反馈。Catrice 作业 ws1219-client 负责准备双客户端验收工具，桌面验收限定在用户指定的虚拟机。

## 2026-12-19 Windows 10 虚拟机交互验收

- Windows 10 19045、VMware SVGA 3D、150% 缩放，中文设置 1350×1020，隔离数据目录。12 月 16 日的构建在设置窗口白屏，hyw_mirror 切换到 standard 时发生 0xc0000005。开启与关闭插件均在 vm3dgl64.dll 偏移 0x126ba46 复现。Mesa 对照也有访问冲突。
- UI 和 Cubism 复用 GL 上下文。原先 UI 绘制结束后仍绑定 UI 顶点数组，Cubism 会重新指定顶点属性指针。修复后上传索引前先绑定 UI 自己的顶点数组，初始化、上传、绘制及缩放缓存展示后释放绑定。仅采用 Catrice ws1219-vao 的两个文件改动。ws1219-switch 探索了延后模型选择，独立对照已通过，未采用这项时序调整。
- 构建机 E:/tmp/ws1219build 复用 12 月 16 日 SDK 和工具链，Release 构建后全套 CTest 9/9 通过（8.56 秒，tests.log）。修复版 SHA-256 为 4a97dadb671be38809e653157d8e595a020234da8c6a45f1eca1ef4d75d0a622。构建机、本地 dist/ws1219-windows-x64 和 dev 的 %TEMP%/ws1219 程序一致。正式安装目录未更新。
- 默认无监听，打开后界面显示 127.0.0.1 和实际动态端口，倒计时截图为 59 s 和 55 s。使用界面复制两份配对码，经匿名管道送入 Catrice ws1219-client 双客户端。两端获 model.read，切换 hyw_mirror → standard → hyw_mirror → standard，各轮均接收相同代次通知并重查成功。每轮第一端连续发 8 次请求后停读，第二端仍能查询，界面撤销第二端确认断线。客户端各轮退出码 0。
- 后两轮把客户端接收队列高水位降为 1，停读时合成按键。按下、松开截图确认 hyw_mirror 键位高亮和 standard 手部按下、恢复。检查了动作响应，未测持续帧率。调整窗口大小后正常显示。手动关闭后端口 54096 无监听。再次开启 54110 后定时正常退出，重启使用同一数据目录，监听数 0，两次退出码均为 0。
- 检查 preferences.json、session.json 和两份启动日志，未匹配到独立的 32 位十六进制配对码。虚拟机测试使用临时 Python 和 websockets 13.1，未改系统图形配置。已注销两个临时计划任务。截图及测试工具留在 dev 的 %TEMP%/ws1219。
