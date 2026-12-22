#include "model/SettingsRepo.h"

#include "model/Database.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace whalepet::model {

namespace {

bool toBool(const QVariant &v, bool defaultValue)
{
    if (!v.isValid() || v.isNull()) {
        return defaultValue;
    }
    return v.toInt() != 0;
}

// json_ext 文本 → 对象。空串 / 非法 JSON / 非对象一律返回空对象（不抛错，不静默改写语义）。
QJsonObject parseExtObject(const QString &text)
{
    if (text.isEmpty()) {
        return {};
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return {};
    }
    return doc.object();
}

// P6 扩展设置项在 json_ext 中的键名（SETTINGS.md §3）
const char *const kKeyPetEnabled = "pet_enabled";
const char *const kKeyNightQuiet = "night_quiet";
const char *const kKeyDragInertia = "drag_inertia";
// 小游戏（扫雷）难度选择
const char *const kKeyMiniGamePreset = "minigame_preset";
const char *const kKeyMiniGameWidth = "minigame_custom_width";
const char *const kKeyMiniGameHeight = "minigame_custom_height";
const char *const kKeyMiniGameMines = "minigame_custom_mines";
const char *const kKeyKittenDifficulty = "kitten_difficulty";
// 小游戏（国际象棋）：引擎路径 / 棋力档位 / 执子
const char *const kKeyChessEnginePath = "chess_engine_path";
const char *const kKeyChessDifficulty = "chess_difficulty";
const char *const kKeyChessHumanIsWhite = "chess_human_is_white";
// P7：工作状态感知与本地 Context API（docs/CONTEXT-API.md §5）
const char *const kKeyWorkAwareEnabled = "work_aware_enabled";
const char *const kKeyContextApiEnabled = "context_api_enabled";
const char *const kKeyContextApiPort = "context_api_port";
const char *const kKeyContextApiToken = "context_api_token";
// P7.5：ACP / IDE 显式信号（docs/CONTEXT-API.md §6）
const char *const kKeyAcpEnabled = "acp_enabled";
const char *const kKeyAcpSignalPath = "acp_signal_path";
// P7.6：ACP（Agent Client Protocol）客户端（docs/ACP-EVAL.md）
const char *const kKeyAcpDshPath = "acp_dsh_path";
const char *const kKeyAcpProfile = "acp_profile";
const char *const kKeyAcpWorkspace = "acp_workspace";
// EX3：已移除的「外部游戏陪玩」旧键（仅保留用于启动时清理，不再读写）
const char *const kKeyGameCompanionEnabled = "game_companion_enabled";
const char *const kKeyGameProfilePath = "game_profile_path";
// P8：预设对话 + 彩云天气（docs/DIALOGUE.md、docs/SETTINGS.md §4）
const char *const kKeyDialogueEnabled = "dialogue_enabled";
const char *const kKeyWeatherKey = "weather_key";
const char *const kKeyWeatherLocation = "weather_location";
// P10 工作台（工作能力插件）：俏皮话开关 / 产出目录 / 会话时长
// 注：旧 `code_egg_enabled` / `code_egg_workspace`（往用户源码工作区藏话）已随彩蛋迁移**退役**：
//     不再读写，仅保留在 json_ext 中（见 docs/ARCHITECTURE.md 附录 D.4）
const char *const kKeyWorkEnabled = "work_enabled";
const char *const kKeyWorkOutputDir = "work_output_dir";
const char *const kKeyWorkDurationMin = "work_duration_min";
// 立绘激活 18（sweep）：回收站清理提醒
const char *const kKeyRecycleBinReminderEnabled = "recycle_bin_reminder_enabled";
// EX6：随机闪现
const char *const kKeyFlickerEnabled = "flicker_enabled";
// 鲸鱼娘的日记本：开关 + 外部输入工具路径
const char *const kKeyDiaryEnabled = "diary_enabled";
const char *const kKeyDiaryEmulatorPath = "diary_emulator_path";
// EX8 工作台「学习」栏：已导入的学习条目（JSON 数组文本，见 docs/STUDY.md §5）
const char *const kKeyStudyImported = "study_imported";
// EX9 界面与交互：贴边阈值 / 打字速度 / 气泡停留（docs/PRESENTATION.md、SETTINGS.md）
const char *const kKeyEdgeSnapPx = "edge_snap_px";
const char *const kKeyBubbleStreamMs = "bubble_stream_ms";
const char *const kKeyBubbleTtlMs = "bubble_ttl_ms";
// EX10：外部语料库（JSON 目录）
const char *const kKeyCorpusExternalEnabled = "corpus_external_enabled";
const char *const kKeyCorpusDir = "corpus_dir";
// EX12：运行日志级别（debug / info / warning / error；docs/PERFORMANCE.md M9 同期落地）
const char *const kKeyLogLevel = "log_level";
// EX14：语音播报（离线扩展包；docs/VOICE.md §5）
const char *const kKeyVoiceEnabled = "voice_enabled";
const char *const kKeyVoiceVolume = "voice_volume";
const char *const kKeyVoicePackDir = "voice_pack_dir";
const char *const kKeyVoiceClickDebounceMs = "voice_click_debounce_ms";
// EX15：受限外部游戏陪玩（自研游戏文件快照；docs/EXTERNAL-BRIDGE.md）
const char *const kKeyExternalCompanionEnabled = "external_companion_enabled";
const char *const kKeyExternalCompanionPath = "external_companion_path";
const char *const kKeyExternalCompanionPollSeconds = "external_companion_poll_seconds";
const char *const kKeyExternalCompanionShowNotices = "external_companion_show_notices";

} // namespace

