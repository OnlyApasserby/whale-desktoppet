#include <QtTest>

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "core/GameNoticeRules.h"
#include "core/GameSnapshot.h"
#include "core/MiniGameCompanion.h"
#include "core/PoseCatalog.h" // poseExists（语气白名单必须落在既有立绘上）
#include "core/PetStateMachine.h"
#include "view/SpeechBubble.h"
#include "viewmodel/CompositeCompanionSource.h"
#include "viewmodel/ExternalGameCompanionSource.h"
#include "viewmodel/GameCompanionService.h"
#include "viewmodel/IGameCompanionSource.h"
#include "viewmodel/PosePresenter.h"

#include <memory>
#include <string>
#include <vector>

// EX15 受限外部游戏陪玩：
//   * 文件快照协议 v1（docs/EXTERNAL-BRIDGE.md）：解析 / 新鲜度 / 数值夹取 / 通知上限；
//   * 节拍缓存（轮询秒数生效）；
//   * 通知去重（sessionId + seq）/ 限流 / 过期 / 开关；
//   * 外部文本直出（PoseResult::lineText）与「持续态只切立绘」（ownText）。
//
// 全部用临时文件 + 注入时钟驱动：**不依赖 Node、不依赖 Vstock、不联网**。

using whalepet::core::GameNotice;
using whalepet::core::GameSnapshot;
using whalepet::core::PetStateMachine;
using whalepet::viewmodel::CompositeCompanionSource;
using whalepet::viewmodel::ExternalGameCompanionSource;
using whalepet::viewmodel::GameCompanionService;
using whalepet::viewmodel::IGameCompanionSource;

namespace {

constexpr qint64 kNow = 1'791'380'000'000LL;

const char *readFixture()
{
#ifdef WHALEPET_BRIDGE_FIXTURE
    return WHALEPET_BRIDGE_FIXTURE;
#else
    return nullptr;
#endif
}

QString writeText(const QTemporaryDir &dir, const QString &name, const QByteArray &content)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return {};
    }
    file.write(content);
    file.close();
    return path;
}

QByteArray frameWith(const QJsonObject &state, const QJsonArray &notices, qint64 ts,
                     const QString &source = QStringLiteral("vstock"), int schema = 1)
{
    QJsonObject root;
    root.insert(QStringLiteral("schema"), schema);
    root.insert(QStringLiteral("source"), source);
    root.insert(QStringLiteral("ts"), static_cast<double>(ts));
    root.insert(QStringLiteral("state"), state);
    root.insert(QStringLiteral("notices"), notices);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QJsonObject baseState()
{
    QJsonObject state;
    state.insert(QStringLiteral("sessionId"), QStringLiteral("session-A"));
    state.insert(QStringLiteral("running"), true);
    state.insert(QStringLiteral("finished"), false);
    state.insert(QStringLiteral("won"), false);
    state.insert(QStringLiteral("ownText"), true);
    state.insert(QStringLiteral("level"), 2);
    state.insert(QStringLiteral("progressDone"), 12);
    state.insert(QStringLiteral("progressTotal"), 30);
    state.insert(QStringLiteral("score"), 1032);
    state.insert(QStringLiteral("danger"), false);
    return state;
}

QJsonObject notice(int seq, const QString &text, qint64 at, qint64 ttl,
                   const QString &tone = QStringLiteral("tease"))
{
    QJsonObject object;
    object.insert(QStringLiteral("seq"), seq);
    object.insert(QStringLiteral("tone"), tone);
    object.insert(QStringLiteral("text"), text);
    object.insert(QStringLiteral("at"), static_cast<double>(at));
    object.insert(QStringLiteral("ttlMs"), static_cast<double>(ttl));
    return object;
}

std::size_t utf8CodePoints(const std::string &text)
{
    std::size_t count = 0;
    for (const unsigned char c : text) {
        if ((c & 0xC0U) != 0x80U) {
            ++count;
        }
    }
    return count;
}

// 可控数据源：按顺序返回预设快照。
class FakeSource : public IGameCompanionSource {
public:
    std::vector<GameSnapshot> snapshots;
    std::size_t index = 0;

    bool attach(QString *) override { return true; }
    void detach() override {}
    bool attached() const override { return true; }
    bool read(whalepet::core::GameSample *, QString *) override { return false; }
    bool readSnapshot(GameSnapshot *out, QString *) override
    {
        if (out == nullptr || index >= snapshots.size()) {
            return false;
        }
        *out = snapshots[index];
        return true;
    }
};

GameSnapshot snapshotWithNotices(const std::string &sessionId, int seq, qint64 at,
                                 bool available = true)
{
    GameSnapshot snapshot;
    snapshot.available = available;
    snapshot.gameId = "vstock";
    snapshot.sessionId = sessionId;
    snapshot.running = true;
    snapshot.ownText = true;
    GameNotice item;
    item.seq = seq;
    item.tone = "tease";
    item.text = "测试通知";
    item.atMs = at;
    item.ttlMs = 120000;
    snapshot.notices.push_back(item);
    return snapshot;
}

} // namespace

