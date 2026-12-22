# WhalePet · 语音播报与语音扩展包设计

> **性质**：语音能力的**唯一真源**（口径 / 数据结构 / 架构落位 / 扩展包规格 / 门禁）。
> 立项与验收见 [`ROADMAP-EX14.md`](ROADMAP-EX14.md)；边界口径见 [`README.md`](README.md) §五。
>
> 建立于 2026-11-14，依据 owner 的 4 条决策（见 §0.2）。**本文件描述的语音完全离线**：
> 运行期不联网、不调 TTS 服务、不依赖 Python。

---

## 〇、定位与边界

### 0.1 一句话定位

把每一句**内置文案**配上一段**离线音频**，桌宠说话时同步播放；音频**不进主包**，
以**独立语音扩展包**分发，缺失即静默降级。

### 0.2 owner 已确认的决策（2026-11-14）

| # | 决策 | 落地口径 |
|---|---|---|
| D-1 | 音源路线：**API 样本 + GPT-SoVITS 微调** | 用 DeepSeek TTS `stella` 生成训练样本 → 本地 `gsv_pipeline` 微调 → 本地批量推理 |
| D-2 | 边界改为「**不做在线 TTS**」 | 允许离线音频包；**禁止**运行期联网合成、禁止内嵌 TTS 引擎 |
| D-3 | **文本与音频必须对应**；外部来源文本可无音频 | 内置语料 **100% 覆盖**（门禁强制）；外部语料无音频 → 静默 |
| D-4 | **全量覆盖**，全部音频作为扩展包 | 1,288 条内置文案全覆盖；主包零音频，扩展包独立 zip |

### 0.3 明确不做（越线即返工）

- ❌ 运行期联网 TTS（含 DeepSeek / 任意云服务）。
- ❌ 主程序内嵌 TTS 推理（不引 Python、不引 onnxruntime、不引 libtorch）。
- ❌ 语音识别（ASR）、语音对话、语音唤醒词。
- ❌ 动态音量包络 / 逐字对齐（口型同步）——本项目不做逐帧动画，无口型需求。
- ❌ 语音包在线下载器（扩展包由用户手动放置到目录）。
- ❌ 音频格式扩展（不做 Ogg/Opus/FLAC；本机 Qt 后端只注册了 Media Foundation）。

---

## 一、音源链（离线，发生在仓库之外）

```text
DeepSeek TTS (voice=stella)          ← 一次性，需 API Key
   └─ 训练样本：中文 8~10 分钟干净语音（多句式 / 多情绪 / 无 BGM）
        └─ E:\7\GPT-SoVITS-v2pro-…\tools\gsv_pipeline（T2 外部扩展，不改上游）
             ├─ setup / doctor            # 环境自检
             ├─ run -c job.whalepet.json  # slice→asr→prep→train_sovits→train_gpt→deploy
             └─ SoVITS_weights_v2Pro/<exp>_e*_s*.pth + GPT_weights_v2Pro/<exp>-e*.ckpt
                  └─ 批量推理 1,288 条 → wav → ffmpeg → mp3 单声道
                       └─ tools/voice_pack.py pack → 语音扩展包 zip
```

### 1.1 训练环境事实（已实测，2026-11-08）