bool SettingsRepo::load(SettingsData &out) const
{
    if (m_db == nullptr || !m_db->isOpen()) {
        return false;
    }

    QSqlQuery q(m_db->db());
    if (!q.exec(QStringLiteral("SELECT pos_x, pos_y, pose_size, bubble_enabled, particles_enabled,"
                               " keyword_aware, minigame_enabled, json_ext"
                               " FROM settings WHERE id = 1"))) {
        qWarning() << "[SettingsRepo] load 失败:" << q.lastError().text();
        return false;
    }
    if (!q.next()) {
        return false;
    }

    SettingsData s;
    const QVariant posX = q.value(0);
    const QVariant posY = q.value(1);
    s.hasPosition = posX.isValid() && !posX.isNull() && posY.isValid() && !posY.isNull();
    s.posX = posX.toInt();
    s.posY = posY.toInt();
    s.poseSize = q.value(2).toInt();
    s.bubbleEnabled = toBool(q.value(3), true);
    s.particlesEnabled = toBool(q.value(4), true);
    s.keywordAware = toBool(q.value(5), false);
    s.minigameEnabled = toBool(q.value(6), true);
    s.jsonExt = q.value(7).toString();

    // P6：从 json_ext 取扩展设置项；键缺失 / 值非法时沿用默认值（向后兼容老库）
    const QJsonObject ext = parseExtObject(s.jsonExt);
    s.petEnabled = ext.value(QLatin1String(kKeyPetEnabled)).toBool(true);
    s.nightQuiet = ext.value(QLatin1String(kKeyNightQuiet)).toBool(true);
    s.dragInertia = ext.value(QLatin1String(kKeyDragInertia)).toBool(true);
    s.minigamePreset = ext.value(QLatin1String(kKeyMiniGamePreset)).toInt(0);
    s.minigameCustomWidth = ext.value(QLatin1String(kKeyMiniGameWidth)).toInt(9);
    s.minigameCustomHeight = ext.value(QLatin1String(kKeyMiniGameHeight)).toInt(9);
    s.minigameCustomMines = ext.value(QLatin1String(kKeyMiniGameMines)).toInt(10);
    s.kittenDifficulty = ext.value(QLatin1String(kKeyKittenDifficulty)).toInt(0);
    s.chessEnginePath = ext.value(QLatin1String(kKeyChessEnginePath)).toString();
    s.chessDifficulty = ext.value(QLatin1String(kKeyChessDifficulty)).toInt(0);
    s.chessHumanIsWhite = ext.value(QLatin1String(kKeyChessHumanIsWhite)).toBool(true);
    // P7：感知与 Context API（缺省即默认：均关闭）
    s.workAwareEnabled = ext.value(QLatin1String(kKeyWorkAwareEnabled)).toBool(false);
    s.contextApiEnabled = ext.value(QLatin1String(kKeyContextApiEnabled)).toBool(false);
    s.contextApiPort = ext.value(QLatin1String(kKeyContextApiPort)).toInt(0);
    s.contextApiToken = ext.value(QLatin1String(kKeyContextApiToken)).toString();
    // P7.5：ACP 显式信号（缺省即默认：关闭）
    s.acpEnabled = ext.value(QLatin1String(kKeyAcpEnabled)).toBool(false);
    s.acpSignalPath = ext.value(QLatin1String(kKeyAcpSignalPath)).toString();
    // P7.6：ACP 客户端（dsh 路径为空 = 不启动子进程）
    s.acpDshPath = ext.value(QLatin1String(kKeyAcpDshPath)).toString();
    s.acpProfile = ext.value(QLatin1String(kKeyAcpProfile)).toString();
    s.acpWorkspace = ext.value(QLatin1String(kKeyAcpWorkspace)).toString();
    // EX3：「外部游戏陪玩」旧键不再读取（game_companion_enabled / game_profile_path 已移除）
    // P8：预设对话（默认开）+ 彩云天气（默认空 = 不联网）
    s.dialogueEnabled = ext.value(QLatin1String(kKeyDialogueEnabled)).toBool(true);
    s.weatherKey = ext.value(QLatin1String(kKeyWeatherKey)).toString();
    s.weatherLocation = ext.value(QLatin1String(kKeyWeatherLocation)).toString();
    // P10 工作台（缺省即默认：俏皮话关；产出目录为空 = 不产出；会话时长 25 分钟）
    s.workEnabled = ext.value(QLatin1String(kKeyWorkEnabled)).toBool(false);
    s.workOutputDir = ext.value(QLatin1String(kKeyWorkOutputDir)).toString();
    s.workDurationMin = ext.value(QLatin1String(kKeyWorkDurationMin)).toInt(25);
    // 立绘激活 18：回收站清理提醒（缺省即默认：开）
    s.recycleBinReminderEnabled =
        ext.value(QLatin1String(kKeyRecycleBinReminderEnabled)).toBool(true);
    // EX6：随机闪现（缺省即默认：关）
    s.flickerEnabled = ext.value(QLatin1String(kKeyFlickerEnabled)).toBool(false);
    // 鲸鱼娘的日记本（缺省即默认：关 / 空路径 = 自动查找）
    s.diaryEnabled = ext.value(QLatin1String(kKeyDiaryEnabled)).toBool(false);
    s.diaryEmulatorPath = ext.value(QLatin1String(kKeyDiaryEmulatorPath)).toString();
    // EX8 学习页（缺省即默认：空清单；非法 / 空文本由 StudyService 自行容错）
    s.studyImported = ext.value(QLatin1String(kKeyStudyImported)).toString();
    // EX9 交互手感（缺省即默认；越界值在应用侧被夹取 / 忽略）
    s.edgeSnapPx = ext.value(QLatin1String(kKeyEdgeSnapPx)).toInt(20);
    s.bubbleStreamMs = ext.value(QLatin1String(kKeyBubbleStreamMs)).toInt(40);
    s.bubbleTtlMs = ext.value(QLatin1String(kKeyBubbleTtlMs)).toInt(4000);
    // EX10：外部语料库（缺省即默认：关 / 空目录）
    s.corpusExternalEnabled = ext.value(QLatin1String(kKeyCorpusExternalEnabled)).toBool(false);
    s.corpusDir = ext.value(QLatin1String(kKeyCorpusDir)).toString();
    // EX12：日志级别（缺省即默认 info；非法值由 applog::levelFromKey 回落）
    s.logLevel = ext.value(QLatin1String(kKeyLogLevel)).toString(QStringLiteral("info"));
    // EX14：语音播报（缺省即默认：关 / 70 / 空目录 / 500ms 去抖）
    s.voiceEnabled = ext.value(QLatin1String(kKeyVoiceEnabled)).toBool(false);
    s.voiceVolume = ext.value(QLatin1String(kKeyVoiceVolume)).toInt(70);
    s.voicePackDir = ext.value(QLatin1String(kKeyVoicePackDir)).toString();
    s.voiceClickDebounceMs = ext.value(QLatin1String(kKeyVoiceClickDebounceMs)).toInt(500);
    // EX15：受限外部游戏陪玩（缺省即默认：关 / 空路径 / 30s / 显示通知）
    s.externalCompanionEnabled =
        ext.value(QLatin1String(kKeyExternalCompanionEnabled)).toBool(false);
    s.externalCompanionPath = ext.value(QLatin1String(kKeyExternalCompanionPath)).toString();
    s.externalCompanionPollSeconds =
        ext.value(QLatin1String(kKeyExternalCompanionPollSeconds)).toInt(30);
    s.externalCompanionShowNotices =
        ext.value(QLatin1String(kKeyExternalCompanionShowNotices)).toBool(true);

    out = s;
    return true;
}

