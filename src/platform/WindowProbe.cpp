#include "platform/WindowProbe.h"

#include <QString>
#include <QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace whalepet::platform {

#ifdef Q_OS_WIN

namespace {

QString processNameForPid(DWORD pid)
{
    if (pid == 0) {
        return {};
    }
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (handle == nullptr) {
        return {};
    }
    wchar_t buffer[1024] = {};
    DWORD size = 1024;
    QString name;
    if (QueryFullProcessImageNameW(handle, 0, buffer, &size) != 0) {
        const QString full = QString::fromWCharArray(buffer, static_cast<int>(size));
        const int slash = full.lastIndexOf(QLatin1Char('\\'));
        name = (slash >= 0) ? full.mid(slash + 1) : full;
    }
    CloseHandle(handle);
    return name;
}

QString windowTitleForHwnd(HWND hwnd)
{
    if (hwnd == nullptr) {
        return {};
    }
    const int length = static_cast<int>(GetWindowTextLengthW(hwnd));
    if (length <= 0) {
        return {};
    }
    QString title(static_cast<int>(length) + 1, Qt::Uninitialized);
    const int copied = GetWindowTextW(hwnd, reinterpret_cast<wchar_t *>(title.data()),
                                      static_cast<int>(title.size()));
    title.truncate(copied > 0 ? copied : 0);
    return title;
}

struct WindowSearchContext {
    QString processLower;
    QString titleLower;
    HWND found = nullptr;
};

BOOL CALLBACK enumWindowProc(HWND hwnd, LPARAM lparam)
{
    auto *ctx = reinterpret_cast<WindowSearchContext *>(lparam);
    if (ctx == nullptr || ctx->found != nullptr) {
        return TRUE;
    }
    if (IsWindowVisible(hwnd) == 0) {
        return TRUE;
    }
    const QString title = windowTitleForHwnd(hwnd);
    if (!ctx->titleLower.isEmpty() && !title.toLower().contains(ctx->titleLower)) {
        return TRUE;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!ctx->processLower.isEmpty()) {
        const QString process = processNameForPid(pid).toLower();
        if (process != ctx->processLower) {
            return TRUE;
        }
    }
    if (title.isEmpty()) {
        return TRUE;
    }
    ctx->found = hwnd;
    return FALSE;
}

} // namespace

std::int64_t userIdleMs()
{
    LASTINPUTINFO info{};
    info.cbSize = sizeof(info);
    if (!GetLastInputInfo(&info)) {
        return -1;
    }
    const DWORD now = GetTickCount();
    const DWORD idle = static_cast<DWORD>(now - info.dwTime);
    return static_cast<std::int64_t>(idle);
}

ForegroundWindowInfo foregroundWindow()
{
    ForegroundWindowInfo out;
    HWND hwnd = GetForegroundWindow();
    if (hwnd == nullptr) {
        return out;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    out.hwnd = reinterpret_cast<std::uintptr_t>(hwnd);
    out.pid = static_cast<std::uint32_t>(pid);
    out.processName = processNameForPid(pid);
    out.windowTitle = windowTitleForHwnd(hwnd);
    return out;
}

std::uintptr_t findWindowByProcessAndTitle(const QString &processName,
                                           const QString &titleContains)
{
    WindowSearchContext ctx;
    ctx.processLower = processName.trimmed().toLower();
    ctx.titleLower = titleContains.trimmed().toLower();
    if (ctx.processLower.isEmpty() && ctx.titleLower.isEmpty()) {
        return 0;
    }
    EnumWindows(&enumWindowProc, reinterpret_cast<LPARAM>(&ctx));
    return reinterpret_cast<std::uintptr_t>(ctx.found);
}

bool isWindow(std::uintptr_t hwnd)
{
    if (hwnd == 0) {
        return false;
    }
    return IsWindow(reinterpret_cast<HWND>(hwnd)) != 0;
}

bool isForeground(std::uintptr_t hwnd)
{
    return hwnd != 0 && GetForegroundWindow() == reinterpret_cast<HWND>(hwnd);
}

bool bringWindowToForeground(std::uintptr_t hwndValue)
{
    if (hwndValue == 0) {
        return false;
    }
    HWND hwnd = reinterpret_cast<HWND>(hwndValue);
    if (!IsWindow(hwnd)) {
        return false;
    }
    if (GetForegroundWindow() == hwnd) {
        return true;
    }
    if (IsIconic(hwnd) != 0) {
        ShowWindow(hwnd, SW_RESTORE);
    } else {
        ShowWindow(hwnd, SW_SHOW);
    }

    const HWND foreground = GetForegroundWindow();
    const DWORD foregroundThread =
        (foreground != nullptr) ? GetWindowThreadProcessId(foreground, nullptr) : 0;
    const DWORD targetThread = GetWindowThreadProcessId(hwnd, nullptr);
    const DWORD selfThread = GetCurrentThreadId();

    bool attachedForeground = false;
    bool attachedTarget = false;
    if (foregroundThread != 0 && foregroundThread != selfThread) {
        attachedForeground = AttachThreadInput(selfThread, foregroundThread, TRUE) != 0;
    }
    if (targetThread != 0 && targetThread != selfThread && targetThread != foregroundThread) {
        attachedTarget = AttachThreadInput(selfThread, targetThread, TRUE) != 0;
    }

    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);

    if (attachedTarget) {
        AttachThreadInput(selfThread, targetThread, FALSE);
    }
    if (attachedForeground) {
        AttachThreadInput(selfThread, foregroundThread, FALSE);
    }
    return GetForegroundWindow() == hwnd;
}

bool closeWindowGracefully(std::uintptr_t hwndValue)
{
    if (hwndValue == 0) {
        return false;
    }
    HWND hwnd = reinterpret_cast<HWND>(hwndValue);
    if (!IsWindow(hwnd)) {
        return false;
    }
    return PostMessageW(hwnd, WM_CLOSE, 0, 0) != 0;
}

bool isCurrentProcessElevated()
{
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) == 0) {
        return false;
    }
    TOKEN_ELEVATION elevation{};
    DWORD size = sizeof(elevation);
    const bool elevated =
        GetTokenInformation(token, TokenElevation, &elevation, size, &size) != 0
        && elevation.TokenIsElevated != 0;
    CloseHandle(token);
    return elevated;
}

#else // !Q_OS_WIN

std::int64_t userIdleMs()
{
    return -1;
}

ForegroundWindowInfo foregroundWindow()
{
    return {};
}

std::uintptr_t findWindowByProcessAndTitle(const QString &, const QString &)
{
    return 0;
}

bool isWindow(std::uintptr_t)
{
    return false;
}

bool isForeground(std::uintptr_t)
{
    return false;
}

bool bringWindowToForeground(std::uintptr_t)
{
    return false;
}

bool closeWindowGracefully(std::uintptr_t)
{
    return false;
}

bool isCurrentProcessElevated()
{
    return false;
}

#endif // Q_OS_WIN

} // namespace whalepet::platform
