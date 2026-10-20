#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""poses 资源审计（M1~M8 静态口径）+ refs 回填。

用法
----
    python tools/audit_poses.py                 # 只打印报告（不改文件）
    python tools/audit_poses.py --write-refs     # 回填 poses.json 的 refs 字段
    python tools/audit_poses.py --check-refs     # 只比对，refs 过期时退出码 1

口径（唯一真源：docs/POSE-ASSETS.md §五）
----------------------------------------
* 分子/分母都以 **poses.json 索引条目**为基准。
* 「引用」= `src/` 中除 `PoseNames.h`（索引生成物）与 `PoseLibrary.cpp`（预载档位声明）
  之外的文件里出现 `"<key>"` 字面量。注释里的提及不算（扫描时剥掉 `//` 之后的内容）。
* M3（常驻内存）/ M9（预载命中率）是**运行期**指标，本脚本不产出，见
  `PoseLibrary::residentBytes()` 与 `ensureLoaded` 的命中计数。

本脚本是开发期工具，不进入构建链路。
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

CATEGORY_PREFIXES = ("meme", "work", "daily", "weather", "game", "festival", "react")
NAME_RE = re.compile(r"^dsh-whale-(?:state-[a-z0-9-]+|peek-[a-z0-9-]+)$")


def read_text(path):
    with open(path, "r", encoding="utf-8", errors="ignore", newline="") as handle:
        return handle.read().replace("\r\n", "\n")


def code_only(text):
    """剥掉行注释：只保留「代码里真的有这个字面量」的部分。"""
    return "\n".join(line.split("//")[0] for line in text.split("\n"))


def scan_refs(keys):
    excluded = {os.path.normcase(HEADER_PATH), os.path.normcase(LIBRARY_PATH)}
    sources = []
    for base, _dirs, files in os.walk(os.path.join(ROOT, "src")):
        for name in files:
            if not name.endswith((".cpp", ".h")):
                continue
            path = os.path.join(base, name)
            if os.path.normcase(path) in excluded:
                continue
            sources.append(path)

    texts = {p: code_only(read_text(p)) for p in sources}
    refs = {}
    for key in keys:
        needle = '"%s"' % key
        refs[key] = sorted(
            os.path.relpath(p, ROOT).replace("\\", "/") for p, text in texts.items() if needle in text
        )
    return refs


def category_of(key):
    if key.endswith("-peek") or key.endswith("-bottom"):
        return "peek"
    for prefix in CATEGORY_PREFIXES:
        if key.startswith(prefix + "-"):
            return prefix
    return "core"


def expected_file(key, category):
    if category == "peek":
        if key.endswith("-peek"):
            scene = key[: -len("-peek")]
        elif key.endswith("-bottom"):
            scene = "bottom"  # home-bottom 是「底边探头」，不是「home 场景」
        else:
            scene = key
        return "dsh-whale-peek-" + scene
    return "dsh-whale-state-" + key


def parse_header_files():
    return re.findall(r'\{"[^"]+",\s*"([^"]+)"\}', read_text(HEADER_PATH))


def parse_qrc_files():
    return re.findall(r'alias="poses/([^"]+)\.webp"', read_text(QRC_PATH))


