#pragma once

// 运行日志落盘 + 级别开关（EX12）。
//
// 现状背景：全仓此前只有 stderr（Qt 默认处理器），进程退出后现场不可回溯，
// 用户报「刚才弹出过一个错误」时无从查证（docs/manual/UX-HANDBOOK.md §2.4）。
//
// 设计取舍：
//   * **只做本地文件**，不引入任何第三方日志库（docs/README.md §5.1 零第三方依赖）；
//   * **按天分文件**：`<dataDir>/logs/whalepet-YYYYMMDD.log`，启动时清理 7 天前的旧文件；
//   * **级别过滤在处理器内**：低于当前级别的消息既不落盘也不写 stderr（保持「关掉就安静」）；
//   * **stderr 行为保留**：仍然逐行写 stderr，Qt Creator「应用程序输出」照旧可见；
//   * 处理器内部**不得再调 qWarning/qInfo**（会递归），文件打开失败一律用 fprintf 报告。

#include <QString>
#include <QStringList>

namespace whalepet::applog {

enum class Level {
    Debug = 0,
    Info = 1,
    Warning = 2,
    Error = 3,
};

// 安装消息处理器（幂等）。dataDir 为数据目录（与 whalepet.db 同级的 `data/`）。
// 目录不可写时只保留 stderr 并打一行提示，不抛异常、不影响启动。
void install(const QString &dataDir);

// 运行期调整级别（设置页即时生效）
void setLevel(Level level);
Level level();

// 日志目录（未安装时为空）
QString logDirectory();

// 最近一次实际写入的日志文件路径（未写盘时为空）
QString currentLogFile();

// 级别 ↔ 设置项字符串（"debug" / "info" / "warning" / "error"）
QString levelKey(Level level);
Level levelFromKey(const QString &key, Level fallback = Level::Info);
QStringList levelKeys();

} // namespace whalepet::applog
