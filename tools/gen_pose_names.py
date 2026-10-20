#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""poses 索引生成器（唯一真源 = assets/poses/poses.json）。

用途
----
把「立绘资源」的三处人工同步（磁盘文件 / src/core/PoseNames.h / assets/assets.qrc）
收敛为「改一份 JSON → 跑一次脚本」。生成物入库，漂移由 tests/test_pose_assets.cpp 拦截
（A1~A9 断言，见 docs/POSE-ASSETS.md §S1.3）。

三个模式
--------
1) `python tools/gen_pose_names.py --bootstrap`
   仅在 poses.json 不存在时使用：以**仓库现状为基准**反向生成索引
   （磁盘文件 + PoseNames.h 现有顺序 + PoseLibrary 的 core/warm 档位 + 源码引用扫描），
   保证生成结果与仓库当前状态一致（不改动任何既有文件）。
2) `python tools/gen_pose_names.py`
   由 poses.json 重写 `src/core/PoseNames.h` 与 `assets/assets.qrc` 的 poses 段。
   **索引数组顺序 = 生成顺序**，不按字母重排（避免无意义 diff）。
3) `python tools/gen_pose_names.py --check`
   只比对不落盘：与仓库文件不一致时打印差异并以退出码 1 结束。

约束
----
* 纯开发期工具，**不进入构建链路**（不引入构建期 Python 依赖，见 docs/README.md §5.1）。
* poses.json 的 `refs` 由 `tools/audit_poses.py --write-refs` 自动回填，本脚本只读。
* 本脚本不访问网络、不修改 assets/poses/*.webp。
"""

import argparse
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
POSES_DIR = os.path.join(ROOT, "assets", "poses")
INDEX_PATH = os.path.join(POSES_DIR, "poses.json")
HEADER_PATH = os.path.join(ROOT, "src", "core", "PoseNames.h")
QRC_PATH = os.path.join(ROOT, "assets", "assets.qrc")
LIBRARY_PATH = os.path.join(ROOT, "src", "view", "PoseLibrary.cpp")

SCHEMA_VERSION = 1
CATEGORY_PREFIXES = ("meme", "work", "daily", "weather", "game", "festival", "react")

HEADER_TEMPLATE = """#pragma once

#include <iterator>

// 本文件由 tools/gen_pose_names.py 从 assets/poses/poses.json 生成，禁止手改。
// {count} 张立绘：统一 256x256 webp（VP8X）。

namespace whalepet::core {{

struct PoseEntry {{
    const char *key;   // 语义 pose 名（状态机使用）
    const char *file;  // 资源文件基名，路径 = :/poses/<file>.webp
}};

inline constexpr PoseEntry kPoses[] = {{
{entries}
}};

// A5：派生量，不再手写常量——中间插入条目也不会静默丢尾项。
inline constexpr int kPoseCount = static_cast<int>(std::size(kPoses));

}} // namespace whalepet::core
"""

QRC_POSES_JSON_LINE = '        <file alias="poses/poses.json">poses/poses.json</file>'


def read_text(path):
    with open(path, "r", encoding="utf-8", newline="") as handle:
        return handle.read()


def write_text(path, text):
    """沿用目标文件既有的换行风格（本仓库工作副本为 CRLF，见 git autocrlf）。

    比较（--check）一律在 LF 归一化后进行，避免「只有换行不同」被误判为漂移。
    """
    text = text.replace("\r\n", "\n")
    if not text.endswith("\n"):
        text += "\n"
    crlf = "\r\n" in read_text(path) if os.path.exists(path) else False
    payload = text.replace("\n", "\r\n") if crlf else text
    with open(path, "w", encoding="utf-8", newline="") as handle:
        handle.write(payload)


def category_of(key):
    if key.endswith("-peek") or key.endswith("-bottom"):
        return "peek"
    for prefix in CATEGORY_PREFIXES:
        if key.startswith(prefix + "-"):
            return prefix
    return "core"


def scene_of(key):
    """peek 族的场景名。

    key 族的语义是「哪个方向的贴边 / 哪个窗口的探头」：
      home-peek / settings-peek / workbench-peek → home / settings / workbench
      home-bottom                              → bottom（底边探头，不是「home」）
    """
    if key.endswith("-peek"):
        return key[: -len("-peek")]
    if key.endswith("-bottom"):
        return "bottom"
    return key


def expected_file(key, category):
    """S4.1 命名模板。"""
    if category == "peek":
        return "dsh-whale-peek-" + scene_of(key)
    return "dsh-whale-state-" + key


def parse_header_entries():
    text = read_text(HEADER_PATH)
    return re.findall(r'\{"([^"]+)",\s*"([^"]+)"\}', text)


def parse_tier_lists():
    """从 PoseLibrary.cpp 的 coreKeys()/warmKeys() 字面量里取档位（bootstrap 用）。"""
    text = read_text(LIBRARY_PATH)

    def grab(func_name):
        match = re.search(func_name + r"\(\)\s*\{(.*?)\n\}", text, re.S)
        if not match:
            return []
        return re.findall(r'QStringLiteral\("([^"]+)"\)', match.group(1))

    return grab("coreKeys"), grab("warmKeys")


def scan_refs(all_keys):
    """扫描 src 下对 pose key 的字面量引用，返回 {key: [相对路径...]}。

    排除：
      * src/core/PoseNames.h —— 索引本身
      * src/view/PoseLibrary.cpp —— core/warm 档位声明（属预载配置，不是使用点）
    这样 refs 才等价于「M1 引用覆盖率」的分子口径。
    """
    excluded = {
        os.path.normcase(HEADER_PATH),
        os.path.normcase(LIBRARY_PATH),
    }
    sources = []
    for base, _dirs, files in os.walk(os.path.join(ROOT, "src")):
        for name in files:
            if not name.endswith((".cpp", ".h")):
                continue
            path = os.path.join(base, name)
            if os.path.normcase(path) in excluded:
                continue
            sources.append(path)

    texts = {}
    for path in sources:
        with open(path, "r", encoding="utf-8", errors="ignore") as handle:
            texts[path] = handle.read()

    refs = {}
    for key in all_keys:
        needle = '"%s"' % key
        hits = []
        for path, text in texts.items():
            if needle in text:
                hits.append(os.path.relpath(path, ROOT).replace("\\", "/"))
        refs[key] = sorted(hits)
    return refs


def bootstrap():
    if os.path.exists(INDEX_PATH):
        sys.stderr.write("poses.json 已存在；bootstrap 仅用于首次建档，已中止。\n")
        return 1

    disk = sorted(
        os.path.splitext(name)[0]
        for name in os.listdir(POSES_DIR)
        if name.endswith(".webp")
    )
    header_entries = parse_header_entries()
    core_keys, warm_keys = parse_tier_lists()

    ordered = list(header_entries)
    known_keys = {key for key, _file in ordered}
    for name in disk:  # 磁盘有、头文件无（理论上不会发生）时按字母追加到末尾
        base = name[len("dsh-whale-state-"):] if name.startswith("dsh-whale-state-") else name
        if name not in {file for _key, file in ordered}:
            key = base
            if key not in known_keys:
                ordered.append((key, name))
                known_keys.add(key)

    all_keys = [key for key, _file in ordered]
    refs = scan_refs(all_keys)

    poses = []
    for key, file_base in ordered:
        category = category_of(key)
        if key in core_keys:
            preload = "core"
        elif key in warm_keys:
            preload = "warm"
        else:
            preload = "none"
        poses.append({
            "key": key,
            "file": file_base,
            "category": category,
            "status": "active",
            "preload": preload,
            "refs": refs[key],
            "note": "bootstrap 自仓库现状（category 由 key 前缀派生；preload 取自 PoseLibrary 档位）",
        })

    document = {
        "schemaVersion": SCHEMA_VERSION,
        "generatedBy": "tools/gen_pose_names.py --bootstrap（首次建档后手改本文件，勿再 bootstrap）",
        "poses": poses,
    }
    with open(INDEX_PATH, "w", encoding="utf-8", newline="\n") as handle:
        json.dump(document, handle, ensure_ascii=False, indent=2)
        handle.write("\n")
    print("bootstrap: %d 条写入 %s" % (len(poses), os.path.relpath(INDEX_PATH, ROOT)))
    return 0


def load_index():
    with open(INDEX_PATH, "r", encoding="utf-8") as handle:
        return json.load(handle)


def render_header(index):
    entries = "\n".join(
        '    {"%s", "%s"},' % (pose["key"], pose["file"]) for pose in index["poses"]
    )
    return HEADER_TEMPLATE.format(count=len(index["poses"]), entries=entries)


def render_qrc(index):
    """把 qrc 里连续的 poses 资源行整块替换（保留其余段与注释）。"""
    text = read_text(QRC_PATH).replace("\r\n", "\n")
    block = [
        '        <file alias="poses/%s.webp">poses/%s.webp</file>' % (pose["file"], pose["file"])
        for pose in index["poses"]
    ]
    block.append(QRC_POSES_JSON_LINE)

    pattern = re.compile(r"(?m)^        <file alias=\"poses/[^\"]+\">[^<]*</file>\n(?:        <file alias=\"poses/[^\"]+\">[^<]*</file>\n)*")
    matches = list(pattern.finditer(text))
    if len(matches) != 1:
        raise SystemExit("assets.qrc 中 poses 资源行不是单一连续块（命中 %d 处），拒绝改写" % len(matches))
    start, end = matches[0].span()
    return text[:start] + "\n".join(block) + "\n" + text[end:]


def generate(check_only):
    index = load_index()
    new_header = render_header(index)
    new_qrc = render_qrc(index)
    old_header = read_text(HEADER_PATH).replace("\r\n", "\n")
    old_qrc = read_text(QRC_PATH).replace("\r\n", "\n")

    drift = []
    if new_header != old_header:
        drift.append(os.path.relpath(HEADER_PATH, ROOT))
    if new_qrc != old_qrc:
        drift.append(os.path.relpath(QRC_PATH, ROOT))

    if check_only:
        if drift:
            print("DRIFT: " + ", ".join(drift))
            return 1
        print("OK: PoseNames.h / assets.qrc 与 poses.json 一致（%d 条）" % len(index["poses"]))
        return 0

    if drift:
        write_text(HEADER_PATH, new_header)
        write_text(QRC_PATH, new_qrc)
        print("生成完成：%s（%d 条）" % (", ".join(drift), len(index["poses"])))
    else:
        print("无需改动：生成物已是最新（%d 条）" % len(index["poses"]))
    return 0


def main(argv):
    parser = argparse.ArgumentParser(description="由 assets/poses/poses.json 生成 PoseNames.h 与 qrc poses 段")
    parser.add_argument("--bootstrap", action="store_true", help="首次建档：以仓库现状反向生成 poses.json")
    parser.add_argument("--check", action="store_true", help="只比对，不落盘（漂移时退出码 1）")
    args = parser.parse_args(argv)

    if args.bootstrap:
        return bootstrap()
    return generate(args.check)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