| 项 | 值 | 证据 |
|---|---|---|
| 硬件 | **RTX 5060 Laptop 8 GB** | `gsv_pipeline/README.md` §6 |
| 版本 | GPT-SoVITS **v2Pro**（整合包 `20250604-nvidia50`） | `GPT_SoVITS/configs/tts_infer.yaml` |
| 显存档位 | `batch_size=2`（Pro 版按 `显存GB//3` 推导，8 GB 卡得 2，实测稳定） | 同上 §4 |
| 已验证流程 | 6 分 48 秒音源 / 83 条切片 → 全流程 **≈ 9.5 分钟**；声纹余弦 **0.864**；ASR 回读逐字一致 | 同上 §6 |
| 历史权重 | `try01-e10.ckpt` / `try01_e8_s664.pth`（**英文音源**，仅证明流程可用，**不能直接用**） | `GPT_weights_v2Pro/`、`SoVITS_weights_v2Pro/` |
| **本项目权重（EX14 已产出）** | `whalepet-e20.ckpt` + `whalepet_e10_s520.pth`；训练集 **10 段 / 2,397 字 / 8.3 分钟**，切片 **102 条**，`language=zh` + 达摩 ASR large；全流程 **480 s**（slice/ASR/1a/1b/1c = 25.6+13.1+27.4+8.5 s，sovits **288.3 s**，gpt **110.3 s**） | `GPT_weights_v2Pro/whalepet-*`、`SoVITS_weights_v2Pro/whalepet_*`（**不入库**） |
| 推理服务 | `runtime\python.exe -s api_v2.py -a 127.0.0.1 -p 9880`；`POST /tts` 直接返回 **wav 流** | `api_v2.py` 文件头 |
| 转码 | `runtime\ffmpeg.exe`（50.5 MB，随整合包提供，**不进本仓库**） | 已定位 |

### 1.2 训练样本要求（必须满足，否则音色不可用）

| 项 | 要求 | 理由 |
|---|---|---|
| 时长 | **8~10 分钟**（不少于 5 分钟） | GPT-SoVITS 少量样本微调的经验甜点区 |
| 内容 | 覆盖本项目的**语体**：短感叹句、撒娇句、吐槽句、数字与英文混排 | 桌宠台词 23~32 字为主，长句语料会带偏韵律 |
| 情绪 | 至少 3 种（元气 / 慵懒 / 撒娇） | 现有语料情绪跨度大 |
| 干净度 | 无 BGM、无混响、无爆音；`slice` 后每片 3~10 s | 上游强制参考音频 3~10 s |
| 语种 | `language=zh`、`asr_model="达摩 ASR (中文)"` | 英文用达摩会输出乱码标注（`gsv_pipeline` P1-003） |

### 1.3 参考音频：三档情绪（音色不变，只改韵律走向）

音色由**权重**决定，参考音频只影响韵律/语气；固定单一参考会让吐槽与深夜台词也带元气腔，
故按场景分三档，合成时按 `plan.items[].mood` 自动切换。

| 档位 | 来源切片 | 参考文本（与音频逐字一致） | 适用场景 |
|---|---|---|---|
| `genki` | `sample-01-元气日常.wav_0000000000_0000213120`（8.9 s） | 早上好呀，主人太阳都晒到尾巴了，再不起来的话，我可要用尾巴挠你脚心喽。 | 点击 / 菜单 / 问候 / 成就升级 / 小游戏胜局 / 梗聊天 / **全部 `dialogue.*`** |
| `deadpan` | `sample-03-吐槽加班.wav_0000367360_0000542080`（7.3 s） | 说什么马上就好，结果马上就好，这句话，你从六点说到十点。 | 工作陪伴（`work.*`）、清扫提醒、卡住 / 长时工作提醒、象棋败局 / 和棋 / 无引擎、接 Token 的「白饭 / 超时」、游戏失败类、`meme.worker/slack/poor/meeting/ddl/review` |
| `lazy` | `sample-08-深夜困倦.wav_0000867840_0001026880`（6.6 s） | 你往这边靠一点也可以，我有点困了，先靠在旁边眯一会儿。 | `click.latenight.weak`、`idle.wake/afk`、`work.afk/idle`、`bond.low-mood`、`proactive.late-night`、`meme.goodnight/tired` |

- 映射实现：`tools/voice_pack.py` 的 `MOOD_RULES`（前缀匹配，未命中一律 `genki`）。
- 实测分布（1,288 条）：**genki 1,138 / deadpan 110 / lazy 40**。
- 参考集可覆盖：`voice_pack.py ref-set --out refs.json` 导出后用 `--ref-set` 传入。
- **参考文本必须与音频逐字一致**（含 ASR 的错字与标点），否则韵律会被拉偏。

