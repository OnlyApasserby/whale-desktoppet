#include <QtTest>

#include "core/Chess.h"
#include "core/IRandom.h"
#include "core/PetStateMachine.h"
#include "core/PetTypes.h"
#include "core/ReminderCoordinator.h"
#include "minigame/MiniGameHints.h"
#include "minigame/chess/ChessView.h"
#include "minigame/minesweeper/MinesweeperView.h"
#include "view/PoseView.h"
#include "view/SettingsDialog.h"
#include "view/SpeechBubble.h"

#include <QKeyEvent>
#include <QLabel>
#include <QSignalSpy>
#include <QTabWidget>

// EX9：界面与交互优化（B1 / B2 / B4）的纯逻辑与表现层守卫。
//
// 覆盖点：
//   * 悬停微反应：抬起量随时间增长、离开后回落；
//   * 双击：状态机产出专属姿态与台词场景（wink / click.double），不依赖 UI；
//   * 气泡点击：跳过打字 → 立即整句；非法设置值被忽略；
//   * 提醒仲裁：高优先级占用时低优先级让位、占用到期自动释放、同类最小间隔、
//     低价值打扰（闪现）不排队、排队项超时作废。

namespace {

qint64 at(int seconds)
{
    return 1000000 + static_cast<qint64>(seconds) * 1000;
}

} // namespace

class InteractionTest : public QObject {
    Q_OBJECT
private slots:
    void hoverLiftsAndFallsBack();
    void doubleClickProducesDedicatedPoseAndLine();
    void bubbleSkipToEndCompletesText();
    void bubbleRejectsOutOfRangeSettings();
    void coordinatorBlocksLowerPriorityWhileRecycleBinHolds();
    void coordinatorExpiresHoldAutomatically();
    void coordinatorKeepsLowValueReminderOutOfQueue();
    void coordinatorDropsExpiredPending();
    void chessBoardKeyboardMovesPawn();
    void chessBoardKeyboardIgnoresInputWhenNotInteractive();
    void settingsTabsFollowInformationArchitecture();
    void miniGameHintsAreUnifiedAndNonEmpty();
    void miniGameRewardLabelIsSharedByBaseClass();
};

void InteractionTest::hoverLiftsAndFallsBack()
{
    whalepet::PoseView view;
    QCOMPARE(view.hoverScaleFactor(), 1.0); // 未悬停

    view.setHovered(true);
    QVERIFY(view.hovered());
    QTest::qWait(220); // 超过 kHoverRampMs(160)
    const qreal lifted = view.hoverScaleFactor();
    QVERIFY2(lifted > 1.005,
             qPrintable(QStringLiteral("悬停未抬起: %1").arg(lifted, 0, 'f', 4)));

    view.setHovered(false);
    QVERIFY(!view.hovered());
    QTest::qWait(220);
    const qreal back = view.hoverScaleFactor();
    QVERIFY2(back < 1.001,
             qPrintable(QStringLiteral("悬停未回落: %1").arg(back, 0, 'f', 4)));
}

void InteractionTest::doubleClickProducesDedicatedPoseAndLine()
{
    whalepet::core::SystemRandom rng;
    whalepet::core::PetStateMachine sm(&rng);

    const whalepet::core::PoseResult result = sm.handle(
        whalepet::core::Event::simple(whalepet::core::EventType::DoubleClick, at(0)));
    QCOMPARE(QString::fromStdString(result.pose), QStringLiteral("wink"));
    QCOMPARE(QString::fromStdString(result.lineKey), QStringLiteral("click.double"));
}

void InteractionTest::bubbleSkipToEndCompletesText()
{
    whalepet::SpeechBubble bubble;
    bubble.startStream(QStringLiteral("主人今天也要开开心心的呀"), 0);
    QVERIFY(bubble.streaming());
    QVERIFY(!bubble.streamFinished());

    bubble.skipToEnd();
    QVERIFY(!bubble.streaming());
    QVERIFY(bubble.streamFinished());
    QCOMPARE(bubble.displayedText(), QStringLiteral("主人今天也要开开心心的呀"));

    // 完成后再点击 = 关闭（mouseReleaseEvent 私有路径，测试直接验证 hideLine 的复位语义）
    bubble.hideLine();
    QVERIFY(bubble.displayedText().isEmpty());
}

