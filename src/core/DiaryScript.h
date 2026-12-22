#pragma once

// 鲸鱼娘的日记本 —— 纯逻辑（零 Qt）：
//   * 输入计划解析后的操作模型与校验；
//   * 最终正文推算（text / enter / backspace；pause / save 不影响正文）；
//   * 每日一次 + 空闲 100 秒的触发判定。
//
// 外部输入由 Keyboard_Input_emulator 的 --auto-plan 模式执行；
// 本模块不碰进程、不碰界面，便于脱 UI 单测。

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace whalepet::core {

// 每日只触发一次：满足「开关开启 + 今日未触发 + 用户已空闲 >= 100 秒」
inline constexpr int kDiaryIdleThresholdMs = 100 * 1000;
inline constexpr int kDiaryMaxOps = 64;
inline constexpr int kDiaryMaxOpTextLength = 1000;
inline constexpr int kDiaryMaxFinalLength = 2000;

enum class DiaryOpKind {
    Text,      // 输入一段文本
    Pause,     // 停顿 value 毫秒（露出「真实想法」后的思考/犹豫）
    Backspace, // 退格 value 次
    Enter,     // 回车
    Save,      // 保存（Ctrl+S）
};

struct DiaryOp {
    DiaryOpKind kind = DiaryOpKind::Text;
    std::string text; // Text 使用
    int value = 0;    // Pause=毫秒；Backspace=次数
};

struct DiaryEntry {
    std::string id;
    std::vector<DiaryOp> ops;
};

// 校验操作序列：非空；操作数 / 文本长度 / 停顿与退格范围；最终正文非空。
bool validateDiaryOps(const std::vector<DiaryOp> &ops, std::string *errorOut = nullptr);

// 最终正文：依次拼接 text / enter，按 backspace 删除末尾字符（pause / save 忽略）。
std::string diaryFinalText(const std::vector<DiaryOp> &ops);

// 输入字符数（只统计 text 操作的字符；用于估算耗时/诊断）。
int diaryTypedCharCount(const std::vector<DiaryOp> &ops);

// 估算自动输入耗时（毫秒）：字符 * charDelayMs + 停顿 + 退格/回车/保存的保守估计。
int diaryEstimatedDurationMs(const std::vector<DiaryOp> &ops, int charDelayMs = 150);

// 触发判定：开关开启、今天与上次触发日不同、空闲 >= 100 秒。
// today / lastTriggeredDay 为 yyyy-MM-dd 文本；空串表示从未触发。
bool diaryShouldTrigger(bool enabled, const std::string &today,
                        const std::string &lastTriggeredDay, std::int64_t idleMs);

} // namespace whalepet::core
