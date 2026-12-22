#pragma once

// 桌面左/右边框与「贴边立绘」的**纯逻辑**：
//   - 判定桌宠窗口当前贴合了哪条边框；
//   - 给出该边框对应的立绘 pose（已登记在 PoseNames.h 的 kPoses 中）。
//
// 2026-11-14 起只支持**左右**两条边框：上下边框不再贴边（既不吸附也不换探头立绘）。
// 原因：上下方向只是「倒向 / 横向」探头，贴边期间画面上没有可用的交互反馈素材，
// 点击 / 摸头 / 悬停全部无视觉回应（见 docs/PRESENTATION.md §3.1）。
// `home-peek` 立绘仍保留在资源与索引中，但只服务预设问答（q-edge）立绘映射。
//
// 零 Qt 依赖（只用整型几何），可脱离界面单测；表现层实现见
// src/view/PoseView.cpp 与 src/view/PetWindow.cpp，设计说明见 docs/PRESENTATION.md §3.1。

namespace whalepet::core {

// 桌面（屏幕可用区域）的左右边框；None = 未贴边（常规居中显示）
enum class DesktopEdge {
    None = 0,
    Left,   // 左边框
    Right   // 右边框
};

// 边框 → 贴边立绘 pose：
//   Left  → settings-peek  （竖向探头，贴合左边框）
//   Right → workbench-peek （竖向探头，贴合右边框）
// None 返回 nullptr（不换图）。
inline const char *edgePoseKey(DesktopEdge edge)
{
    switch (edge) {
    case DesktopEdge::Left:
        return "settings-peek";
    case DesktopEdge::Right:
        return "workbench-peek";
    case DesktopEdge::None:
        break;
    }
    return nullptr;
}

// 判定窗口贴合了哪条边框（**只判定左右**；上下边框恒返回 None）。
//   - 矩形以 (x, y, w, h) 给出，(x + w) 为**排他**的右边界（与 QRect 一致）；
//   - 窗口某条边到桌面同侧边框的距离 <= thresholdPx 即视为「贴合」；
//   - 两侧同时满足时取最近的一条，距离相同按「左 → 右」取先者；
//   - 超出阈值的一律不算（返回 None）。
//
// 上下方向不参与判定，因此 y / h 与可用区域的 y / height 只作形状对齐保留。
// 边界情形：窗口被拖出桌面之外时距离可为负，仍按绝对值比较（由调用方负责夹回可见区域）。
inline DesktopEdge detectDesktopEdge(int winX, [[maybe_unused]] int winY, int winW,
                                     [[maybe_unused]] int winH, int areaX,
                                     [[maybe_unused]] int areaY, int areaW,
                                     [[maybe_unused]] int areaH, int thresholdPx)
{
    // 负距离 = 越过边框（窗口被拖出桌面）；取绝对值统一参与比较
    const int toLeft = winX - areaX;
    const int toRight = (areaX + areaW) - (winX + winW);

    struct Candidate {
        DesktopEdge edge;
        int distance; // 绝对值
    };
    const Candidate candidates[] = {
        { DesktopEdge::Left, toLeft < 0 ? -toLeft : toLeft },
        { DesktopEdge::Right, toRight < 0 ? -toRight : toRight },
    };

    DesktopEdge best = DesktopEdge::None;
    int bestDistance = 0;
    for (const Candidate &c : candidates) {
        if (c.distance > thresholdPx) {
            continue;
        }
        if (best == DesktopEdge::None || c.distance < bestDistance) {
            best = c.edge;
            bestDistance = c.distance;
        }
    }
    return best;
}

} // namespace whalepet::core
