#pragma once

// DiaryService（鲸鱼娘的日记本）：
//   * 设置开启后，每 1s 检查一次「今日未触发 + 用户空闲 >= 100s」；满足即触发一次，
//     每天最多一次（`meta.diary.last_day` 持久化）；
//   * 打开系统记事本写入一个空的日记文件 → 置前 → 启动外部 KeyboardInputEmulator
//     `--auto-plan` 子进程按日记剧本输入（心里话 → 停顿 → 括号 → 嘴硬正文）；
//   * 完成后校验/落盘最终正文到 <数据目录>/diary/，关闭记事本，发出 diaryCompleted；
//   * 前台被切走 / 记事本关闭 / 超时 / 子进程异常 → 中止并记录原因。
//
// 边界：不负责弹出对话面板（宿主连接 diaryCompleted 后触发聊天）；不直接操作 UI。

#include "core/DiaryScript.h"
#include "core/IRandom.h"
#include "viewmodel/DiaryCorpus.h"

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <functional>

class QTimer;

namespace whalepet::model {
class Database;
}

namespace whalepet::viewmodel {

class DiaryService : public QObject {
    Q_OBJECT
public:
    enum class Phase { Idle, StartingNotepad, Typing };

    explicit DiaryService(const QString &dataDir, QObject *parent = nullptr);
    ~DiaryService() override;

    void setDatabase(model::Database *db);
    void setEnabled(bool on);
    bool enabled() const { return m_enabled; }

    // 外部 KeyboardInputEmulator 路径（空 = 按约定目录自动查找）
    void setEmulatorPath(const QString &path);
    QString emulatorPath() const { return m_emulatorPath; }
    QString resolvedEmulatorPath() const;
    bool emulatorConfigured() const { return !resolvedEmulatorPath().isEmpty(); }

    // 宿主门槛：桌宠可见 / 面板未打开 / 无小游戏等（为空 = 始终允许）
    void setCanTrigger(std::function<bool()> hook);

    // 可测注入点：空闲毫秒来源（默认平台探针）；返回 -1 表示不可用
    void setIdleProvider(std::function<qint64()> provider);

    bool running() const;
    bool sessionActive() const { return m_phase != Phase::Idle; }
    Phase phase() const { return m_phase; }
    QString phaseText() const;

    QString lastTriggerDay() const;
    QString lastDiaryPath() const { return m_lastDiaryPath; }
    QString lastError() const { return m_lastError; }
    int corpusEntryCount() const { return m_corpus.count(); }
    void loadCorpus(); // 重新读取内置语料（测试/诊断用）

    // 一个调度节拍（公开以便单测/诊断；正常由内部 QTimer 每秒调用）
    void pollNow();

signals:
    void diaryStarted();
    void diaryCompleted(const QString &filePath);
    void diaryAborted(const QString &reason);

private slots:
    void onTick();
    void onWindowPoll();
    void onActiveTick();
    void onEmulatorFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onEmulatorError(QProcess::ProcessError error);

private:
    void startNotepad();
    void startEmulator();
    void pollActive();
    void finishCompleted();
    void abortSession(const QString &reason, bool removeEmptyFile = false);
    void resetSession();
    QString todayKey() const;
    QString metaValue(const QString &key) const;
    void setMetaValue(const QString &key, const QString &value);
    QString buildPlanJson(const QString &titleContains) const;
    QStringList emulatorCandidates() const;

    QString m_dataDir;
    QString m_emulatorPath;
    model::Database *m_db = nullptr; // 非拥有
    bool m_enabled = false;
    std::function<bool()> m_canTrigger;
    std::function<qint64()> m_idleProvider;
    core::SystemRandom m_rng;
    DiaryCorpus m_corpus;

    QTimer *m_tickTimer = nullptr;   // 1s：空闲/每日触发检查
    QTimer *m_windowTimer = nullptr; // 100ms：等待记事本窗口 / 试图置前
    QTimer *m_activeTimer = nullptr; // 150ms：输入中检查前台/超时

    Phase m_phase = Phase::Idle;
    core::DiaryEntry m_entry;
    QString m_diaryPath;
    QString m_expectedText;
    QString m_planPath;
    QString m_resultPath;
    std::uintptr_t m_notepadHwnd = 0;
    QString m_emulatorProgram;
    QStringList m_emulatorArgs;
    QProcess *m_emulator = nullptr;
    qint64 m_windowDeadlineMs = 0;
    qint64 m_typingDeadlineMs = 0;
    qint64 m_retryAfterMs = 0;
    QString m_lastDiaryPath;
    QString m_lastError;
    QString m_memoryLastDay;
};

} // namespace whalepet::viewmodel