class ExternalCompanionTest : public QObject {
    Q_OBJECT

private slots:
    // ---- 语气与文本规则 ----
    void toneWhitelistUsesExistingPoses();
    void sanitizeCollapsesAndTruncates();
    void ttlIsClamped();

    // ---- 协议解析 ----
    void parsesFixtureFrame();
    void rejectsStaleAndFuture();
    void rejectsBadSchemaOrSource();
    void unreachableFrameIsUnavailable();
    void toleratesBom();
    void rejectsOversizedFile();
    void clampsNumbers();
    void filtersBadAndExpiredNotices();
    void pollIntervalCachesUntilElapsed();
    void missingFileRecovers();

    // ---- 通知去重 / 限流 / 开关 ----
    void serviceDeduplicatesAndResetsOnSessionChange();
    void serviceRateLimitsAndHonorsDisabled();

    // ---- 表现通道 ----
    void ownTextSuppressesMilestoneScene();
    void speakTextCarriesLineText();
    void presenterUsesLineTextDirectly();
    void compositePrefersFirstProvider();
};

void ExternalCompanionTest::toneWhitelistUsesExistingPoses()
{
    const char *tones[] = {"normal", "tease", "mock", "danger", "broke", "console", "cry",
                           "celebrate"};
    for (const char *tone : tones) {
        const char *pose = whalepet::core::gameNoticePose(tone);
        QVERIFY2(pose != nullptr, tone);
        QVERIFY2(whalepet::core::poseExists(pose), pose);
    }
    // 未知 tone 回落 normal，且不允许直传立绘名。
    QCOMPARE(QString::fromLatin1(whalepet::core::gameNoticePose("meme-kyun")),
             QStringLiteral("game-happy"));
    QCOMPARE(QString::fromLatin1(whalepet::core::gameNoticePose("")),
             QStringLiteral("game-happy"));
}

void ExternalCompanionTest::sanitizeCollapsesAndTruncates()
{
    QCOMPARE(QString::fromStdString(whalepet::core::sanitizeGameNoticeText("  多  空\n格\t ")),
             QStringLiteral("多 空 格"));
    // 注意：C++ 的 \x 转义是贪婪的，拆成多个字面量避免 "\x02b" 被解析成 '+'
    QCOMPARE(QString::fromStdString(whalepet::core::sanitizeGameNoticeText("a\x01" "\x02" "b")),
             QStringLiteral("a b"));

    const std::string longText = QString(150, QChar(0x54C8)).toUtf8().toStdString();
    const std::string sanitized = whalepet::core::sanitizeGameNoticeText(longText);
    QCOMPARE(utf8CodePoints(sanitized), whalepet::core::kGameNoticeMaxTextChars);
    QVERIFY(QString::fromStdString(sanitized).endsWith(QChar(0x2026)));
}

