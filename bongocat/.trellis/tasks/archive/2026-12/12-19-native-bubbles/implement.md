# 实施与验收

2026-12-19，分支 hyw。独立气泡权限、按连接清理、主线程队列与 Windows 分层窗口已实现。DirectWrite 排版，Direct2D 绘制。客户端使用 plugins/bubbles/bubble.py，交互步骤见同目录 README.md。

- Linux CTest 9/9，Windows Cubism Release CTest 10/10，Python 客户端 2/2。随后新增 Windows bubble_draw 单测单独通过，120 和 144 DPI 均覆盖四个尾部方向、限高换行、透明边缘、预乘透明度及深色文字和浅色背景。
- dev 桌面 150% 缩放，通过设置配对，连续发送五条模拟消息，截图顺序 1、3、4、5。中文换行和单色彩虹正常。移至顶边时气泡从上方转至左侧，前台窗口不变，鼠标命中穿透。到期、清空和连接关闭后均无气泡窗口。125% 仅做位图测试。
- 本地 dist/bubble19 保存私用测试包和截图。dev 临时目录 bubble19 中的 BongoCat.exe 与打包文件一致，SHA256 为 3b030cf0eee774d0243030e3b1dbb9926cc493882fccfc239558ba3006bb55db。测试进程已结束，临时计划任务已注销。未覆盖正式安装，未连接直播平台。