bool SettingsRepo::save(const SettingsData &in)
{
    if (m_db == nullptr || !m_db->isOpen()) {
        return false;
    }

    // P6：把扩展设置项合并进 json_ext（保留已有未知键），再整串写回
    QJsonObject ext = parseExtObject(in.jsonExt);
    ext.insert(QLatin1String(kKeyPetEnabled), in.petEnabled);
    ext.insert(QLatin1String(kKeyNightQuiet), in.nightQuiet);
    ext.insert(QLatin1String(kKeyDragInertia), in.dragInertia);
    ext.insert(QLatin1String(kKeyMiniGamePreset), in.minigamePreset);
    ext.insert(QLatin1String(kKeyMiniGameWidth), in.minigameCustomWidth);
    ext.insert(QLatin1String(kKeyMiniGameHeight), in.minigameCustomHeight);
    ext.insert(QLatin1String(kKeyMiniGameMines), in.minigameCustomMines);
    ext.insert(QLatin1String(kKeyKittenDifficulty), in.kittenDifficulty);
    ext.insert(QLatin1String(kKeyChessEnginePath), in.chessEnginePath);
    ext.insert(QLatin1String(kKeyChessDifficulty), in.chessDifficulty);
    ext.insert(QLatin1String(kKeyChessHumanIsWhite), in.chessHumanIsWhite);
    ext.insert(QLatin1String(kKeyWorkAwareEnabled), in.workAwareEnabled);
    ext.insert(QLatin1String(kKeyContextApiEnabled), in.contextApiEnabled);
    ext.insert(QLatin1String(kKeyContextApiPort), in.contextApiPort);
    ext.insert(QLatin1String(kKeyContextApiToken), in.contextApiToken);
    ext.insert(QLatin1String(kKeyAcpEnabled), in.acpEnabled);
    ext.insert(QLatin1String(kKeyAcpSignalPath), in.acpSignalPath);
    ext.insert(QLatin1String(kKeyAcpDshPath), in.acpDshPath);
    ext.insert(QLatin1String(kKeyAcpProfile), in.acpProfile);
    ext.insert(QLatin1String(kKeyAcpWorkspace), in.acpWorkspace);
    // EX3：不再写入已移除的「外部游戏陪玩」旧键；并顺手清除历史残留
    ext.remove(QLatin1String(kKeyGameCompanionEnabled));
    ext.remove(QLatin1String(kKeyGameProfilePath));
    ext.insert(QLatin1String(kKeyDialogueEnabled), in.dialogueEnabled);
    ext.insert(QLatin1String(kKeyWeatherKey), in.weatherKey);
    ext.insert(QLatin1String(kKeyWeatherLocation), in.weatherLocation);
    ext.insert(QLatin1String(kKeyWorkEnabled), in.workEnabled);
    ext.insert(QLatin1String(kKeyWorkOutputDir), in.workOutputDir);
    ext.insert(QLatin1String(kKeyWorkDurationMin), in.workDurationMin);
    ext.insert(QLatin1String(kKeyRecycleBinReminderEnabled), in.recycleBinReminderEnabled);
    ext.insert(QLatin1String(kKeyFlickerEnabled), in.flickerEnabled);
    ext.insert(QLatin1String(kKeyDiaryEnabled), in.diaryEnabled);
    ext.insert(QLatin1String(kKeyDiaryEmulatorPath), in.diaryEmulatorPath);
    ext.insert(QLatin1String(kKeyStudyImported), in.studyImported);
    ext.insert(QLatin1String(kKeyEdgeSnapPx), in.edgeSnapPx);
    ext.insert(QLatin1String(kKeyBubbleStreamMs), in.bubbleStreamMs);
    ext.insert(QLatin1String(kKeyBubbleTtlMs), in.bubbleTtlMs);
    ext.insert(QLatin1String(kKeyCorpusExternalEnabled), in.corpusExternalEnabled);
    ext.insert(QLatin1String(kKeyCorpusDir), in.corpusDir);
    ext.insert(QLatin1String(kKeyLogLevel), in.logLevel);
    ext.insert(QLatin1String(kKeyVoiceEnabled), in.voiceEnabled);
    ext.insert(QLatin1String(kKeyVoiceVolume), in.voiceVolume);
    ext.insert(QLatin1String(kKeyVoicePackDir), in.voicePackDir);
    ext.insert(QLatin1String(kKeyVoiceClickDebounceMs), in.voiceClickDebounceMs);
    ext.insert(QLatin1String(kKeyExternalCompanionEnabled), in.externalCompanionEnabled);
    ext.insert(QLatin1String(kKeyExternalCompanionPath), in.externalCompanionPath);
    ext.insert(QLatin1String(kKeyExternalCompanionPollSeconds), in.externalCompanionPollSeconds);
    ext.insert(QLatin1String(kKeyExternalCompanionShowNotices), in.externalCompanionShowNotices);
    const QString extText = QString::fromUtf8(QJsonDocument(ext).toJson(QJsonDocument::Compact));

    QSqlQuery q(m_db->db());
    q.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO settings"
        "(id, pos_x, pos_y, pose_size, bubble_enabled, particles_enabled,"
        " keyword_aware, minigame_enabled, json_ext)"
        " VALUES(1, :posX, :posY, :size, :bubble, :particles, :keyword, :minigame, :ext)"));
    q.bindValue(QStringLiteral(":posX"), in.hasPosition ? QVariant(in.posX) : QVariant(QMetaType(QMetaType::Int)));
    q.bindValue(QStringLiteral(":posY"), in.hasPosition ? QVariant(in.posY) : QVariant(QMetaType(QMetaType::Int)));
    q.bindValue(QStringLiteral(":size"), in.poseSize);
    q.bindValue(QStringLiteral(":bubble"), in.bubbleEnabled ? 1 : 0);
    q.bindValue(QStringLiteral(":particles"), in.particlesEnabled ? 1 : 0);
    q.bindValue(QStringLiteral(":keyword"), in.keywordAware ? 1 : 0);
    q.bindValue(QStringLiteral(":minigame"), in.minigameEnabled ? 1 : 0);
    q.bindValue(QStringLiteral(":ext"), extText);

    if (q.exec()) {
        return true;
    }
    qWarning() << "[SettingsRepo] save 失败:" << q.lastError().text();
    return false;
}

