# P-124 · 语音合成 prompt 残留 `⏳` 导致本地 TTS 返回 HTTP 400

- **原编号**：`TRAP-EX14-001`
- **阶段**：EX14（语音播报与语音扩展包）
- **模块**：`tools/voice_pack.py`（`to_prompt` 文本清洗）、本地 GPT-SoVITS `api_v2.py`
- **分层**：工具脚本 + 外部服务交互（非本仓库运行时缺陷）

## 1. 现象（可复现）

批量合成第 100 条时，1 条失败：

```text
[fail] ca93482a :: gsv 重试 3 次仍失败：
HTTP 400: {"message":"tts failed",
"Exception":"'gbk' codec can't encode character '\u23f3' in position 27: illegal multibyte sequence"}
```

复现步骤：

1. `python tools/voice_pack.py synth --plan build/voice/plan.json --out build/voice/pack --limit 100`
2. 命中语料中含 `⏳`（U+23F3）的条目即复现，重试 3 次全部失败。

## 2. 根因

两层原因叠加：

1. **本仓库侧**：`to_prompt()` 早期用区间正则清洗 emoji，区间写作
   `[\U0001F000-\U0001FAFF\u2600-\u27BF\uFE0F\u200D\u2190-\u21FF\u2B00-\u2BFF]`，
   **漏掉了 `U+2300–23FF`（Miscellaneous Technical）**，`⏳`（U+23F3）因此漏网进入 prompt。
2. **外部服务侧**：本地 `api_v2.py` 在 Windows 下用 GBK 控制台输出日志，遇到 `⏳` 抛
   `UnicodeEncodeError`，被 FastAPI 捕获后整体返回 `HTTP 400 tts failed`（**并非模型推理失败**）。

即：服务端编码缺陷被我们「没洗干净」的输入触发。

## 3. 解决

`to_prompt()` 改为**按 Unicode 类别判定**，不再依赖手写区间：

```python
_DECOR_CP = {0xFE0F, 0x200D, 0x20E3}          # 变体选择符 / 零宽连接符 / 键帽

def _is_decorative(ch):
    if ord(ch) in _DECOR_CP:
        return True
    return unicodedata.category(ch) in ("So", "Sk", "Cf", "Cs", "Co")
```

覆盖 `So`（Other Symbol，含绝大多数 emoji 与技术符号）与 `Sk`（修饰符），
标点（`Po`）、数学符号（`Sm`）、汉字与字母**不受影响**。

修复后重新 `export`，全库 prompt 变化 **8 条**（0.6%）；已生成的 8 条陈旧产物删除后重跑。

### 3.1 第二次命中：`•`（U+2022）——类别判定不够，必须按服务端编码约束过滤

全量 1,288 条时仍失败 1 条：

```text
[fail] 43115891 :: HTTP 400 ... "'gbk' codec can't encode character '\u2022' in position 23"
原文：「唔…前面是礁石，撞得鲸鱼娘头有点晕，绕开走吧•́ω•̀」
```

`•` 的类别是 **`Po`（Other Punctuation）**，与中文逗号句号同类，**不能整体删除**，
故类别判定无法覆盖。

**最终方案**：既然根因是「服务端只能用 GBK 编码」，就把 prompt 限定在 GBK 字符集内：

```python
def _gbk_safe(ch):
    try:
        ch.encode("gbk"); return True
    except UnicodeEncodeError:
        return False
```

与 `_is_decorative` 串联后重新 `export`，全库 prompt 只变 **1 条**（即失败那条），
重跑补 1 条即全量 **1,288/1,288 成功**。

**结论**：装饰符号用「类别判定」，编码兼容用「GBK 白名单」，两者不可互相替代。

## 4. 影响与关联文档

- 影响面：仅 `tools/voice_pack.py` 的 prompt 生成；**语料原文与音频键不受影响**（键取自未清洗文本）。
- 同类风险：任何含「非 `Po`/非汉字」装饰字符的台词都可能触发，故改为类别判定而非补区间。
- 关联：[`VOICE.md`](../../VOICE.md) §2.3（`text` / `prompt` 分离）、
  [`ROADMAP-EX14.md`](../../ROADMAP-EX14.md) V1-4。
- 补充结论：外部服务的 GBK 控制台问题是**上游缺陷**，本仓库不去修（standalone 外部项目零改动），
  只保证送进去的文本不含其无法编码的字符。
