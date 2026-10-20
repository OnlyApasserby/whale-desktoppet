#pragma once

// P12：冷启动分点计时（docs/PERFORMANCE.md 指标 M12）。
//
// 口径：
//   - 秒表在**静态初始化期**启动（早于 main 中的 QApplication 构造），因此
//     "app-created" 一点包含 Qt 应用对象创建耗时；
//   - 时间基准是 **QElapsedTimer 进程内单调时钟**，不是系统墙钟
//     （P4 曾因 elapsed 值泄漏到内容层产生 1970 时间戳，见 docs/pitfalls/p4/P-026）；
//   - 每个分点只记录**首次**，重复 mark 不覆盖、不追加，便于在构造 / 重绘等
//     多次调用的位置无脑埋点；
//   - 记录时输出一行 qInfo（`[Startup] 分点 微秒`），供 Qt Creator「应用程序输出」
//     或 DebugView 读取；同时暴露只读接口供单元测试断言单调性。
//
// 边界：只做观测，不改变任何启动行为；未 mark 的点不产生任何开销。

#include <QElapsedTimer>
#include <QString>
#include <QVector>

namespace whalepet {

class StartupTrace {
public:
    struct Mark {
        QString point;
        qint64 micros = 0; // 自秒表启动起的微秒数
    };

    // 静态存储期实例需要在命名空间作用域构造，故构造函数公开（不提供其它创建入口）。
    // 构造即启动秒表：只有这样才能覆盖 main() 之前的 Qt / CRT 初始化耗时。
    StartupTrace() { m_clock.start(); }

    // 全局唯一实例（静态存储期，先于 main 构造）
    static StartupTrace &instance();

    // 清空分点并重启秒表（仅供测试使用）
    void reset();

    // 记录一个分点；同一名字只保留首次记录
    void mark(const char *point);

    bool hasPoint(const char *point) const;
    // 未记录时返回 -1
    qint64 microsAt(const char *point) const;

    const QVector<Mark> &marks() const { return m_marks; }
    // 最后一个分点相对第一个分点的差值（微秒）；不足两点返回 0
    qint64 spanMicros() const;

    // 形如 `app-created=12034us first-frame=210870us`，供日志与失败信息使用
    QString summary() const;

private:
    QElapsedTimer m_clock;
    QVector<Mark> m_marks;
};

// 便捷入口：`startupMark("app-created")`
void startupMark(const char *point);

} // namespace whalepet
