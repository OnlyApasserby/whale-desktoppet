#pragma once

// P9-A：宿主服务经 builtin 层注册化（docs/ROADMAP-P9-Fin.md §P9-A、docs/ARCHITECTURE.md §A.6）。
//
// 背景：GrowthService / StomachService / DialogueService / RecycleBinService / FlickerService
// 本体均**零界面依赖**，此前由 `PetWindow` 逐个 `new` 并手工接线（22 个 `setup*` 中的 5 个）。
// P10 追加：EasterEggService（戳一戳 → 改写用户源码工作区）随「彩蛋迁移进工作台」退役，
//   其位置由 WorkService（工作台：服务 + 面板一体）取代。
// 本文件把它们的「创建 + 逻辑型接线 + 能力注册」收敛为 builtin 插件：
//   * 插件归属 `whalepet_view`（与 MiniGameCompatAdapter 同构），因此能力总线
//     （`whalepet_plugin`）**不反向依赖** view / model；
//   * 服务的 QObject parent 由宿主注入（`host`），生命周期与既有一致；
//   * 插件只做「逻辑型」接线；**UI 反应**（状态面板刷新 / 对话面板 / 托盘气泡）仍由宿主连接；
//   * 插件实现需自行 include 宿主类型头——`PluginContext` 中的 `PetController` / `Database`
//     为**前向声明**（见 src/plugin/PluginInterface.h），解引用成员前必须补 include。
//
// 边界（2026-10-05 修订）：P9-A / P9-B 验收通过后 P9-C 已启动，后续将引入通用 UI 宿主契约
//   （G1 `IPluginUiHost`）与贡献点协议（G2）；本文件当前仍只提供**窄回调**（`BuiltinServiceHooks`）。

#include "plugin/PluginRegistry.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class QTabWidget;

namespace whalepet {

namespace viewmodel {
class DialogueService;
class DiaryService; // 鲸鱼娘的日记本
class FlickerService;
class GrowthService;
class RecycleBinService;
class StomachService;
class WorkService;
} // namespace viewmodel

// 插件 start() 后回填的服务句柄；宿主据此做 UI 反应接线与只读访问。
// 全部为**非拥有**指针：服务对象的 QObject parent 是注册时注入的 host（宿主窗口）。
struct BuiltinServiceHandles {
    viewmodel::GrowthService *growth = nullptr;
    viewmodel::StomachService *stomach = nullptr;
    viewmodel::DialogueService *dialogue = nullptr;
    // P10：工作台（工作能力插件）——取代退役的代码彩蛋服务
    viewmodel::WorkService *work = nullptr;
    viewmodel::RecycleBinService *recycleBin = nullptr;
    viewmodel::FlickerService *flicker = nullptr; // EX6：随机闪现
    viewmodel::DiaryService *diary = nullptr;     // 鲸鱼娘的日记本（每日一次 / 空闲 100s）
};

// 宿主注入的窄回调：只承载「读取宿主 UI 状态」的门槛判断，不含通用 UI 契约。
struct BuiltinServiceHooks {
    // 预设对话的主动提问门槛（桌宠可见 / 气泡空闲 / 无面板占用 / 非工作 busy / 非深夜）。
    // 为空时 DialogueService 视为「始终允许」（与既有 setCanAsk(nullptr) 的语义一致）。
    std::function<bool()> dialogueCanAsk;

    // EX6 随机闪现的触发门槛（桌宠可见 / 非拖拽 / 松手惯性已收敛 / 非深夜装死 /
    // 无可见小游戏 / 自主行为门槛链）。为空时 FlickerService 视为「始终允许」。
    std::function<bool()> flickerAllowed;

    // EX9 回收站提醒的打扰门槛（与主动提问共用门槛链 + 提醒仲裁）。
    // 为空 = 始终允许（与既有行为一致）；**只作用于周期轮询**，手动检查不受限。
    std::function<bool()> recycleBinAllowed;

    // P10 工作台：面板里改选产出目录时回传宿主**持久化**（写 `work_output_dir`）。
    // 为空 = 不持久化（只在本次运行期生效）。
    std::function<void(const QString &)> workOutputDirChosen;

    // P11：工作台面板的**可扩展页**注入点 —— 宿主把 WorkbenchPage 贡献点（如绘画模块的三页）
    // 挂载到工作台页签容器（QTabWidget）。为空 = 工作台只有内置的「干活」页（与 P10 行为一致）。
    // 调用时机：工作台面板**首次创建**时（菜单项点击），宿主此时已完成贡献点注册。
    std::function<void(QTabWidget *)> workbenchFillPages;

    // 鲸鱼娘的日记本：触发门槛（桌宠可见 / 无面板占用 / 无可见小游戏；空闲判定由服务自己做）。
    std::function<bool()> diaryAllowed;
};

// 把 7 个宿主服务插件注册进能力总线（builtin 层），返回注册成功数；参数非法返回 -1。
//   host    ：服务 QObject 的 parent（宿主窗口；存活期须覆盖插件）；
//   hooks   ：宿主回调（按引用取地址保存，生命周期须覆盖插件存活期）；
//   handles ：服务句柄回填结构（同上）。
int registerBuiltinServicePlugins(plugin::PluginRegistry &registry, QObject *host,
                                  const BuiltinServiceHooks &hooks,
                                  BuiltinServiceHandles *handles);

// 服务只读状态能力 id（唯一真源；供可用性门控与测试核对，避免 id 漂移）。
QStringList builtinServiceCapabilityIds();

} // namespace whalepet
