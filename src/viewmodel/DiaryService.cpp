#include "viewmodel/DiaryService.h"

#include "model/Database.h"
#include "platform/WindowProbe.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace whalepet::viewmodel {

namespace {
const char *const kMetaLastDay = "diary.last_day";
constexpr int kTickMs = 1000;
constexpr int kWindowPollMs = 100;
constexpr int kActivePollMs = 150;
constexpr qint64 kNotepadWaitMs = 10000;
constexpr qint64 kFailureBackoffMs = 10 * 60 * 1000;
} // namespace

DiaryService::DiaryService(const QString &dataDir, QObject *parent)
    : QObject(parent)
    , m_dataDir(dataDir)
{
    m_idleProvider = []() { return static_cast<qint64>(platform::userIdleMs()); };
    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(kTickMs);
    m_tickTimer->setTimerType(Qt::CoarseTimer);
    connect(m_tickTimer, &QTimer::timeout, this, &DiaryService::onTick);

    m_windowTimer = new QTimer(this);
    m_windowTimer->setInterval(kWindowPollMs);
    connect(m_windowTimer, &QTimer::timeout, this, &DiaryService::onWindowPoll);

    m_activeTimer = new QTimer(this);
    m_activeTimer->setInterval(kActivePollMs);
    connect(m_activeTimer, &QTimer::timeout, this, &DiaryService::onActiveTick);

    loadCorpus();
}

DiaryService::~DiaryService()
{
    if (m_tickTimer != nullptr) {
        m_tickTimer->stop();
    }
    if (m_windowTimer != nullptr) {
        m_windowTimer->stop();
    }
    if (m_activeTimer != nullptr) {
        m_activeTimer->stop();
    }
    if (m_emulator != nullptr) {
        m_emulator->disconnect(this);
        if (m_emulator->state() != QProcess::NotRunning) {
            m_emulator->terminate();
            if (!m_emulator->waitForFinished(300)) {
                m_emulator->kill();
                m_emulator->waitForFinished(500);
            }
        }
        m_emulator = nullptr;
    }
}

void DiaryService::setDatabase(model::Database *db)
{
    m_db = db;
}

void DiaryService::setEmulatorPath(const QString &path)
{
    m_emulatorPath = path.trimmed();
}

void DiaryService::setCanTrigger(std::function<bool()> hook)
{
    m_canTrigger = std::move(hook);
}

void DiaryService::setIdleProvider(std::function<qint64()> provider)
{
    m_idleProvider = provider ? std::move(provider)
                              : std::function<qint64()>([]() {
                                    return static_cast<qint64>(platform::userIdleMs());
                                });
}

void DiaryService::loadCorpus()
{
    m_corpus = DiaryCorpusLoader::loadBundled();
    if (m_corpus.isEmpty()) {
        qWarning() << "[DiaryService] 内置日记语料为空或不可用";
    }
}

void DiaryService::setEnabled(bool on)
{
    if (m_enabled == on) {
        if (on && m_phase == Phase::Idle && m_tickTimer != nullptr && !m_tickTimer->isActive()) {
            m_tickTimer->start(kTickMs);
        }
        return;
    }
    m_enabled = on;
    if (on) {
        if (m_phase == Phase::Idle) {
            m_tickTimer->start(kTickMs);
            QTimer::singleShot(0, this, &DiaryService::pollNow);
        }
    } else {
        if (m_tickTimer != nullptr) {
            m_tickTimer->stop();
        }
        if (m_phase != Phase::Idle) {
            abortSession(QStringLiteral("设置已关闭"));
        }
    }
}

bool DiaryService::running() const
{
    return m_tickTimer != nullptr && m_tickTimer->isActive();
}

QString DiaryService::phaseText() const
{
    switch (m_phase) {
    case Phase::StartingNotepad:
        return QStringLiteral("等待记事本");
    case Phase::Typing:
        return QStringLiteral("输入中");
    case Phase::Idle:
    default:
        return QStringLiteral("空闲");
    }
}

void DiaryService::onTick()
{
    pollNow();
}