void InteractionTest::bubbleRejectsOutOfRangeSettings()
{
    whalepet::SpeechBubble bubble;
    const int defaultStream = bubble.streamIntervalMs();
    const int defaultTtl = bubble.defaultTtlMs();

    bubble.setStreamIntervalMs(0);    // 下界外（会变成忙循环）
    bubble.setStreamIntervalMs(9999); // 上界外
    QCOMPARE(bubble.streamIntervalMs(), defaultStream);

    bubble.setDefaultTtlMs(10);      // 太短
    bubble.setDefaultTtlMs(600000);  // 太长
    QCOMPARE(bubble.defaultTtlMs(), defaultTtl);

    bubble.setStreamIntervalMs(60);
    QCOMPARE(bubble.streamIntervalMs(), 60);
    bubble.setDefaultTtlMs(2500);
    QCOMPARE(bubble.defaultTtlMs(), 2500);
}

void InteractionTest::coordinatorBlocksLowerPriorityWhileRecycleBinHolds()
{
    whalepet::core::ReminderCoordinator coordinator;
    QVERIFY(coordinator.request(whalepet::core::ReminderKind::RecycleBin, at(0)));
    QCOMPARE(coordinator.inFlight(at(0)), whalepet::core::ReminderKind::RecycleBin);

    // 6s 占用窗口内：闪现与提问让位
    QVERIFY(!coordinator.request(whalepet::core::ReminderKind::Flicker, at(1)));
    QVERIFY(!coordinator.request(whalepet::core::ReminderKind::DialogueAsk, at(1)));
    // 占用期结束后放行
    QVERIFY(coordinator.request(whalepet::core::ReminderKind::Flicker, at(7)));
}

void InteractionTest::coordinatorExpiresHoldAutomatically()
{
    whalepet::core::ReminderCoordinator coordinator;
    QVERIFY(coordinator.request(whalepet::core::ReminderKind::RecycleBin, at(0)));
    QCOMPARE(coordinator.inFlight(at(5)), whalepet::core::ReminderKind::RecycleBin);
    QCOMPARE(coordinator.inFlight(at(7)), whalepet::core::ReminderKind::None);

    // 同类最小间隔（10min）：刚过占用窗口仍不放行新一轮回收站提醒
    QVERIFY(!coordinator.request(whalepet::core::ReminderKind::RecycleBin, at(60)));
    QVERIFY(coordinator.request(whalepet::core::ReminderKind::RecycleBin, at(11 * 60)));
}

void InteractionTest::coordinatorKeepsLowValueReminderOutOfQueue()
{
    whalepet::core::ReminderCoordinator coordinator;
    QVERIFY(coordinator.request(whalepet::core::ReminderKind::RecycleBin, at(0)));
    QVERIFY(!coordinator.request(whalepet::core::ReminderKind::Flicker, at(1)));
    // 闪现 validForMs == 0：不排队（被挡下即放弃）
    QVERIFY(!coordinator.pending(whalepet::core::ReminderKind::Flicker, at(1)));
    QVERIFY(!coordinator.pending(whalepet::core::ReminderKind::Flicker, at(2)));
}

void InteractionTest::coordinatorDropsExpiredPending()
{
    whalepet::core::ReminderCoordinator coordinator;
    QVERIFY(coordinator.request(whalepet::core::ReminderKind::RecycleBin, at(0)));
    QVERIFY(!coordinator.request(whalepet::core::ReminderKind::DialogueAsk, at(1)));
    QVERIFY(coordinator.pending(whalepet::core::ReminderKind::DialogueAsk, at(60)));

    // 提问的 pending 有效期 30min：超过后视为作废
    QVERIFY(!coordinator.pending(whalepet::core::ReminderKind::DialogueAsk, at(31 * 60)));
    QVERIFY(coordinator.request(whalepet::core::ReminderKind::DialogueAsk, at(31 * 60)));
}

