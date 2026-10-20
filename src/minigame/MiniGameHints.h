#pragma once

// EX9（B8）：小游戏「操作提示」的唯一真源。
//
// 背景：四款小游戏的鼠标 / 键盘操作各不相同，提示文案此前只有接 Token 写在窗口里，
// 其余三款只能靠猜。这里把文案收敛为一处，并统一挂在棋盘控件的 tooltip 上
// （零布局改动：不新增行、不改窗口尺寸，避免触发各游戏的 adjustSize / 固定棋盘尺寸回归）。
//
// 约束：
//   - 文案只描述**已有**操作，不得承诺未实现的手势；
//   - 不在这里放配色 / 样式（外观仍由 qt-ui 与项目 qss 决定）。

#include <QString>

namespace whalepet {

inline QString miniGameControlsHint(const QString &pluginId)
{
    if (pluginId == QLatin1String("minesweeper")) {
        return QStringLiteral("左键翻开格子 · 右键插旗 · Esc 关闭");
    }
    if (pluginId == QLatin1String("kitten")) {
        return QStringLiteral("方向键 / WASD 或点击相邻格移动 · Esc 关闭");
    }
    if (pluginId == QLatin1String("chess")) {
        return QStringLiteral("点击或拖动走子 · 方向键 + Enter 走子 · Esc 取消选中");
    }
    if (pluginId == QLatin1String("tokencatch")) {
        return QStringLiteral("← / → 或 A / D 移动 · 也可点击某列 · Esc 关闭");
    }
    return QStringLiteral("Esc 关闭");
}

} // namespace whalepet
