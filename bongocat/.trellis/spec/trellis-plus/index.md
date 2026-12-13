# BongoCat 开发入口

从 bongocat/ 运行命令。新机器用 Python 3 执行 `python3 .trellis/scripts/init_developer.py <name>`，再执行 `python3 .trellis/scripts/task.py list`。Codex 本地适配可选，不随 Git 共享。AGENTS.md 提供主会话入口。没有钩子时手动读取任务 PRD、设计与两个清单列出的文件。

每个任务都读[原生开发与验证](native.md)、[归档](commit-policy.md)和[主线](../../mainline.md)。对每个文件和本索引分别执行以下命令，路径相对 bongocat/，先核对已有条目避免重复。

```sh
python3 .trellis/scripts/task.py add-context "$task" implement "$file" "项目约束"
python3 .trellis/scripts/task.py add-context "$task" check "$file" "验收依据"
python3 .trellis/scripts/task.py validate "$task"
```

启动、恢复、决策变更、验证和归档时同步主线证据。无任务时收到进度或继续请求，以及归档后，主会话先只读核对主线、需求、任务列表、归档、Git 和检查结果，报告已完成、阻塞与下一步。guided 等用户选择，paused 只报状态，serial 仅顺序启动明确授权且依赖满足的子任务，遇风险或范围变化立即停。主会话管理生命周期和验收，受托人只交付指定任务的结果与证据。

更新 Trellis 后核对管理区、[许可清单](../../../third_party/index.md)、入口、主线和双清单解析。保留项目层，勿改运行时或模板。
