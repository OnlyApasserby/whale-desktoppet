# P-115 · 增量构建出现 `LNK1236：损坏或无效的 COFF 节`（静态库损坏，重建目标库即修复）

- **阶段**：EX9（界面与交互优化）
- **模块**：`whalepet_view` 静态库 / `src/viewmodel/builtin/RecycleBinServicePlugin.cpp`
- **报错分层**：link
- **严重度**：major（同一构建目录下**第二次复现**，且不是「重试就好」；但无代码缺陷、无产物残留，重建目标库即恢复）

---

## 1. 现象（可复现步骤 / 报错原文）

### 第一次（EX9 首轮）

改完 `RecycleBinServicePlugin`（新增 `BuiltinServiceHooks *hooks` 参数）后执行：

```powershell
cmake --build build --config Debug --parallel
```

`test_service_plugins` 链接失败：

```
whalepet_view.lib(RecycleBinServicePlugin.obj) : fatal error LNK1236: 损坏或无效的 COFF 节
  [F:\develop\desktoppet\build\test_service_plugins.vcxproj]
EXITCODE=1
```

原样重跑同一条命令 → `EXITCODE=0`，CTest 41/41。当时判为「一次性」。

### 第二次（EX9 续做 B7/B8，同一天）

同一构建目录再次出现，**同一个 obj**，一次性波及 16 个测试目标：

```
whalepet_view.lib(RecycleBinServicePlugin.obj) : fatal error LNK1236 ...
  [build\test_minigame_companion.vcxproj]
  ...（test_flicker / test_recyclebin / test_acp / test_chat / test_content /
       test_game_companion / test_growth / test_python_blocks / test_settings /
       test_study / test_ui_plugin_host / test_observability /
       test_docs_consistency / test_plugin_registry / test_smoke 同报）
EXITCODE=1
```

**原样重试不再有效**（说明不是短暂的写冲突）。

## 2. 原因分析

- **已验证**：
  1. 报错只出现在「从 `whalepet_view.lib` 链接」的目标上，`whalepet_view` 自身的**编译**没有报错；
  2. 单独重建库目标（`cmake --build build --config Debug --target whalepet_view`）→ 退出码 0，
     随即全量构建 → 退出码 0、CTest 全绿；
  3. 代码、头文件、宏定义均无变化，且 Debug / Release 均能通过。
- **结论**：**静态库归档文件（`whalepet_view.lib`）中的该成员处于损坏状态**，不是源文件或编译器错误；
  增量构建在「对象已更新、库未完整重写」的窗口里留下了坏节。
- **明确排除**：磁盘满（构建继续写入其他目标成功）、源码语法/宏、debug/release 混用、缺少 Qt 依赖、
  并行编译竞争（单目标重建即恢复）。
- **未取证**：具体是 `lib.exe` 增量替换成员时的哪一步产生坏节（工具链内部行为，不做进一步调试）。

## 3. 解决或规避

1. 先按**目标重建**处理，不动整个构建目录、不 clean：
   ```powershell
   cmake --build build --config Debug --target whalepet_view --parallel
   cmake --build build --config Debug --parallel
   ```
2. 若重建库仍复现，再按 `debug` 技能定位（记录 `lib.exe` 命令行、成员时间戳、是否有第二个
   MSBuild / Qt Creator 同时在写同一构建目录）；
3. **禁止**：直接 `--clean-first`、删除 `build/`、新建构建目录来绕过。

## 4. 预防措施（可回灌为规则）

- 命中 `LNK1236` 且错误指向**静态库内某个 .obj** 时，判定顺序固定为：
  「单目标重建该库 → 全量构建」，不要先怀疑源码；
- 该现象与「并行构建 + 增量归档」相关，构建结束应确认 `EXITCODE=0` 后再跑 CTest；
- 本条为**工具链/增量归档**问题，与 EX9 的界面改动无关，后续任何阶段命中同款报错可直接套用本节。

## 5. 影响与关联文档

- 影响：两次构建失败（第一次重试通过，第二次按目标重建修复），**无产物污染**；
  修复后 Debug / Release CTest 各 41/41。
- 关联：`docs/BUILD.md`（构建基线）、`docs/ROADMAP-EX9.md` §5、`debug` 技能「重试 3 次」终止纪律。
