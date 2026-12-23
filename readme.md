# Vlaina Live2D

<p align="center">
  <img src="./logo.svg" alt="hyw Live2D logo" width="480">
</p>

角色半身图 -> Live2D 桌宠，可用于 [Vlaina](https://vlaina.com/)，提供基于 [BongoCat](https://bongocat.pet/) 的本地移植

整理制作流程、工具配置和示例；涵盖素材拆层、模型绑定、动作物理及键鼠交互

hyw 1 和 hyw 2 独立维护。两个系列都支持键鼠和 Xbox 手柄，各有正向和人物镜像两种布局。

- **hyw 1** 最新版 [1.1.1](docs/releases/1.1.1.md) · [下载](https://github.com/sparkuru/v/releases/tag/1.1.1)
- **hyw 2** 最新版 [2.1.0](docs/releases/2.1.0.md) · [下载](https://github.com/sparkuru/v/releases/tag/hyw-2.1.0) · 四款都已修复头顶白线

[模型目录](public/readme.md) · [原版与可编辑工程](public/hyw/)

> BongoCat 本地移植说明

启动桌宠、配对插件、配置操作速度反馈和 B 站直播弹幕，请看 [BongoCat 中文使用指南](./bongocat/README.md)。

从 [BongoCat v1.15.0](https://github.com/vladelaina/BongoCat/releases/tag/v1.15.0) clone 后放入到了当前分支, 并伴随本地修改

这是本项目集成的上游源码副本及本地修改，并非 fork 或上游官方发布. 具体来源和许可见 [本地维护说明](./bongocat/LOCAL_CHANGES.md), 源码与修改都在当前项目分支中，目录内没有单独的 git repo

## 用到什么

- **PSD2Live 与 MCP**：导入分层素材，制作和导出模型，让 Agent 协助编辑；本项目包含 3.8.4 的导出修复
- **imagegen**：生成和补绘角色图层及遮挡底画，需要 ChatGPT/Codex
- **Vlaina/BongoCat**：加载模型并连接键盘、鼠标输入；[BongoCat 本地移植](docs/bongocat.md)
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
3. `bongocat/` 的程序源码及本地修改按 [AGPL-3.0-only](bongocat/LICENSE) 处理，其内置模型素材按 [单独的 MIT 许可](bongocat/resources/assets/LICENSE-MIT) 处理
4. Live2D Cubism Editor 按其官方许可使用。BongoCat 可使用另行取得的 Cubism SDK for Native 5-r.5：其中 Core 适用 [专有软件许可](https://www.live2d.com/eula/live2d-proprietary-software-license-agreement_en.html)，Framework 和 Samples 属于 Components，适用 [开放软件许可](https://www.live2d.com/eula/live2d-open-software-license-agreement_en.html)；SDK 中的示例模型另有[素材许可](https://www.live2d.com/eula/live2d-free-material-license-agreement_en.html)和各模型的使用条件。发行时还须核对适用的 [SDK 发行许可](https://www.live2d.com/en/download/cubism-sdk/release-license/)。SDK 未包含在本仓库中
5. 构建 BongoCat 的 Cubism OpenGL 后端需要另行取得 GLEW 2.2.0，其许可和版权声明见 [GLEW LICENSE.txt](https://github.com/nigels-com/glew/blob/glew-2.2.0/LICENSE.txt)
6. [Vlaina](https://vlaina.com/) 是一款已获株式会社 Live2D「Live2D 可扩展性应用」授权的桌宠/直播应用，可以轻松导入 Live2D 模型、GIF、PNG、PNGTuber 模型等 内容，打造属于自己的桌面伙伴；购买链接 [steam](https://store.steampowered.com/app/5438180/vlaina/)

## Prompt

Paste this prompt into your agent CLI:

```text
阅读 readme.md 和 docs/guide.md，先了解项目并检查当前环境。

按指南尝试运行 hyw demo，说明实际结果和缺少的条件；然后询问我准备的角色素材和目标，协助制作自己的 Live2D 模型。

遵循项目规则，保留已有数据。
```