void DiaryService::pollNow()
{
    if (!m_enabled || m_phase != Phase::Idle) {
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now < m_retryAfterMs) {
        return;
    }
    if (m_canTrigger && !m_canTrigger()) {
        return;
    }
    const QString today = todayKey();
    const qint64 idle = m_idleProvider ? m_idleProvider() : static_cast<qint64>(platform::userIdleMs());
    if (!core::diaryShouldTrigger(true, today.toStdString(), lastTriggerDay().toStdString(), idle)) {
        return;
    }
    if (m_corpus.isEmpty()) {
        m_lastError = QStringLiteral("内置日记语料不可用");
        m_retryAfterMs = now + kFailureBackoffMs;
        qWarning() << "[DiaryService]" << m_lastError;
        return;
    }
    if (m_dataDir.isEmpty()) {
        m_lastError = QStringLiteral("数据目录不可用，无法写日记");
        m_retryAfterMs = now + kFailureBackoffMs;
        qWarning() << "[DiaryService]" << m_lastError;
        return;
    }
    if (resolvedEmulatorPath().isEmpty()) {
        m_lastError = QStringLiteral("未找到外部输入工具 KeyboardInputEmulator（请在设置中指定路径）");
        m_retryAfterMs = now + kFailureBackoffMs;
        qWarning() << "[DiaryService]" << m_lastError;
        return;
    }

    const int index = m_rng.nextInt(m_corpus.count());
    m_entry = m_corpus.entries.at(index);
    m_expectedText = QString::fromStdString(core::diaryFinalText(m_entry.ops));
    if (m_expectedText.isEmpty()) {
        m_lastError = QStringLiteral("日记最终正文为空");
        m_retryAfterMs = now + kFailureBackoffMs;
        return;
    }

    const QString diaryDir = QDir(m_dataDir).filePath(QStringLiteral("diary"));
    if (!QDir().mkpath(diaryDir)) {
        m_lastError = QStringLiteral("无法创建日记目录");
        m_retryAfterMs = now + kFailureBackoffMs;
        qWarning() << "[DiaryService]" << m_lastError << diaryDir;
        return;
    }
    QString path = QDir(diaryDir).filePath(today + QStringLiteral(".txt"));
    for (int n = 2; QFileInfo::exists(path) && n < 1000; ++n) {
        path = QDir(diaryDir).filePath(QStringLiteral("%1-%2.txt").arg(today).arg(n));
    }
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            m_lastError = QStringLiteral("无法创建当天的日记文件：%1").arg(file.errorString());
            m_retryAfterMs = now + kFailureBackoffMs;
            qWarning() << "[DiaryService]" << m_lastError;
            return;
        }
    }

    m_diaryPath = path;
    m_planPath = QDir(diaryDir).filePath(QStringLiteral(".run-plan.json"));
    m_resultPath = QDir(diaryDir).filePath(QStringLiteral(".run-result.json"));
    QFile::remove(m_resultPath);
    m_lastError.clear();

    m_phase = Phase::StartingNotepad;
    if (!QProcess::startDetached(QStringLiteral("notepad.exe"), QStringList{ m_diaryPath })) {
        abortSession(QStringLiteral("无法启动记事本"), true);
        m_retryAfterMs = now + 30000;
        return;
    }
    setMetaValue(QString::fromLatin1(kMetaLastDay), today);
    m_windowDeadlineMs = now + kNotepadWaitMs;
    m_windowTimer->start(kWindowPollMs);
    qInfo() << "[DiaryService] 日记事件开始，目标文件:" << path << "条目:" << QString::fromStdString(m_entry.id);
    emit diaryStarted();
}

void DiaryService::onWindowPoll()
{
    if (m_phase != Phase::StartingNotepad) {
        m_windowTimer->stop();
        return;
    }
    const QString titleNeedle = QFileInfo(m_diaryPath).fileName();
    const std::uintptr_t hwnd =
        platform::findWindowByProcessAndTitle(QStringLiteral("notepad.exe"), titleNeedle);
    if (hwnd != 0) {
        m_notepadHwnd = hwnd;
        if (platform::bringWindowToForeground(hwnd) || platform::isForeground(hwnd)) {
            m_windowTimer->stop();
            startEmulator();
            return;
        }
    }
    if (QDateTime::currentMSecsSinceEpoch() >= m_windowDeadlineMs) {
        abortSession(QStringLiteral("等待记事本窗口超时"), true);
    }
}