def main(argv):
    parser = argparse.ArgumentParser(description="poses 资源审计（M1~M8）")
    parser.add_argument("--write-refs", action="store_true", help="回填 poses.json 的 refs")
    parser.add_argument("--check-refs", action="store_true", help="refs 与代码不一致时退出码 1")
    args = parser.parse_args(argv)

    with open(INDEX_PATH, "r", encoding="utf-8") as handle:
        document = json.load(handle)
    poses = document["poses"]
    keys = [pose["key"] for pose in poses]

    scanned = scan_refs(keys)
    drift = [pose["key"] for pose in poses if sorted(pose.get("refs") or []) != scanned[pose["key"]]]

    if args.check_refs and drift:
        print("REFS-DRIFT: %d 条与代码不一致（例：%s）" % (len(drift), ", ".join(drift[:5])))
        return 1
    if args.write_refs and drift:
        for pose in poses:
            pose["refs"] = scanned[pose["key"]]
        with open(INDEX_PATH, "w", encoding="utf-8", newline="\n") as handle:
            json.dump(document, handle, ensure_ascii=False, indent=2)
            handle.write("\n")
        print("refs 已回填 %d 条" % len(drift))
    elif drift:
        print("提示：refs 有 %d 条与代码不一致，可跑 --write-refs 回填" % len(drift))

    total = len(poses)
    with_refs = [pose for pose in poses if scanned[pose["key"]]]
    preloaded = [pose for pose in poses if pose.get("preload") in ("core", "warm")]
    redundant = [pose for pose in preloaded if not scanned[pose["key"]]]
    ref_points = sum(len(scanned[pose["key"]]) for pose in poses)
    disk = {os.path.splitext(name)[0] for name in os.listdir(POSES_DIR) if name.endswith(".webp")}
    header_files = parse_header_files()
    qrc_files = parse_qrc_files()
    index_files = [pose["file"] for pose in poses]
    consistent = len(
        set(index_files) & disk & set(header_files) & set(qrc_files)
    )
    naming_ok = [pose for pose in poses if NAME_RE.match(pose["file"])]
    retired_reserved_bytes = sum(
        os.path.getsize(os.path.join(POSES_DIR, pose["file"] + ".webp"))
        for pose in poses
        if pose.get("status") in ("retired", "reserved")
        and os.path.exists(os.path.join(POSES_DIR, pose["file"] + ".webp"))
    )
    total_bytes = sum(
        os.path.getsize(os.path.join(POSES_DIR, name)) for name in os.listdir(POSES_DIR) if name.endswith(".webp")
    )

    def pct(numerator, denominator):
        return "%.1f%%" % (100.0 * numerator / denominator) if denominator else "N/A"

    print("== poses 资源审计 ==")
    print("条目总数            : %d" % total)
    print("M1 引用覆盖率       : %s（%d/%d）" % (pct(len(with_refs), total), len(with_refs), total))
    print("M2 预载冗余率       : %s（预载 %d 张，其中零引用 %d 张）"
          % (pct(len(redundant), len(preloaded)), len(preloaded), len(redundant)))
    print("M4 复用密度         : %.2f（引用点 %d / 有引用 %d）"
          % ((float(ref_points) / len(with_refs)) if with_refs else 0.0, ref_points, len(with_refs)))
    print("M5 索引一致率       : %s（%d/%d）"
          % (pct(consistent, total), consistent, len(index_files)))
    print("M6 命名合规率       : %s（%d/%d）" % (pct(len(naming_ok), total), len(naming_ok), total))
    print("M7 零引用存量       : %d" % (total - len(with_refs)))
    print("M8 打包冗余体积     : %s（%d/%d 字节；不退役策略下仅作观测）"
          % (pct(retired_reserved_bytes, total_bytes), retired_reserved_bytes, total_bytes))
    print("M3 常驻立绘内存     : 运行期指标，见 PoseLibrary::residentBytes()（单测断言 ≤10 MiB）")
    print("M9 预载命中率       : 运行期指标，见 PoseLibrary 命中计数（见 docs/PERFORMANCE.md）")

    orphans = [pose["key"] for pose in poses if not scanned[pose["key"]]]
    if orphans:
        print("零引用清单         : " + " ".join(orphans))
    problems = []
    if disk != set(index_files):
        problems.append("磁盘与索引文件集不一致")
    if header_files != index_files:
        problems.append("PoseNames.h 与索引顺序/内容不一致（跑 gen_pose_names.py）")
    if qrc_files != index_files:
        problems.append("assets.qrc 与索引不一致（跑 gen_pose_names.py）")
    for pose in poses:
        expected = expected_file(pose["key"], category_of(pose["key"]))
        if pose["file"] != expected:
            problems.append("%s: file=%s 期望 %s" % (pose["key"], pose["file"], expected))
    if problems:
        print("门禁问题：")
        for item in problems:
            print("  - " + item)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
