#include "viewmodel/builtin/DiaryServicePlugin.h"

#include "model/Database.h"
#include "viewmodel/DiaryService.h"
#include "viewmodel/builtin/ServiceStatusCapability.h"

#include <QDebug>
#include <QFileInfo>
#include <QJsonObject>
#include <QStandardPaths>
#include <QString>

#include <memory>

namespace whalepet {

namespace {
const char *const kPluginId = "builtin.diary";
const char *const kCapabilityId = "service.diary";

QString resolveDataDir(const model::Database *db)
{
    if (db != nullptr && db->mode() != model::StorageMode::Memory) {
        const QString dir = QFileInfo(db->location()).absolutePath();
        if (!dir.isEmpty() && dir != QStringLiteral(".")) {
            return dir;
        }
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}
} // namespace

DiaryServicePlugin::DiaryServicePlugin(QObject *host, const BuiltinServiceHooks *hooks,
                                       BuiltinServiceHandles *handles)
    : m_host(host)
    , m_hooks(hooks)
    , m_handles(handles)
{
}

plugin::PluginInfo DiaryServicePlugin::info() const
{
    plugin::PluginInfo info;
    info.id = QString::fromLatin1(kPluginId);
    info.displayName = QStringLiteral("鲸鱼娘的日记本");
    info.description = QStringLiteral("每日空闲 100 秒后打开记事本，由外部 KeyboardInputEmulator 输入日记（只读状态）");
    return info;
}

void DiaryServicePlugin::registerCapabilities(plugin::CapabilityRegistry &registry)
{
    registry.add(std::make_unique<ServiceStatusCapability<DiaryServicePlugin>>(
        makeServiceCapabilityDescriptor(kCapabilityId, QStringLiteral("日记本状态"),
                                        QStringLiteral("开关 / 是否调度 / 当前阶段 / 语料条数 / 外部工具可用性 / 上次触发日")),
        this,
        [](DiaryServicePlugin *plugin) {
            viewmodel::DiaryService *service = plugin->service();
            QJsonObject out;
            out.insert(QStringLiteral("enabled"), service->enabled());
            out.insert(QStringLiteral("running"), service->running());
            out.insert(QStringLiteral("sessionActive"), service->sessionActive());
            out.insert(QStringLiteral("phase"), service->phaseText());
            out.insert(QStringLiteral("corpusEntries"), service->corpusEntryCount());
            out.insert(QStringLiteral("emulatorConfigured"), service->emulatorConfigured());
            out.insert(QStringLiteral("lastTriggerDay"), service->lastTriggerDay());
            out.insert(QStringLiteral("lastDiaryPath"), service->lastDiaryPath());
            out.insert(QStringLiteral("lastError"), service->lastError());
            return out;
        },
        QStringLiteral("日记本服务不可用（插件未启动）")));
}

bool DiaryServicePlugin::start(plugin::PluginContext &ctx)
{
    if (m_service != nullptr) {
        return true;
    }
    if (m_host == nullptr) {
        qWarning() << "[DiaryServicePlugin] 缺少宿主窗口，跳过日记本服务";
        return false;
    }
    const QString dataDir = resolveDataDir(ctx.db);
    m_service = new viewmodel::DiaryService(dataDir, m_host);
    if (ctx.db != nullptr) {
        m_service->setDatabase(ctx.db);
    }
    if (m_hooks != nullptr && m_hooks->diaryAllowed) {
        m_service->setCanTrigger(m_hooks->diaryAllowed);
    }
    if (m_handles != nullptr) {
        m_handles->diary = m_service;
    }
    qInfo() << "[DiaryServicePlugin] 日记本服务已创建，数据目录:" << dataDir;
    return true;
}

void DiaryServicePlugin::stop()
{
    if (m_handles != nullptr) {
        m_handles->diary = nullptr;
    }
    if (m_service != nullptr) {
        m_service->setEnabled(false);
    }
}

} // namespace whalepet
