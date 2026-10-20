# P-116 · 无 BOM 的 .ps1 含中文 → PowerShell 5.1 按 ANSI 解析，脚本语法全崩

- **阶段**：P13（语料库外置与图形化接入）
- **模块**：`scripts/convert-lines-to-corpus.ps1`
- **报错分层**：script
- **严重度**：minor（脚本自身问题，未影响产品代码与构建）

---

## 1. 现象（可复现步骤 / 报错原文）

新建迁移脚本（UTF-8 **无 BOM**，含中文注释与中文字符串）后执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/convert-lines-to-corpus.ps1
```

解析阶段即失败，报错位置与实际代码行**对不上**：

```
所在位置 ...\convert-lines-to-corpus.ps1:137 字符: 52
+     [System.IO.File]::WriteAllText($path, $json + \"`n\", $utf8)
+                                                    ~~~~~~~~~~~
表达式或语句中包含意外的标记“`n\", $utf8)
...
字符串缺少终止符: '。
```

同一份文件用 UTF-8 阅读器看是完全合法的 PowerShell。

## 2. 原因分析

- **已验证**：文件为 UTF-8 无 BOM；PowerShell 5.1 在无 BOM 时按**当前 ANSI 代码页（GBK）**解码 `.ps1`，
  中文字符被拆成非法字节，导致引号 / 括号配对错乱，报错位置偏移。
- **已验证**：把脚本改为**纯 ASCII**（英文注释与提示）后，同一解释器一次通过。
- **排除**：脚本逻辑错误、路径含空格、执行策略。

## 3. 解决或规避

1. 项目脚本一律**纯 ASCII**（含注释与输出文案）；需要中文时改为 `Write-Host` 的 UTF-8 输出或放进文档；
2. 若必须保留中文：`.ps1` 保存为 **UTF-8 with BOM**（BOM 对 `pwsh` 无副作用）；
3. 不要用「改写编码后原地重写」的方式修（同文件读写混编码会二次损坏，工具已拦截）；直接重写文件。

## 4. 预防措施（可回灌为规则）

- 新增 `scripts/*.ps1` 时先确认编码：无 BOM 则内容必须纯 ASCII；
- 脚本报「字符串缺少终止符 / 括号不匹配」但肉眼看不到问题 → 先怀疑编码，不要改逻辑；
- 与 `qt-msvc-cmake` 第 2 节「`.ps1` 保存为 UTF-8 with BOM」互为印证：
  **本仓库选择更严格的口径——纯 ASCII**。

## 5. 影响与关联文档

- 影响：一次脚本执行失败；产品代码、构建与测试未受影响（迁移脚本重写后一次成功）。
- 关联：`docs/ROADMAP-P13.md` §4、`scripts/convert-lines-to-corpus.ps1` 文件头说明。
