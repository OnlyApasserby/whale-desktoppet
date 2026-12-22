# P-126 · `AudioService::ready()` 与 `play()` 互相等待，导致「配好语音包也一声不响」

- **原编号**：`TRAP-EX14-003`
- **阶段**：EX14（语音播报与语音扩展包）
- **模块**：`src/view/AudioService.*`、`src/viewmodel/PosePresenter::voiceUsable`
- **分层**：运行期逻辑缺陷（不出错、不崩溃，只是**静默不播**）

## 1. 现象（可复现）

owner 按 `ROADMAP-EX14.md` §五 配好语音包（`manifest.json` + 1,288 条 mp3）、
勾选「启用语音播报」后点击桌宠：**气泡正常、完全没有声音，日志也没有任何告警**。

复现步骤：

1. 设置 → 内容与服务 → 语音 → 目录指向语音包 → 勾选启用
2. 点击桌宠任意分区
3. 观察：气泡有文字，扬声器无声；`data/logs/whalepet-*.log` 里没有 `[AudioService]` 记录

## 2. 根因

两条路径**互为前置**，形成死锁：

```text
PosePresenter::voiceUsable()
    └─ if (!m_voice->ready()) return false;      // ① 前置判断
            ↑
AudioService::ready()  →  m_ready               // ② 初始为 false
            ↑
AudioService::play()   →  ensureInitialized()    // ③ 唯一把 m_ready 置 true 的地方
```

① 因为 ② 为 false 直接返回 → ③ 永远不会被调用 → ② 永远是 false。

补充：`ensureInitialized()` 是**懒初始化**（刻意避免在无声卡 / CI 环境启动多媒体后端），
所以「构造即 ready」这条直觉在这里不成立。

## 3. 解决

`ready()` 改为**未初始化时乐观返回 true**，把真实可用性探测留在首次 `play()` 内：

```cpp
bool ready() const override { return !m_initialized || m_ready; }
```

- 首次：`ready()` 返回 true → 调用 `play()` → `ensureInitialized()` 探测设备 →
  成功 `m_ready=true`；失败 `m_ready=false`（并打一条 `[AudioService] 未检测到音频输出设备`）。
- 之后：`ready()` 如实返回 `m_ready`，无设备时不再反复尝试。

## 4. 验证

`tools/voice_probe.cpp`（开发期探针，不注册 CTest）在 **offscreen** 平台下逐层打印：

```text
[probe] QPA 平台 = offscreen
[probe] 1) 装载语音包 build\voice\pack → 成功（条目 1288，音色 whalepet-stella-v1）
[probe] 2) 文本 =「今天心情怎么样呀？」
[probe]    键   = 715e6f13a7fa73453f5cd6e82c5b0a2bc2385a8f
[probe] 3) 命中 → build/voice/pack/audio/715e....mp3（1.82 s，7725 字节）
[probe] 4) AudioService.ready() = true（未初始化时为乐观值）
[probe]    音量 80% → 有效 64%；播放调用 1 次
[probe] 5) 4 秒后：播放调用 1 次，失败 0 次，槽位 3，ready = true
```

## 5. 附带发现（不是产品缺陷，但会误导演排）

Windows 下把 stdout/stderr **重定向到文件/管道**时，Qt 会认为「没有控制台」并把 `qInfo/qWarning`
送到 `OutputDebugString`，于是日志文件是空的 —— 看起来像「程序什么都没打印」。
排查时需加：

```powershell
$env:QT_ASSUME_STDERR_HAS_CONSOLE = "1"
```

同时 offscreen 需要 `QT_PLUGIN_PATH` 指向 Qt 安装的 `plugins`（Debug 构建目录未部署插件）。

## 6. 影响与关联文档

- 影响面：**所有**语音播报（100% 静默），但不影响其它功能，属「功能形同虚设」而非崩溃。
- 教训：**懒初始化 + 前置可用性判断**是经典死锁组合；新增此类「懒加载后端」时，
  前置判断必须允许「未初始化」这种乐观态。
- 关联：[`VOICE.md`](../../VOICE.md) §4.2、[`ROADMAP-EX14.md`](../../ROADMAP-EX14.md) V2-4 / V3-1。
