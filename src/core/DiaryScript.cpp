#include "core/DiaryScript.h"

namespace whalepet::core {

bool validateDiaryOps(const std::vector<DiaryOp> &ops, std::string *errorOut)
{
    const auto fail = [errorOut](const char *message) {
        if (errorOut != nullptr) {
            *errorOut = message;
        }
        return false;
    };
    if (ops.empty()) {
        return fail("日记输入计划为空");
    }
    if (ops.size() > static_cast<std::size_t>(kDiaryMaxOps)) {
        return fail("日记输入计划操作数过多");
    }
    int textTotal = 0;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        const DiaryOp &op = ops[i];
        switch (op.kind) {
        case DiaryOpKind::Text:
            if (op.text.empty()) {
                return fail("日记文本操作不能为空");
            }
            if (op.text.size() > static_cast<std::size_t>(kDiaryMaxOpTextLength)) {
                return fail("单段日记文本过长");
            }
            textTotal += static_cast<int>(op.text.size());
            break;
        case DiaryOpKind::Pause:
            if (op.value < 0 || op.value > 30000) {
                return fail("日记停顿毫秒数必须在 0..30000");
            }
            break;
        case DiaryOpKind::Backspace:
            if (op.value < 1 || op.value > 1000) {
                return fail("日记退格次数必须在 1..1000");
            }
            break;
        case DiaryOpKind::Enter:
        case DiaryOpKind::Save:
            break;
        }
    }
    if (textTotal > kDiaryMaxFinalLength) {
        return fail("日记正文总长度超过上限");
    }
    const std::string finalText = diaryFinalText(ops);
    if (finalText.empty()) {
        return fail("日记最终正文为空");
    }
    if (errorOut != nullptr) {
        errorOut->clear();
    }
    return true;
}

std::string diaryFinalText(const std::vector<DiaryOp> &ops)
{
    std::string out;
    for (const DiaryOp &op : ops) {
        switch (op.kind) {
        case DiaryOpKind::Text:
            out += op.text;
            break;
        case DiaryOpKind::Enter:
            out += '\n';
            break;
        case DiaryOpKind::Backspace:
            if (op.value > 0) {
                const std::size_t count = static_cast<std::size_t>(op.value);
                if (out.size() <= count) {
                    out.clear();
                } else {
                    out.erase(out.size() - count);
                }
            }
            break;
        case DiaryOpKind::Pause:
        case DiaryOpKind::Save:
            break;
        }
    }
    return out;
}

int diaryTypedCharCount(const std::vector<DiaryOp> &ops)
{
    int count = 0;
    for (const DiaryOp &op : ops) {
        if (op.kind == DiaryOpKind::Text) {
            count += static_cast<int>(op.text.size());
        }
    }
    return count;
}

int diaryEstimatedDurationMs(const std::vector<DiaryOp> &ops, int charDelayMs)
{
    const int delay = (charDelayMs > 0) ? charDelayMs : 150;
    int total = 0;
    for (const DiaryOp &op : ops) {
        switch (op.kind) {
        case DiaryOpKind::Text:
            total += static_cast<int>(op.text.size()) * delay;
            // 标点/空格/换行停顿的保守余量
            total += static_cast<int>(op.text.size()) * 25;
            break;
        case DiaryOpKind::Pause:
            total += op.value;
            break;
        case DiaryOpKind::Backspace:
            total += op.value * 80;
            break;
        case DiaryOpKind::Enter:
            total += 200;
            break;
        case DiaryOpKind::Save:
            total += 250;
            break;
        }
    }
    return total;
}

bool diaryShouldTrigger(bool enabled, const std::string &today,
                        const std::string &lastTriggeredDay, std::int64_t idleMs)
{
    if (!enabled) {
        return false;
    }
    if (today.empty()) {
        return false;
    }
    if (!lastTriggeredDay.empty() && lastTriggeredDay == today) {
        return false;
    }
    return idleMs >= kDiaryIdleThresholdMs;
}

} // namespace whalepet::core
