#pragma once

// EX13/O3：单实例门（docs/ROADMAP-EX13.md §1.2）。
//
// 解决的问题：多开会让 ① 内存翻倍 ② 出现两个托盘图标 ③ 全局热键第二个注册必失败
// ④ 两个进程并发写同一个 SQLite 文件。三者都是**可证缺陷**，不是「体验优化」。
//
// 边界：
//   * 只用 Qt 自带的 QLockFile，零第三方依赖、零新资源；
//   * 锁文件固定放 `AppDataLocation`（每用户一份），**不放** DataPaths 的数据目录 ——
//     便携版那里是安装目录，可能落在只读介质上；
//   * **任何失败都降级为「不启用单实例」并放行启动**：锁建不出来（目录只读、
//     定位失败）不得导致用户打不开程序；
//   * 逃生阀 `WHALEPET_ALLOW_MULTI=1` 由调用方（main）判断，本类不读环境变量，
//     以便单测可以精确控制行为。

#include <QString>
#include <QtGlobal>

class QLockFile;

namespace whalepet {

class SingleInstanceGuard {
public:
    // 默认锁路径：<AppDataLocation>/whalepet.instance.lock；定位失败时返回空串
    static QString defaultLockPath();

    SingleInstanceGuard();
    // 指定锁路径（单测 / 将来多实例场景用）
    explicit SingleInstanceGuard(const QString &lockPath);
    ~SingleInstanceGuard();

    SingleInstanceGuard(const SingleInstanceGuard &) = delete;
    SingleInstanceGuard &operator=(const SingleInstanceGuard &) = delete;

    // 尝试取得单实例所有权。返回 true 表示「可以继续启动」（含降级放行的情况）。
    // 返回 false 表示确有另一个实例在运行（已通过 holderPid() 记下对方 pid）。
    bool tryAcquire();
    void release();

    bool isHeld() const { return m_held; }
    // 失败时对方进程 pid；取不到返回 -1
    qint64 holderPid() const { return m_holderPid; }
    QString lockPath() const { return m_lockPath; }

private:
    QString m_lockPath;
    QLockFile *m_lock = nullptr;
    bool m_held = false;
    qint64 m_holderPid = -1;
};

} // namespace whalepet
