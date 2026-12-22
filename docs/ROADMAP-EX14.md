# ROADMAP-EX14 · 语音播报与语音扩展包

> **阶段性质**：**EX（扩展阶段）**——主目标（P0~P13）已交付，本阶段不涉及核心玩法与状态机语义变更。
> **设计真源**：[`VOICE.md`](VOICE.md)。**边界**：[`README.md`](README.md) §五（已由「不做 TTS」改签为「不做在线 TTS」）。
> 建立于 2026-11-14；owner 决策见 `VOICE.md` §0.2（D-1~D-4）。

---

## 一、范围

把 1,288 条内置文案配上离线音频，音频以**独立扩展包**分发；运行期**不联网、不内嵌 TTS 引擎**。

| 维度 | 内容 |
|---|---|
| **含** | 音频键（由正文派生）· 语音包加载与查表 · Qt Multimedia 播放层 · 播放仲裁 · 4 个设置项 · 生成器工具链 · 语音扩展包产物 |
| **不含** | 在线 TTS · ASR · 语音唤醒 · 口型同步 · 语音包在线下载 · 第三方音频解码库 |
| **触碰红线** | `QT_ANDROID`/跨平台（否）· `default.qss`（否）· 小游戏插件族（否）· `workState` 语义（否）· LLM/联网（否） |

---

## 二、交付物

| # | 交付物 | 落位 | 依赖前置 |
|---|---|---|---|
| ① | **音色权重**（ex14 / stella 派生）与训练记录 | 仓库外（owner 本机 `E:\7\GPT-SoVITS-…`）；仓库只留记录 | V1-1 |
| ② | **生成器** `tools/voice_pack.py`（`export` / `synth` / `check` / `pack`） | 仓库 | ① |
| ③ | **`core::AudioKey`**（NFC + trim + UTF8 + SHA1，与生成器向量一致）；**语料与 `CorpusLoader` 零改动** | `src/core/AudioKey.h` | ② |
| ④ | **播放层**：`core::AudioRules` + `viewmodel::VoicePackLoader` + `view::AudioService`（含 `IAudioSink`） | 仓库 | ③ |
| ⑤ | **宿主接线 + 设置项**（`voice_enabled` / `voice_volume` / `voice_pack_dir` / `voice_bubble_follow`，「内容与服务」页新分组） | `PetWindow`、`SettingsDialog`、`SettingsKeys` | ④ |
| ⑥ | **语音扩展包** `WhalePet-<ver>-voice-zh.zip`（≈28 MB） | 发布产物（不入库） | ①② |
| ⑦ | **`test_voice`** 测试目标 + 文档四处同步 | `cmake/Tests.cmake`、`docs/*` | ③④⑤ |

---

## 三、实施步骤（V1 → V4）

### V1 · 素材链（离线，仓库外 + `tools/`）

| 步骤 | 动作 | 产物 / 判据 |
|---|---|---|
| V1-1 | 用 DeepSeek TTS（`stella`）生成 **8~10 分钟**中文训练样本，覆盖短感叹 / 撒娇 / 吐槽 / 数字英文混排四种语体 | `<samples>/*.wav`，人工听检无明显机械感 |
| V1-2 | `gsv_pipeline` 跑通微调：`doctor` → `run --dry-run` → `run --to train_gpt` | ✅ `SoVITS_weights_v2Pro/whalepet_e10_s520.pth` + `GPT_weights_v2Pro/whalepet-e20.ckpt`；全流程 **480 s**（102 条切片 / 8.3 分钟音源） |
| V1-3 | 写 `tools/voice_pack.py export`：遍历 `assets/corpus/*.json` 的 `line.text` 与 `dialogue.question/answers` → 算 `voiceKey` → 导出待合成清单（`key` / `text` / `prompt`）；**不写回语料** | 清单 1,288 条（实测去重后仍 1,288，零重复） |
| V1-4 | 写 `synth`：启 `api_v2.py`（9880）→ 逐条 `POST /tts` → wav → `ffmpeg` → mp3 32 kbps 单声道；**按 `mood` 自动切换三档参考音频**（`VOICE.md` §1.3）；失败重试 3 次并落清单 | `audio/*.mp3`；实测 ≈ **21.5 MB**，合成 ≈ **1.1 s/条** |
| V1-5 | 写 `pack` + `check`：生成 `manifest.json`、打包 zip、六条门禁断言（`VOICE.md` §6.2） | zip 与 manifest 自洽 |

> **工具边界**：`tools/voice_pack.py` 是**离线工具**，与 `gen_pose_names.py` 同类。
> **不进入主程序依赖**，不影响 `README.md` §5.1「零第三方依赖」口径。

### V2 · 运行期骨架（不接线，可单测）

| 步骤 | 动作 | 判据 |
|---|---|---|
| V2-1 | `cmake/QtDependencies.cmake` 加 `Multimedia` + **构建期校验** `windowsmediaplugin.dll` | ✅ 已落地（`if(WIN32)` 下 FATAL_ERROR；口径见 `VOICE.md` §4.4） |
| V2-2 | `AudioRules`（纯逻辑） | ✅ `isClickScene` / `perceptualVolume` / `decideVoice`，落 `viewmodel`（core 零 Qt，见 §4.1 修正） |
| V2-3 | `viewmodel::VoicePackLoader`（扫目录 / 解析 / 查表 / 统计） | ✅ 5 组容错用例：未配置 / 坏 JSON / 格式或版本不符 / 正常包 / 文件缺失 |
| V2-4 | `view::AudioService` + `IVoiceSink` + 多媒体实现 + 3 实例池 | ✅ 懒初始化（无设备降级静音）+ 抢占 + 失败计数；测试**不构造**真实实现 |
| V2-5 | `AudioKey` 与 Python 生成器的**向量一致性用例** | ✅ **15 条**夹具（emoji / 全角标点 / 中英混排 / 首尾空白）逐条相等；语料与 `CorpusLoader` **零改动** |

