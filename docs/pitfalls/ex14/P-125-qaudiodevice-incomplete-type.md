# P-125 · `QMediaDevices::defaultAudioOutput().isNull()` 编译报 C2027（使用了未定义类型 `QAudioDevice`）

- **原编号**：`TRAP-EX14-002`
- **阶段**：EX14（语音播报与语音扩展包）
- **模块**：`src/view/AudioService.cpp`
- **分层**：编译期错误（MSVC + Qt6::Multimedia）

## 1. 现象（可复现）

```
F:\develop\desktoppet\src\view\AudioService.cpp(49,24): error C2027:
    使用了未定义类型“QAudioDevice”
      D:\Qt-debug\include\QtMultimedia\qaudiooutput.h(15,7):
      参见“QAudioDevice”的声明
```

复现：首次引入 `Qt6::Multimedia` 并写出

```cpp
if (QMediaDevices::defaultAudioOutput().isNull()) { ... }
```

即触发。

## 2. 根因

`<QMediaDevices>` 只做了 `class QAudioDevice;` 的**前向声明**，
而 `QAudioDevice::isNull()` 需要**完整类型**才能调用成员函数。
`<QAudioOutput>` 同理只是转发声明（报错位置正是 `qaudiooutput.h` 的 forward-declare 行）。

即：包含「提供返回值的头」不等于包含「返回类型的头」。

## 3. 解决

在 `AudioService.cpp` 显式补头：

```cpp
#include <QAudioDevice>   // isNull() 需要完整类型（QMediaDevices 只前向声明）
#include <QAudioOutput>
#include <QMediaDevices>
```

重新构建通过（`test_voice` 链接成功）。

## 4. 影响与关联文档

- 影响面：仅 `AudioService` 的「无设备降级」探测一行；不加该头就只能退化为「不探测设备」，
  那会让无声卡环境在首次 `play()` 时才失败（噪声更大）。
- **同类风险**：Qt6 中凡「返回某类型的工厂函数」（`QMediaDevices::defaultAudioOutput`、
  `defaultVideoInput`、`QMediaDevices::audioOutputs()` 的遍历）都需包含对应类型的头。
- 关联：[`VOICE.md`](../../VOICE.md) §4.4（依赖与构建期校验）、
  [`ROADMAP-EX14.md`](../../ROADMAP-EX14.md) V2-4。
