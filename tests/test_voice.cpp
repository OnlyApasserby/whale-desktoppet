#include <QtTest>

#include "viewmodel/AudioKey.h"
#include "viewmodel/AudioRules.h"
#include "viewmodel/VoicePackLoader.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

// EX14：语音播报的纯逻辑与包加载守卫（docs/VOICE.md §6.3）。
//
// 覆盖点：
//   * 语音键与 Python 生成器**逐字节一致**（夹具由 tools/voice_pack.py 生成）——
//     两侧不统一就是「1,288 条全部查不到」，所以这是本组最关键的一条；
//   * 点击去抖判定（< 阈值 → Defer；>= 阈值 / 非点击 / 阈值 0 → PlayNow）；
//   * 音量感知线性化曲线；
//   * 语音包容错：空目录 / 坏 JSON / 格式不符 / 版本不识别 / 文件缺失 / 正常包。
//
// **禁止**构造 view::AudioService（会初始化多媒体后端，在无声卡 / offscreen 环境失败）。

class VoiceTest : public QObject {
    Q_OBJECT
private slots:
    void voiceKeyMatchesGenerator();
    void clickSceneDetection();
    void perceptualVolumeCurve();
    void decideVoiceRules();
    void loaderRejectsUnconfiguredDir();
    void loaderRejectsBadJson();
    void loaderRejectsWrongFormatOrVersion();
    void loaderLoadsValidPack();
    void loaderReportsMissingFile();

private:
    static QString writePack(QTemporaryDir &dir, const QJsonObject &manifest, bool withAudio);
};

namespace {

// 由 tools/voice_pack.py 生成（含 emoji / 全角标点 / 中英混排 / 首尾空白）
const struct {
    const char *key;
    const char *text;
} kKeyVectors[] = {
    {"5be4da3064e4522a6cde53f5fe680f05607169ab",
     "鲸鱼娘呀！不过主人要是想给我起小名……也不是不行，就、就偷偷叫那种😳"},
    {"005320fedec8d3ff97d523d420238b801265fc0b",
     "叫我鲸鱼娘就好啦！名字是海里祖传的，发音要带一点气泡音才标准哦🐋"},
    {"9d83ffb51da99ff8b20ae6576ac5081bb4779694",
     "鲸鱼娘！要是主人记不住……那就多喊几遍，喊到我不好意思为止😌"},
    {"1a87e9462a61df27989b00a205251c806c7d7970",
     "都是！鲸鱼是本体的骄傲，女孩子是……专门当主人桌宠的那种设定哦🐋"},
    {"07070e8d8c523a5f7eb5a5b5818aea0e5bf897aa",
     "怎么，想确认我是不是合格的女孩子呀？哼哼，这个问题我要考虑一下再回答😤"},
    {"ab7049e3f3b5fe3bde8fd3b706d1ee1a3b461ee3",
     "是我们之间的默契刻度呀！Lv3 有新动作，Lv5 有称号，Lv7 有藏了好久的彩蛋🎁"},
    {"fd3266f8d09ec548b0729dcd94a1dcfe379c9c99",
     "Lv3 有新动作，Lv5 有称号，Lv7 有彩蛋。别问 Lv8 有什么，问就是先冲 Lv7😤"},
    {"4e38a233ae1dc5944af3d451a362c631d4010f94", "接Token好玩吗？"},
    {"715e6f13a7fa73453f5cd6e82c5b0a2bc2385a8f", "今天心情怎么样呀？"},
    {"dddd4839da01cd3bb29e5e7ca6d98b6402dc4a66", "还不错！看到主人来问我就更好了"},
    {"ea85e1054b9a42c93aa28a69809c0d34cffd7706", "有一点点累，不过陪你待一会儿就缓过来了"},
    {"30b6f68aeda152038fc8f885352aa813043dfd71", "好得想原地转三圈！主人要不要也开心一点"},
    {"9f3dad63238eacf12791d4da2fbc5323737d1caf", "  首尾有空白的测试文本  "},
    {"3bcf927bb6364b375ece6ff82306cd041b310f40", "中文与 English 混排 123"},
    {"1469b512d197b71a7df7202bedbb68068ff80b15", "全角标点：你好——世界！"},
};

} // namespace

