#include "view/ui/RoomUiPlugin.h"

#include "view/WhaleRoomWindow.h"

#include <QWidget>

#include <utility>

namespace whalepet::ui {
namespace {

const char *const kPluginId = "builtin.room";
const char *const kContextMenuId = "ui.room.contextMenu";
const char *const kTrayMenuId = "ui.room.trayMenu";

// 与「状态」(20) 相邻、排在「日常」之前
constexpr int kMenuOrder = 25;

} // namespace

RoomUiPlugin::RoomUiPlugin(Hooks hooks)
    : m_hooks(std::move(hooks))
{
}

RoomUiPlugin::~RoomUiPlugin()
{
    delete m_window;
    m_window = nullptr;
}

plugin::PluginInfo RoomUiPlugin::info() const
{
    plugin::PluginInfo info;
    info.id = QString::fromLatin1(kPluginId);
    info.displayName = QStringLiteral("鲸鱼娘的房间");
    info.description = QStringLiteral("UI 面板型插件（EX11）：经贡献点注册房间入口，仅观赏、不产生收益");
    return info;
}

void RoomUiPlugin::registerCapabilities(plugin::CapabilityRegistry &registry)
{
    Q_UNUSED(registry); // 只提供 UI 贡献点，不注册能力
}

bool RoomUiPlugin::start(plugin::PluginContext &ctx)
{
    Q_UNUSED(ctx);
    // 窗口延迟到首次打开时创建，避免开机即载入 3MB 图集
    return true;
}

void RoomUiPlugin::stop()
{
    // 窗口所有权归插件，随析构释放；stop 只做逻辑停止（与 IPlugin 语义一致）
}

QWidget *RoomUiPlugin::ensureWindow() const
{
    if (m_window == nullptr) {
        // 顶层窗口：**不设 QObject 父**，所有权归插件，避免与宿主父子关系双重释放
        m_window = new WhaleRoomWindow(nullptr);
    }
    return m_window;
}

QList<plugin::PluginContribution> RoomUiPlugin::contributions(const plugin::IPluginUiHost &host) const
{
    Q_UNUSED(host);

    const auto makeContribution = [this](const QString &id, plugin::ContributionKind kind) {
        plugin::PluginContribution contribution;
        contribution.pluginId = QString::fromLatin1(kPluginId);
        contribution.id = id;
        contribution.kind = kind;
        contribution.label = QStringLiteral("鲸鱼娘的房间…");
        contribution.order = kMenuOrder;
        contribution.createView = [this](QWidget *) -> QWidget * {
            if (m_hooks.canEnter && !m_hooks.canEnter()) {
                if (m_hooks.onLocked) {
                    m_hooks.onLocked();
                }
                return nullptr; // 未解锁：不创建窗口
            }
            QWidget *window = ensureWindow();
            if (window != nullptr && m_hooks.onEntered) {
                m_hooks.onEntered();
            }
            return window;
        };
        return contribution;
    };

    QList<plugin::PluginContribution> list;
    list.append(makeContribution(QString::fromLatin1(kContextMenuId),
                                 plugin::ContributionKind::ContextMenu));
    list.append(makeContribution(QString::fromLatin1(kTrayMenuId),
                                 plugin::ContributionKind::TrayMenu));
    return list;
}

} // namespace whalepet::ui