bool SettingsRepo::clearPosition()
{
    if (m_db == nullptr || !m_db->isOpen()) {
        return false;
    }
    QSqlQuery q(m_db->db());
    if (q.exec(QStringLiteral("UPDATE settings SET pos_x = NULL, pos_y = NULL WHERE id = 1"))) {
        return true;
    }
    qWarning() << "[SettingsRepo] clearPosition 失败:" << q.lastError().text();
    return false;
}

bool SettingsRepo::purgeLegacyGameCompanionKeys()
{
    if (m_db == nullptr || !m_db->isOpen()) {
        return false;
    }
    QSqlQuery q(m_db->db());
    if (!q.exec(QStringLiteral("SELECT json_ext FROM settings WHERE id = 1")) || !q.next()) {
        return false;
    }
    QJsonObject ext = parseExtObject(q.value(0).toString());
    if (!ext.contains(QLatin1String(kKeyGameCompanionEnabled))
        && !ext.contains(QLatin1String(kKeyGameProfilePath))) {
        return false; // 无残留，无需清理
    }
    ext.remove(QLatin1String(kKeyGameCompanionEnabled));
    ext.remove(QLatin1String(kKeyGameProfilePath));
    const QString cleaned = QString::fromUtf8(QJsonDocument(ext).toJson(QJsonDocument::Compact));

    QSqlQuery u(m_db->db());
    u.prepare(QStringLiteral("UPDATE settings SET json_ext = :ext WHERE id = 1"));
    u.bindValue(QStringLiteral(":ext"), cleaned);
    if (!u.exec()) {
        qWarning() << "[SettingsRepo] purgeLegacyGameCompanionKeys 失败:" << u.lastError().text();
        return false;
    }
    return true;
}

} // namespace whalepet::model
