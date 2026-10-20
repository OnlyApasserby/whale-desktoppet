#pragma once

// 建表与 schema_version 迁移 —— 与 docs/DATA-MODEL.md §2/§3 严格对应。
//
// 约定：所有 DDL 都写 IF NOT EXISTS，迁移只做「版本号推进 + 缺表补齐」，
// 不做无谓的表重建。
//
// 版本历史：
//   v1  P3 初始版本：9 张表
//   v2  EX12（A5）：新增热点索引 idx_bond_diary_kind_detail_ts；
//       并且**不再每次启动都跑一遍建表 DDL**（跳过条件见 Schema::migrate）

#include <QString>
#include <QStringList>

class QSqlDatabase;

namespace whalepet::model {

class Schema {
public:
    static constexpr int kVersion = 2;

    static QString versionKey() { return QStringLiteral("schema_version"); }

    // 迁移前置：meta 表必须最先存在
    static bool ensureMeta(QSqlDatabase &db);

    // v1 全部表的 DDL（meta 之后的表）
    static QStringList statementsV1();

    // v2 索引 DDL（幂等；只为有全表扫描证据的热点查询补）
    static QStringList statementsIndexes();

    // v1 的 9 张表是否都在（用于决定能否跳过建表）
    static bool allV1TablesPresent(QSqlDatabase &db);

    // 建表（幂等）+ 版本号推进；返回 false 表示脚本执行失败
    static bool migrate(QSqlDatabase &db);

    // 读取当前库内版本号；无记录返回 0
    static int readVersion(QSqlDatabase &db);

    static bool writeVersion(QSqlDatabase &db, int version);
};

} // namespace whalepet::model