void DiaryService::startEmulator()
{
    if (m_phase != Phase::StartingNotepad) {
        return;
    }
    const QString titleNeedle = QFileInfo(m_diaryPath).fileName();
    const QString emulator = resolvedEmulatorPath();
    if (emulator.isEmpty()) {
        abortSession(QStringLiteral("未找到外部输入工具"));
        return;
    }

    const QByteArray planJson = buildPlanJson(titleNeedle).toUtf8();
    QSaveFile planFile(m_planPath);
    if (!planFile.open(QIODevice::WriteOnly) || planFile.write(planJson) != planJson.size()
        || !planFile.commit()) {
        abortSession(QStringLiteral("写入日记输入计划失败"));
        return;
    }
    QFile::remove(m_resultPath);

    if (m_emulator != nullptr) {
        m_emulator->disconnect(this);
        m_emulator->deleteLater();
        m_emulator = nullptr;
    }
    m_emulator = new QProcess(this);
    m_emulator->setProcessChannelMode(QProcess::SeparateChannels);
    m_emulator->setStandardOutputFile(QProcess::nullDevice());
    m_emulator->setStandardErrorFile(QProcess::nullDevice());

    const QString parentPid = QString::number(QCoreApplication::applicationPid());
    m_emulatorProgram = emulator;
    m_emulatorArgs.clear();
    if (emulator.endsWith(QStringLiteral(".py"), Qt::CaseInsensitive)) {
        const QString python = QStandardPaths::findExecutable(QStringLiteral("python"));
        m_emulatorProgram = python.isEmpty() ? QStringLiteral("python") : python;
        m_emulatorArgs << emulator;
    }
    m_emulatorArgs << QStringLiteral("--auto-plan") << m_planPath
                   << QStringLiteral("--result") << m_resultPath
                   << QStringLiteral("--parent-pid") << parentPid;

#ifdef Q_OS_WIN
    m_emulator->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments *args) { args->flags |= CREATE_NO_WINDOW; });
#endif
    m_emulator->start(m_emulatorProgram, m_emulatorArgs);
    if (!m_emulator->waitForStarted(3000)) {
        abortSession(QStringLiteral("外部输入工具启动失败：%1").arg(m_emulator->errorString()));
        return;
    }
    connect(m_emulator, &QProcess::finished, this, &DiaryService::onEmulatorFinished);
    connect(m_emulator, &QProcess::errorOccurred, this, &DiaryService::onEmulatorError);

    m_phase = Phase::Typing;
    const qint64 estimate = static_cast<qint64>(
        core::diaryEstimatedDurationMs(m_entry.ops));
    m_typingDeadlineMs = QDateTime::currentMSecsSinceEpoch() + qMax<qint64>(20000, estimate * 2 + 10000);
    m_activeTimer->start(kActivePollMs);
    qInfo() << "[DiaryService] 已验证记事本在前台，启动外部输入工具:" << m_emulatorProgram;
}

void DiaryService::onActiveTick()
{
    if (m_phase != Phase::Typing) {
        m_activeTimer->stop();
        return;
    }
    if (m_notepadHwnd == 0 || !platform::isWindow(m_notepadHwnd)) {
        abortSession(QStringLiteral("记事本已关闭"));
        return;
    }
    if (!platform::isForeground(m_notepadHwnd)) {
        abortSession(QStringLiteral("前台窗口已切换"));
        return;
    }
    if (QDateTime::currentMSecsSinceEpoch() >= m_typingDeadlineMs) {
        abortSession(QStringLiteral("日记输入超时"));
    }
}

void DiaryService::onEmulatorFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (m_phase != Phase::Typing) {
        return;
    }
    m_activeTimer->stop();
    QString status;
    QString reason;
    QFile resultFile(m_resultPath);
    if (resultFile.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(resultFile.readAll());
        resultFile.close();
        if (doc.isObject()) {
            status = doc.object().value(QStringLiteral("status")).toString();
            reason = doc.object().value(QStringLiteral("reason")).toString();
        }
    }
    if (exitStatus == QProcess::NormalExit && exitCode == 0
        && (status.isEmpty() || status == QStringLiteral("completed"))) {
        finishCompleted();
        return;
    }
    QString text = reason;
    if (text.isEmpty()) {
        text = status.isEmpty() ? QStringLiteral("外部输入工具异常退出（%1）").arg(exitCode)
                                : status;
    }
    abortSession(QStringLiteral("外部输入中止：%1").arg(text));
}

void DiaryService::onEmulatorError(QProcess::ProcessError error)
{
    if (m_phase != Phase::Typing) {
        return;
    }
    if (error == QProcess::Crashed || error == QProcess::FailedToStart) {
        abortSession(QStringLiteral("外部输入工具错误（%1）").arg(static_cast<int>(error)));
    }
}