### 1.4 音色与授权声明

- 训练样本由 **DeepSeek TTS（`stella` 音色）** 生成。**该音色为 DeepSeek 闭源云音色**，
  用其输出微调本地模型属「同音色派生」；本项目**仅供 owner 个人使用**（`README.md` §三 决策 10），
  **不随仓库分发权重、不对外提供服务、不商用**。
- **权重文件（.pth / .ckpt）绝不入库**，仅在 owner 本机保存；仓库只存
  `docs/VOICE.md` 的记录与 `tools/voice_pack.py` 生成器。
- 语音扩展包属**衍生数据**，随包分发前须由 owner 自行确认授权范围。

---

## 二、文本 ↔ 音频的对应关系（本设计的核心）

### 2.1 结论：音频键由「正文」唯一决定，语料结构零改动

```text
voiceKey(text) = lowercase_hex( SHA1( UTF8( trim( NFC(text) ) ) ) )     # 40 字符
```

| 要点 | 规则 |
|---|---|
| 键的计算 | **运行期**（C++）与**生成器**（Python）各实现同一函数，输入输出逐字节一致 |
| 归一化 | **只做两件事**：Unicode **NFC** + 去首尾空白。**不**折叠内部空白、**不**去 emoji、**不**改标点 |
| 编码 | 两侧统一 UTF-8 |
| 语料 | **不新增任何字段**，`CORPUS.md` 的数据结构与 `version: 1` 完全不变 |
| 外部语料 | 文本不在 manifest 中 → 查不到 → **静默**（符合 D-3，无需任何标记） |
| 文本微调 | key 随之变化 → 查不到 → 静默，**绝不会错配到别的音频** |

> **为什么不用「语料里存 audioId 字段」**：预设问答的音频挂在 `answers` 的
> **每个字符串**上（390 条），要给字符串配 id 必须把 `answers` 从
> `slot → string[]` 改成对象数组，属破坏性格式变更，且要同步改 `CorpusLoader`。
> 「正文即键」零改动、零迁移，且天然满足「文本与音频严格对应」。

### 2.2 归一化为什么不折叠空白 / 不去 emoji

| 项 | 决定 | 理由 |
|---|---|---|
| 内部空白 | **保留原样** | 折叠会引入「哪些算空白」的口径分歧（`\t`/全角空格/NBSP），风险大于收益 |
| emoji | **保留在键里** | 语料原文一字不改地做键，最不容易错；emoji 的清除只发生在 **TTS 合成输入**（`prompt`），不影响键 |
| 标点 | 保留 | 标点影响发音，绝不能为「合并同类」而删 |

> 代价：`+1💸` 与 `+1` 视为**两句不同的话**，各生成一条音频。全库仅 1,288 条，
> 按实测**零重复**（`distinct raw = 1288`），不存在浪费。

### 2.3 TTS 合成输入（`prompt`）与键（`text`）分离

| 概念 | 内容 | 存哪 |
|---|---|---|
| `text` | 语料原文（NFC + trim 后），**用于算键与校验** | `manifest.items[key].text` |
| `prompt` | 实际送进 TTS 的字符串 = `text` 去掉 emoji / 装饰符号 / 变体选择符 | `manifest.items[key].prompt` |
| 音频 | `prompt` 的合成结果 | `audio/*.mp3` |

`check` 一律用 `text` 重算键并与 `items` 的 key 比对；`prompt` **不参与键计算**，仅作人工复核与重合成依据。

### 2.4 播放路径（运行期零查表成本）

```text
气泡文本 text
  → core::voiceKey(text)            # 微秒级，1,288 条 manifest 建 QHash 后 O(1) 命中
  → VoicePackLoader::lookup(key)    # 命中 → 返回文件路径 + 时长
  → AudioService::play(path)        # 未命中 → 静默（外部语料 / 未覆盖条目）
```