void ExternalCompanionTest::ttlIsClamped()
{
    using namespace whalepet::core;
    QCOMPARE(clampGameNoticeTtl(0), kGameNoticeDefaultTtlMs);
    QCOMPARE(clampGameNoticeTtl(1), kGameNoticeMinTtlMs);
    QCOMPARE(clampGameNoticeTtl(9'999'999), kGameNoticeMaxTtlMs);
    QCOMPARE(clampGameNoticeTtl(60'000), 60'000LL);
}

void ExternalCompanionTest::parsesFixtureFrame()
{
    const char *fixturePath = readFixture();
    QVERIFY2(fixturePath != nullptr, "未定义 WHALEPET_BRIDGE_FIXTURE");
    QFile fixture(QString::fromUtf8(fixturePath));
    QVERIFY2(fixture.open(QIODevice::ReadOnly), qPrintable(fixture.fileName()));
    QJsonObject root = QJsonDocument::fromJson(fixture.readAll()).object();
    fixture.close();
    QCOMPARE(root.value(QStringLiteral("schema")).toInt(), 1);
    // 夹具的 ts 是固定值：换上「现在」再走真实解析路径。
    root.insert(QStringLiteral("ts"), static_cast<double>(kNow));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path =
        writeText(dir, QStringLiteral("fixture.json"),
                  QJsonDocument(root).toJson(QJsonDocument::Compact));
    QVERIFY(!path.isEmpty());

    ExternalGameCompanionSource source(path, 30, [] { return kNow; });
    QString error;
    QVERIFY(source.attach(&error));
    GameSnapshot snapshot;
    QVERIFY(source.readSnapshot(&snapshot, &error));
    QVERIFY(snapshot.available);
    QCOMPARE(QString::fromStdString(snapshot.sessionId), QStringLiteral("fixture-session-0001"));
    QVERIFY(snapshot.running);
    QVERIFY(snapshot.ownText);
    QCOMPARE(snapshot.level, 2);
    QCOMPARE(snapshot.progressDone, 12);
    QCOMPARE(snapshot.progressTotal, 30);
    QCOMPARE(static_cast<int>(snapshot.notices.size()), 2);
    QCOMPARE(snapshot.notices.front().seq, 41);
    QVERIFY(snapshot.notices.front().text.find("手续费") != std::string::npos);
}

void ExternalCompanionTest::rejectsStaleAndFuture()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const qint64 staleTs = kNow - 61'000; // 30s 轮询 → 判死窗口 60s
    const QString stalePath =
        writeText(dir, QStringLiteral("stale.json"),
                  frameWith(baseState(), QJsonArray{}, staleTs));
    ExternalGameCompanionSource stale(stalePath, 30, [] { return kNow; });
    QVERIFY(stale.attach(nullptr));
    GameSnapshot snapshot;
    QVERIFY(stale.readSnapshot(&snapshot, nullptr));
    QVERIFY(!snapshot.available);
    QVERIFY(stale.lastError().contains(QStringLiteral("陈旧")));

    const qint64 futureTs = kNow + 6'000;
    const QString futurePath =
        writeText(dir, QStringLiteral("future.json"),
                  frameWith(baseState(), QJsonArray{}, futureTs));
    ExternalGameCompanionSource future(futurePath, 30, [] { return kNow; });
    QVERIFY(future.attach(nullptr));
    GameSnapshot futureSnapshot;
    QVERIFY(future.readSnapshot(&futureSnapshot, nullptr));
    QVERIFY(!futureSnapshot.available);
    QVERIFY(future.lastError().contains(QStringLiteral("超前")));
}

void ExternalCompanionTest::rejectsBadSchemaOrSource()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString badSchemaPath =
        writeText(dir, QStringLiteral("schema.json"),
                  frameWith(baseState(), QJsonArray{}, kNow, QStringLiteral("vstock"), 2));
    ExternalGameCompanionSource badSchema(badSchemaPath, 30, [] { return kNow; });
    QVERIFY(badSchema.attach(nullptr));
    GameSnapshot schemaSnapshot;
    QVERIFY(badSchema.readSnapshot(&schemaSnapshot, nullptr));
    QVERIFY(!schemaSnapshot.available);

    const QString badSourcePath =
        writeText(dir, QStringLiteral("source.json"),
                  frameWith(baseState(), QJsonArray{}, kNow, QStringLiteral("other-game")));
    ExternalGameCompanionSource badSource(badSourcePath, 30, [] { return kNow; });
    QVERIFY(badSource.attach(nullptr));
    GameSnapshot sourceSnapshot;
    QVERIFY(badSource.readSnapshot(&sourceSnapshot, nullptr));
    QVERIFY(!sourceSnapshot.available);
}

