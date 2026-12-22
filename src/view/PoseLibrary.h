#pragma once

// 立绘库：**按需加载 + 容量受限的 LRU 缓存**（docs/POSE-ASSETS.md 阶段 B「路径 A」）。
//
// 与旧版的差异（旧版 = 启动后无条件全量预载 92 张并永久常驻）：
//   * **分档预载**：core 档启动同步加载（首帧与延迟敏感路径），warm 档启动后定时补齐，
//     其余姿态**不预载**、首次显示时由 PoseView 按需加载并回填本缓存。
//   * **容量上限**：缓存条目超过 kCacheCapacity 后按「最久未使用」逐出，
//     不再出现 92 张（≈23.3 MiB）永久常驻。
//   * **负缓存**：单张加载失败只记录一次（PoseLoadError 分类），不重复解码、
//     不重复打日志；资源被回填后自动清除负缓存。
//   * **严格校验**：所有加载都经 PoseImageLoader（格式白名单 + 尺寸必须 256x256）。
//
// 行为等价性：PoseView 在库未命中时本就会按需即时加载单张，故「不预载」只影响
// 首次显示的一点点解码延迟，不影响正确性。
//
// 档位**真源是 `assets/poses/poses.json` 的 `preload` 字段**（启动时读 `:/poses/poses.json`）；
// 代码内的 `coreKeys()` / `warmKeys()` 退化为**兜底**：索引缺失或解析失败时使用，
// 并打一条告警（`tierFromIndex()` 可观测实际来源，单测断言二者一致）。

#include "view/PoseImageLoader.h"

#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QString>
#include <QStringList>

class QTimer;

namespace whalepet {

class PoseLibrary : public QObject {
    Q_OBJECT
public:
    explicit PoseLibrary(QObject *parent = nullptr);

    // 启动预载：core 档同步 + warm 档定时补齐。幂等（重复调用无副作用）。
    void startPreload();

    // 纯查询，不更新 LRU 时间戳
    bool isLoaded(const QString &key) const { return m_cache.contains(key); }
    // key 是否是已登记的 pose（用于判断能否回填缓存）
    bool isKnown(const QString &key) const { return m_allKeys.contains(key); }

    // 取一张已缓存的立绘；未命中返回空 QPixmap。**命中会更新 LRU 时间戳。**
    QPixmap take(const QString &key);

    // 回填一张调用方已加载好的立绘（按需加载路径用），受容量上限约束。
    // 同时清除该 key 的负缓存。返回是否入得去。
    bool put(const QString &key, const QPixmap &pixmap);

    // **按需确保**某张立绘已加载并进入缓存；已缓存直接返回 true（并更新 LRU）。
    // 内部与预载队列走**完全相同**的严格校验 + 负缓存路径，
    // 因此 PoseView 的按需加载可以直接委托到这里，不必自己解码。
    bool ensureLoaded(const QString &key);

    // 调整容量上限并立即逐出（newCapacity <= 0 视为不变）
    void setCapacity(int newCapacity);

    // ---- EX13/O1：字节预算（主约束，docs/ROADMAP-EX13.md §1.1）----
    // 与容量上限共同构成**双闸**：`size > capacity || bytes > budget` 时逐出最久未用。
    // 条数上限的职责不变（保证 core+warm 预载完成后不互相逐出），字节预算负责
    // 「预算语义与真实尺寸绑定」——混合尺寸资源进来时不会像「条数 × 固定尺寸」那样失真。
    // 调整预算并立即逐出（newBudgetBytes <= 0 视为不变）。
    void setBudgetBytes(qint64 newBudgetBytes);
    qint64 budgetBytes() const { return m_budgetBytes; }

    // 由 pose key 拼出资源路径（全工程唯一拼接点）；未登记返回空串
    static QString resourcePath(const QString &key);

    // ---- 诊断（此前只有声明、零调用；路径 A 起可供单测与设置面板使用）----
    int loadedCount() const { return m_cache.size(); }
    int totalCount() const { return m_allKeys.size(); }
    int failedCount() const { return m_failed.size(); }
    int capacity() const { return m_capacity; }
    // 已过滤（去未登记项）后的实际 core / warm 档数量
    int coreCount() const { return m_core.size(); }
    int warmCount() const { return m_warm.size(); }
    // 常驻立绘像素内存估算（ARGB32 理论下限，字节）——对应 POSE-ASSETS.md 的 M3
    qint64 residentBytes() const;
    // 累计真正触发过解码的次数（负缓存命中不计入）。用于验证「失败不重复解码」。
    int decodeAttempts() const { return m_decodeAttempts; }
    // 累计解码成功的张数
    int decodedTotal() const { return m_decodedTotal; }
    bool preloadFinished() const { return !m_preloadStarted || m_cursor >= m_pending.size(); }

