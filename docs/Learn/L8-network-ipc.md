# L8 · 网络与进程间通信：QProcess / 本地通道 / JSON-RPC

> 阶段定位：桌宠要「和外部程序说话」——驱动 UCI 象棋引擎、对接 MCP / ACP Agent。
> 本阶段读透 `src/contextapi/`（27 个文件）与 `minigame/chess/UciEngine`，
> 掌握 QProcess、本地套接字 / 命名管道 / TCP 三种通道与分帧协议。

## 阶段目标

- 会用 `QProcess` 启动子进程并做异步读写（UI 不阻塞）；
- 理解三种本地通道的差异：stdio / 命名管道 / 回环 HTTP，及各自的安全边界；
- 掌握**分帧协议**（Content-Length 帧头、NDJSON）与 JSON-RPC 分发；
- 理解 fail-closed 安全设计（token 为空即不监听、Origin 校验）。

## 先修

- L6（分层与接口）；
- 「请求/响应」协议的基本概念。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `src/minigame/chess/UciEngine.{h,cpp}` | 本阶段最佳入口：`QProcess` 启动外部引擎、UCI 指令对话（`uci`/`isready`/`position`/`go depth n movetime ms`/`bestmove`）、异步解析不阻塞 UI、引擎缺失/启动失败/非法着法**优雅降级** |
| `src/contextapi/ContextApiService.{h,cpp}` | 服务编排：`start()` 一并启停 HTTP 与命名管道、失败回滚、token 门控 |
| `src/contextapi/JsonRpcDispatcher.{h,cpp}` | JSON-RPC 分发：方法表、参数校验、错误码；`QJsonDocument` / `QJsonObject`（不引第三方 JSON 库） |
| `src/contextapi/ContextSnapshot.{h,cpp}`、`IContextProvider.h` | 上下文数据模型与提供者接口（viewmodel 侧实现，避免反向依赖） |
| `src/contextapi/transport/StdioTransport.{h,cpp}` | 分帧收发核心：Content-Length 帧头解析（MCP 风格） |
| `src/contextapi/transport/LocalPipeTransport.{h,cpp}` | 命名管道通道：`QLocalServer` + 每条连接复用 `StdioTransport`（同源分帧）；管道名唯一约定 `kDefaultContextPipeName` |
| `src/contextapi/transport/LocalHttpTransport.{h,cpp}` | 回环 HTTP 通道：`QTcpServer`；**三层纵深防御**（token 空 → fail closed；`Content-Type` 必须 json 阻断 CORS 简单请求；`Origin` 必须同源同端口 → 403；定长比较令牌；响应从不带 CORS 头） |
| `src/app/mcp_bridge_main.cpp` | `whalepet-mcp.exe`：stdio ↔ 命名管道字节转发（**故意不加 `WIN32`**，保留控制台）；`--pipe` / `--token` / `--help` |
| `src/contextapi/acp/AcpClient.{h,cpp}` | ACP 客户端：NDJSON over stdio + 子进程生命周期 + `initialize` / `session/*` + 权限自动应答 + 崩溃隔离 |
| `src/contextapi/acp/AcpEventMapper.{h,cpp}` | ACP `session/update` → `CoreSignal` 纯映射（可单测） |
| `src/plugin/process/McpStdioClient.{h,cpp}` | 外部进程插件侧的同款分帧客户端（复用视角） |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| `QProcess` 生命周期 | `UciEngine` / `AcpClient`：start / readyRead 信号 / 写指令 / 结束回收 | 能解释「为什么不 `waitForBytesWritten` 阻塞 UI」 |
| 异步协议状态机 | UCI 的 `isready → readyok` 握手；MCP 的 `initialize → tools/list → tools/call` | 会画一个「发一条、等一个标志响应」的状态转移 |
| 分帧协议 | Content-Length 帧头（stdio / 管道同源）；NDJSON 按行帧 | 能解释「为什么桥接两侧都必须分帧」（真实踩坑） |
| `QLocalServer` / `QLocalSocket` | 命名管道通道；`test_context_pipe` 用**真实桥接进程**端到端验证 | 知道命名管道比 TCP 更适合本机（浏览器不可达） |
| `QTcpServer` / `QTcpSocket` | 回环 HTTP 通道（`127.0.0.1`） | 能说出「仅回环」的访问控制意义 |
| JSON-RPC | `JsonRpcDispatcher`：方法分发 + 错误码 + 参数校验 | 能手写一个最小 JSON-RPC 请求/响应 |
| fail-closed 安全 | token 为空即不监听；Origin 同源校验；无大小/总时长上限的修复 | 能列举「开放本机端口」的所有风险面 |
| 崩溃隔离 | 外部进程插件 / ACP 子进程崩溃不影响宿主；会话状态可查询 | 理解进程边界的价值 |
| 平台 I/O 陷阱 | `std::fread` 读管道会阻塞到读满 4096 字节而永久死锁 → 必须 `_read` | 记住这类「看起来对其实死锁」的坑（见踩坑记录） |
| 字节转发桥 | `mcp_bridge_main.cpp` 两侧都分帧、慢速流不永久阻塞 | 能解释桥接进程存在的理由（把命名管道通道包装成 MCP stdio） |

## 实践任务

### 任务 1 · 读：下一盘棋的通信记录

读 `UciEngine.{h,cpp}`，列出从「用户选难度」到「引擎返回 bestmove」之间，
程序与引擎之间收发的每一条指令；标出哪些是同步等待、哪些是异步信号。

**验收**：能回答「六档棋力（深度 3/4/6/8/11/14 + movetime）如何下发、谁先到谁停」。

### 任务 2 · 读：画三种通道对比表

对比 stdio / 命名管道 / 回环 HTTP：传输对象、谁能连接、安全措施、失败回滚行为。

**验收**：能回答「为什么 token 为空时选择不监听（fail closed）而不是放行？」

### 任务 3 · 读：安全修复复盘

读 `docs/pitfalls/p7/` 中 HTTP 通道相关条目（`TRAP-P7-013` 起的安全加固 8 条），
对照 `LocalHttpTransport` 现行代码，逐条确认修复仍在位。

**验收**：能向别人讲解「浏览器跨站调用本机端口」的完整攻击链与三层防御各自阻断的环节。

## 自检问题

1. `QProcess` 的 `readyRead` 信号驱动解析，相比轮询好在哪里？
2. Content-Length 分帧解决什么问题？两侧不分帧会发生什么（`TRAP-P7-010`）？
3. 命名管道通道为什么对每条新连接**复用** `StdioTransport`？这样做的收益是什么？
4. HTTP 通道的 `Content-Type: application/json` 要求，为什么能阻断 CORS 简单请求？
5. `whalepet-mcp.exe` 为什么「故意不加 `WIN32`」？它和 `WhalePet.exe` 是什么关系？

## 延伸阅读

- [`../CONTEXT-API.md`](../CONTEXT-API.md)（数据模型、方法表、三通道、隐私边界）
- [`../ACP-EVAL.md`](../ACP-EVAL.md)（ACP 协议要点与 `session/update` 映射）
- [`../MINIGAME-INTERFACE.md`](../MINIGAME-INTERFACE.md) §11（UCI 引擎接入规格）
- `tests/test_context_pipe.cpp`、`tests/test_context_http_security.cpp`、`tests/test_process_plugin.cpp`、`tests/test_acp_client.cpp`（含真实子进程端到端）
- `docs/pitfalls/p7/`（`TRAP-P7-010` ~ `TRAP-P7-020` 十条通信/安全真实踩坑）
