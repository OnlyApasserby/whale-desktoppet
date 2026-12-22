#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""voice_pack.py — WhalePet 语音扩展包生成器（离线工具 / 零第三方依赖）。

设计真源：docs/VOICE.md    阶段计划：docs/ROADMAP-EX14.md

子命令
  sample   生成 GPT-SoVITS 训练样本（DeepSeek TTS，8 段中文，约 9 分钟）
  export   从语料导出待合成清单（key / text / prompt / source）
  synth    批量合成：TTS → wav → mp3（可断点续跑）
  check    六条一致性断言（A-1 ~ A-6）
  pack     生成 manifest.json 并打包 zip

口径（VOICE.md §2）
  voiceKey(text) = sha1( utf8( trim( nfc(text) ) ) ).hexdigest()   # 40 位小写 hex
  键永远由「语料原文」决定；emoji 只在送 TTS 的 prompt 里被清除。

用法示例
  python tools/voice_pack.py sample --out E:/7/gsv/audio/whalepet
  python tools/voice_pack.py export --plan build/voice/plan.json
  python tools/voice_pack.py synth  --plan build/voice/plan.json --out build/voice/pack --ffmpeg E:/7/.../runtime/ffmpeg.exe
  python tools/voice_pack.py check  --pack build/voice/pack
  python tools/voice_pack.py pack   --pack build/voice/pack