void ExternalCompanionTest::unreachableFrameIsUnavailable()
{
    QJsonObject root;
    root.insert(QStringLiteral("schema"), 1);
    root.insert(QStringLiteral("source"), QStringLiteral("vstock"));
    root.insert(QStringLiteral("ts"), static_cast<double>(kNow));
    root.insert(QStringLiteral("reachable"), false);
    root.insert(QStringLiteral("state"), baseState());
    QJsonArray notices;
    notices.append(notice(1, QStringLiteral("不该显示"), kNow, 60000));
    root.insert(QStringLiteral("notices"), notices);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeText(dir, QStringLiteral("unreachable.json"),
                                   QJsonDocument(root).toJson(QJsonDocument::Compact));
    ExternalGameCompanionSource source(path, 30, [] { return kNow; });
    QVERIFY(source.attach(nullptr));
    GameSnapshot snapshot;
    QVERIFY(source.readSnapshot(&snapshot, nullptr));
    QVERIFY(!snapshot.available);           // 桥接说「连不上游戏」：立即退出陪玩态
    QVERIFY(snapshot.notices.empty());      // 旧通知不得补播
}

void ExternalCompanionTest::toleratesBom()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QByteArray withBom = QByteArray("\xEF\xBB\xBF");
    withBom += frameWith(baseState(), QJsonArray{}, kNow);
    const QString path = writeText(dir, QStringLiteral("bom.json"), withBom);
    ExternalGameCompanionSource source(path, 30, [] { return kNow; });
    QVERIFY(source.attach(nullptr));
    GameSnapshot snapshot;
    QVERIFY(source.readSnapshot(&snapshot, nullptr));
    QVERIFY(snapshot.available);
}

void ExternalCompanionTest::rejectsOversizedFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QByteArray huge(300 * 1024, 'x');
    const QString path = writeText(dir, QStringLiteral("huge.json"), huge);
    ExternalGameCompanionSource source(path, 30, [] { return kNow; });
    QVERIFY(source.attach(nullptr));
    GameSnapshot snapshot;
    QVERIFY(source.readSnapshot(&snapshot, nullptr));
    QVERIFY(!snapshot.available);
    QVERIFY(source.lastError().contains(QStringLiteral("上限")));
}

void ExternalCompanionTest::clampsNumbers()
{
    QJsonObject state = baseState();
    state.insert(QStringLiteral("level"), 1.0e30);
    state.insert(QStringLiteral("score"), -1.0e30);
    state.insert(QStringLiteral("progressDone"), 1.0e30);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeText(dir, QStringLiteral("numbers.json"),
                                   frameWith(state, QJsonArray{}, kNow));
    ExternalGameCompanionSource source(path, 30, [] { return kNow; });
    QVERIFY(source.attach(nullptr));
    GameSnapshot snapshot;
    QVERIFY(source.readSnapshot(&snapshot, nullptr));
    QVERIFY(snapshot.available);
    QCOMPARE(snapshot.level, 1000000000);
    QCOMPARE(snapshot.score, -1000000000);
    QCOMPARE(snapshot.progressDone, 1000000000);
}