void VoiceTest::voiceKeyMatchesGenerator()
{
    for (const auto &row : kKeyVectors) {
        const QString expected = QString::fromLatin1(row.key);
        const QString actual = whalepet::viewmodel::voiceKey(QString::fromUtf8(row.text));
        QVERIFY2(actual == expected,
                 qPrintable(QStringLiteral("键不一致：%1\n  期望 %2\n  实际 %3")
                                .arg(QString::fromUtf8(row.text), expected, actual)));
        QCOMPARE(actual.size(), 40);
    }
}

void VoiceTest::clickSceneDetection()
{
    using whalepet::viewmodel::isClickScene;
    QVERIFY(isClickScene(QStringLiteral("click.head")));
    QVERIFY(isClickScene(QStringLiteral("click.latenight.weak")));
    QVERIFY(!isClickScene(QStringLiteral("game.chain")));
    QVERIFY(!isClickScene(QStringLiteral("greet.morning")));
    QVERIFY(!isClickScene(QString()));
    QVERIFY(!isClickScene(QStringLiteral("click"))); // 无点号不算点击族
}

void VoiceTest::perceptualVolumeCurve()
{
    using whalepet::viewmodel::perceptualVolume;
    QCOMPARE(perceptualVolume(0), 0);
    QCOMPARE(perceptualVolume(50), 25);
    QCOMPARE(perceptualVolume(70), 49);
    QCOMPARE(perceptualVolume(100), 100);
    QCOMPARE(perceptualVolume(-10), 0);   // 越界夹取
    QCOMPARE(perceptualVolume(150), 100);
}

void VoiceTest::decideVoiceRules()
{
    using whalepet::viewmodel::decideVoice;
    using whalepet::viewmodel::VoiceDecision;

    // 非点击：永远立即播（不参与去抖）
    QCOMPARE(decideVoice(QStringLiteral("greet.morning"), 0, 500), VoiceDecision::PlayNow);
    QCOMPARE(decideVoice(QStringLiteral("game.chain"), 10, 500), VoiceDecision::PlayNow);
    // 点击：间隔小于阈值 → 挂起
    QCOMPARE(decideVoice(QStringLiteral("click.head"), 0, 500), VoiceDecision::Defer);
    QCOMPARE(decideVoice(QStringLiteral("click.tail"), 499, 500), VoiceDecision::Defer);
    // 点击：间隔达到阈值 → 立即播
    QCOMPARE(decideVoice(QStringLiteral("click.belly"), 500, 500), VoiceDecision::PlayNow);
    QCOMPARE(decideVoice(QStringLiteral("click.head"), 5000, 500), VoiceDecision::PlayNow);
    // 去抖关闭（阈值 <= 0）：每条都立即播
    QCOMPARE(decideVoice(QStringLiteral("click.head"), 1, 0), VoiceDecision::PlayNow);
    QCOMPARE(decideVoice(QStringLiteral("click.head"), -1, 0), VoiceDecision::PlayNow);
}

QString VoiceTest::writePack(QTemporaryDir &dir, const QJsonObject &manifest, bool withAudio)
{
    const QString root = dir.path();
    QDir().mkpath(root + QStringLiteral("/audio"));
    QFile mf(root + QStringLiteral("/manifest.json"));
    if (!mf.open(QIODevice::WriteOnly)) {
        return QString();
    }
    mf.write(QJsonDocument(manifest).toJson(QJsonDocument::Compact));
    mf.close();
    if (withAudio) {
        QFile af(root + QStringLiteral("/audio/a.mp3"));
        if (af.open(QIODevice::WriteOnly)) {
            af.write(QByteArray(2048, 'x'));
        }
    }
    return root;
}

void VoiceTest::loaderRejectsUnconfiguredDir()
{
    whalepet::viewmodel::VoicePackLoader loader;
    QVERIFY(!loader.load(QString()));
    QVERIFY(!loader.valid());
    QVERIFY(!loader.error().isEmpty());

    QTemporaryDir missing;
    QVERIFY(!loader.load(missing.path() + QStringLiteral("/nope")));
    QVERIFY(!loader.valid());

    whalepet::viewmodel::VoiceItem item;
    QVERIFY(!loader.lookup(QStringLiteral("x"), &item));
}

