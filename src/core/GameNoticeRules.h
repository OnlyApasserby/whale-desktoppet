#pragma once

// EX15：外部游戏桥接的**文本通知规则**（零 Qt，可脱 UI 单测）。
//
// 职责边界：
//   * 只做「语气 → 既有立绘」的白名单映射（不接受外部直传 pose，守住资产门禁）；
//   * 只做文本净化（控制字符 / 空白折叠 / UTF-8 字符数截断）；
//   * 不做业务判断（成交 / 爆仓的语义留在游戏侧桥接）。
//
// 协议与阈值口径见 docs/EXTERNAL-BRIDGE.md、docs/ROADMAP-EX15.md。

#include "core/GameSnapshot.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace whalepet::core {

inline constexpr std::size_t kGameNoticeMaxTextChars = 120; // 展示字符数上限（UTF-8 码点）
inline constexpr int kGameNoticeMaxPerFile = 8;             // 单帧最多接受的通知条数
inline constexpr int kGameNoticeMaxPerPoll = 1;             // 每次轮询最多展示条数
inline constexpr std::int64_t kGameNoticeMinGapMs = 10'000; // 两条通知的最小展示间隔
inline constexpr std::int64_t kGameNoticeMinTtlMs = 3'000;
inline constexpr std::int64_t kGameNoticeMaxTtlMs = 300'000;
inline constexpr std::int64_t kGameNoticeDefaultTtlMs = 120'000;

// 语气 → 立绘（未知 tone 一律回落 normal；返回值恒非空）。
const char *gameNoticePose(const std::string &tone);

// 净化展示文本：控制字符转空格、折叠连续空白、去首尾空白、
// 超过 kGameNoticeMaxTextChars 个码点时截断并追加「…」（总长仍不超过上限）。
std::string sanitizeGameNoticeText(const std::string &raw);

// TTL 夹取到 [kGameNoticeMinTtlMs, kGameNoticeMaxTtlMs]；<=0 取默认值。
std::int64_t clampGameNoticeTtl(std::int64_t ttlMs);

// 通知是否已过期（atMs + ttlMs < nowMs）。
bool gameNoticeExpired(const GameNotice &notice, std::int64_t nowMs);

} // namespace whalepet::core
