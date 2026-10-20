# P-119 同一索引语义在三处实现不一致（peek 场景名推导 / refs 相对路径）

| 字段 | 取值 |
|---|---|
| 阶段 | EX12 优化收口（poses 索引治理） |
| 模块 | `tools/gen_pose_names.py` / `tools/audit_poses.py` / `tests/test_pose_assets.cpp` / `cmake/Tests.cmake` |
| 报错分层 | test |
| 严重度 | minor |
| 原始编号 | TRAP-EX12-002 |

## 1. 现象（可复现步骤）

**现象 A（场景名推导）**：索引落地后跑审计：

```
$ python tools/audit_poses.py
门禁问题：
  - home-bottom: file=dsh-whale-peek-bottom 期望 dsh-whale-peek-home
```

同一套推导在生成器里没报错（生成器只按索引 `file` 字段输出，不校验自身推导），所以
`--check` 是绿的、审计是红的，两边结论相反。

**现象 B（refs 相对路径）**：`test_pose_assets` 新增 A6 用例后：

```
FAIL!  : PoseAssetsTest::indexActiveEntriesHaveRealReferences() 'info.exists()' returned FALSE.
         (home-peek: ref 不存在于 src/core/DesktopEdge.h)
```

## 2. 原因分析

- **现象 A**：`key` 后缀的语义不等于场景名。`home-peek` / `settings-peek` 去掉 `-peek` 就是场景，
  但 `home-bottom` 表示「**底边**探头」（场景 = `bottom`），去掉 `-bottom` 得到的 `home` 是错的。
  生成器、审计脚本、门禁测试三处各写了一份 `scene` 推导，第一次实现三份都错，修的时候必须同时改三处。
- **现象 B**：`refs` 字段的口径没写死。生成器写的是**仓库根相对**路径（`src/core/DesktopEdge.h`），
  门禁测试却按 `WHALEPET_SRC_DIR + ref` 拼接（等于期望 `src` 相对）。两边都「自洽」，合起来就错。
  同类问题在 `cmake/Tests.cmake` 的宏定义里（`WHALEPET_SRC_DIR` vs `WHALEPET_ROOT`）也有一次返工。

**共性**：索引是「一处真源、多处消费者」，而消费侧的推导 / 相对基准没有单一真源，
于是出现「生成物正确、校验错误」的假失败，容易被误判为资源缺失。

## 3. 解决方案

1. **场景名推导收敛为唯一规则并写进文档**（`docs/POSE-ASSETS.md` §S4.1）：

```
key 以 -peek 结尾 → scene = key 去掉 -peek   （home-peek → home）
key 以 -bottom 结尾 → scene = "bottom"        （home-bottom → bottom，底边探头）
file = dsh-whale-peek-<scene>.webp
```

2. 生成器 `scene_of()`、审计 `expected_file()`、测试用例内联推导三处**逐字对齐**（注释互相指认）；
3. `refs` 口径定为**仓库根相对**，并写进索引字段表（§S1.1）；测试改用 `WHALEPET_ROOT` 拼接，
   `cmake/Tests.cmake` 同步把宏从 `WHALEPET_SRC_DIR` 改为 `WHALEPET_ROOT`；
4. 复跑结果：`python tools/audit_poses.py` 无门禁问题、`python tools/gen_pose_names.py --check` 一致、
   `test_pose_assets` **34 passed / 0 failed**。

## 4. 预防措施

- **索引类改造落地前，先把「字段口径」写进文档**（谁相对谁、后缀怎么映射），再动手写三份实现；
- 生成器不能只「按索引输出」——它自己也要跑一遍**反向校验**（本轮审计脚本承担），
  否则生成器与校验器会互相「证明对方正确」；
- 同一语义出现第 2 份实现时，必须留注释指认第一份（本轮在三处注释互相指认）；
- 门禁断言失败时先问「是数据错还是校验基准错」，禁止直接改数据迁就校验（本次两处都是校验侧/推导侧修正，资源文件未被迁就）。