void VoiceTest::loaderRejectsBadJson()
{
    QTemporaryDir dir;
    QFile mf(dir.path() + QStringLiteral("/manifest.json"));
    QVERIFY(mf.open(QIODevice::WriteOnly));
    mf.write("{ not json ]");
    mf.close();

    whalepet::viewmodel::VoicePackLoader loader;
    QVERIFY(!loader.load(dir.path()));
    QVERIFY(!loader.valid());
    QVERIFY(loader.count() == 0);
}

void VoiceTest::loaderRejectsWrongFormatOrVersion()
{
    QTemporaryDir dir;
    QJsonObject manifest;
    manifest.insert(QStringLiteral("format"), QStringLiteral("something-else"));
    manifest.insert(QStringLiteral("version"), 1);
    QVERIFY(!writePack(dir, manifest, true).isEmpty());

    whalepet::viewmodel::VoicePackLoader loader;
    QVERIFY(!loader.load(dir.path()));
    QVERIFY(!loader.valid());

    QJsonObject wrongVer;
    wrongVer.insert(QStringLiteral("format"), QStringLiteral("whalepet-voice"));
    wrongVer.insert(QStringLiteral("version"), 99);
    QTemporaryDir dir2;
    QVERIFY(!writePack(dir2, wrongVer, true).isEmpty());
    QVERIFY(!loader.load(dir2.path()));
    QVERIFY(!loader.valid());
}

void VoiceTest::loaderLoadsValidPack()
{
    QTemporaryDir dir;
    const QString key = QStringLiteral("0123456789abcdef0123456789abcdef01234567");
    QJsonObject rec;
    rec.insert(QStringLiteral("file"), QStringLiteral("a.mp3"));
    rec.insert(QStringLiteral("dur"), 3.5);
    QJsonObject items;
    items.insert(key, rec);

    QJsonObject manifest;
    manifest.insert(QStringLiteral("format"), QStringLiteral("whalepet-voice"));
    manifest.insert(QStringLiteral("version"), 1);
    manifest.insert(QStringLiteral("voice"), QStringLiteral("test-voice"));
    manifest.insert(QStringLiteral("items"), items);
    QVERIFY(!writePack(dir, manifest, true).isEmpty());

    whalepet::viewmodel::VoicePackLoader loader;
    QVERIFY(loader.load(dir.path()));
    QVERIFY(loader.valid());
    QCOMPARE(loader.count(), 1);
    QCOMPARE(loader.voiceName(), QStringLiteral("test-voice"));

    whalepet::viewmodel::VoiceItem item;
    QVERIFY(loader.lookup(key, &item));
    QVERIFY(item.file.endsWith(QStringLiteral("a.mp3")));
    QCOMPARE(item.durSec, 3.5);
    QCOMPARE(loader.hits(), 1);

    QVERIFY(!loader.lookup(QStringLiteral("ffffffffffffffffffffffffffffffffffffffff"), &item));
    QCOMPARE(loader.misses(), 1);
}

void VoiceTest::loaderReportsMissingFile()
{
    QTemporaryDir dir;
    const QString key = QStringLiteral("0123456789abcdef0123456789abcdef01234567");
    QJsonObject rec;
    rec.insert(QStringLiteral("file"), QStringLiteral("missing.mp3"));
    QJsonObject items;
    items.insert(key, rec);

    QJsonObject manifest;
    manifest.insert(QStringLiteral("format"), QStringLiteral("whalepet-voice"));
    manifest.insert(QStringLiteral("version"), 1);
    manifest.insert(QStringLiteral("items"), items);
    QVERIFY(!writePack(dir, manifest, false).isEmpty());

    whalepet::viewmodel::VoicePackLoader loader;
    QVERIFY(loader.load(dir.path()));
    QVERIFY(loader.valid());
    QCOMPARE(loader.count(), 1);

    whalepet::viewmodel::VoiceItem item;
    QVERIFY(!loader.lookup(key, &item)); // 文件缺失 → 未命中（静默降级）
    QCOMPARE(loader.missingFiles(), 1);
}

QTEST_MAIN(VoiceTest)
#include "test_voice.moc"