void ExternalCompanionTest::filtersBadAndExpiredNotices()
{
    QJsonArray notices;
    notices.append(notice(-1, QStringLiteral("负序号"), kNow, 60000));       // 丢弃
    notices.append(notice(1, QStringLiteral("   "), kNow, 60000));          // 空文本丢弃
    notices.append(notice(2, QStringLiteral("过期"), kNow - 200000, 3000)); // 过期由服务丢弃
    notices.append(notice(3, QStringLiteral("有效\x01文本"), kNow, 60000, QStringLiteral("meme-kyun")));
    for (int seq = 10; seq < 20; ++seq) { // 10 条 → 只保留 seq 最大的 8 条
        notices.append(notice(seq, QStringLiteral("第%1条").arg(seq), kNow, 60000));
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeText(dir, QStringLiteral("notices.json"),
                                   frameWith(baseState(), notices, kNow));
    ExternalGameCompanionSource source(path, 30, [] { return kNow; });
    QVERIFY(source.attach(nullptr));
    GameSnapshot snapshot;
    QVERIFY(source.readSnapshot(&snapshot, nullptr));
    QVERIFY(snapshot.available);
    QCOMPARE(static_cast<int>(snapshot.notices.size()),
             whalepet::core::kGameNoticeMaxPerFile);
    QCOMPARE(snapshot.notices.front().seq, 12); // 最大的 8 条 = 12..19
    QCOMPARE(snapshot.notices.back().seq, 19);
    // 净化在解析层完成
    for (const GameNotice &item : snapshot.notices) {
        QVERIFY(item.text.find('\x01') == std::string::npos);
    }
}

void ExternalCompanionTest::pollIntervalCachesUntilElapsed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    qint64 now = kNow;
    const QString path = writeText(dir, QStringLiteral("cache.json"),
                                   frameWith(baseState(), QJsonArray{}, now));

    ExternalGameCompanionSource source(path, 30, [&now] { return now; });
    QVERIFY(source.attach(nullptr));
    GameSnapshot first;
    QVERIFY(source.readSnapshot(&first, nullptr));
    QCOMPARE(first.level, 2);

    QJsonObject changed = baseState();
    changed.insert(QStringLiteral("level"), 9);
    QVERIFY(!writeText(dir, QStringLiteral("cache.json"),
                       frameWith(changed, QJsonArray{}, now + 1000))
                 .isEmpty());
    GameSnapshot cached;
    QVERIFY(source.readSnapshot(&cached, nullptr));
    QCOMPARE(cached.level, 2); // 未到节拍：沿用缓存

    now += 31'000;
    QVERIFY(!writeText(dir, QStringLiteral("cache.json"),
                       frameWith(changed, QJsonArray{}, now))
                 .isEmpty());
    GameSnapshot refreshed;
    QVERIFY(source.readSnapshot(&refreshed, nullptr));
    QCOMPARE(refreshed.level, 9);
}

void ExternalCompanionTest::missingFileRecovers()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    qint64 now = kNow;
    const QString path = dir.filePath(QStringLiteral("later.json"));

    ExternalGameCompanionSource source(path, 5, [&now] { return now; });
    QVERIFY(source.attach(nullptr));
    GameSnapshot missing;
    QVERIFY(source.readSnapshot(&missing, nullptr));
    QVERIFY(!missing.available);
    QVERIFY(source.lastError().contains(QStringLiteral("不存在")));

    now += 6000;
    QVERIFY(!writeText(dir, QStringLiteral("later.json"),
                       frameWith(baseState(), QJsonArray{}, now))
                 .isEmpty());
    GameSnapshot recovered;
    QVERIFY(source.readSnapshot(&recovered, nullptr));
    QVERIFY(recovered.available);
}

void ExternalCompanionTest::serviceDeduplicatesAndResetsOnSessionChange()
{
    GameCompanionService service;
    int emitted = 0;
    connect(&service, &GameCompanionService::companionNotice, this,
            [&emitted](const GameNotice &, qint64) { ++emitted; });

    service.onSnapshot(snapshotWithNotices("session-A", 5, kNow), kNow);
    QCOMPARE(emitted, 1);
    service.onSnapshot(snapshotWithNotices("session-A", 5, kNow + 1), kNow + 1);
    QCOMPARE(emitted, 1); // 同一 (session, seq) 只出一次

    // 新局：相同 seq 必须重新可用
    service.onSnapshot(snapshotWithNotices("session-B", 5, kNow + 2), kNow + 2);
    QCOMPARE(emitted, 2);
}