void InteractionTest::chessBoardKeyboardMovesPawn()
{
    whalepet::core::ChessGame game;
    whalepet::ChessBoardWidget board;
    board.setGame(&game);
    board.setInteractive(true);

    QSignalSpy spy(&board, &whalepet::ChessBoardWidget::moveRequested);

    // 光标初始在 e2（索引 12）：Enter 选中 → Up×2 到 e4（索引 28）→ Enter 落子
    QTest::keyClick(&board, Qt::Key_Return);
    QTest::keyClick(&board, Qt::Key_Up);
    QTest::keyClick(&board, Qt::Key_Up);
    QTest::keyClick(&board, Qt::Key_Return);

    QCOMPARE(spy.count(), 1);
    const QList<QVariant> args = spy.takeFirst();
    QCOMPARE(args.at(0).toInt(), 12);
    QCOMPARE(args.at(1).toInt(), 28);
}

void InteractionTest::chessBoardKeyboardIgnoresInputWhenNotInteractive()
{
    whalepet::core::ChessGame game;
    whalepet::ChessBoardWidget board;
    board.setGame(&game);
    board.setInteractive(false); // 引擎回合 / 对局结束

    QSignalSpy spy(&board, &whalepet::ChessBoardWidget::moveRequested);
    QTest::keyClick(&board, Qt::Key_Return);
    QTest::keyClick(&board, Qt::Key_Up);
    QTest::keyClick(&board, Qt::Key_Return);

    QCOMPARE(spy.count(), 0);
}

void InteractionTest::settingsTabsFollowInformationArchitecture()
{
    // EX9（B7）：原「陪伴表现」页过载 → 拆成「外观与互动」「内容与服务」两页。
    // 全空依赖构造即可验证信息架构（各页控件在无 DB 时保持默认值）。
    whalepet::SettingsDialog dialog(nullptr, nullptr, nullptr, nullptr, nullptr);
    auto *tabs = dialog.findChild<QTabWidget *>();
    QVERIFY2(tabs != nullptr, "设置面板未找到 QTabWidget");

    const QStringList expected = {
        QStringLiteral("外观与互动"), QStringLiteral("内容与服务"), QStringLiteral("语料库"),
        QStringLiteral("智能感知"),   QStringLiteral("日常"),       QStringLiteral("成就墙"),
        QStringLiteral("成长日记"),   QStringLiteral("小游戏"),     QStringLiteral("外部插件"),
        QStringLiteral("数据与重置"),
    };
    QCOMPARE(tabs->count(), expected.size());
    for (int i = 0; i < expected.size(); ++i) {
        QCOMPARE(tabs->tabText(i), expected.at(i));
    }
    QCOMPARE(tabs->currentIndex(), 0);
}

void InteractionTest::miniGameHintsAreUnifiedAndNonEmpty()
{
    const QStringList ids = {QStringLiteral("minesweeper"), QStringLiteral("kitten"),
                             QStringLiteral("chess"), QStringLiteral("tokencatch")};
    QStringList hints;
    for (const QString &id : ids) {
        const QString hint = whalepet::miniGameControlsHint(id);
        QVERIFY2(!hint.isEmpty(), qPrintable(QStringLiteral("%1 缺少操作提示").arg(id)));
        QVERIFY2(!hints.contains(hint),
                 qPrintable(QStringLiteral("%1 的操作提示与其它游戏重复").arg(id)));
        hints.append(hint);
    }
    // 象棋提示必须覆盖 EX9 新增的键盘路径
    QVERIFY(whalepet::miniGameControlsHint(QStringLiteral("chess"))
                .contains(QStringLiteral("方向键")));
    // 未知 id 有兜底文案（不返回空串）
    QVERIFY(!whalepet::miniGameControlsHint(QStringLiteral("unknown")).isEmpty());
}

void InteractionTest::miniGameRewardLabelIsSharedByBaseClass()
{
    // EX9（B8）：四款视图不再各写一份 m_rewardLabel，统一由 MiniGameView 提供。
    whalepet::MiniGameContext ctx; // 空依赖：仅验证 UI 控件与文案回填
    whalepet::MinesweeperView view(ctx);

    auto *label = view.findChild<QLabel *>(QStringLiteral("MiniGameReward"));
    QVERIFY2(label != nullptr, "未找到统一结算标签 MiniGameReward");

    const QString text = QStringLiteral("本局奖励：好感 +5 · 今日计入 1/3 局");
    view.setRewardText(text);
    QCOMPARE(label->text(), text);
    QVERIFY(label->wordWrap());
}

QTEST_MAIN(InteractionTest)
#include "test_interaction.moc"