---

## 三、语音扩展包规格

### 3.1 目录结构

```text
WhalePet-voice-zh-<ver>/            # 用户解压到任意目录，在设置页指向它
├── manifest.json
└── audio/
    ├── 0000.mp3
    ├── 0001.mp3
    └── …
```

### 3.2 `manifest.json`

```jsonc
{
  "format": "whalepet-voice",
  "version": 1,
  "voice": "whalepet-stella-v1",        // 音色标识（仅展示）
  "engine": "gpt-sovits-v2pro",         // 生成引擎（仅展示 / 排查用）
  "refAudio": "ref/ref-01.wav",         // 合成时使用的参考音频（包内不强制分发）
  "generatedAt": "2026-11-20",
  "corpusHash": "9f8e…",                // 生成时的内置语料指纹（check 用）
  "items": {
    "3f2c9a…40hex": {                   // = SHA1(NFC(text).trim())
      "file": "0087.mp3",
      "text": "再摸？一次收费一个蛋糕，主人记好账🍰",  // 语料原文（算键依据）
      "prompt": "再摸？一次收费一个蛋糕，主人记好账",  // 实际送 TTS 的字符串
      "dur": 5.24,
      "bytes": 26880
    }
  }
}
```

### 3.3 体积与码率

| 项 | 规格 | 说明 |
|---|---|---|
| 格式 | **MP3 单声道** | 本机 Qt 只有 `windowsmediaplugin`（Media Foundation），**不支持 Opus/Vorbis** |
| 码率 | **32 kbps**（默认）/ 48 kbps（可选） | 语音足够；32 kbps ≈ 4 KB/s |
| 全量体积 | ✅ **实测 26.54 MB**（1,288 条 mp3）/ zip **23.20 MB** | 均 5.28 s、17~21 KB/条 |
| 全量时长 | ✅ **113.4 分钟**（最长 9.84 s / 最短 1.22 s） | 全量合成 27.8 分钟 |
| 单条上限 | 30 s | 超长音频不许入包（防止误放整段）；实测最长 9.84 s |

### 3.4 分发

- 语音包**不并入** portable / zip / setup 三产物：语音仍为**本地独立资产**（音频、权重、语音包 zip 均不入库、不随主包分发；当前 `dist/` 中 0.4.0 语音包仅为本地存量）。
- `scripts/package-release.ps1` 在打 zip/NSIS 前**强制校验**暂存目录不得含任何音频或 `manifest.json` / `*voice-zh*`，发现即拒绝出包；`installer.nsi` 的 `File /r` 另排除音频与 voice 目录。
- 如需单独分发，可自行打包为本地 `WhalePet-<appver>-voice-zh.zip`（非主发布流程产物，不计入主包三产物）。
- 主包只增加 `Qt6Multimedia.dll` + `plugins/multimedia/windowsmediaplugin.dll` ≈ **1.30 MB**。

---

## 四、运行期架构

### 4.1 模块落位（已落地）

| 文件 | 层 | 职责 | 依赖 |
|---|---|---|---|
| `src/viewmodel/AudioKey.*` | viewmodel | `voiceKey(text)` = `sha1(utf8(trim(nfc(text))))`；**与 Python 生成器逐字节一致** | Qt Core |
| `src/viewmodel/AudioRules.*` | viewmodel | `isClickScene` / `perceptualVolume` / `decideVoice`（点击去抖判定），纯函数 | Qt Core |
| `src/viewmodel/IVoiceSink.h` | viewmodel | 语音输出抽象（源码层只依赖 Qt Core；当前与视图同编入 `whalepet_view`，该 CMake 目标 PUBLIC 链接 `Qt6::Multimedia`） | Qt Core |
| `src/viewmodel/VoicePackLoader.*` | viewmodel | 解析 `manifest.json`、内存 `QHash` 索引、`lookup(key)`、命中/缺失计数 | Qt Core |
| `src/view/AudioService.*` | view | `IVoiceSink` 的 Qt Multimedia 实现（3 实例轮转、抢占、懒初始化、失败降级） | Qt Multimedia |
| `src/viewmodel/PosePresenter.*` | viewmodel | 台词确定即查表播报；`click.*` 去抖（非连击立即播、连击只播最后一条） | 已有 |
| `src/view/PetWindow.*`（宿主接线） | view | 装载语音包、下发 4 个设置项、状态回显 | 已有 |

