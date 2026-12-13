# 完成与归档

主会话核对验收、人工评审、授权和 git status。用 python3 .trellis/scripts/task.py current 核对当前任务，仅匹配时 finish。使用 python3 .trellis/scripts/task.py archive "$task" --no-commit。核对 list、归档状态与日期，修正移动后的任务引用并 validate。仅暂存获准的明确路径，审查 git diff --cached --name-status 与 git diff --cached --check。排除个人平台配置、密钥和运行状态。

获准提交时在归档提交概述任务、改动、验证与限制，Codex 参与的任务仅在此提交末尾一次写入：

    Co-authored-by: OpenAI Codex <codex@openai.com>

用 git show -1 --stat 与 git log -1 --format=%B 核验路径和唯一署名，回填主线。工作、日志及后续证据提交不重复署名。失败先核对归档与历史，只补未完成步骤，不重归档、不改写历史。
