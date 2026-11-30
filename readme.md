# Vlaina Live2D

<p align="center">
  <img src="./logo.svg" alt="hyw Live2D logo" width="480">
</p>

角色半身图 -> 可在 [Vlaina](https://vlaina.com/)/[bongocat](https://bongocat.pet/) 中使用的 Live2D 桌宠

整理制作流程、工具配置和示例；涵盖素材拆层、模型绑定、动作物理及键鼠交互

示例模型 hyw 和可编辑工程位于 [public/hyw/](public/hyw/), 完整包见 release

## 用到什么

- **PSD2Live 与 MCP**：导入分层素材，制作和导出模型，让 Agent 协助编辑；本项目包含 3.8.4 的导出修复
- **imagegen**：生成和补绘角色图层及遮挡底画，需要 ChatGPT/Codex
- **Vlaina**：加载模型并连接键盘、鼠标输入；另有同作者团队的开源实现 [bongocat](https://bongocat.pet/)
- **Docker、hako、dev.sh**：准备隔离的构建环境和 PSD2Live MCP 服务
- **Live2D Cubism Editor / SDK**：按需原生检查工程或在 Cubism 运行时验证模型

## refers

- [使用与开发指南](docs/guide.md)：运行 hyw demo、准备环境及制作自己的模型
- [PSD2Live](https://github.com/tsunehimatoi/psd2live/tree/v3.8.4)：建模工具与 MCP
- [Amahane Hikari](https://github.com/luomo66ccff/Amahane-Hikari-Live2D)：Live2D 制作与 Web 验证参考
- [BongoCat](https://github.com/vladelaina/BongoCat)：桌宠与模型交互参考

## license

1. 本项目许可见 [license](license)
2. PSD2Live 补丁按 [GPL-3.0](live2d-cubism/patches/PSD2Live-LICENSE.txt) 处理
3. Live2D Cubism Editor 和 SDK 按各自的官方许可使用，其中 Components 和 Core 分别适用 [开放软件许可](https://www.live2d.com/eula/live2d-open-software-license-agreement_en.html) 和 [专有软件许可](https://www.live2d.com/eula/live2d-proprietary-software-license-agreement_en.html)
4. [Vlaina](https://vlaina.com/) 是一款已获株式会社 Live2D「Live2D 可扩展性应用」授权的桌宠/直播应用，可以轻松导入 Live2D 模型、GIF、PNG、PNGTuber 模型等 内容，打造属于自己的桌面伙伴；购买链接 [steam](https://store.steampowered.com/app/5438180/vlaina/)

## Prompt

Paste this prompt into your agent CLI:

```text
阅读 readme.md 和 docs/guide.md，先了解项目并检查当前环境。

按指南尝试运行 hyw demo，说明实际结果和缺少的条件；然后询问我准备的角色素材和目标，协助制作自己的 Live2D 模型。

遵循项目规则，保留已有数据。
```
