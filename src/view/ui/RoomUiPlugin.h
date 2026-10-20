#pragma once

// EX11：鲸鱼娘的房间（UI 面板型插件，与 StatusPanelUiPlugin 同范式）。
//
// 为什么不做成小游戏插件：
//   * 房间**不结算、不产生收益**（用户在 2026-10-20 明确），而 IMiniGamePlugin 的语义是
//     「一局 → core::MiniGameResult → 结算链路」，且入口固定挂在「小游戏…」子菜单；
//   * 因此改为 UI 贡献点插件：右键 / 托盘各一个「鲸鱼娘的房间…」入口，
//     宿主菜单代码零改动，由 UiContributionHost 统一分发。
//
// 边界：
//   * 插件**创建并拥有** WhaleRoomWindow（顶层窗口，无 QObject 父）；
//   * 解锁门槛经窄回调注入（与私密对话同条件：core::kSensitiveUnlockAffinity），
//     插件不自带数值、不读数据库、不反向依赖 PetWindow；
//   * 未解锁时不创建窗口，只回调 onLocked（由宿主播报一句台词）。

#include "plugin/PluginInterface.h"

#include <functional>

class QWidget;

namespace whalepet {
class WhaleRoomWindow;
} // namespace whalepet

namespace whalepet::ui {

class RoomUiPlugin : public plugin::IPlugin {
public:
    struct Hooks {
        std::function<bool()> canEnter; // 好感门槛；为空视为始终可进
        std::function<void()> onLocked; // 未解锁时点击入口的回调（宿主播报）
        std::function<void()> onEntered; // 每次成功打开房间后回调（可选）
    };

    explicit RoomUiPlugin(Hooks hooks);
    ~RoomUiPlugin() override;

    plugin::PluginInfo info() const override;
    void registerCapabilities(plugin::CapabilityRegistry &registry) override;
    bool start(plugin::PluginContext &ctx) override;
    void stop() override;
    QList<plugin::PluginContribution> contributions(const plugin::IPluginUiHost &host) const override;

    // 当前房间窗口（延迟创建；从未打开过时为 nullptr）；供宿主与单测诊断。
    WhaleRoomWindow *window() const { return m_window; }

private:
    QWidget *ensureWindow() const;

    Hooks m_hooks;
    mutable WhaleRoomWindow *m_window = nullptr; // 拥有（顶层窗口，无 QObject 父）
};

} // namespace whalepet::ui
