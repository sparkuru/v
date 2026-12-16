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
