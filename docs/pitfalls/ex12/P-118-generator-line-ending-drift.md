# P-118 生成器统一写 LF，导致 CRLF 工作副本出现「假全文件改写」

| 字段 | 取值 |
|---|---|
| 阶段 | EX12 优化收口（poses 索引治理） |
| 模块 | `tools/gen_pose_names.py` → `src/core/PoseNames.h` / `assets/assets.qrc` |
| 报错分层 | script |
| 严重度 | minor |
| 原始编号 | TRAP-EX12-001 |

## 1. 现象（可复现步骤）

1. 新增 `tools/gen_pose_names.py`，用 `open(..., newline="\n")` 写生成物；
2. 首次跑 `python tools/gen_pose_names.py`，功能正确，`git diff --stat` 也只显示预期行数；
3. 但 git 立刻报警：

```
warning: in the working copy of 'assets/assets.qrc', LF will be replaced by CRLF the next time Git touches it
warning: in the working copy of 'src/core/PoseNames.h', LF will be replaced by CRLF the next time Git touches it
```

4. 此时工作副本里这两个文件已是 LF，而仓库其余文件是 CRLF（`core.autocrlf=true`，无 `.gitattributes`）。
   `--check` 下一次仍报「无漂移」（因为比较前做了 LF 归一化），所以**测试不会发现**，
   只有编辑器 / diff 工具会看到整文件换行改变。

## 2. 原因分析

- 仓库工作副本是 CRLF（Windows + autocrlf），git 只在**提交时**归一化为 LF，索引里看不出差异；
- 生成器按「跨平台最佳实践」写死 LF，等于把目标文件的换行风格改掉；
- 比较逻辑又做了 `\r\n → \n` 归一化，于是「换行被改写」这一真实副作用被自己的检查掩盖；
- 与 `TRAP-EXT0-003`（三方同步）同源：生成物与仓库既有约定不一致时，人肉不易察觉。

## 3. 解决方案

1. `write_text()` 改为**沿用目标文件既有换行风格**：

```python
crlf = "\r\n" in read_text(path) if os.path.exists(path) else False
payload = text.replace("\n", "\r\n") if crlf else text
open(path, "w", encoding="utf-8", newline="").write(payload)
```

2. 一次性把已被写坏的两个文件转回 CRLF（按 LF→CRLF 重写，内容不变）；
3. 复跑 `python tools/gen_pose_names.py --check` → `OK: ... 一致（93 条）`，git 警告消失。

## 4. 预防措施

- **生成器不得擅自决定目标文件的换行风格**：以「目标文件现状」为准，仅在文件不存在时用 LF；
- `--check` 的归一化只用于**内容比较**，不能代替「写入是否改变字节」的验证——改完必须看 `git diff --stat` 行数是否符合预期；
- 任何生成物首次入库时，用 `git diff` 复核一次「改动行数 ≈ 预期改动行数」，出现整文件 diff 一律先查换行 / BOM；
- 相关事实写进 `docs/POSE-ASSETS.md`「阶段 A/C 落地详情」的 A2 行，避免下一个人重踩。
