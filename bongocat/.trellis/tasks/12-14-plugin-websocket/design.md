# 本地协议 v1 首轮

沿用[归档设计](../archive/2026-12/12-13-plugin-design/design.md)。以下为首轮实施范围。

## 依赖和入口

复用 yyjson，网络层使用 Boost.Beast / Asio 1.88.0。CivetWeb v1.16 在应用回调前分配帧内存，无法在回调层落实 8 KiB 上限，故未采用。见[依赖配置](../../../cmake/PluginTransport.cmake)与[许可记录](../../../third_party/index.md)。传输线程最多接纳 16 个连接，HTTP 升级和首条消息各限 5 秒。只接受 /plugin，按完整消息限制分片总长。发送队列包含已投递但尚未执行的写任务。

## 配对和消息

宿主设置页按会话开启 127.0.0.1 动态端口。拒绝携带 Origin 的连接。每次配对在界面展示独立的一次性随机凭据，60 秒失效。用户交给对应插件，验证成功即消费，断线需重新配对。凭据只授予 model.read。首帧须在 5 秒内到达，失败或版本不符关闭连接。以下凭据为占位符。

```jsonl
{"op":"hello","version":1,"token":"<one-time-token>"}
{"ok":true,"version":1,"permissions":["model.read"]}
{"id":"1","op":"model.info"}
{"id":"1","ok":true,"data":{"generation":4,"expressions":[],"motions":[]}}
{"event":"model.changed","generation":5}
{"id":"2","op":"expression.set"}
{"id":"2","ok":false,"error":"forbidden"}
```

请求 id 为连接内递增的十进制正整数字符串，按 uint64 校验。无模型返回 no_model，查询结果超过 8 KiB 返回 response_too_large。仅列出资源名称，排除锁定动作、路径和输入信息。模型替换或卸载时主线程递增代次并发布事件，入队时记录代次，跨代待办返回 stale_model。未知操作、字段错误或重复 id 返回 invalid_request。每条 UTF-8 JSON 文本消息最多 8 KiB，按完整消息计，超长或无法解析时关闭连接。

## 调度与释放

网络回调只校验、限流、复制请求和唤醒 SDL。每连接滚动一秒最多 20 条，超限返回 rate_limited。每连接最多等待 32 条，满时返回 busy。src/runtime/app.c:252–253 排空输入后、模型更新前轮询各连接，每轮合计最多 8 条，有积压则继续唤醒。主线程只生成响应快照，网络侧异步发送，单连接发送队列满 32 条则断开慢客户端。

用连接代次隔离重连。撤销、断线先使连接失效，再丢弃收发队列和迟到回复。关闭功能时停止接收、作废所有凭据、取消等待并回收线程，最后释放宿主资源。监听失败保持关闭并在界面提示。
