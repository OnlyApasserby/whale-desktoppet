#include "model/Schema.h"

#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace whalepet::model {

namespace {

bool exec(QSqlDatabase &db, const QString &sql, QString *errorOut)
{
    QSqlQuery q(db);
    if (q.exec(sql)) {
        return true;
    }
    if (errorOut != nullptr) {
        *errorOut = q.lastError().text() + QStringLiteral(" | SQL: ") + sql;
    }
    return false;
}

} // namespace

bool Schema::ensureMeta(QSqlDatabase &db)
{
    return exec(db,
                QStringLiteral("CREATE TABLE IF NOT EXISTS meta ("
                               "  key TEXT PRIMARY KEY,"
                               "  value TEXT"
                               ")"),
                nullptr);
}

QStringList Schema::statementsV1()
{
    return {
        // 3.2 pet_state（单例，id 恒为 1）
        QStringLiteral("CREATE TABLE IF NOT EXISTS pet_state ("
                       "  id INTEGER PRIMARY KEY,"
                       "  level INTEGER NOT NULL DEFAULT 1,"
                       "  exp INTEGER NOT NULL DEFAULT 0,"
                       "  coins INTEGER NOT NULL DEFAULT 0,"
                       "  mood INTEGER NOT NULL DEFAULT 70,"
                       "  affinity INTEGER NOT NULL DEFAULT 0,"
                       "  satiety INTEGER NOT NULL DEFAULT 80,"
                       "  bond_level INTEGER NOT NULL DEFAULT 1,"
                       "  companion_ms INTEGER NOT NULL DEFAULT 0,"
                       "  streak_days INTEGER NOT NULL DEFAULT 0,"
                       "  last_active_ms INTEGER NOT NULL DEFAULT 0,"
                       "  updated_ms INTEGER NOT NULL DEFAULT 0"
                       ")"),
        // 3.3 settings（单例，id 恒为 1；pos_x/pos_y 可空表示「未设置」）
        QStringLiteral("CREATE TABLE IF NOT EXISTS settings ("
                       "  id INTEGER PRIMARY KEY,"
                       "  pos_x INTEGER,"
                       "  pos_y INTEGER,"
                       "  pose_size INTEGER NOT NULL DEFAULT 200,"
                       "  bubble_enabled INTEGER NOT NULL DEFAULT 1,"
                       "  particles_enabled INTEGER NOT NULL DEFAULT 1,"
                       "  keyword_aware INTEGER NOT NULL DEFAULT 0,"
                       "  minigame_enabled INTEGER NOT NULL DEFAULT 1,"
                       "  json_ext TEXT"
                       ")"),
        // 3.4 achievements（P4 使用，v1 即建表，避免 P4 追加迁移）
        QStringLiteral("CREATE TABLE IF NOT EXISTS achievements ("
                       "  ach_id TEXT PRIMARY KEY,"
                       "  unlocked INTEGER NOT NULL DEFAULT 0,"
                       "  unlocked_ms INTEGER NOT NULL DEFAULT 0"
                       ")"),
        // 3.5 quests（每日任务）
        QStringLiteral("CREATE TABLE IF NOT EXISTS quests ("
                       "  quest_id TEXT PRIMARY KEY,"
                       "  slot INTEGER NOT NULL DEFAULT 0,"
                       "  progress INTEGER NOT NULL DEFAULT 0,"
                       "  target INTEGER NOT NULL DEFAULT 0,"
                       "  done INTEGER NOT NULL DEFAULT 0,"
                       "  claimed INTEGER NOT NULL DEFAULT 0,"
                       "  day_key TEXT"
                       ")"),
        // 3.6 signin（周签到）
        QStringLiteral("CREATE TABLE IF NOT EXISTS signin ("
                       "  day_index INTEGER PRIMARY KEY,"
                       "  week_key TEXT,"
                       "  signed INTEGER NOT NULL DEFAULT 0,"
                       "  reward_claimed INTEGER NOT NULL DEFAULT 0"
                       ")"),
        // 3.7 bond_diary（成长日记）
        QStringLiteral("CREATE TABLE IF NOT EXISTS bond_diary ("
                       "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "  kind TEXT,"
                       "  detail TEXT,"
                       "  ts_ms INTEGER NOT NULL DEFAULT 0"
                       ")"),
        // 3.8 chat_history（可选，用于最近发言去重）
        QStringLiteral("CREATE TABLE IF NOT EXISTS chat_history ("
                       "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "  line_key TEXT,"
                       "  text TEXT,"
                       "  ts_ms INTEGER NOT NULL DEFAULT 0"
                       ")"),
        // 3.9 hotwords（P6 追加：用户录入的「热词 → 关键词 id」）
        // 刻意仍写在 v1 脚本中、**不升版本号**：与 3.4–3.7（P4 表）同样的处理——
        // 全部 DDL 都是 CREATE TABLE IF NOT EXISTS，幂等，老库升级时自动补建，
        // 无需迁移分支（见 DATA-MODEL.md §3.9 的说明）。
        QStringLiteral("CREATE TABLE IF NOT EXISTS hotwords ("
                       "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "  word TEXT NOT NULL UNIQUE,"
                       "  keyword_id TEXT NOT NULL,"
                       "  created_ms INTEGER NOT NULL DEFAULT 0"
                       ")"),
    };
}