void DiaryService::finishCompleted()
{
    const QString path = m_diaryPath;
    const QString expected = m_expectedText;

    // Ctrl+S 由 KIE 的 save 操作发出；给记事本一点时间刷盘，再核对文件内容。
    QString savedText;
    QElapsedTimer flushTimer;
    flushTimer.start();
    while (flushTimer.elapsed() < 1500) {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly)) {
            QString text = QString::fromUtf8(file.readAll());
            file.close();
            text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
            text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
            if (text == expected) {
                savedText = text;
                break;
            }
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
        QThread::msleep(30);
    }

    bool contentOk = (savedText == expected);
    if (!contentOk) {
        // KIE 的保存未生效（例如目标程序未响应 Ctrl+S）：宿主兜底原子写入最终正文。
        QSaveFile save(path);
        if (save.open(QIODevice::WriteOnly)) {
            const QByteArray utf8 = expected.toUtf8();
            if (save.write(utf8) == utf8.size() && save.commit()) {
                contentOk = true;
            }
        }
        if (!contentOk) {
            QFile direct(path);
            if (direct.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                const QByteArray utf8 = expected.toUtf8();
                contentOk = (direct.write(utf8) == utf8.size());
            }
        }
        if (!contentOk) {
            m_lastError = QStringLiteral("最终日记落盘失败");
            qWarning() << "[DiaryService]" << m_lastError << path;
        }
    }

    // 关闭记事本（已通过 Ctrl+S 去掉修改标记时 WM_CLOSE 会直接关闭）。
    if (m_notepadHwnd != 0 && platform::isWindow(m_notepadHwnd)) {
        platform::closeWindowGracefully(m_notepadHwnd);
        QElapsedTimer closeTimer;
        closeTimer.start();
        while (platform::isWindow(m_notepadHwnd) && closeTimer.elapsed() < 1500) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
            QThread::msleep(30);
        }
        if (platform::isWindow(m_notepadHwnd)) {
            qWarning() << "[DiaryService] 记事本未能在超时内关闭（可能停在保存确认）";
        }
    }

    QFile::remove(m_planPath);
    QFile::remove(m_resultPath);
    if (m_emulator != nullptr) {
        m_emulator->disconnect(this);
        m_emulator->deleteLater();
        m_emulator = nullptr;
    }
    m_lastDiaryPath = path;
    resetSession();
    qInfo() << "[DiaryService] 日记完成并落盘:" << path;
    emit diaryCompleted(path);
}

void DiaryService::abortSession(const QString &reason, bool removeFile)
{
    if (m_phase == Phase::Idle && m_emulator == nullptr) {
        return;
    }
    const Phase previous = m_phase;
    const QString path = m_diaryPath;
    const QString planPath = m_planPath;
    const QString resultPath = m_resultPath;
    m_phase = Phase::Idle; // 先置空闲，避免清理期间的信号/定时器重入

    if (m_tickTimer != nullptr) {
        // 保持 tick 定时器状态由 enabled 决定；这里只停止本轮相关定时器
    }
    if (m_windowTimer != nullptr) {
        m_windowTimer->stop();
    }
    if (m_activeTimer != nullptr) {
        m_activeTimer->stop();
    }
    if (m_emulator != nullptr) {
        m_emulator->disconnect(this);
        if (m_emulator->state() != QProcess::NotRunning) {
            m_emulator->terminate();
            if (!m_emulator->waitForFinished(300)) {
                m_emulator->kill();
                m_emulator->waitForFinished(500);
            }
        }
        m_emulator->deleteLater();
        m_emulator = nullptr;
    }
    if (previous == Phase::StartingNotepad && m_notepadHwnd == 0 && !path.isEmpty()) {
        // 记事本可能已经打开但标题尚未匹配：尝试找到并关闭，避免留下空窗口
        const std::uintptr_t hwnd = platform::findWindowByProcessAndTitle(
            QStringLiteral("notepad.exe"), QFileInfo(path).fileName());
        if (hwnd != 0) {
            platform::closeWindowGracefully(hwnd);
        }
    }
    QFile::remove(planPath);
    QFile::remove(resultPath);
    const bool shouldRemoveFile = removeFile || previous == Phase::StartingNotepad;
    resetSession();
    if (shouldRemoveFile && !path.isEmpty()) {
        QFile::remove(path);
    }
    m_lastError = reason;
    qWarning() << "[DiaryService] 日记事件中止:" << reason;
    emit diaryAborted(reason);
}

void DiaryService::resetSession()
{
    if (m_windowTimer != nullptr) {
        m_windowTimer->stop();
    }
    if (m_activeTimer != nullptr) {
        m_activeTimer->stop();
    }
    m_phase = Phase::Idle;
    m_entry = core::DiaryEntry{};
    m_diaryPath.clear();
    m_expectedText.clear();
    m_planPath.clear();
    m_resultPath.clear();
    m_notepadHwnd = 0;
    m_emulatorProgram.clear();
    m_emulatorArgs.clear();
    m_emulator = nullptr;
    m_windowDeadlineMs = 0;
    m_typingDeadlineMs = 0;
}