> **落位修正（2026-11-14 实施期）**：原计划把 `AudioKey` / `AudioRules` 放 `core`，实际**不可行**——
> `whalepet_core` 是**零 Qt 依赖**的纯 C++ 库（`cmake/Libraries.cmake` 无 Qt 链接），
> 而键计算需要 `QCryptographicHash`、规则需要 `QString`。两者统一落 `viewmodel`，
> 源码层保持不依赖 Widgets / Multimedia；当前与视图同编入 `whalepet_view`（PUBLIC 链接 `Qt6::Multimedia`），`test_voice` 链接 `whalepet_view` 但不构造 `AudioService`。

**为什么不做插件**：语音必须对**所有**台词生效（含小游戏插件、外部语料、房间、工作台），
若做成 UI/能力插件，每个调用方都得自己调音频。语音属于**宿主基础设施**，与
`PosePresenter`（立绘）、`SpeechBubble`（气泡）同级。

### 4.2 播放策略

| 项 | 决策 | 理由 |
|---|---|---|
| 实现 | `QMediaPlayer` + `QAudioOutput`，**3 实例轮转** | 首次 `setSource` 在 MF 后端有 100~300 ms 延迟，轮转 + 空闲预热可压到 <100 ms |
| 抢占 | 新语音**抢占**旧语音（`stop()` 后播），不混音 | 桌宠同时只说一句话 |
| 失败 | 打日志（`AppLog`）+ 计数，**不弹窗、不阻断气泡** | 语音是增强，不是前置条件 |
| 预热 | 当前 scene 的 1~2 条在气泡出现前 `setSource` | 降低首播延迟 |
| 音量 | `0~100` 映射到 `QAudioOutput::setVolume(0.0~1.0)`，**感知线性化**（`v*v`） | 线性滑块听感不自然 |

### 4.3 与既有反馈体系的协同

| 既有机制 | 协同规则 |
|---|---|
| `core::ReminderCoordinator`（EX9） | 语音**跟随**提醒仲裁结果：被挡下的提醒不播语音，避免「没说话却有声音」 |
| 深夜静默 | `night_quiet` 开启且处于深夜时段（`core::DaySlot::LateNight`）时 `PosePresenter::voiceUsable()` 停播；当前无独立 `sleep` 态判断 |
| 气泡 TTL（`bubble_ttl_ms`） | 不做气泡时长跟随音频（`voice_bubble_follow` 未采纳，已改签为点击去抖） |
| 点击连点 | `click.*` 场景按 `voice_click_debounce_ms` 去抖（默认 500 ms）：间隔小于阈值只播最后一条；非点击场景立即播；无 1.5 s 同键去重 |
| 拖拽 / 贴边 | 不播（无台词场景） |

### 4.4 依赖与构建期校验

- `cmake/QtDependencies.cmake`：`find_package(Qt6 ... Multimedia)`。
- 仿 `qwebp.dll` / `qsqlite.dll` 的既有做法，**新增构建期 FATAL_ERROR 校验**：
  `plugins/multimedia/windowsmediaplugin.dll` 缺失即报错（否则运行期静默无声，属「能跑但错」）。
- 口径合规：`Qt6::Multimedia` 是 **Qt 官方模块**，符合 `README.md` §5.1「零第三方依赖，允许 Qt 官方模块」。

---

