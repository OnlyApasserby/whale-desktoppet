#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""gen_voice_vectors.py — 生成 `tests/test_voice.cpp` 用的语音键向量夹具。

为什么需要它：语音键由 Python 生成器（tools/voice_pack.py）与 C++ 运行期
（src/viewmodel/AudioKey.cpp）各算一遍，**两侧必须逐字节一致**，否则 1,288 条
音频全部查不到。本脚本从真实语料里挑样本 + 三条手工构造用例，输出 C++ 数组。

用法：
    python tools/gen_voice_vectors.py            # 打印到 stdout
    python tools/gen_voice_vectors.py --write    # 直接改写 tests/test_voice.cpp 的夹具块
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import voice_pack as vp  # noqa: E402

MANUAL = [
    "  首尾有空白的测试文本  ",
    "中文与 English 混排 123",
    "全角标点：你好——世界！",
]
COUNT = 15


def collect():
    rows = []
    items = vp.build_plan()
    # 优先挑「带 emoji」「含英文数字」「短句」三类，覆盖归一化最容易出偏差的输入
    buckets = [
        [i for i in items if any(ord(c) > 0x1F000 for c in i["text"])],
        [i for i in items if "CPU" in i["text"] or "Token" in i["text"] or "Lv" in i["text"]],
        items,
    ]
    seen = set()
    for bucket in buckets:
        for item in bucket:
            if item["key"] in seen:
                continue
            seen.add(item["key"])
            rows.append((item["key"], item["text"]))
            if len(rows) >= COUNT - len(MANUAL):
                break
        if len(rows) >= COUNT - len(MANUAL):
            break
    for text in MANUAL:
        rows.append((vp.voice_key(text), text))
    return rows


def render(rows):
    lines = []
    for key, text in rows:
        escaped = text.replace("\\", "\\\\").replace('"', '\\"')
        lines.append('    {"%s",\n     "%s"},' % (key, escaped))
    return "\n".join(lines)


def main(argv):
    rows = collect()
    body = render(rows)
    if "--write" in argv:
        path = os.path.join(vp.REPO_ROOT, "tests", "test_voice.cpp")
        with open(path, "r", encoding="utf-8") as fh:
            text = fh.read()
        start = text.index("} kKeyVectors[] = {")
        end = text.index("};", start)
        text = text[:start] + "} kKeyVectors[] = {\n" + body + "\n" + text[end:]
        with open(path, "w", encoding="utf-8", newline="\n") as fh:
            fh.write(text)
        print("已写回 %s（%d 条）" % (path, len(rows)))
        return 0
    print(body)
    print("// %d 条" % len(rows))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
