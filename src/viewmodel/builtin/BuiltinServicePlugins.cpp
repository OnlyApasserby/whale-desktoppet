#include "viewmodel/builtin/BuiltinServicePlugins.h"

#include "viewmodel/builtin/DialogueServicePlugin.h"
#include "viewmodel/builtin/DiaryServicePlugin.h"
#include "viewmodel/builtin/FlickerServicePlugin.h"
#include "viewmodel/builtin/GrowthServicePlugin.h"
#include "viewmodel/builtin/RecycleBinServicePlugin.h"
#include "viewmodel/builtin/StomachServicePlugin.h"
#include "viewmodel/builtin/WorkServicePlugin.h"

#include <QDebug>

#include <memory>

namespace whalepet {

namespace {

// 能力 id 唯一真源（与各插件 registerCapabilities 内使用的常量必须一致；
// builtinServiceCapabilityIds() 供测试与可用性门控核对，避免漂移）。
const char *const kGrowthId = "service.growth";
const char *const kStomachId = "service.stomach";
const char *const kDialogueId = "service.dialogue";
// P10：工作台（工作能力插件）——取代退役的 `service.easterEgg`（戳一戳彩蛋已迁移进工作台）
const char *const kWorkId = "service.work";
const char *const kRecycleBinId = "service.recycleBin";
// EX6：随机闪现
const char *const kFlickerId = "service.flicker";
// 鲸鱼娘的日记本
const char *const kDiaryId = "service.diary";

} // namespace

int registerBuiltinServicePlugins(plugin::PluginRegistry &registry, QObject *host,
                                  const BuiltinServiceHooks &hooks,
                                  BuiltinServiceHandles *handles)
{
    if (host == nullptr || handles == nullptr) {
        qWarning() << "[BuiltinServicePlugins] host / handles 为空，拒绝注册宿主服务插件";
        return -1;
    }

    // 注册顺序即 startAll 顺序：养成服务先于对话服务（对话的好感度来源经 handles 读取）。
    int registered = 0;
    if (registry.add(std::make_unique<GrowthServicePlugin>(host, handles))) {
        ++registered;
    }
    if (registry.add(std::make_unique<StomachServicePlugin>(host, handles))) {
        ++registered;
    }
    if (registry.add(std::make_unique<RecycleBinServicePlugin>(host, handles, &hooks))) {
        ++registered;
    }
    // P10：工作台（服务 + 面板一体；菜单 / 托盘贡献点由 setupUiContributions 统一挂载）
    if (registry.add(std::make_unique<WorkServicePlugin>(host, handles, &hooks))) {
        ++registered;
    }
    if (registry.add(std::make_unique<DialogueServicePlugin>(host, &hooks, handles))) {
        ++registered;
    }
    // EX6：随机闪现（调度与门槛；落点抽样与窗口移动由宿主做 UI 反应）
    if (registry.add(std::make_unique<FlickerServicePlugin>(host, &hooks, handles))) {
        ++registered;
    }
    // 鲸鱼娘的日记本（每日一次 / 空闲 100s；记事本 + 外部输入工具）
    if (registry.add(std::make_unique<DiaryServicePlugin>(host, &hooks, handles))) {
        ++registered;
    }

    if (registered != 7) {
        qWarning() << "[BuiltinServicePlugins] 宿主服务插件注册数异常:" << registered << "/ 7";
    }
    return registered;
}

QStringList builtinServiceCapabilityIds()
{
    return { QString::fromLatin1(kGrowthId), QString::fromLatin1(kStomachId),
             QString::fromLatin1(kDialogueId), QString::fromLatin1(kWorkId),
             QString::fromLatin1(kRecycleBinId), QString::fromLatin1(kFlickerId),
             QString::fromLatin1(kDiaryId) };
}

} // namespace whalepet
