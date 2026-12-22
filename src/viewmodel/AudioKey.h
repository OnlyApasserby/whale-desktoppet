#pragma once

// 语音键（docs/VOICE.md §2.1）：
//   voiceKey(text) = lowercase_hex( sha1( utf8( trim( nfc(text) ) ) ) )   // 40 字符
//
// **必须与 tools/voice_pack.py 的 voice_key() 逐字节一致** —— 生成器用 Python 算键，
// 播放层用 C++ 算键，两侧不统一就是「1,288 条全部查不到」。一致性由 test_voice 的
// 向量用例守住（夹具由 Python 侧生成）。
//
// 为什么落在 viewmodel 而不是 core：`whalepet_core` 是**零 Qt 依赖**的纯 C++ 库
// （见 cmake/Libraries.cmake 的说明），而 QCryptographicHash 属 Qt6::Core。
// 为不破坏该口径，本文件放在 viewmodel 层。

#include <QString>

namespace whalepet::viewmodel {

QString voiceKey(const QString &text);

} // namespace whalepet::viewmodel