QStringList Schema::statementsIndexes()
{
    // v2（EX12）：只为「有全表扫描证据」的热点查询补索引。
    //   bond_diary：DiaryRepo::appendDaily 每次写入前都要
    //   `COUNT(*) WHERE kind=? AND detail=? AND ts_ms>=? AND ts_ms<?`（去重判定），
    //   没有索引时是全表扫描，且它位于交互路径（任务 / 签到 / 成就完成时各查一遍）。
    // 其余表（settings / pet_state 单行主键，quests / signin 3–7 行，achievements 39 行）
    // 规模太小，加索引只会增加写放大，明确不加。
    return {
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_bond_diary_kind_detail_ts"
                       " ON bond_diary(kind, detail, ts_ms)"),
    };
}

int Schema::readVersion(QSqlDatabase &db)
{
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT value FROM meta WHERE key = 'schema_version'"))) {
        return 0;
    }
    if (!q.next()) {
        return 0;
    }
    bool ok = false;
    const int v = q.value(0).toString().toInt(&ok);
    return ok ? v : 0;
}

bool Schema::writeVersion(QSqlDatabase &db, int version)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO meta(key, value) VALUES('schema_version', :v)"
                             " ON CONFLICT(key) DO UPDATE SET value = :v"));
    q.bindValue(QStringLiteral(":v"), QString::number(version));
    if (q.exec()) {
        return true;
    }
    // 老驱动不支持 UPSERT：退回「删后插」
    QSqlQuery del(db);
    del.prepare(QStringLiteral("DELETE FROM meta WHERE key = 'schema_version'"));
    if (!del.exec()) {
        qWarning() << "[Schema] writeVersion delete 失败:" << del.lastError().text();
        return false;
    }
    QSqlQuery ins(db);
    ins.prepare(QStringLiteral("INSERT INTO meta(key, value) VALUES('schema_version', :v)"));
    ins.bindValue(QStringLiteral(":v"), QString::number(version));
    if (!ins.exec()) {
        qWarning() << "[Schema] writeVersion insert 失败:" << ins.lastError().text();
        return false;
    }
    return true;
}

bool Schema::migrate(QSqlDatabase &db)
{
    if (!ensureMeta(db)) {
        qWarning() << "[Schema] 创建 meta 表失败";
        return false;
    }

    const int from = readVersion(db);
    if (from > kVersion) {
        // 库比程序新：不破坏、不降级写入，仅告警（可能被旧版本程序打开）
        qWarning() << "[Schema] 库版本" << from << "高于程序支持的" << kVersion
                   << "，跳过迁移（只读兼容）";
        return true;
    }

    QString error;
    // v1 建表：**只在需要时执行**（EX12 / A5）。旧版每次启动都无条件跑 9 条
    // CREATE TABLE IF NOT EXISTS，纯属白跑；但也不能只按版本号判断——
    // 手工删表后版本号仍是新的，会导致后续查询在运行期才炸。
    // 因此判据是「版本落后 或 表不全」，两者都不满足才跳过。
    if (from < 1 || !allV1TablesPresent(db)) {
        for (const QString &sql : statementsV1()) {
            if (!exec(db, sql, &error)) {
                qWarning() << "[Schema] 建表失败:" << error;
                return false;
            }
        }
    }

    // v2：索引（幂等；老库 from==1 时补建）
    if (from < 2) {
        for (const QString &sql : statementsIndexes()) {
            if (!exec(db, sql, &error)) {
                qWarning() << "[Schema] 建索引失败:" << error;
                return false;
            }
        }
    }

    if (from != kVersion) {
        if (!writeVersion(db, kVersion)) {
            qWarning() << "[Schema] 写入 schema_version 失败";
            return false;
        }
        qInfo() << "[Schema] schema 迁移完成:" << from << "->" << kVersion;
    }
    return true;
}

bool Schema::allV1TablesPresent(QSqlDatabase &db)
{
    // meta + statementsV1() 的 8 张表 = 9 张；一次性 COUNT 比逐表探测省事
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral(
            "SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN"
            " ('meta','pet_state','settings','achievements','quests','signin',"
            "  'bond_diary','chat_history','hotwords')"))) {
        return false; // 查询失败按「表不全」处理：宁可补建（幂等）也不留半初始化库
    }
    if (!q.next()) {
        return false;
    }
    return q.value(0).toInt() == 9;
}

} // namespace whalepet::model
