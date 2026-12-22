# P-127 · 用例里 `"a\x01\x02b"` 的十六进制转义贪婪吞掉 `b`

- **模块**：`tests/test_external_companion.cpp`（EX15 文本净化用例）
- **报错分层**：test（断言失败，非编译错误）
- **严重度**：minor

## 现象（可复现步骤 / 报错原文）

`test_external_companion::sanitizeCollapsesAndTruncates` 首次运行失败：

```
FAIL!  : ExternalCompanionTest::sanitizeCollapsesAndTruncates() Compared values are not the same
   Actual   (QString::fromStdString(sanitizeGameNoticeText("a\x01\x02b"))): "a +"
   Expected (QStringLiteral("a b"))                                      : "a b"
```

## 根因

C++ 的 `\x` 转义**贪婪**读取后续十六进制字符：`"a\x01\x02b"` 中 `\x02b` 被解析为
码点 `0x2B`（`+`），而不是 `\x02` 后接 `b`。于是净化输入实际是 `"a\x01+"`，
控制字符被替换成空格后得到 `"a +"`。产品代码行为正确，**用例字符串写错**。

## 解决或规避

- 用例改为分段字面量：`"a\x01" "\x02" "b"`，让转义在字符串边界处终止。
- 规避：任何 `\x` 后紧跟十六进制字符（`0-9A-Fa-f`）的场合都必须拆段或改用 `\u` / 显式 QChar。

## 影响与关联文档

- `tests/test_external_companion.cpp`（`sanitizeCollapsesAndTruncates`）。
- 产品代码未改动；Debug / Release CTest 47/47 通过。