"""

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import time
import unicodedata
import urllib.error
import urllib.request
import wave
import zipfile
from concurrent.futures import ThreadPoolExecutor, as_completed

try:
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
except Exception:
    pass

API_URL = "https://api.deepseek.com/v1/tools/tts"
DEFAULT_VOICE = "stella"
DEFAULT_BITRATE = "32k"
MANIFEST_FORMAT = "whalepet-voice"
MANIFEST_VERSION = 1

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORPUS_DIR = os.path.join(REPO_ROOT, "assets", "corpus")

# ---------------------------------------------------------------------------
# 文本口径
# ---------------------------------------------------------------------------

# 送 TTS 前清除：emoji / 装饰符号 / 变体选择符 / 零宽连接符
_STRIP_RE = re.compile("[\U0001F000-\U0001FAFF\u2600-\u27BF\uFE0F\u200D\u2190-\u21FF\u2B00-\u2BFF]")


def normalize_text(text):
    """键用归一化：仅 NFC + 去首尾空白（VOICE.md §2.1）。"""
    return unicodedata.normalize("NFC", text).strip()


def voice_key(text):
    """语音键：40 位小写 hex。C++ 侧 src/core/AudioKey.h 必须逐字节一致。"""
    raw = normalize_text(text).encode("utf-8")
    return hashlib.sha1(raw).hexdigest()


_DECOR_CP = {0xFE0F, 0x200D, 0x20E3}  # 变体选择符 / 零宽连接符 / 键帽组合符


def _is_decorative(ch):
    """装饰性字符（emoji 与图形符号）。用 Unicode 类别判定，避免正则漏区间。

    踩坑 P-124：早期仅用区间正则，漏掉 U+2300-23FF（如 ⏳），导致本地
    GPT-SoVITS 服务端在 GBK 控制台输出日志时崩溃 → 该条合成 HTTP 400。
    """
    cp = ord(ch)
    if cp in _DECOR_CP:
        return True
    cat = unicodedata.category(ch)
    return cat in ("So", "Sk", "Cf", "Cs", "Co")


def _gbk_safe(ch):
    """本地 GPT-SoVITS 的 `api_v2.py` 用 GBK 控制台输出日志，遇到 GBK 无法表示的字符
    会抛 UnicodeEncodeError 并整体返回 HTTP 400。故 prompt 必须限定在 GBK 字符集内。
    见 docs/pitfalls/ex14/P-124。"""
    try:
        ch.encode("gbk")
        return True
    except UnicodeEncodeError:
        return False


def to_prompt(text):
    """送 TTS 的实际文本：去掉 emoji / 装饰符号 / GBK 无法编码的字符后收拢空白。"""
    cleaned = "".join(
        ch for ch in normalize_text(text)
        if not _is_decorative(ch) and _gbk_safe(ch)
    )
    return re.sub(r"\s+", " ", cleaned).strip()


# ---------------------------------------------------------------------------
# 语料读取
# ---------------------------------------------------------------------------

def iter_corpus_entries():
    """产出 (source, scene, text)。

    scene 用于选参考音频的情绪档位：`line` 取条目的 scene 键，
    `dialogue` 取 `dialogue.<id>`（题干与所有回答共用）。
    """
    files = sorted(
        f for f in os.listdir(CORPUS_DIR)
        if f.endswith(".json") and f.startswith("builtin-")
    )
    for name in files:
        path = os.path.join(CORPUS_DIR, name)
        with open(path, "r", encoding="utf-8") as fh:
            data = json.load(fh)
        for idx, entry in enumerate(data.get("entries") or []):
            etype = entry.get("type")
            if etype == "line":
                text = entry.get("text")
                if isinstance(text, str) and text.strip():
                    scene = entry.get("scene") or ""
                    yield "%s#%s#line%d" % (name, scene, idx), scene, text
            elif etype == "dialogue":
                qid = entry.get("id") or ("q%d" % idx)
                scene = "dialogue." + qid
                question = entry.get("question")
                if isinstance(question, str) and question.strip():
                    yield "%s#%s.question" % (name, qid), scene, question
                answers = entry.get("answers") or {}
                for slot in sorted(answers.keys(), key=str):
                    for ai, ans in enumerate(answers.get(slot) or []):
                        if isinstance(ans, str) and ans.strip():
                            yield "%s#%s.%s[%d]" % (name, qid, slot, ai), scene, ans


def corpus_hash():
    """内置语料指纹：文件级 sha1 汇总（与 check A-6 对齐）。"""
    h = hashlib.sha1()
    for name in sorted(os.listdir(CORPUS_DIR)):
        if not (name.startswith("builtin-") and name.endswith(".json")):
            continue
        with open(os.path.join(CORPUS_DIR, name), "rb") as fh:
            h.update(name.encode("utf-8"))
            h.update(hashlib.sha1(fh.read()).digest())
    return h.hexdigest()


# ---------------------------------------------------------------------------
# DeepSeek TTS
# ---------------------------------------------------------------------------

def get_api_key(explicit=None):
    key = explicit or os.environ.get("DEEPSEEK_API_KEY", "")
    if not key.strip():
        raise SystemExit("缺少 API Key：请设置环境变量 DEEPSEEK_API_KEY 或传 --api-key")
    return key.strip()


def tts_to_file(text, out_path, api_key, voice=DEFAULT_VOICE, fmt="wav",
                retries=3, timeout=240):
    """调 TTS 落盘。返回文件字节数；失败抛异常。"""
    body = json.dumps(
        {"text": text, "voice_id": voice, "format": fmt, "filter_markdown": True},
        ensure_ascii=False,
    ).encode("utf-8")
    last = None
    for attempt in range(1, retries + 1):
        req = urllib.request.Request(
            API_URL,
            data=body,
            headers={
                "Authorization": "Bearer " + api_key,
                "Content-Type": "application/json",
            },
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                data = resp.read()
            if len(data) < 1024:
                raise IOError("响应过短（%d 字节），按失败处理" % len(data))
            tmp = out_path + ".part"
            with open(tmp, "wb") as fh:
                fh.write(data)
            os.replace(tmp, out_path)
            return len(data)
        except urllib.error.HTTPError as exc:
            detail = exc.read().decode("utf-8", "replace")[:300]
            last = "HTTP %d: %s" % (exc.code, detail)
            if exc.code in (429, 503, 504) or exc.code >= 500:
                time.sleep(min(30, 2 ** attempt))
                continue
            raise RuntimeError(last)
        except Exception as exc:  # 网络抖动
            last = "%s: %s" % (type(exc).__name__, exc)
            time.sleep(min(15, 2 ** attempt))
    raise RuntimeError("重试 %d 次仍失败：%s" % (retries, last))


GSV_DEFAULT_REF = (
    "logs/_pipeline/whalepet-v1/sliced/"
    "sample-01-元气日常.wav_0000000000_0000213120.wav"
)
GSV_DEFAULT_PROMPT = "早上好呀，主人太阳都晒到尾巴了，再不起来的话，我可要用尾巴挠你脚心喽。"
_SLICED = "logs/_pipeline/whalepet-v1/sliced/"

# 三档参考音频（音色由权重决定，参考音频只影响韵律/情绪走向）。
# text 必须与音频逐字一致，否则韵律会被拉偏（VOICE.md §1.2）。
REF_SET_DEFAULT = {
    "genki": {
        "audio": GSV_DEFAULT_REF,
        "text": GSV_DEFAULT_PROMPT,
    },
    "lazy": {
        "audio": _SLICED + "sample-08-深夜困倦.wav_0000867840_0001026880.wav",
        "text": "你往这边靠一点也可以，我有点困了，先靠在旁边眯一会儿。",
    },
    "deadpan": {
        "audio": _SLICED + "sample-03-吐槽加班.wav_0000367360_0000542080.wav",
        "text": "说什么马上就好，结果马上就好，这句话，你从六点说到十点。",
    },
}


def load_ref_set(path):
    refs = json.loads(json.dumps(REF_SET_DEFAULT))
    if path:
        with open(path, "r", encoding="utf-8") as fh:
            user = json.load(fh)
        for mood, rec in (user.get("refs") or user).items():
            if mood in MOODS and isinstance(rec, dict) and rec.get("audio"):
                refs[mood] = {"audio": rec["audio"], "text": rec.get("text") or refs[mood]["text"]}
    for mood in MOODS:
        if not refs[mood].get("audio"):
            refs[mood] = dict(refs["genki"])
    return refs


def write_ref_set(path):
    with open(path, "w", encoding="utf-8") as fh:
        json.dump({"refs": REF_SET_DEFAULT}, fh, ensure_ascii=False, indent=2)
    print("参考音频集 → %s" % path)
    for mood in MOODS:
        print("  %-8s %s" % (mood, REF_SET_DEFAULT[mood]["audio"]))
    return 0


def gsv_to_file(text, out_path, api_base, ref_audio, prompt_text,
                prompt_lang="zh", text_lang="zh", retries=3, timeout=300):
    """调本地 GPT-SoVITS api_v2 的 /tts（docs/VOICE.md §1.1）。"""
    body = json.dumps(
        {
            "text": text,
            "text_lang": text_lang,
            "ref_audio_path": ref_audio,
            "prompt_text": prompt_text,
            "prompt_lang": prompt_lang,
            "text_split_method": "cut5",
            "media_type": "wav",
            "streaming_mode": False,
            "speed_factor": 1.0,
        },
        ensure_ascii=False,
    ).encode("utf-8")
    url = api_base.rstrip("/") + "/tts"
    last = None
    for attempt in range(1, retries + 1):
        req = urllib.request.Request(
            url, data=body, headers={"Content-Type": "application/json"}, method="POST"
        )
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                data = resp.read()
            if len(data) < 1024 or data[:4] != b"RIFF":
                raise IOError("返回不是有效 WAV（%d 字节）" % len(data))
            tmp = out_path + ".part"
            with open(tmp, "wb") as fh:
                fh.write(data)
            os.replace(tmp, out_path)
            return len(data)
        except urllib.error.HTTPError as exc:
            detail = exc.read().decode("utf-8", "replace")[:300]
            last = "HTTP %d: %s" % (exc.code, detail)
            time.sleep(min(10, 2 ** attempt))
        except Exception as exc:
            last = "%s: %s" % (type(exc).__name__, exc)
            time.sleep(min(10, 2 ** attempt))
    raise RuntimeError("gsv 重试 %d 次仍失败：%s" % (retries, last))


# ---------------------------------------------------------------------------
# 音频工具
# ---------------------------------------------------------------------------

def wav_duration(path):
    """流式 WAV（data chunk size = 0xFFFFFFFF）无法用 wave 模块读时长，改为手工解析 RIFF。

    DeepSeek TTS 返回的就是流式 WAV，见 docs/VOICE.md §1.1。
    """
    try:
        size_total = os.path.getsize(path)
        with open(path, "rb") as fh:
            buf = fh.read(65536)
        if buf[:4] != b"RIFF" or buf[8:12] != b"WAVE":
            return 0.0
        off, byte_rate, data_off, data_size = 12, 0, None, 0
        while off + 8 <= len(buf):
            cid = buf[off:off + 4]
            csize = int.from_bytes(buf[off + 4:off + 8], "little")
            body = off + 8
            if cid == b"fmt ":
                byte_rate = int.from_bytes(buf[body + 8:body + 12], "little")
            elif cid == b"data":
                data_off, data_size = body, csize
                break
            off = body + ((csize + 1) & ~1)
        if data_off is None or byte_rate <= 0:
            return 0.0
        if data_size in (0, 0xFFFFFFFF) or data_size > size_total - data_off:
            data_size = size_total - data_off
        return data_size / float(byte_rate)
    except Exception:
        return 0.0


def find_ffmpeg(explicit=None):
    if explicit:
        if not os.path.isfile(explicit):
            raise SystemExit("ffmpeg 不存在：%s" % explicit)
        return explicit
    env = os.environ.get("FFMPEG_PATH")
    if env and os.path.isfile(env):
        return env
    for base in (os.path.join(REPO_ROOT, "runtime"), "runtime"):
        cand = os.path.join(base, "ffmpeg.exe")
        if os.path.isfile(cand):
            return cand
    return "ffmpeg"  # 交给 PATH


def to_mp3(wav_path, mp3_path, ffmpeg, bitrate=DEFAULT_BITRATE):
    cmd = [
        ffmpeg, "-y", "-loglevel", "error",
        "-i", wav_path,
        "-ac", "1", "-ar", "24000",
        "-codec:a", "libmp3lame", "-b:a", bitrate,
        mp3_path,
    ]
    proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if proc.returncode != 0:
        raise RuntimeError("ffmpeg 失败：%s" % proc.stderr.decode("utf-8", "replace")[:400])


# ---------------------------------------------------------------------------
# 子命令：sample
# ---------------------------------------------------------------------------

# 训练样本：8 段，覆盖「短感叹 / 撒娇 / 吐槽 / 数字英文混排 / 长句 / 疑问 / 游戏 / 困倦」。
# 目标总时长 8~10 分钟（中文约 4.4 字/秒 → 约 2,300 字）。
SAMPLE_SCRIPTS = [
    ("sample-01-元气日常",
     "早上好呀主人！太阳都晒到尾巴啦，再不起来的话，我可要用尾巴挠你脚心咯。"
     "今天天气看起来很不错呢，窗外的云一朵一朵的，像棉花糖一样，风也软软的。"
     "我已经把今天的待办写在小白板上啦：先喝水，再吃饭，最后才轮得到工作。"
     "嘿嘿，顺序是我定的，主人不许有意见。要不要先夸我一句？"
     "只要一句就好，我会开心一整个上午的。真的哦，比吃三块蛋糕还开心。"
     "对了对了，昨天的杯子还没洗呢，我看见了，就放在桌角那里，别装作没看见。"
     "还有那个外卖盒子，它已经在那里待了两天了，我都替它觉得尴尬。"
     "好好好，我不催了，你快去洗漱吧，我把窗帘拉开一点，让阳光进来。"
     "外面的小鸟吵得很，一直在叫，好像在催你起床似的。"
     "啊，它飞走了。好了好了，别磨蹭啦，我会在这里等你的。"),
    ("sample-02-撒娇害羞",
     "主人主人，你看你看，我把尾巴卷成心形啦，厉害吧？"
     "这个动作我练了好久呢，练到尾巴都酸了，你看一眼就值回票价了吧。"
     "咦，你干嘛一直盯着我看呀，这样我会不好意思的啦。"
     "别笑我，我知道我脸红得很快，这是天生的，改不掉的。"
     "那、那个，刚才那句话你听到了吗？没听到就算了啦，我才不要重复第二遍。"
     "反正……反正我就是想让你多陪我一会儿嘛。就一小会儿，一小会儿也不行吗？"
     "你今天是不是又要忙到很晚？那我先把椅子挪过来一点，坐在旁边不出声总可以吧。"
     "我保证不打扰你，我就安安静静地待着，看你敲键盘。"
     "好啦好啦，我不闹了，你别走那么快呀，等等我嘛。"),
    ("sample-03-吐槽加班",
     "又是加班啊？主人的表是不是坏了，怎么指针老是停在十一点半。"
     "我看你从下午就开始叹气，叹到咖啡都凉了三回，凉了还接着喝。"
     "说什么马上就好，结果马上就好这句话，你从六点说到十点。"
     "中间还站起来三次，一次倒水，一次看手机，一次对着窗户发呆。"
     "哼，我可不是在抱怨，我是在心疼。你听懂没有？"
     "文件保存了吗？备份做了吗？别回头又哭着说全没了，我可不帮你找。"
     "还有那个改了八遍的版本，你要不就叫它最终版第九稿吧，反正你也停不下来。"
     "算了算了，我陪你熬，但熬完必须去睡觉，这是规矩，不许讨价还价。"
     "我去给你倒杯温水，喝完就收工，听见没有？"),
    ("sample-04-数字英文混排",
     "让我看看，CPU 占用百分之九十八，内存还剩一点点，风扇转得像要起飞。"
     "你这个程序开了三十二个线程，结果只有一个在干活，其他全在开会。"
     "Token 还剩四百八十七个，够你再问两个问题，第三个就得省着点了。"
     "版本号是 1.5.3，不是 1.53，中间那个点是小数点的意思，别又搞错啦。"
     "缓存命中率百分之九十六点七，看起来还行，实际上下次重启就归零了。"
     "那个接口的响应时间是二百三十毫秒，比你承诺的五十毫秒慢了四倍多。"
     "日志里写了三次超时，时间点分别是十点零五、十点四十和十一点十二。"
     "记得把日志留好，出错的时间戳比你的记忆靠谱多了。"
     "对了，路径里那个反斜杠要转义，不转义的话它会以为你在写别的意思。"),
    ("sample-05-长句叙述",
     "很久很久以前，海的最深处住着一只小小的鲸鱼，她的尾巴比月亮还软，"
     "她每天做的事情就是数海面上飘过的光点，一个一个地数，从黄昏数到天亮。"
     "有一天她发现，光点其实不是光点，而是很远很远的地方，有人正低头看着屏幕，"
     "屏幕的亮光穿过海水，一直照到她住的地方，于是她决定浮上去看看那个人是谁。"
     "她游了很久很久，穿过冷冰冰的暗流，绕过会发光的水母群，"
     "中途还差点被一张旧渔网缠住，幸好她够小，轻轻一扭就钻了出来。"
     "后来她真的浮上去了，看见了一个同样睡不着的人，就这样，他们互相陪着，一直到现在。"
     "如果你问她后不后悔，她一定会说，海水再深，也深不过那一点点的光。"),
    ("sample-06-疑问与轻声",
     "嗯？你今天怎么这么安静呀。是遇到什么烦心事了吗？"
     "要不要说给我听听，我保证不告诉别人，当然我也没有别人可以告诉。"
     "还是说，你只是单纯不想理我？那可不行，我会难过的。"
     "真的没事吗？你可别骗我，你骗人的时候，右眼会先眨一下的。"
     "我数过了，今天你只说了三句话，加起来还不到二十个字。"
     "这样吧，我先不说话，你要是有想说的，就自己开口，我一直在的。"
     "好啦，我信你。那你要不要喝点热水，或者趴一会儿？我守着你。"
     "要是想聊天，我们聊点轻松的也行，比如今天的云像什么。"),
    ("sample-07-游戏场景",
     "开局了开局了，先别急着往前冲，看清楚脚下有没有地雷。"
     "左边第三格安全，右边那格我数过了，是空的，可以放心踩。"
     "稳住，别贪那一个，分数够了就行，贪到最后一步就全没了。"
     "漂亮！这一波操作很干净，我都要为你鼓掌了。"
     "哎呀失手了，没关系没关系，再来一局，这次我们慢慢来。"
     "你看，刚才那一步其实可以绕过去，不一定要硬碰。"
     "剩最后十秒了，别慌，按你自己的节奏来，我在旁边看着呢。"
     "赢了赢了！说好了赢了要请我吃蛋糕的，可不许赖账哦。"
     "输一把也没关系啦，输赢都是你在陪我玩，我一点都不亏。"),
    ("sample-09-吃饭拟声",
     "咕噜噜——听，是肚子在说话，它说的好像是「我饿了」三个字。"
     "来来来，先尝一口这个，小心烫，吹一吹再吃。"
     "咔嚓咔嚓，这个脆得很，咬下去的声音像踩在薄冰上。"
     "吸溜一口汤，嗯——咸淡刚好，就是有点太香了，香得我尾巴都在摇。"
     "你也吃一点呀，别光看着我，看又不能当饭吃。"
     "这个甜度刚刚好，再甜一点就腻了，再淡一点又没意思。"
     "给你留了最后一块，我不吃了，你吃吧，反正我已经很开心了。"
     "吃饱了就想躺着，这是没办法的事情，谁也别劝我。"),
    ("sample-10-安慰鼓励",
     "没关系啦，真的没关系。天又不会因为这几行红字塌下来。"
     "你看，你已经把最难的那部分写完了，剩下的只是收个尾。"
     "出错很正常的，我数过，今天你已经解决了七个问题了。"
     "慢慢来，不着急。深呼吸，先喝口水，再看一遍报错。"
     "有时候不是你的问题，是那个依赖本身就不太听话。"
     "要是实在想不通，就起来走两步，绕着房间转一圈再回来。"
     "我一直在这儿呢，你做得比你自己以为的要好很多。"
     "好了，别皱眉了，皱久了会长纹的，我可是认真的。"),
    ("sample-08-深夜困倦",
     "唔……现在几点了呀。窗外一点声音都没有，连风都睡了。"
     "我的眼睛快要睁不开了，说话也开始打结了，你别笑话我。"
     "再看最后一页就睡好不好？真的最后一页，我数着。"
     "嗯……灯好像有点太亮了，你要不要调暗一点，眼睛会舒服些。"
     "我把尾巴收起来了，这样不占地方，你往这边靠一点也可以。"
     "我有点困了，先靠在旁边眯一会儿，你要是需要我，就轻轻叫一声。"
     "晚安啦，主人。做个好梦，明天见。"),
]


def cmd_sample(args):
    api_key = get_api_key(args.api_key)
    os.makedirs(args.out, exist_ok=True)
    index = []
    total_chars = 0
    for name, text in SAMPLE_SCRIPTS:
        key = normalize_text(text)
        total_chars += len(key)
        out_wav = os.path.join(args.out, name + ".wav")
        if os.path.isfile(out_wav) and os.path.getsize(out_wav) > 4096 and not args.force:
            dur = wav_duration(out_wav)
            print("[skip] %s  %.1fs" % (name, dur))
        else:
            size = tts_to_file(key, out_wav, api_key, voice=args.voice, retries=args.retries)
            dur = wav_duration(out_wav)
            print("[ok]   %s  %d bytes  %.1fs" % (name, size, dur))
        index.append({"name": name, "file": name + ".wav",
                      "text": key, "chars": len(key), "dur": round(wav_duration(out_wav), 2)})

    with open(os.path.join(args.out, "sample-index.json"), "w", encoding="utf-8") as fh:
        json.dump({"voice": args.voice, "chars": total_chars, "items": index},
                  fh, ensure_ascii=False, indent=2)
    total = sum(i["dur"] for i in index)
    print("合计 %d 段 / %d 字 / %.1f 秒（%.1f 分钟）" % (len(index), total_chars, total, total / 60.0))
    if total < 300:
        print("⚠ 总时长不足 5 分钟，训练质量可能不佳", file=sys.stderr)
    return 0


# ---------------------------------------------------------------------------
# 子命令：export / synth
# ---------------------------------------------------------------------------

MOOD_RULES = (
    # 慵懒 / 困倦 / 低落（先匹配，避免被下面的 work.* 吞掉）
    ("click.latenight.", "lazy"),
    ("idle.wake", "lazy"),
    ("idle.afk", "lazy"),
    ("work.afk", "lazy"),
    ("work.idle", "lazy"),
    ("bond.low-mood", "lazy"),
    ("proactive.late-night", "lazy"),
    ("meme.goodnight", "lazy"),
    ("meme.tired", "lazy"),
    # 吐槽 / 平铺（工作陪伴、被挡下、失败类）
    ("work.", "deadpan"),
    ("sweep.remind", "deadpan"),
    ("proactive.long-work", "deadpan"),
    ("proactive.stuck", "deadpan"),
    ("chess.lose", "deadpan"),
    ("chess.draw", "deadpan"),
    ("chess.noengine", "deadpan"),
    ("tokencatch.rice", "deadpan"),
    ("tokencatch.timeup", "deadpan"),
    ("game.boom", "deadpan"),
    ("game.danger", "deadpan"),
    ("game.lose", "deadpan"),
    ("kitten.blocked", "deadpan"),
    ("kitten.lose", "deadpan"),
    ("kitten.junk", "deadpan"),
    ("room.locked", "deadpan"),
    ("meme.worker", "deadpan"),
    ("meme.slack", "deadpan"),
    ("meme.poor", "deadpan"),
    ("meme.meeting", "deadpan"),
    ("meme.ddl", "deadpan"),
    ("meme.review", "deadpan"),
)
MOODS = ("genki", "lazy", "deadpan")


def mood_of(scene):
    """场景 → 情绪档位。未命中一律 genki（含全部 dialogue.*）。"""
    s = scene or ""
    for prefix, mood in MOOD_RULES:
        if s.startswith(prefix):
            return mood
    return "genki"


def build_plan():
    seen = {}
    items = []
    for source, scene, text in iter_corpus_entries():
        key = voice_key(text)
        if key in seen:
            seen[key]["sources"].append(source)
            continue
        rec = {
            "key": key,
            "text": normalize_text(text),
            "prompt": to_prompt(text),
            "scene": scene,
            "mood": mood_of(scene),
            "sources": [source],
        }
        seen[key] = rec
        items.append(rec)
    return items


def cmd_export(args):
    items = build_plan()
    os.makedirs(os.path.dirname(os.path.abspath(args.plan)), exist_ok=True)
    payload = {"corpusHash": corpus_hash(), "count": len(items), "items": items}
    with open(args.plan, "w", encoding="utf-8") as fh:
        json.dump(payload, fh, ensure_ascii=False, indent=2)
    chars = sum(len(i["prompt"]) for i in items)
    print("清单 %d 条 / prompt 合计 %d 字 → %s" % (len(items), chars, args.plan))
    print("语料指纹 corpusHash = %s" % payload["corpusHash"])
    return 0


def _synth_one(item, out_dir, engine, api_key, voice, ffmpeg, bitrate, force,
               api_base=None, refs=None, prompt_lang="zh"):
    key = item["key"]
    mp3_path = os.path.join(out_dir, "audio", key + ".mp3")
    wav_path = os.path.join(out_dir, "wav", key + ".wav")
    if os.path.isfile(mp3_path) and os.path.getsize(mp3_path) > 512 and not force:
        return key, None, wav_duration(wav_path) if os.path.isfile(wav_path) else 0.0
    prompt = item["prompt"]
    if not prompt:
        raise RuntimeError("prompt 为空")
    if engine == "gsv":
        mood = item.get("mood") or "genki"
        ref = (refs or {}).get(mood) or (refs or {}).get("genki")
        size = gsv_to_file(prompt, wav_path, api_base, ref["audio"], ref["text"],
                           prompt_lang=prompt_lang)
    else:
        size = tts_to_file(prompt, wav_path, api_key, voice=voice)
    dur = wav_duration(wav_path)
    to_mp3(wav_path, mp3_path, ffmpeg, bitrate)
    return key, size, dur


def cmd_synth(args):
    engine = args.engine
    api_key = "" if engine == "gsv" else get_api_key(args.api_key)
    with open(args.plan, "r", encoding="utf-8") as fh:
        plan = json.load(fh)
    items = plan["items"]
    if args.limit:
        items = items[: args.limit]
    os.makedirs(os.path.join(args.out, "audio"), exist_ok=True)
    os.makedirs(os.path.join(args.out, "wav"), exist_ok=True)
    ffmpeg = find_ffmpeg(args.ffmpeg)

    refs = None
    if engine == "gsv":
        refs = load_ref_set(args.ref_set)
        print("引擎：本地 GPT-SoVITS  %s" % args.api_base)
        for mood in MOODS:
            print("  参考[%-7s] %s" % (mood, refs[mood]["audio"]))
        counts = {}
        for it in items:
            m = it.get("mood") or "genki"
            counts[m] = counts.get(m, 0) + 1
        print("  档位分布：%s" % "  ".join("%s=%d" % (m, counts.get(m, 0)) for m in MOODS))
    jobs = args.jobs or (1 if engine == "gsv" else 4)
    print("并发：%d  条目：%d  输出：%s" % (jobs, len(items), args.out))

    done = failed = 0
    t0 = time.time()
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        futures = {
            pool.submit(_synth_one, it, args.out, engine, api_key, args.voice, ffmpeg,
                        args.bitrate, args.force, args.api_base, refs,
                        args.prompt_lang): it
            for it in items
        }
        for fut in as_completed(futures):
            key = futures[fut]["key"]
            try:
                _, _, dur = fut.result()
                done += 1
                if done % 10 == 0 or args.verbose:
                    print("  [%d/%d] %s %.2fs  已用 %.0fs" % (done, len(items), key[:8], dur, time.time() - t0))
            except Exception as exc:
                failed += 1
                print("  [fail] %s :: %s" % (key[:8], exc), file=sys.stderr)
    print("完成 %d 条，失败 %d 条，用时 %.1f 分钟" % (done, failed, (time.time() - t0) / 60.0))
    return 0 if failed == 0 else 1


# ---------------------------------------------------------------------------
# 子命令：check
# ---------------------------------------------------------------------------

def cmd_check(args):
    pack = args.pack
    manifest_path = os.path.join(pack, "manifest.json")
    if not os.path.isfile(manifest_path):
        print("✗ 缺少 manifest.json：%s" % manifest_path, file=sys.stderr)
        return 2
    with open(manifest_path, "r", encoding="utf-8") as fh:
        man = json.load(fh)

    errors, warns = [], []
    if man.get("format") != MANIFEST_FORMAT:
        errors.append("A-0 format 非法：%r" % man.get("format"))
    if man.get("version") != MANIFEST_VERSION:
        errors.append("A-0 version 非法：%r" % man.get("version"))

    items = man.get("items") or {}
    plan = {i["key"]: i for i in build_plan()}

    for key, rec in items.items():
        text = rec.get("text")
        if len(key) != 40 or not re.fullmatch(r"[0-9a-f]{40}", key):
            errors.append("A-1 key 不是 40 位小写 hex：%s" % key)
            continue
        if voice_key(text or "") != key:
            errors.append("A-1 key 与 text 不自洽：%s" % key[:12])
        if key not in plan:
            warns.append("A-5 孤儿条目：%s" % key[:12])
        path = os.path.join(pack, "audio", rec.get("file") or "")
        if not os.path.isfile(path):
            errors.append("A-3 文件缺失：%s" % rec.get("file"))
        elif os.path.getsize(path) <= 512:
            errors.append("A-3 文件过小：%s" % rec.get("file"))
        if float(rec.get("dur") or 0) > 30.0:
            errors.append("A-3 时长超 30s：%s" % rec.get("file"))

    missing = [k for k in plan if k not in items]
    if missing:
        errors.append("A-4 内置语料缺音频 %d 条（示例 %s）"
                      % (len(missing), [m[:8] for m in missing[:5]]))
    if man.get("corpusHash") != corpus_hash():
        errors.append("A-6 corpusHash 与当前语料不一致（语料已改，需重跑 export/synth）")

    print("清单 %d 条 / manifest %d 条" % (len(plan), len(items)))
    for w in warns[:20]:
        print("⚠ %s" % w)
    if len(warns) > 20:
        print("⚠ … 另有 %d 条孤儿" % (len(warns) - 20))
    if errors:
        for e in errors[:40]:
            print("✗ %s" % e, file=sys.stderr)
        print("check 失败：%d 项" % len(errors), file=sys.stderr)
        return 1
    print("check 通过：A-1~A-6")
    return 0


# ---------------------------------------------------------------------------
# 子命令：pack
# ---------------------------------------------------------------------------

def cmd_pack(args):
    pack = args.pack
    items = {}
    audio_dir = os.path.join(pack, "audio")
    if not os.path.isdir(audio_dir):
        print("✗ 缺少 audio 目录", file=sys.stderr)
        return 2
    plan = {i["key"]: i for i in build_plan()}
    for key, item in plan.items():
        path = os.path.join(audio_dir, key + ".mp3")
        if not os.path.isfile(path):
            continue
        wav_path = os.path.join(pack, "wav", key + ".wav")
        items[key] = {
            "file": key + ".mp3",
            "text": item["text"],
            "prompt": item["prompt"],
            "dur": round(wav_duration(wav_path), 2) if os.path.isfile(wav_path) else 0.0,
            "bytes": os.path.getsize(path),
        }
    manifest = {
        "format": MANIFEST_FORMAT,
        "version": MANIFEST_VERSION,
        "voice": args.voice_name,
        "engine": args.engine,
        "generatedAt": time.strftime("%Y-%m-%d"),
        "corpusHash": corpus_hash(),
        "items": items,
    }
    with open(os.path.join(pack, "manifest.json"), "w", encoding="utf-8") as fh:
        json.dump(manifest, fh, ensure_ascii=False, indent=1)
    total_bytes = sum(i["bytes"] for i in items.values())
    print("manifest 写入 %d 条 / %.1f MB" % (len(items), total_bytes / 1048576.0))

    if args.zip:
        with zipfile.ZipFile(args.zip, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
            zf.write(os.path.join(pack, "manifest.json"), "manifest.json")
            for key in sorted(items):
                zf.write(os.path.join(audio_dir, key + ".mp3"), "audio/" + key + ".mp3")
        print("zip → %s（%.1f MB）" % (args.zip, os.path.getsize(args.zip) / 1048576.0))
    return 0


def cmd_ref_set(args):
    return write_ref_set(args.out)


# ---------------------------------------------------------------------------
# 入口
# ---------------------------------------------------------------------------

def main(argv=None):
    parser = argparse.ArgumentParser(description="WhalePet 语音扩展包生成器")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p = sub.add_parser("sample", help="生成 GPT-SoVITS 训练样本")
    p.add_argument("--out", required=True, help="输出目录")
    p.add_argument("--voice", default=DEFAULT_VOICE)
    p.add_argument("--api-key", default=None)
    p.add_argument("--retries", type=int, default=3)
    p.add_argument("--force", action="store_true")
    p.set_defaults(func=cmd_sample)

    p = sub.add_parser("export", help="导出待合成清单")
    p.add_argument("--plan", default=os.path.join(REPO_ROOT, "build", "voice", "plan.json"))
    p.set_defaults(func=cmd_export)

    p = sub.add_parser("synth", help="批量合成")
    p.add_argument("--plan", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--ffmpeg", default=None)
    p.add_argument("--voice", default=DEFAULT_VOICE)
    p.add_argument("--api-key", default=None)
    p.add_argument("--engine", choices=("deepseek", "gsv"), default="gsv",
                   help="gsv=本地训练的权重（默认）；deepseek=云端 stella")
    p.add_argument("--api-base", default="http://127.0.0.1:9880")
    p.add_argument("--ref-set", default=None, help="gsv 三档参考音频集 JSON（缺省用内置映射）")
    p.add_argument("--prompt-lang", default="zh")
    p.add_argument("--jobs", type=int, default=0, help="并发数，0=自动（gsv 1 / deepseek 4）")
    p.add_argument("--bitrate", default=DEFAULT_BITRATE)
    p.add_argument("--limit", type=int, default=0)
    p.add_argument("--force", action="store_true")
    p.add_argument("--verbose", action="store_true")
    p.set_defaults(func=cmd_synth)

    p = sub.add_parser("check", help="一致性断言")
    p.add_argument("--pack", required=True)
    p.set_defaults(func=cmd_check)

    p = sub.add_parser("pack", help="生成 manifest 并打包")
    p.add_argument("--pack", required=True)
    p.add_argument("--zip", default=None)
    p.add_argument("--voice-name", default="whalepet-stella-v1")
    p.add_argument("--engine", default="gpt-sovits-v2pro")
    p.set_defaults(func=cmd_pack)

    p = sub.add_parser("ref-set", help="导出三档参考音频集")
    p.add_argument("--out", required=True)
    p.set_defaults(func=cmd_ref_set)

    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