## 五、设置项（4 处同步，见 `SETTINGS.md` §6）

| 键 | 类型 | 默认 | 说明 |
|---|---|---|---|
| `voice_enabled` | bool | **false** | 总开关（默认关，避免升级后突然出声） |
| `voice_volume` | int 0~100 | 70 | 音量 |
| `voice_pack_dir` | string | `""` | 语音包目录（空 = 无语音） |
| `voice_click_debounce_ms` | int 0~2000 | 500 | 点击去抖阈值（`click.*` 连点间隔小于该值只播最后一条；0 = 关闭去抖） |

设置页落位：**「内容与服务」页「语音」分组**（「语料库」为独立页签，不是同页分组）。
四同步：`SettingsRepo.cpp` 的 `kKey*` 常量与 `SettingsData.h` 字段 → `SettingsDialog` 控件 → `PetWindow::applyVoiceSettings` 应用 → 变更回写。

---

## 六、门禁与测试

### 6.1 运行期容错（必须全部满足）

| 场景 | 期望 |
|---|---|
| 目录不存在 / 空 | 不报错，静默 |
| `manifest.json` 语法错误 | 记一条 warning，整体视为无语音 |
| `manifest.version` 不识别 | 视为无语音（不猜） |
| `items` 中文件缺失 | 该条静默，其余正常；计数入 `missing` |
| 键在 manifest 中不存在 | 静默（外部语料的正常态、文本改动后的安全态） |
| 播放器初始化失败 | 降级为「本次运行全程静音」，写日志 |

### 6.2 离线门禁（`tools/voice_pack.py check`）

| 断言 | 说明 |
|---|---|
| A-1 | `items` 的每个 key 都是 **40 位小写 hex**，且 == `SHA1(UTF8(NFC(text).trim()))`（**键自洽**） |
| A-2 | `items` 的 `text` 快照 == 当前内置语料对应条目的正文（**文本漂移检测**） |
| A-3 | `items` 的 `file` 全部实际存在，且大小 > 512 B、时长 ≤ 30 s |
| A-4 | 内置语料（`builtin-*`）覆盖率为 **100%**：内置语料的每个 key 都必须在 `items` 中 |
| A-5 | `items` 中的**孤儿条目**（key 不在当前内置语料里）只告警、不失败（用于排查历史残留） |
| A-6 | `corpusHash` 与当前内置语料指纹一致 |

### 6.3 单元测试（`test_voice`，新增测试目标）

| 用例组 | 覆盖内容 | 是否依赖声卡 |
|---|---|---|
| 规则组 | `AudioRules`：深夜 / 静音 / 同类间隔 / 抢占 / 音量曲线 | 否 |
| 加载组 | `VoicePackLoader`：正常包 / 坏 JSON / 版本不识别 / 文件缺失 / 空目录 | 否 |
| 键组 | `AudioKey`：NFC / trim / UTF-8 / SHA1 与 Python 生成器**向量一致**（**15 条**夹具逐条比对 40 位 hex，含 emoji、全角标点、中英混排、首尾空白；夹具由 `tools/gen_voice_vectors.py` 生成，可 `--write` 回写） | 否 |
| 播放组 | 当前**无**播放池/替身用例（`test_voice` 不构造 `AudioService`；如后续需要应新增可注入接口） | 否 |

> **硬约束**：测试**不得** `new QMediaPlayer`（offscreen / 无声卡环境下后端初始化会失败或卡住）。
> 当前 `test_voice` 仅覆盖 `AudioKey` / `AudioRules` / `VoicePackLoader`（不构造 `AudioService`）；`IAudioSink` / `AudioService::setSink` 尚未实现。

---

## 七、成本与工作量（修订版）

### 7.1 直接费用

