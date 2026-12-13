# 原生开发与验证

先读 [本地差异](../../../LOCAL_CHANGES.md) 和仓库 docs/bongocat.md。开发期优先最小可验证改动，按实测原因修复，沿用现有调用链。保留已发布模型、12/15 路映射、用户配置及外部契约。新增兼容层须给实例。保留他人修改，只清理自身临时文件，未经要求不改 README。遵循父级远端、安装与保密限制。诊断只记录必要状态，禁止输出输入内容、密钥或聊天原文。

## 实例与边界

- C 层在 src/core/input_state.c 汇集输入。src/runtime/app.c 的主循环先调用 bongo_cat_app_drain_input(app, true)，再按 bongo_cat_model_frame_due 调用 update_model。平台回调不得绘图。
- src/runtime/model_update.c 的 bongo_cat_app_step_live2d 分步调用 bongo_cat_live2d_update。C++ 动作由 src/live2d/cubism_model_update.cpp 的 NativeModel::start_motion 处理。查找失败须区分资源缺失与调度冲突。不要在后台线程持有模型指针。
- src/ui/preferences_behavior_dialog.c 的 tr、centered、hit 分开处理文案、绘制和命中。沿用 src/core/i18n.c 与 src/ui/preferences.c 的交互路径。检查缩放、中文字体、透明区域、焦点与鼠标穿透。

## 检查与评审

工作流改动检查 task.py list、validate、清单引用和 git diff --check。原生程序使用 build.bat 或父仓库 docs/bongocat.md 的 VS 2022 x64 与 SDK 配置。在已配置的 PowerShell 构建目录执行：
```powershell
cmake --build $build --config Release --parallel
ctest --test-dir $build -C Release --output-on-failure -R $pattern
```
先用 ctest --test-dir $build -C Release -N 查实际名称。按行为选取测试，参考 tests/test_input.c、tests/test_app_state.c。仅共享模块变更或用户要求时去掉过滤运行全套。记录复现、预期、实际、依赖和未测项。Windows SDL 桌面用实际窗口验证，不依赖 Web 服务、Docker 预览、Playwright 或移动端。首次引入浏览器界面时另建启动、就绪、桌面和适用移动视口的自动化档案。

UI 规划时检查本地 UUPM 授权与可用性。如启用，按本地技能用 --design-system 研究原生桌宠，许可允许时保存 research/ui-ux-pro-max.md，否则只写原创摘要。把选定状态和验收写进 design.md，两类上下文登记研究及决策。实现遵循已批准设计，变化同步记录。验证布局、对比度、溢出、空态与异常，验证后只提升通用规则。

提交或归档前，先跑可自动化检查。关键检查缺失、真实硬件或权限、部署风险与未定体验为 human-required，暂停并给出复现步骤、期望与待确认点。低风险视觉偏好为 human-optional，可继续。纯文档经引用和范围核对后为 human-not-needed。

本机 Codex 使用 uipro 2.15.0。新机器经授权在 bongocat/ 执行 uipro init --ai codex，检查 .agents/skills/ui-ux-pro-max/SKILL.md、scripts/search.py 和 data，再用 python3 .agents/skills/ui-ux-pro-max/scripts/search.py "<场景与技术栈>" --design-system -p BongoCat 验证。个人目录不进 Git。