QString DiaryService::todayKey() const
{
    return QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
}

QString DiaryService::metaValue(const QString &key) const
{
    if (key == QString::fromLatin1(kMetaLastDay)) {
        if (m_db != nullptr && m_db->isOpen()) {
            const QString value = m_db->meta(key);
            if (!value.isEmpty()) {
                return value;
            }
        }
        return m_memoryLastDay;
    }
    return {};
}

void DiaryService::setMetaValue(const QString &key, const QString &value)
{
    if (key == QString::fromLatin1(kMetaLastDay)) {
        m_memoryLastDay = value;
    }
    if (m_db != nullptr && m_db->isOpen()) {
        m_db->setMeta(key, value);
    }
}

QString DiaryService::lastTriggerDay() const
{
    return metaValue(QString::fromLatin1(kMetaLastDay));
}

QString DiaryService::buildPlanJson(const QString &titleContains) const
{
    QJsonArray ops;
    auto appendOp = [&ops](const QJsonObject &object) { ops.append(object); };
    for (const core::DiaryOp &op : m_entry.ops) {
        QJsonObject object;
        switch (op.kind) {
        case core::DiaryOpKind::Text:
            object.insert(QStringLiteral("op"), QStringLiteral("text"));
            object.insert(QStringLiteral("text"), QString::fromStdString(op.text));
            break;
        case core::DiaryOpKind::Pause:
            object.insert(QStringLiteral("op"), QStringLiteral("pause"));
            object.insert(QStringLiteral("ms"), op.value);
            break;
        case core::DiaryOpKind::Backspace:
            object.insert(QStringLiteral("op"), QStringLiteral("backspace"));
            object.insert(QStringLiteral("count"), op.value);
            break;
        case core::DiaryOpKind::Enter:
            object.insert(QStringLiteral("op"), QStringLiteral("enter"));
            break;
        case core::DiaryOpKind::Save:
            object.insert(QStringLiteral("op"), QStringLiteral("save"));
            break;
        }
        appendOp(object);
    }
    if (!ops.isEmpty()
        && ops.last().toObject().value(QStringLiteral("op")).toString()
               != QStringLiteral("save")) {
        appendOp(QJsonObject{ { QStringLiteral("op"), QStringLiteral("save") } });
    }
    if (ops.isEmpty()) {
        appendOp(QJsonObject{ { QStringLiteral("op"), QStringLiteral("save") } });
    }

    QJsonObject pacing;
    pacing.insert(QStringLiteral("char_delay_ms"), 150.0);
    pacing.insert(QStringLiteral("char_delay_jitter_pct"), 35.0);
    pacing.insert(QStringLiteral("punctuation_pause_ms"), 220.0);
    pacing.insert(QStringLiteral("space_pause_ms"), 30.0);
    pacing.insert(QStringLiteral("newline_pause_ms"), 220.0);

    QJsonObject target;
    target.insert(QStringLiteral("process"), QStringLiteral("notepad.exe"));
    target.insert(QStringLiteral("title_contains"), titleContains);

    QJsonObject plan;
    plan.insert(QStringLiteral("version"), 1);
    plan.insert(QStringLiteral("target"), target);
    plan.insert(QStringLiteral("target_wait_ms"), 5000);
    plan.insert(QStringLiteral("pacing"), pacing);
    plan.insert(QStringLiteral("ops"), ops);
    return QString::fromUtf8(QJsonDocument(plan).toJson(QJsonDocument::Compact));
}

QStringList DiaryService::emulatorCandidates() const
{
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList out;
    if (!m_dataDir.isEmpty()) {
        out << QDir(m_dataDir).filePath(QStringLiteral("tools/KeyboardInputEmulator/KeyboardInputEmulator.exe"))
            << QDir(m_dataDir).filePath(QStringLiteral("tools/KeyboardInputEmulator.exe"));
    }
    out << QDir(appDir).filePath(QStringLiteral("tools/KeyboardInputEmulator/KeyboardInputEmulator.exe"))
        << QDir(appDir).filePath(QStringLiteral("tools/KeyboardInputEmulator.exe"));
    return out;
}

QString DiaryService::resolvedEmulatorPath() const
{
    const QString configured = m_emulatorPath.trimmed();
    if (!configured.isEmpty()) {
        const QFileInfo info(configured);
        return (info.exists() && info.isFile()) ? info.absoluteFilePath() : QString();
    }
    const QStringList candidates = emulatorCandidates();
    for (const QString &candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.exists() && info.isFile()) {
            return info.absoluteFilePath();
        }
    }
    return {};
}

} // namespace whalepet::viewmodel