### V3 · 接线与交互

| 步骤 | 动作 | 判据 |
|---|---|---|
| V3-1 | 台词确定即 `voiceKey(text)` 查表播放（**不等流式打完**） | ✅ 接线点在 `PosePresenter::present`（唯一台词出口），`bubble_stream_ms=40ms/字` 下不延迟 |
| V3-2 | **点击去抖**：`click.*` 间隔 < 阈值时只播最后一条 | ✅ `decideVoice` + 单次定时器；非连击**立即播**（零延迟）、连击**立即掐断**并挂起最后一条 |
| V3-3 | ~~`voice_bubble_follow`（气泡时长跟随音频）~~ | ⛔ **未采纳**（owner 2026-11-14 只确认 4 个键；该键不在范围内） |
| V3-4 | 4 个设置项四处同步 + 「内容与服务」页「语音」分组 | ✅ `voice_enabled` / `voice_volume` / `voice_pack_dir` / `voice_click_debounce_ms`；含状态回显 |
| V3-5 | 回填 `VOICE.md` §八 的实测值 | ✅ M-V1 / M-V3 / M-V4 / M-V7 已回填 |
| V3-6 | 深夜静默 | ✅ 与既有 `night_quiet` 联动：`daySlotOf(hour)==LateNight` 时不播（每次播报实时判定） |

### V4 · 验收与发布

| 步骤 | 动作 |
|---|---|
| V4-1 | `test_voice` 全绿；Debug / Release **CTest 45 → 46/46** ✅（9 个用例，0.13 s） |
| V4-2 | 发布回归：`scripts/package-release.ps1` + `TESTING.md` §8.2 十一项 ✅ 第 1~9 项（第 10 项待人工） |
| V4-3 | 语音包单独打包（`WhalePet-voice-zh.zip` 23.20 MB）并登记 `release.md` ✅ |
| V4-4 | 文档同步：`README.md`（索引 / 边界 / 测试目标数 46）、`SETTINGS.md`（4 键）、`VOICE.md`（落位修正 + 实测）✅；`CORPUS.md` 确认零改动 |
| V4-5 | 踩坑登记 `docs/pitfalls/ex14/P-124`、`pitfalls/index.md` 补行 ✅ ｜ 实施期另见 `P-125`（`QAudioDevice` 需显式包含头） |

### V5 · 待办（未做，交付后追加）

| # | 事项 | 原因 |
|---|---|---|
| 1 | `packages.md` 补语音包分发说明 | 本轮只登记了 `release.md`；语音包不并入三产物，需在打包文档补一节 |
| 2 | `PERFORMANCE.md` 的 M-V 小节并入 | M-V1/3/4/7 现只写在 `VOICE.md` §八，尚未并入统一性能表 |
| 3 | A6 目视验收 | 需 owner 装上语音包、随机抽听 ≥10 条 |

---

## 四、验收标准（A1~A6）

| # | 项 | 通过条件 |
|---|---|---|
| **A1** | 构建 | Debug / Release 退出码 0；`Multimedia` 缺失时 configure **必须** FATAL_ERROR（反向验证） |
| **A2** | 测试 | CTest **46/46**（Debug + Release），`test_voice` 全绿，既有 45 项**零回归** |
| **A3** | 语料一致性 | `voice_pack.py check` 六条断言全过；内置语料 **1,288 条 key 覆盖率 100%**；孤儿条目仅告警 |
| **A4** | 降级 | 无语音包 / 坏包 / 文件缺失 / 后端失败 四种场景下，程序**功能完整、仅无声**，且有日志 |
| **A5** | 交互 | 深夜静默、提醒仲裁联动、点击去重、气泡时长跟随四项手动验证通过 |
| **A6** | 目视验收（**由 owner 执行**） | 全量包装上后随机抽 10 条：音频与文本**逐条对应**、无串音、无明显延迟；A6 未完成不得宣称阶段完成 |

---

## 五、明确不做

1. 运行期联网 TTS / 语音包在线下载器。
2. ASR、语音对话、唤醒词、口型同步。
3. 引入 Python 解释器、libtorch、onnxruntime、任何第三方音频解码库。
4. 把音频并入主包（三产物体积口径不变）。
5. 修改 `default.qss` / `project.qss` 的取值口径（设置页沿用既有样式）。
6. 语音包多音色切换（一包一音色，未来如需多音色按新 EX 立项）。

---

## 六、风险与处置（实施期）

| ID | 风险 | 处置 |
|---|---|---|
| R-1 | 8 GB 显存训练 OOM | `batch_size=2` 已实测稳定；训练期**禁止**开 WebUI 训练页（`gsv_pipeline` R-03） |
| R-2 | 文本改动 → 音频错配 | 键由正文派生：文本一改键即变，查不到**只静默、绝不会错配**；`check` A-2 检出覆盖率下降 |
| R-3 | 首播延迟手感差 | 3 实例池 + 说话前预热；不达标则高频 scene 改预合成 WAV 子集（单独立项） |
| R-4 | 测试环境无声卡致红 | 强制 `IAudioSink` 替身，`test_voice` 禁止真实播放器 |
| R-5 | 训练样本授权 | `VOICE.md` §1.3；权重不入库、不对外分发、不商用 |
| R-6 | 气泡与语音不同步 | `voice_bubble_follow` 提供联动；默认关，避免行为突变 |
