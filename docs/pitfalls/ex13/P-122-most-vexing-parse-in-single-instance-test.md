# P-122 `SingleInstanceGuard guard(QString());` 被解析为函数声明，编译报 C2228

| 字段 | 取值 |
|---|---|
| 阶段 | EX13 资源生命周期治理（O3 单实例门） |
| 模块 | `tests/test_single_instance.cpp` |
| 报错分层 | compile |
| 严重度 | minor |
| 原始编号 | TRAP-EX13-001 |

## 1. 现象（可复现步骤）

1. 在 `test_single_instance.cpp` 的「锁路径不可用应降级放行」用例里写：

```cpp
SingleInstanceGuard guard(QString());
QVERIFY2(guard.tryAcquire(), "锁路径不可用时必须降级放行，不得拒绝启动");
```

2. `cmake --build build --config Debug` 失败（原样，控制台为 GBK 乱码，此处按语义复原）：

```
tests\test_single_instance.cpp(86,5): error C2228: “.tryAcquire”的左边必须有类/结构/联合
  [F:\develop\desktoppet\build\test_single_instance.vcxproj]
```

3. 同一文件里 `SingleInstanceGuard guard(lockPath);`（传具名变量）不报错，只有传**临时对象** `QString()` 的这处报错。

## 2. 原因分析

- `SingleInstanceGuard guard(QString());` 中 `QString()` 可被读作「参数类型为『返回 QString 的无参函数』」，
  于是整行成为**函数声明**：`guard` 是函数名，而非对象；
- 因此 `guard.tryAcquire()` 的左边是函数（类型 `SingleInstanceGuard()(...)`），自然报「必须有类/结构/联合」；
- 这是 C++ 的经典歧义（most vexing parse），与 Qt / MSVC 版本无关；只在「以临时对象作为唯一实参」时出现，
  传具名变量时不会被误读，所以同类写法在文件里并存时只有一处报错，容易误判为「某个头文件有宏」。

## 3. 解决方案

改用花括号初始化，明确表达「构造对象」：

```cpp
// 注意：这里必须用花括号 —— `SingleInstanceGuard guard(QString());` 会被解析成
// 函数声明（most vexing parse），`guard` 随即变成函数名而非对象。
SingleInstanceGuard guard{QString()};
```

复跑：`cmake --build build --config Debug` → `test_single_instance.vcxproj -> ...\test_single_instance.exe`，随后 CTest 通过。

## 4. 预防措施

- 构造「仅有临时对象实参」的局部对象时**一律用花括号**（`T obj{arg};`），或先落一个具名变量再传；
- 看到 `error C2228` / `error C2064`（调用非函数）指向一个「明明是对象」的局部变量时，
  第一反应应是**回看它的声明是否被解析成函数声明**，而不是怀疑宏冲突；
- 本类错误的判别特征：报错行的变量**从未出现在其它上下文报错**，且该行括号内只有临时对象构造表达式。
