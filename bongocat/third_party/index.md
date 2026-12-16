# 工作流材料

[@mindfoldhq/trellis 0.6.17](https://www.npmjs.com/package/@mindfoldhq/trellis/v/0.6.17) 随包 [LICENSE](Trellis-0.6.17-LICENSE) 原样保存。Linux 下使用 trellis init --codex --no-monorepo -y -u wkyuu 生成 .gitattributes、AGENTS.md 管理区及 .trellis 的运行时、模板和脚手架。项目自写规则、主线和任务记录单独维护。模型、SDK 和程序来源见 [本地说明](../LOCAL_CHANGES.md)。

## 插件传输

[Boost 1.88.0](https://archives.boost.io/release/1.88.0/source/) 以头文件方式使用 Beast、Asio 及其依赖。[Boost Software License 1.0](Boost-1.88.0-LICENSE) 随源码保存。版本和归档 SHA-256 固定在 cmake/PluginTransport.cmake。离线构建设置 BONGO_CAT_BOOST_ROOT 指向包含 boost/beast.hpp 的解压目录。