void ExternalCompanionTest::serviceRateLimitsAndHonorsDisabled()
{
    GameCompanionService service;
    int emitted = 0;
    connect(&service, &GameCompanionService::companionNotice, this,
            [&emitted](const GameNotice &, qint64) { ++emitted; });

    service.onSnapshot(snapshotWithNotices("s", 1, kNow), kNow);
    QCOMPARE(emitted, 1);
    // 5s 后第二条：被 10s 间隔挡住（游标已推进，之后不会补播）
    service.onSnapshot(snapshotWithNotices("s", 2, kNow + 5000), kNow + 5000);
    QCOMPARE(emitted, 1);
    service.onSnapshot(snapshotWithNotices("s", 2, kNow + 5000), kNow + 5001);
    QCOMPARE(emitted, 1);
    // 10s 后第三条：放行
    service.onSnapshot(snapshotWithNotices("s", 3, kNow + 11000), kNow + 11000);
    QCOMPARE(emitted, 2);

    // 关闭展示：不再发信号，但游标继续推进
    service.setNoticesEnabled(false);
    service.onSnapshot(snapshotWithNotices("s", 4, kNow + 25000), kNow + 25000);
    QCOMPARE(emitted, 2);
    service.setNoticesEnabled(true);
    service.onSnapshot(snapshotWithNotices("s", 4, kNow + 25000), kNow + 25001);
    QCOMPARE(emitted, 2); // 不补播
    service.onSnapshot(snapshotWithNotices("s", 5, kNow + 40000), kNow + 40000);
    QCOMPARE(emitted, 3);
}

void ExternalCompanionTest::ownTextSuppressesMilestoneScene()
{
    whalepet::core::GameMilestoneSet milestones;
    milestones.levelUp = true;

    PetStateMachine ownTextMachine;
    const whalepet::core::PoseResult own = ownTextMachine.handle(
        whalepet::core::Event::gameStateChanged(1 /*Normal*/, 0, milestones, kNow, true));
    QCOMPARE(QString::fromStdString(own.pose), QStringLiteral("levelup"));
    QVERIFY(own.lineKey.empty());

    PetStateMachine localTextMachine;
    const whalepet::core::PoseResult local = localTextMachine.handle(
        whalepet::core::Event::gameStateChanged(1 /*Normal*/, 0, milestones, kNow, false));
    QCOMPARE(QString::fromStdString(local.pose), QStringLiteral("levelup"));
    QCOMPARE(QString::fromStdString(local.lineKey), QStringLiteral("game.levelup"));
}

void ExternalCompanionTest::speakTextCarriesLineText()
{
    PetStateMachine machine;
    const whalepet::core::PoseResult result =
        machine.speak("meme-smug", "__notice", 5000,
                      whalepet::core::Event::tick(kNow), false,
                      "主人，手续费已经先行一步。");
    QCOMPARE(QString::fromStdString(result.pose), QStringLiteral("meme-smug"));
    QCOMPARE(QString::fromStdString(result.lineKey), QStringLiteral("__notice"));
    QCOMPARE(QString::fromStdString(result.lineText),
             QStringLiteral("主人，手续费已经先行一步。"));
    QVERIFY(result.lineSerial > 0);
}

void ExternalCompanionTest::presenterUsesLineTextDirectly()
{
    whalepet::SpeechBubble bubble;
    whalepet::PosePresenter presenter(nullptr, &bubble);
    whalepet::core::LineTable lines;
    presenter.setLineTable(&lines);

    whalepet::core::PoseResult result;
    result.pose = "meme-smug";
    result.lineKey = "__notice";
    result.lineText = "外部直出文本";
    result.lineSerial = 1;
    presenter.present(result);

    bubble.skipToEnd();
    QCOMPARE(bubble.displayedText(), QStringLiteral("外部直出文本"));
}

void ExternalCompanionTest::compositePrefersFirstProvider()
{
    auto first = std::make_unique<FakeSource>();
    GameSnapshot unavailable;
    unavailable.available = false;
    first->snapshots.push_back(unavailable);

    auto second = std::make_unique<FakeSource>();
    GameSnapshot available;
    available.available = true;
    available.gameId = "vstock";
    available.sessionId = "s";
    second->snapshots.push_back(available);

    CompositeCompanionSource::Sources sources;
    sources.push_back(std::move(first));
    sources.push_back(std::move(second));
    CompositeCompanionSource composite(std::move(sources));
    QString error;
    QVERIFY(composite.attach(&error));
    GameSnapshot out;
    QVERIFY(composite.readSnapshot(&out, &error));
    QVERIFY(out.available);
    QCOMPARE(QString::fromStdString(out.gameId), QStringLiteral("vstock"));
}

QTEST_MAIN(ExternalCompanionTest)
#include "test_external_companion.moc"
