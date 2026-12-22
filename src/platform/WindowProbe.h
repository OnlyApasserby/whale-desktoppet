#pragma once

// 桌面窗口探针（鲸鱼娘的日记本用）：
//   * 用户空闲时长（GetLastInputInfo）；
//   * 前台窗口进程名 / 标题（含 HWND / PID）；
//   * 按进程名 + 标题片段查找窗口（记事本）；
//   * 把指定窗口带到前台、发送 WM_CLOSE 关闭；
//   * 当前进程是否提权（High IL 下注入会受 UIPI 限制，日记本拒绝运行）。
//
// 只做系统查询/窗口消息，不读写用户内容；无可用实现的环境返回安全默认值。

#include <QString>
#include <QtGlobal>

#include <cstdint>

namespace whalepet::platform {

struct ForegroundWindowInfo {
    std::uintptr_t hwnd = 0;
    std::uint32_t pid = 0;
    QString processName; // 仅文件名，例如 notepad.exe
    QString windowTitle;
};

// 距用户最近一次真实输入的空闲毫秒数；不可用返回 -1。
std::int64_t userIdleMs();

// 当前前台窗口信息；不可用返回空结构。
ForegroundWindowInfo foregroundWindow();

// 枚举可见顶层窗口，返回第一个「进程名匹配（忽略大小写）且标题包含 titleContains」的 HWND；
// 未找到返回 0。processName / titleContains 至少一个非空。
std::uintptr_t findWindowByProcessAndTitle(const QString &processName,
                                           const QString &titleContains);

bool isWindow(std::uintptr_t hwnd);
bool isForeground(std::uintptr_t hwnd);

// 尽力将窗口置于前台并获得焦点；返回是否成功成为前台窗口。
bool bringWindowToForeground(std::uintptr_t hwnd);

// 向窗口投递 WM_CLOSE（不强制结束进程）；返回是否投递成功。
bool closeWindowGracefully(std::uintptr_t hwnd);

// 当前进程是否处于提权（High integrity）状态。
bool isCurrentProcessElevated();

} // namespace whalepet::platform
