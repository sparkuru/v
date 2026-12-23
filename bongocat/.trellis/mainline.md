# BongoCat 插件主线

来源为用户提出的操作速度反馈、直播间文字气泡和 Trellis Plus 初始化要求。现有能力见 [本地维护说明](../LOCAL_CHANGES.md)。弹幕客户端已归档，真实直播联调待验收。无父任务。模式 guided，归档后或用户要求继续时执行只读进度核对。

| 顺序 | 范围 | 状态及条件 |
|---|---|---|
| 0 | 初始化 00-bootstrap-guidelines | [已归档](tasks/archive/2026-12/00-bootstrap-guidelines/prd.md)，2026-12-13 |
| 1 | [插件设计](tasks/archive/2026-12/12-13-plugin-design/prd.md) | 2026-12-14 设计验收通过，归档为后续规划依据 |
| 2 | [本地 WebSocket 协议](tasks/archive/2026-12/12-14-plugin-websocket/prd.md) | 2026-12-19 已归档。修复设置白屏和模型切换崩溃，Cubism 9/9 和 dev 交互验收通过。见[验证记录](tasks/archive/2026-12/12-14-plugin-websocket/implement.md) |
| 3 | [操作速度反馈](tasks/archive/2026-12/12-19-activity-feedback/prd.md) | 2026-12-19 已归档。Linux 8/8、Windows 9/9、插件 5/5。dev 已验证专注、发呆、困倦、手动优先和断开恢复。见[验收记录](tasks/archive/2026-12/12-19-activity-feedback/implement.md) |
| 4 | [原生文字气泡](tasks/archive/2026-12/12-19-native-bubbles/prd.md) | 2026-12-19 已归档。dev 桌面 150% 和 Windows 125%、150% 位图验证通过。见[验收记录](tasks/archive/2026-12/12-19-native-bubbles/implement.md) |
| 5 | [Bilibili 弹幕插件](tasks/archive/2026-12/12-19-bilibili-client/prd.md) | 2026-12-19 客户端、启动配置与文档已归档。见[验证记录](tasks/archive/2026-12/12-19-bilibili-client/implement.md) |
| 6 | 直播姬联调 | 待验证真实账号登录、接收实时弹幕和预览同时采集桌宠与气泡 |

## 插件设计基线

[协议与场景](tasks/archive/2026-12/12-13-plugin-design/design.md) 和 [验证顺序](tasks/archive/2026-12/12-13-plugin-design/implement.md) 保留完整示例及失败路径。以下数值供首次联调验证。

- 宿主默认关闭监听，启用后仅在本机接受配对插件。统计、角色控制和气泡分别授权。网络线程解析并排队，主线程在排空输入后、更新模型前执行命令。切换模型时拒绝旧代请求。
- 宿主仅发布最近 5 秒的键鼠速率和空闲时长，每 500 毫秒一次。合计速率连续两次达到每秒 6 次进入专注，连续两次低于 4 次退出。空闲 10 秒发呆、60 秒困倦。手动控制优先，互动其次，恢复时只采用仍有效的状态。
- 直播插件负责平台连接、去重和过滤，宿主只接收纯文本。同时显示一条，最多等待三条，满时淘汰最早等待项。展示时开始计时，到期隐藏，断线清理所属气泡，重连不补播。

### 设计验收与下一步

已按 PRD 推演按键到角色反馈、直播消息到气泡消失两条路径，核对线程边界、异常响应与 JSON 示例。仓库内 gamepad、keyboard、standard 均声明三个表情及 CAT_motion、CAT_motion_lock 两组动作。语义映射待实测，锁定动作不对插件开放。示例资源名不能直接用作模型配置。

2026-12-14 第 2 项采用 Boost.Beast 和 yyjson，首轮仅授权 model.read。2026-12-16 Windows 已恢复，MSVC 诊断构建通过。Cubism 5-r.5 正式版已部署，模型和设置窗口冒烟通过。待核对交互配对、切换和慢读。
2026-12-19 Windows 和 Linux 回显测试确认慢读连接断开后另一端仍可收发，宿主正常退出。虚拟机已验证双端配对、模型切换、撤销、停读时手部反馈、关闭及重启。修复版留在 dev 和本地 dist，正式安装目录仍为 12 月 16 日版。

## 初始化证据

本地提交 bb9a400 归档 00，含唯一 Codex 署名。独立导出完整 bongocat 索引后，无本机身份即可列出唯一规划任务并验证两套双清单。设计链接、JSON 示例和清单去重检查通过。未执行产品构建与远端操作。

Trellis Plus 交付核对共 36 项。PASS 28 项，N/A 8 项，GAP 与 UNKNOWN 均为 0。具体依据见归档 PRD。

| 编号 | 结果 | 核对依据 |
|---|---|---|
| 01–08 | PASS | 同版本洁净初始化比对、项目独立规范、入口、双清单、个人目录排除及许可 |
| 09–15 | PASS | native.md 的原生开发、验证、评审和既有构建入口 |
| 16–21 | N/A | 无服务预览或新增环境配置 |
| 22–24 | PASS | Codex 本地 UUPM 实际查询、研究摘要与原生窗口适用性判断 |
| 25–26 | N/A | 无浏览器或移动端交付 |
| 27–29 | PASS | 文档检查、禁用自动提交的归档与署名核验 |
| 30–33 | PASS | 需求来源、主线、授权边界及当前清单核对 |
| 34–36 | PASS | 00 已完成并移出活动列表，独立索引检出通过 |

## HYW 2.1.0 运行时

[情绪跟随与切换](tasks/12-20-hyw-response/implement.md) Windows Release 构建、CTest 11/11 通过，实机随模型验收。
