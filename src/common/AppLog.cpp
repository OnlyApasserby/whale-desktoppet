#include "common/AppLog.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>

#include <cstdio>

namespace whalepet::applog {
namespace {

constexpr int kKeepDays = 7;
const char *const kFilePrefix = "whalepet-";

QMutex g_mutex;
Level g_level = Level::Info;
QString g_dir;
QString g_filePath;
QFile g_file;
QDate g_fileDate;
bool g_installed = false;
bool g_fileWarned = false;

Level levelOf(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return Level::Debug;
    case QtInfoMsg:
        return Level::Info;
    case QtWarningMsg:
        return Level::Warning;
    case QtCriticalMsg:
    case QtFatalMsg:
        return Level::Error;
    }
    return Level::Info;
}

const char *tagOf(Level level)
{
    switch (level) {
    case Level::Debug:
        return "debug";
    case Level::Info:
        return "info";
    case Level::Warning:
        return "warn";
    case Level::Error:
        return "error";
    }
    return "info";
}

bool isLogFile(const QFileInfo &info)
{
    const QString name = info.fileName();
    return info.isFile() && name.startsWith(QLatin1String(kFilePrefix))
        && name.endsWith(QLatin1String(".log"));
}

// 清理 kKeepDays 天前的日志（只认 whalepet-*.log，绝不碰目录里的其它文件）
void pruneOldLogs(const QString &dir)
{
    const QDate cutoff = QDate::currentDate().addDays(-kKeepDays);
    const QFileInfoList files = QDir(dir).entryInfoList(QDir::Files);
    for (const QFileInfo &info : files) {
        if (!isLogFile(info)) {
            continue;
        }
        const QDateTime modified = info.lastModified();
        if (modified.isValid() && modified.date() < cutoff) {
            QFile::remove(info.absoluteFilePath());
        }
    }
}

// 调用方必须持有 g_mutex
bool ensureFileOpen(QDate today)
{
    if (g_dir.isEmpty()) {
        return false;
    }
    if (g_file.isOpen() && g_fileDate == today) {
        return true;
    }
    if (g_file.isOpen()) {
        g_file.close();
    }
    if (!QDir().mkpath(g_dir)) {
        return false;
    }
    pruneOldLogs(g_dir);
    g_filePath = QDir(g_dir).filePath(QStringLiteral("%1%2.log")
                                          .arg(QLatin1String(kFilePrefix),
                                               today.toString(QStringLiteral("yyyyMMdd"))));
    g_file.setFileName(g_filePath);
    if (!g_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        if (!g_fileWarned) {
            g_fileWarned = true;
            std::fprintf(stderr, "[AppLog] 日志文件不可写（仅保留 stderr）: %s\n",
                         qPrintable(g_file.fileName()));
        }
        g_filePath.clear();
        return false;
    }
    // 日志按 UTF-8 写（Qt 6 的 QTextStream 默认编码）。给**新建的空文件**补 BOM，
    // 否则 Windows 记事本等工具会按本地代码页解读，中文变成乱码。
    // 只在 size == 0 时写：追加打开时再写 BOM 会在文件中段插入多余字节。
    if (g_file.size() == 0) {
        g_file.write("\xEF\xBB\xBF");
        g_file.flush();
    }
    g_fileDate = today;
    return true;
}

void handler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const Level level = levelOf(type);
    const QDateTime now = QDateTime::currentDateTime();
    QString line = QStringLiteral("[%1][%2] %3")
                       .arg(now.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
                            QLatin1String(tagOf(level)), message);
    if (context.file != nullptr && level >= Level::Warning) {
        // 告警以上附带源码位置，便于对着 PDB 定位
        line += QStringLiteral(" (%1:%2)").arg(QString::fromUtf8(context.file)).arg(context.line);
    }

    {
        QMutexLocker locker(&g_mutex);
        if (level < g_level) {
            return;
        }
        if (ensureFileOpen(now.date())) {
            QTextStream stream(&g_file);
            stream << line << '\n';
            stream.flush();
        }
    }
    // 始终保留 stderr（Qt Creator 输出面板 / 命令行重定向都依赖它）
    std::fprintf(stderr, "%s\n", line.toLocal8Bit().constData());
}

} // namespace

void install(const QString &dataDir)
{
    QMutexLocker locker(&g_mutex);
    if (!dataDir.isEmpty()) {
        g_dir = QDir(dataDir).filePath(QStringLiteral("logs"));
    }
    if (g_installed) {
        return;
    }
    g_installed = true;
    locker.unlock();
    qInstallMessageHandler(handler);
}

void setLevel(Level newLevel)
{
    QMutexLocker locker(&g_mutex);
    g_level = newLevel;
}

Level level()
{
    QMutexLocker locker(&g_mutex);
    return g_level;
}

QString logDirectory()
{
    QMutexLocker locker(&g_mutex);
    return g_dir;
}

QString currentLogFile()
{
    QMutexLocker locker(&g_mutex);
    return g_filePath;
}

QString levelKey(Level value)
{
    switch (value) {
    case Level::Debug:
        return QStringLiteral("debug");
    case Level::Info:
        return QStringLiteral("info");
    case Level::Warning:
        return QStringLiteral("warning");
    case Level::Error:
        return QStringLiteral("error");
    }
    return QStringLiteral("info");
}

Level levelFromKey(const QString &key, Level fallback)
{
    const QString normalized = key.trimmed().toLower();
    if (normalized == QLatin1String("debug")) {
        return Level::Debug;
    }
    if (normalized == QLatin1String("info")) {
        return Level::Info;
    }
    if (normalized == QLatin1String("warning") || normalized == QLatin1String("warn")) {
        return Level::Warning;
    }
    if (normalized == QLatin1String("error")) {
        return Level::Error;
    }
    return fallback;
}

QStringList levelKeys()
{
    return {QStringLiteral("debug"), QStringLiteral("info"), QStringLiteral("warning"),
            QStringLiteral("error")};
}

} // namespace whalepet::applog