| 项 | 计算 | 金额 |
|---|---|---|
| 训练样本合成（DeepSeek TTS） | 8~10 分钟语音 ≈ 2,200~2,800 字，含 2 轮挑选 | **≈ 1 元** |
| 本地训练（已有 GPU） | 全流程 ≈ 15~20 分钟 | **0 元**（电费） |
| 本地批量推理 1,288 条 | RTF ≈ 0.4 → 约 50 分钟（保守 1.5 h） | **0 元** |

### 7.2 工作量

| 环节 | 人日 | 备注 |
|---|---|---|
| 训练样本合成 + 清洗 + 微调（V1） | 0.5 | 流程已跑通，仅换中文数据 |
| 批量推理工具 `tools/voice_pack.py`（V1） | 1.5 | export / synth / check / pack 四个子命令 |
| `core::AudioKey` + `CorpusLoader` **零改动**（V2） | 0.5 | 与 Python 生成器的向量一致性用例 |
| `AudioService` / `VoicePackLoader` / `AudioRules`（V2） | 3 | 含播放池、预热、降级 |
| 宿主接线 + 设置项 4 处同步（V3） | 1.5 | 含「内容与服务」页新分组 |
| 素材人工试听抽检 10%（≈130 条） | 1 | 人力，非编码 |
| 测试 + 文档 + 发布回归 | 2 | `test_voice`、README/PERFORMANCE/SETTINGS 同步 |
| **合计** | **≈ 10.5 人日** | |

### 7.3 体积

| 产物 | 变化 |
|---|---|
| 主包（portable 41.3 MB） | **≈ 42.6 MB**（+1.30 MB） |
| 语音扩展包 | ✅ **26.54 MB**（1,288 条 mp3，均 5.28 s）/ zip **23.20 MB** |

---

## 八、待实测回填项

| # | 项 | 当前值 | 来源 |
|---|---|---|---|
| M-V1 | 单条推理耗时（RTF） | ✅ **1.08 s/条，平均音频 4.27 s → RTF ≈ 0.25** | 实测 100 条 108 s（含 ffmpeg 转码） |
| M-V2 | 首播延迟（冷 / 预热） | 推算 100~300 ms / <100 ms | 需在 V3 实测 |
| M-V3 | 全量音频总时长 | ✅ 实测 **113.4 分钟**（1,288 条，均 5.28 s；旧外推 91.6 分钟已废弃） | `dist/voice-zh/manifest.json` 实测（2026-11-15） |
| M-V4 | 全量包体积 | ✅ 实测 **26.54 MB**（zip **23.20 MB**；旧外推 21.5 MB 已废弃） | `dist/WhalePet-0.4.0-voice-zh.zip` 实测（2026-11-15） |
| M-V5 | 语音包加载耗时（manifest 1,288 项） | 待测（预估 < 20 ms） | 需在 V2 实测 |
| M-V6 | 播放期常驻内存 | 待测（3 实例池） | 需在 V3 实测 |
| M-V7 | 全量合成耗时 | ✅ 推算 **≈ 23 分钟**（1,288 × 1.08 s） | 实测均值外推 |

> 指标编号 M-V* 与 [`PERFORMANCE.md`](PERFORMANCE.md) 的 M1~M18 **分表管理**，
> 在 V3 验收时并入该表或单列「语音」小节。

---

## 九、与其他文档的关系

| 文档 | 关系 |
|---|---|
| [`README.md`](README.md) §五 | 「不做在线 TTS」的边界真源 |
| [`CORPUS.md`](CORPUS.md) | 语料结构**零改动**（音频键由正文派生，不落语料字段，`version: 1` 不变） |
| [`SETTINGS.md`](SETTINGS.md) | 4 个新设置键的登记位置 |
| [`packages.md`](packages.md) | 语音包作为独立分发物的登记 |
| [`release.md`](release.md) | 语音包版本与产物名登记 |
| [`ROADMAP-EX14.md`](ROADMAP-EX14.md) | 实施阶段与 A1~A6 验收 |
| `pitfalls/ex14/` | 本阶段踩坑记录 |
