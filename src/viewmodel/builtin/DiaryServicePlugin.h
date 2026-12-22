#pragma once

// 鲸鱼娘的日记本（builtin 插件）：创建 DiaryService、注入宿主门槛、暴露只读状态能力。
// 与 FlickerServicePlugin 同范式：调度/进程编排在服务，宿主只提供窄回调与完成后的 UI 反应。

#include "plugin/PluginInterface.h"
#include "viewmodel/builtin/BuiltinServicePlugins.h"

class QObject;

namespace whalepet {

namespace viewmodel {
class DiaryService;
} // namespace viewmodel

class DiaryServicePlugin : public plugin::IPlugin {
public:
    DiaryServicePlugin(QObject *host, const BuiltinServiceHooks *hooks,
                       BuiltinServiceHandles *handles);

    plugin::PluginInfo info() const override;
    void registerCapabilities(plugin::CapabilityRegistry &registry) override;
    bool start(plugin::PluginContext &ctx) override;
    void stop() override;

    viewmodel::DiaryService *service() const { return m_service; }

private:
    QObject *m_host = nullptr;                    // 非拥有：服务的 QObject parent
    const BuiltinServiceHooks *m_hooks = nullptr; // 非拥有
    BuiltinServiceHandles *m_handles = nullptr;   // 非拥有
    viewmodel::DiaryService *m_service = nullptr; // 非拥有（parent = m_host）
};

} // namespace whalepet