    // ---- M9 预载命中率（显示期请求统计，docs/PERFORMANCE.md M9）----
    // 统计点是 ensureLoaded()：它只被显示路径（PoseView::loadSourcePixmap）调用，
    // 预载走 loadOne() 不经过这里，因此 hits/requests 正是「显示时已在缓存」的比例。
    struct FetchStats {
        quint64 requests = 0;     // 显示期请求总数
        quint64 hits = 0;         // 命中缓存（含 LRU 刷新）
        quint64 negativeHits = 0; // 命中负缓存（已确认失败，未解码）
        quint64 misses = 0;       // 未命中 → 当场解码
        quint64 decodeFails = 0;  // misses 中解码失败
    };
    const FetchStats &fetchStats() const { return m_fetch; }
    qreal hitRate() const;         // requests ? hits/requests : 0.0
    void resetFetchStats() { m_fetch = FetchStats{}; }

    // 档位**兜底声明值**（未经「是否已登记」过滤），供单测校验其全部存在于 core::kPoses。
    // 正常路径下档位来自 poses.json 的 preload 字段，本函数仅在索引不可用时生效。
    static const QStringList &coreKeys();
    static const QStringList &warmKeys();

    // 本次实例的档位来源：true = poses.json 索引，false = 代码兜底白名单
    bool tierFromIndex() const { return m_tierFromIndex; }

signals:
    // 某张立绘补齐完成（PoseView 用它兑现「等待中」的切换请求）
    void poseReady(const QString &key);

private:
    void loadOne(const QString &key);
    void onPreloadTick();
    void evictIfNeeded();
    // 把声明档位过滤为「已登记且去重」的列表；未登记项告警后忽略（退化为按需加载）
    QStringList sanitizeTier(const QStringList &declared, const char *tierName) const;
    // 从 `:/poses/poses.json` 读档位；成功返回 true（并填 core/warm）
    static bool loadTierIndex(QStringList &core, QStringList &warm);

    struct CacheEntry {
        QPixmap pixmap;
        qint64 bytes = 0;     // EX13/O1：ARGB32 记账（w*h*4），字节预算的累计依据
        quint64 lastUsed = 0; // 越大越新；逐出时选最小者
    };

    QHash<QString, CacheEntry> m_cache;
    QHash<QString, PoseLoadError> m_failed; // 负缓存：失败原因分类，避免重复解码与重复告警
    QStringList m_allKeys;                  // 全部 pose key（kPoses 顺序）
    QStringList m_core;                     // 过滤后的 core 档
    QStringList m_warm;                     // 过滤后的 warm 档
    QStringList m_pending;                  // warm 档待补齐队列
    int m_cursor = 0;
    int m_capacity = kCacheCapacity;
    qint64 m_budgetBytes = kCacheBudgetBytes;
    quint64 m_useCounter = 0;
    int m_decodeAttempts = 0; // 累计解码尝试次数（负缓存命中不计入）
    int m_decodedTotal = 0;    // 累计解码成功张数
    FetchStats m_fetch;        // M9：显示期请求统计（预载不计入）
    bool m_preloadStarted = false;
    bool m_tierFromIndex = false; // 档位来源：poses.json（true）/ 代码兜底（false）
    QTimer *m_timer = nullptr;

    // 缓存字节预算（EX13/O1 起为**主约束**）。沿用 M3 现值 10.0 MiB：
    // 92 张立绘全为 256×256，「40 条 × 256KB = 10.0 MiB」与预算同值，
    // 因此本次改造在纯 256×256 资源下**不改变任何驻留行为**（等价性证明见 ROADMAP-EX13 §1.1）。
    // 收益是把「预算」从注释里的乘法改为可执行约束：混合尺寸资源（贴边图 / 缩略图）进来时，
    // 逐出依据仍是真实字节，而不是「条数 × 假定尺寸」。
    static constexpr qint64 kCacheBudgetBytes = 10LL * 1024 * 1024;

    // 缓存条目上限（双闸之一，**安全上限**）。40 × 256KB = 10.0 MiB，满足 M3 目标 ≤ 10 MiB。
    // 容量的唯一职责是「core + warm 预载完成后不互相逐出」：容量必须严格大于两档之和，
    // 否则 preload 过程会把 core（首帧 / 贴边，延迟最敏感）按 LRU 挤出去。
    // P8 从 36 提到 40：core 12→14（时段 night / daily-pajama + 编程 running），
    // warm 22→25（工作立绘池补全 + 移除未接入的 failure / celebrate / levelup → 按需加载）。
    static constexpr int kCacheCapacity = 40;
    // warm 档补齐节奏。保持旧版的 120ms/张：单张解码远小于 16ms 帧预算，
    // 且 warm 档控制在 25 张，总耗时 ≈3s。
    static constexpr int kPreloadIntervalMs = 120;
};

} // namespace whalepet
