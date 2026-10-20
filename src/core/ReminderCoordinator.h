#pragma once

// EX9：主动打扰的优先级仲裁（界面与交互优化 B4）。
//
// 背景：闪现 / 回收站清理提醒 / 预设对话主动提问三类「主动打扰」各自开定时器，
// 密集时可能叠加——例如 sweep 立绘刚出现就被闪现位移打断，或对话面板与回收站气泡同时弹。
// 本类只做**纯逻辑仲裁**（零 Qt 依赖，可 headless 单测），UI 门槛（是否可见 / 是否有面板 /
// 是否深夜）仍留在 PetWindow，两者叠加：`允许 = UI 门槛 && coordinator.request(...)`。
//
// 规则：
//   1. 高优先级占用期间，低优先级一律让位（同级不抢占）；
//   2. 同类提醒在 minGapMs 内不重复放行；
//   3. 被挡下的提醒登记为 pending，超过 validForMs 即作废（避免两天后突然跳提醒）；
//      validForMs == 0 表示「过期即弃、不排队」（闪现这类低价值打扰）。
//   4. 占用窗口 holdMs 到期自动释放，无需调用方回调（回收站 = 一次性表现的 6s）。

#include <cstdint>

namespace whalepet::core {

enum class ReminderKind {
    None = 0,
    StomachTrash, // 胃袋清空（当前只有日志，保留枚举以便后续接入）
    Flicker,      // 随机闪现（瞬时位移，不占位）
    DialogueAsk,  // 预设对话主动提问（面板，不占位）
    RecycleBin    // 回收站清理提醒（sweep 立绘 + 气泡，占位 6s）
};

inline constexpr int kReminderKindCount = 5;

struct ReminderPolicy {
    int priority = 0;            // 数值越大越优先
    std::int64_t minGapMs = 0;   // 同类最小间隔
    std::int64_t validForMs = 0; // pending 有效期（0 = 不排队）
    std::int64_t holdMs = 0;     // 占用窗口（0 = 不占位）
};

inline ReminderPolicy reminderPolicy(ReminderKind kind)
{
    switch (kind) {
    case ReminderKind::RecycleBin:
        // 用户价值最高：可以占位一小会儿，并且排队最多 2 小时
        return { 300, 10 * 60 * 1000LL, 2 * 60 * 60 * 1000LL, 6000 };
    case ReminderKind::DialogueAsk:
        // 本身就是低频（15–30min 抽取一次），只参与优先级仲裁，不占位
        return { 200, 0, 30 * 60 * 1000LL, 0 };
    case ReminderKind::Flicker:
        // 低价值打扰：被挡下即放弃，不排队
        return { 100, 0, 0, 0 };
    case ReminderKind::StomachTrash:
        return { 50, 60 * 60 * 1000LL, 30 * 60 * 1000LL, 0 };
    case ReminderKind::None:
    default:
        return {};
    }
}

class ReminderCoordinator {
public:
    // 申请一次打扰；true = 放行（并登记为已发生）
    bool request(ReminderKind kind, std::int64_t nowMs)
    {
        const int idx = indexOf(kind);
        if (idx < 0) {
            return false;
        }
        expire(nowMs);
        const ReminderPolicy policy = reminderPolicy(kind);

        // pending 过期即作废
        if (m_pendingSince[idx] >= 0 && policy.validForMs > 0
            && nowMs - m_pendingSince[idx] > policy.validForMs) {
            m_pendingSince[idx] = -1;
        }
        // 1. 高优先级占用中 → 让位
        if (m_inFlight != ReminderKind::None
            && policy.priority < reminderPolicy(m_inFlight).priority) {
            rememberPending(idx, nowMs, policy);
            return false;
        }
        // 2. 同类最小间隔
        if (m_lastPresented[idx] >= 0 && nowMs - m_lastPresented[idx] < policy.minGapMs) {
            rememberPending(idx, nowMs, policy);
            return false;
        }

        m_lastPresented[idx] = nowMs;
        m_pendingSince[idx] = -1;
        if (policy.holdMs > 0) {
            m_inFlight = kind;
            m_inFlightUntilMs = nowMs + policy.holdMs;
        }
        return true;
    }

    // 提前释放占用（例如用户立刻关掉了气泡）
    void release(ReminderKind kind)
    {
        if (m_inFlight == kind) {
            m_inFlight = ReminderKind::None;
            m_inFlightUntilMs = 0;
        }
    }

    // 当前占用者（已按时间自动过期）
    ReminderKind inFlight(std::int64_t nowMs) const
    {
        if (m_inFlight != ReminderKind::None && nowMs >= m_inFlightUntilMs) {
            return ReminderKind::None;
        }
        return m_inFlight;
    }

    // 该提醒是否在排队（且未过期）
    bool pending(ReminderKind kind, std::int64_t nowMs) const
    {
        const int idx = indexOf(kind);
        if (idx < 0 || m_pendingSince[idx] < 0) {
            return false;
        }
        const ReminderPolicy policy = reminderPolicy(kind);
        if (policy.validForMs <= 0) {
            return false;
        }
        return nowMs - m_pendingSince[idx] <= policy.validForMs;
    }

    void reset()
    {
        for (int i = 0; i < kReminderKindCount; ++i) {
            m_lastPresented[i] = -1;
            m_pendingSince[i] = -1;
        }
        m_inFlight = ReminderKind::None;
        m_inFlightUntilMs = 0;
    }

private:
    static int indexOf(ReminderKind kind)
    {
        const int idx = static_cast<int>(kind);
        return (idx > 0 && idx < kReminderKindCount) ? idx : -1;
    }

    void expire(std::int64_t nowMs)
    {
        if (m_inFlight != ReminderKind::None && nowMs >= m_inFlightUntilMs) {
            m_inFlight = ReminderKind::None;
            m_inFlightUntilMs = 0;
        }
    }

    void rememberPending(int idx, std::int64_t nowMs, const ReminderPolicy &policy)
    {
        if (idx < 0 || policy.validForMs <= 0) {
            return; // 不排队的类型直接丢弃
        }
        if (m_pendingSince[idx] < 0) {
            m_pendingSince[idx] = nowMs;
        }
    }

    std::int64_t m_lastPresented[kReminderKindCount] = { -1, -1, -1, -1, -1 };
    std::int64_t m_pendingSince[kReminderKindCount] = { -1, -1, -1, -1, -1 };
    ReminderKind m_inFlight = ReminderKind::None;
    std::int64_t m_inFlightUntilMs = 0;
};

} // namespace whalepet::core
