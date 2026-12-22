// 立绘资源与加载策略的自动化门禁（docs/POSE-ASSETS.md 阶段 A + B「路径 A」）。
//
// 覆盖五组不变量：
//   1. **严格校验**：93 张现有立绘全部通过「格式白名单 + 尺寸必须 256x256」。
//   2. **闸门拒绝**：尺寸不合规 / 超大图 / 格式未授权 / 无后缀 / 资源不可读 /
//      数据损坏 一律拒绝，且失败原因**可区分**（不是笼统的「加载失败」）。
//   3. **格式口径**：白名单里的后缀必须**确实**能被 Qt 原生解码
//      （证明「仅接受 Qt 原生支持的格式、不引入额外格式解析」这一约束成立）。
//   4. **预载分档**：core / warm 全部是已登记 pose、互不重叠、总量小于缓存容量；
//      非档位 pose（对应 38 张零引用存量）**不被预载**。
//   5. **缓存**：容量上限、LRU 逐出顺序、访问刷新、负缓存不重复解码、
//      常驻内存估算与缓存条目数一致。

#include <QtTest>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>

#include "common/AppLog.h"
#include "common/PetVisuals.h"
#include "core/DesktopEdge.h"
#include "core/PoseCatalog.h"
#include "core/PoseNames.h"
#include "view/AssetsResource.h"
#include "view/PoseImageLoader.h"
#include "view/PoseLibrary.h"

using namespace whalepet;

namespace {

// 构造一张指定尺寸的测试图并按指定格式落盘，返回文件路径（空串表示失败）。
// 写入失败一律由调用方判定失败——**不 skip、不放宽**：构建期已强制存在 qwebp 插件，
// Qt 官方 imageformats 插件应当支持 webp 写入；写不出来说明环境异常，必须暴露。
// QTemporaryDir 析构即删，故改用「以 pid 命名」的稳定文件，由调用方负责 remove。
QString writeProbe(const QSize &size, const QString &fileName, const QByteArray &format)
{
    const QString path = QDir::temp().filePath(
        QStringLiteral("whalepet-probe-%1-%2").arg(QCoreApplication::applicationPid()).arg(fileName));
    QImage image(size, QImage::Format_ARGB32);
    image.fill(QColor(12, 34, 56, 255));
    // 画几块不透明像素：某些编码器对单色图有特殊处理，避免构造出退化样本
    const int w = qMax(1, size.width() / 4);
    const int h = qMax(1, size.height() / 4);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            image.setPixel(x, y, qRgba(200, 100, 50, 255));
        }
    }
    if (!image.save(path, format.constData())) {
        return {};
    }
    return path;
}

// 造一张可用的 256x256 测试位图（供 LRU 容器行为测试使用；不涉及资源路径）
QPixmap makeProbePixmap(const QString &tag)
{
    const QString path = writeProbe(QSize(kPosePixels, kPosePixels),
                                    QStringLiteral("%1.webp").arg(tag),
                                    QByteArrayLiteral("WEBP"));
    if (path.isEmpty()) {
        return QPixmap();
    }
    QPixmap pixmap;
    const bool ok = pixmap.load(path);
    QFile::remove(path);
    return ok ? pixmap : QPixmap();
}

// 不在 core / warm 任一档位的 pose（对应 38 张零引用存量）
QStringList tierExcludedKeys()
{
    QStringList out;
    for (int i = 0; i < core::kPoseCount; ++i) {
        const QString key = QString::fromUtf8(core::kPoses[i].key);
        if (!PoseLibrary::coreKeys().contains(key) && !PoseLibrary::warmKeys().contains(key)) {
            out << key;
        }
    }
    return out;
}

} // namespace

class PoseAssetsTest : public QObject {
    Q_OBJECT
private slots:
    // ---- 1. 现有 93 张 ----
    void everyRegisteredPosePassesStrictValidation();
    void everyRegisteredPoseIsReachableInQrc();
    void unknownPoseKeyHasNoResourcePath();

    // ---- 2. 闸门拒绝 ----
    void rejectsNonSquareSize();
    void rejectsOversizedBeforeDecoding();
    void rejectsUnlistedSuffix();
    void rejectsMissingSuffix();
    void rejectsMissingFile();
    void rejectsCorruptedData();
    void rejectsEmptyPath();

    // ---- 3. 格式口径 ----
    void allowedSuffixesAreNativelyDecodableByQt();

    // ---- 4. 预载分档 ----
    void tierKeysAreAllRegisteredPoses();
    void coreTierCoversFirstFrameAndEdgePoses();
    void tiersDoNotOverlapAndFitCapacity();
    void libraryPreloadsCoreTierSynchronously();
    void libraryDoesNotPreloadNonTierPoses();
    void libraryPreloadIsIdempotent();

    // ---- 5. 缓存 ----
    void lruEvictsLeastRecentlyUsed();
    void takeRefreshesRecency();
    void putRejectsInvalidInputAndRespectsCapacity();
    void ensureLoadedIsIdempotentAndCountsDecodes();
    void ensureLoadedTracksFetchStats();
    void negativeCacheAvoidsRepeatedFailure();
    void onDemandLoadFillsCacheAndStaysUnderCapacity();
    void residentBytesMatchesCacheSize();

    // ---- 5b. EX13/O1 字节预算（双闸 / 拒收 / 逐空守卫）----
    void byteBudgetEvictsByBytes();
    void putRejectsOversizedPixmap();

    // ---- 6. 索引一致性（A1~A9，docs/POSE-ASSETS.md S1.3）----
    void indexCoversEveryPoseOnDisk();
    void indexMatchesGeneratedHeader();
    void indexMatchesQrcEntries();
    void indexCategoriesAndNamesFollowTemplate();
    void indexEntriesAreClassified();
    void indexActiveEntriesHaveRealReferences();
    void indexPreloadTiersDriveLibrary();
    void poseCountIsDerivedFromCatalog();

    // ---- 7. 运行日志（EX12）----
    void appLogWritesLevelFilteredFile();
};

// ---------------------------------------------------------------------------
// 1. 现有 93 张
// ---------------------------------------------------------------------------

void PoseAssetsTest::everyRegisteredPosePassesStrictValidation()
{
    whalepetInitAssetsResource();
    QCOMPARE(core::kPoseCount, 92);

    QStringList failures;
    for (int i = 0; i < core::kPoseCount; ++i) {
        const QString key = QString::fromUtf8(core::kPoses[i].key);
        const QString path = PoseLibrary::resourcePath(key);
        if (path.isEmpty()) {
            failures << QStringLiteral("%1: 路径为空").arg(key);
            continue;
        }
        PoseLoadError error = PoseLoadError::None;
        QString detail;
        const QPixmap pixmap = PoseImageLoader::loadChecked(path, &error, &detail);
        if (pixmap.isNull()) {
            failures << QStringLiteral("%1: %2 (%3)")
                            .arg(key, PoseImageLoader::describe(error), detail);
            continue;
        }
        if (pixmap.width() != kPosePixels || pixmap.height() != kPosePixels) {
            failures << QStringLiteral("%1: 尺寸 %2x%3")
                            .arg(key)
                            .arg(pixmap.width())
                            .arg(pixmap.height());
        }
    }
    // 逐条列出失败项，避免只看到一个总数而无法定位
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("; "))));
}

void PoseAssetsTest::everyRegisteredPoseIsReachableInQrc()
{
    whalepetInitAssetsResource();
    // 「三处对应」在运行期的自检：key 能拼出 :/poses/ 路径，且资源确实在 qrc 里可读
    for (int i = 0; i < core::kPoseCount; ++i) {
        const QString path = PoseLibrary::resourcePath(QString::fromUtf8(core::kPoses[i].key));
        QVERIFY2(!path.isEmpty(), core::kPoses[i].key);
        QVERIFY2(path.startsWith(QStringLiteral(":/poses/")), qPrintable(path));
        QVERIFY2(QFile::exists(path), qPrintable(path));
    }
}

void PoseAssetsTest::unknownPoseKeyHasNoResourcePath()
{
    QVERIFY(PoseLibrary::resourcePath(QStringLiteral("no-such-pose")).isEmpty());
    QVERIFY(PoseLibrary::resourcePath(QString()).isEmpty());
    PoseLoadError error = PoseLoadError::None;
    QVERIFY(PoseImageLoader::loadChecked(QString(), &error, nullptr).isNull());
    QCOMPARE(error, PoseLoadError::UnknownKey);
}

// ---------------------------------------------------------------------------
// 2. 闸门拒绝
// ---------------------------------------------------------------------------

void PoseAssetsTest::rejectsNonSquareSize()
{
    const QString path = writeProbe(QSize(128, 128), QStringLiteral("small.webp"),
                                    QByteArrayLiteral("WEBP"));
    QVERIFY2(!path.isEmpty(), "无法写入测试用 webp（构建期已保证 qwebp 插件存在）");

    PoseLoadError error = PoseLoadError::None;
    QString detail;
    const QPixmap pixmap = PoseImageLoader::loadChecked(path, &error, &detail);
    QFile::remove(path);

    QVERIFY(pixmap.isNull());
    QCOMPARE(error, PoseLoadError::SizeRejected);
    // 原因文案必须带上实际尺寸，便于定位是哪张图不合规
    QVERIFY2(detail.contains(QStringLiteral("128")), qPrintable(detail));
}

void PoseAssetsTest::rejectsOversizedBeforeDecoding()
{
    // 2048x2048 ARGB32 = 16 MiB。闸门前置到解码之前，这一张才不会先吃掉 16 MiB。
    const QString path = writeProbe(QSize(2048, 2048), QStringLiteral("huge.webp"),
                                    QByteArrayLiteral("WEBP"));
    QVERIFY2(!path.isEmpty(), "无法写入测试用 webp（构建期已保证 qwebp 插件存在）");

    PoseLoadError error = PoseLoadError::None;
    const QPixmap pixmap = PoseImageLoader::loadChecked(path, &error, nullptr);
    QFile::remove(path);

    QVERIFY(pixmap.isNull());
    QCOMPARE(error, PoseLoadError::SizeRejected);
}

void PoseAssetsTest::rejectsUnlistedSuffix()
{
    // 尺寸完全合规（256x256），只把后缀换成未授权格式：
    // 用来证明拒绝理由是**格式**而不是尺寸
    const QString path = writeProbe(QSize(kPosePixels, kPosePixels), QStringLiteral("legit.bmp"),
                                    QByteArrayLiteral("BMP"));
    QVERIFY2(!path.isEmpty(), "Qt 原生支持 BMP 写入，此处失败说明环境异常");

    PoseLoadError error = PoseLoadError::None;
    QString detail;
    const QPixmap pixmap = PoseImageLoader::loadChecked(path, &error, &detail);
    QFile::remove(path);

    QVERIFY(pixmap.isNull());
    QCOMPARE(error, PoseLoadError::FormatRejected);
    // 拒绝文案应回显当前白名单，便于扩充时对齐
    QVERIFY2(detail.contains(QStringLiteral("webp")), qPrintable(detail));
}

void PoseAssetsTest::rejectsMissingSuffix()
{
    const QString path = writeProbe(QSize(kPosePixels, kPosePixels),
                                    QStringLiteral("noextension"), QByteArrayLiteral("WEBP"));
    QVERIFY2(!path.isEmpty(), "无法写入测试用 webp（构建期已保证 qwebp 插件存在）");

    PoseLoadError error = PoseLoadError::None;
    const QPixmap pixmap = PoseImageLoader::loadChecked(path, &error, nullptr);
    QFile::remove(path);

    QVERIFY(pixmap.isNull());
    QCOMPARE(error, PoseLoadError::FormatRejected);
}

void PoseAssetsTest::rejectsMissingFile()
{
    const QString path = QDir::temp().filePath(
        QStringLiteral("whalepet-absent-%1.webp").arg(QCoreApplication::applicationPid()));
    QVERIFY(!QFile::exists(path));

    PoseLoadError error = PoseLoadError::None;
    const QPixmap pixmap = PoseImageLoader::loadChecked(path, &error, nullptr);
    QVERIFY(pixmap.isNull());
    // 文件不存在与「数据损坏」必须可区分
    QVERIFY(error == PoseLoadError::Unreadable || error == PoseLoadError::DecodeFailed);
    const QString expected = error == PoseLoadError::Unreadable
        ? QStringLiteral("资源不可读")
        : QStringLiteral("解码失败");
    QCOMPARE(PoseImageLoader::describe(error), expected);
}

void PoseAssetsTest::rejectsCorruptedData()
{
    // 先写一张合法 256x256 的 webp，再把**数据部分**改坏：
    // 后缀仍在白名单内，内容判定仍是 webp，但数据已不可解码。
    const QString path = writeProbe(QSize(kPosePixels, kPosePixels),
                                    QStringLiteral("broken.webp"), QByteArrayLiteral("WEBP"));
    QVERIFY2(!path.isEmpty(), "无法写入测试用 webp（构建期已保证 qwebp 插件存在）");

    QFile file(path);
    QVERIFY2(file.open(QIODevice::ReadWrite), qPrintable(path));
    const qint64 size = file.size();
    QVERIFY(size > 32);
    QVERIFY2(file.seek(size / 2), "普通文件 seek 失败属环境异常");
    QCOMPARE(file.write(QByteArray(16, '\xA5')), qint64(16));
    file.close();

    PoseLoadError error = PoseLoadError::None;
    const QPixmap pixmap = PoseImageLoader::loadChecked(path, &error, nullptr);
    QFile::remove(path);

    // 核心断言：绝不放行；具体落在哪个失败分类由 Qt 解码器行为决定
    QVERIFY2(pixmap.isNull(), "损坏数据必须被拒绝，不得放行");
    QVERIFY(error != PoseLoadError::None);
}

void PoseAssetsTest::rejectsEmptyPath()
{
    PoseLoadError error = PoseLoadError::None;
    QVERIFY(PoseImageLoader::loadChecked(QString(), &error, nullptr).isNull());
    QCOMPARE(error, PoseLoadError::UnknownKey);
}

// ---------------------------------------------------------------------------
// 3. 格式口径
// ---------------------------------------------------------------------------

void PoseAssetsTest::allowedSuffixesAreNativelyDecodableByQt()
{
    // 「仅接受 Qt 原生支持的图片格式」这一口径的可执行证据：
    // 白名单里的每个后缀都必须落在 QImageReader::supportedImageFormats() 内
    // （该列表含已加载的 Qt 官方 imageformats 插件，如 WebP）。
    // 本项目不引入任何额外格式解析，故白名单不得超出该列表。
    const QStringList suffixes = PoseImageLoader::allowedSuffixes();
    QVERIFY(!suffixes.isEmpty());
    for (const QString &suffix : suffixes) {
        QVERIFY2(suffix == suffix.toLower(), qPrintable(suffix));
        QVERIFY2(PoseImageLoader::qtCanDecodeSuffix(suffix), qPrintable(suffix));
    }
    // 需要额外解析器 / 外部依赖的格式一律不在册
    for (const QString &forbidden : {QStringLiteral("svg"), QStringLiteral("tiff"),
                                     QStringLiteral("ico"), QStringLiteral("pdf")}) {
        QVERIFY2(!suffixes.contains(forbidden), qPrintable(forbidden));
    }
}

// ---------------------------------------------------------------------------
// 4. 预载分档
// ---------------------------------------------------------------------------

void PoseAssetsTest::tierKeysAreAllRegisteredPoses()
{
    // 档位白名单写错 pose 名会在 PoseLibrary 构造时被过滤 + 告警；
    // 此处从源头断言「全部已登记」，让错误在 CTest 阶段就暴露。
    const QStringList core = PoseLibrary::coreKeys();
    const QStringList warm = PoseLibrary::warmKeys();
    // P8：core 12→14（night / daily-pajama / running 加入，sleep 无输出移出）；
    //     warm 22→25（工作立绘池补全 6 张，failure / celebrate / levelup 改按需）
    // EX13（2026-11-14）：core 14→13（上下边框不再贴边，home-bottom 退役）
    QCOMPARE(core.size(), 13);
    QCOMPARE(warm.size(), 25);

    for (const QString &key : core + warm) {
        QVERIFY2(core::poseExists(key.toUtf8().constData()), qPrintable(key));
    }
    QCOMPARE(QSet<QString>(core.begin(), core.end()).size(), core.size());
    QCOMPARE(QSet<QString>(warm.begin(), warm.end()).size(), warm.size());
}

void PoseAssetsTest::coreTierCoversFirstFrameAndEdgePoses()
{
    const QStringList core = PoseLibrary::coreKeys();
    // 首帧（PetWindow 构造时的 kDefaultPose）必须在 core，否则启动会缺图
    QVERIFY(core.contains(QStringLiteral("idle-cute")));
    // 贴边 2 张延迟最敏感（立即换图 + 首帧还要跑 contentBBox 的逐像素扫描）
    // 2026-11-14：上下边框不再贴边，只剩左右两条
    for (core::DesktopEdge edge : {core::DesktopEdge::Left, core::DesktopEdge::Right}) {
        const char *key = core::edgePoseKey(edge);
        QVERIFY(key != nullptr);
        QVERIFY2(core.contains(QString::fromUtf8(key)), key);
    }
    // 退役的上边框探头立绘必须彻底消失（素材 / 索引 / 代码引用三方一致）
    QVERIFY(!core::poseExists("home-bottom"));
    QVERIFY(core::edgePoseKey(core::DesktopEdge::None) == nullptr);
}

void PoseAssetsTest::tiersDoNotOverlapAndFitCapacity()
{
    const QStringList core = PoseLibrary::coreKeys();
    const QStringList warm = PoseLibrary::warmKeys();
    // core 与 warm 不得重叠：否则同一张会被重复排入预载队列
    for (const QString &key : core) {
        QVERIFY2(!warm.contains(key), qPrintable(key));
    }
    PoseLibrary library;
    QVERIFY(core.size() + warm.size() < library.capacity());
}

void PoseAssetsTest::libraryPreloadsCoreTierSynchronously()
{
    PoseLibrary library;
    library.startPreload();

    // core 档是同步加载的：startPreload() 返回时必须全部就绪
    const QStringList core = PoseLibrary::coreKeys();
    QCOMPARE(library.coreCount(), core.size());
    QCOMPARE(library.warmCount(), 25);
    QCOMPARE(library.loadedCount(), core.size());
    for (const QString &key : core) {
        QVERIFY2(library.isLoaded(key), qPrintable(key));
    }
    // 一张都不该失败（构建期保证 qwebp 插件，资产已统一 256x256）
    QCOMPARE(library.failedCount(), 0);
    QCOMPARE(library.decodeAttempts(), core.size());
}

void PoseAssetsTest::libraryDoesNotPreloadNonTierPoses()
{
    PoseLibrary library;
    library.startPreload();

    // 既不在 core 也不在 warm 的 pose（含 38 张零引用存量）：不得被无条件预载。
    // 这正是路径 A 的核心收益——预载成本与使用频率挂钩。
    const QStringList onDemand = tierExcludedKeys();
    QVERIFY(!onDemand.isEmpty());
    QCOMPARE(onDemand.size(), core::kPoseCount - library.coreCount() - library.warmCount());
    for (const QString &key : onDemand) {
        QVERIFY2(!library.isLoaded(key), qPrintable(key));
    }
    // 预载后常驻内存必须远低于「全量 93 张」的 ≈23.3 MiB（对照 M3 ≤ 10 MiB）
    QVERIFY2(library.residentBytes() < 12LL * 1024 * 1024,
             qPrintable(QStringLiteral("residentBytes=%1").arg(library.residentBytes())));
}

void PoseAssetsTest::libraryPreloadIsIdempotent()
{
    PoseLibrary library;
    library.startPreload();
    const int loaded = library.loadedCount();
    QVERIFY(library.warmCount() > 0);
    // warm 队列尚未补齐，此时 preloadFinished() 应为 false
    QVERIFY(!library.preloadFinished());

    library.startPreload();
    library.startPreload();
    // 幂等：重复 startPreload 不得重复排队列、不得改变已加载集合
    QCOMPARE(library.loadedCount(), loaded);
    QCOMPARE(library.decodeAttempts(), loaded);
}

// ---------------------------------------------------------------------------
// 5. 缓存
// ---------------------------------------------------------------------------

void PoseAssetsTest::lruEvictsLeastRecentlyUsed()
{
    const QPixmap probe = makeProbePixmap(QStringLiteral("lru"));
    QVERIFY(!probe.isNull());

    PoseLibrary library;
    library.setCapacity(2);
    QCOMPARE(library.capacity(), 2);

    QVERIFY(library.put(QStringLiteral("a"), probe));
    QVERIFY(library.put(QStringLiteral("b"), probe));
    QCOMPARE(library.loadedCount(), 2);
    QVERIFY(library.isLoaded(QStringLiteral("a")));
    QVERIFY(library.isLoaded(QStringLiteral("b")));

    // 插入第三张 → 逐出最久未用的 a
    QVERIFY(library.put(QStringLiteral("c"), probe));
    QCOMPARE(library.loadedCount(), 2);
    QVERIFY2(!library.isLoaded(QStringLiteral("a")), "最久未使用项应被逐出");
    QVERIFY(library.isLoaded(QStringLiteral("b")));
    QVERIFY(library.isLoaded(QStringLiteral("c")));
}

void PoseAssetsTest::takeRefreshesRecency()
{
    const QPixmap probe = makeProbePixmap(QStringLiteral("take"));
    QVERIFY(!probe.isNull());

    PoseLibrary library;
    library.setCapacity(2);
    QVERIFY(library.put(QStringLiteral("a"), probe));
    QVERIFY(library.put(QStringLiteral("b"), probe));

    // 触碰 a → a 变成最新，b 才是最久未用
    QVERIFY(!library.take(QStringLiteral("a")).isNull());
    QVERIFY(library.put(QStringLiteral("c"), probe));

    QCOMPARE(library.loadedCount(), 2);
    QVERIFY2(library.isLoaded(QStringLiteral("a")), "刚被访问的项不应被逐出");
    QVERIFY2(!library.isLoaded(QStringLiteral("b")), "最久未使用项应被逐出");
    QVERIFY(library.isLoaded(QStringLiteral("c")));
    // 未命中返回空图，且不产生任何副作用
    QVERIFY(library.take(QStringLiteral("missing")).isNull());
    QCOMPARE(library.loadedCount(), 2);
}

void PoseAssetsTest::putRejectsInvalidInputAndRespectsCapacity()
{
    const QPixmap probe = makeProbePixmap(QStringLiteral("put"));
    QVERIFY(!probe.isNull());

    PoseLibrary library;
    QCOMPARE(library.capacity(), 40); // P8：36 → 40（见 PoseLibrary.h 的容量口径注释）
    QCOMPARE(library.failedCount(), 0);

    // 空 key / 空图必须被拒
    QVERIFY(!library.put(QString(), probe));
    QVERIFY(!library.put(QStringLiteral("a"), QPixmap()));
    QCOMPARE(library.loadedCount(), 0);

    for (int i = 0; i < 5; ++i) {
        QVERIFY(library.put(QStringLiteral("k%1").arg(i), probe));
    }
    QCOMPARE(library.loadedCount(), 5);

    // 缩容立即逐出
    library.setCapacity(3);
    QCOMPARE(library.loadedCount(), 3);
    // 非正容量视为不变（防御非法调用）
    library.setCapacity(0);
    library.setCapacity(-1);
    QCOMPARE(library.capacity(), 3);
}

void PoseAssetsTest::ensureLoadedIsIdempotentAndCountsDecodes()
{
    PoseLibrary library;
    const QString key = QStringLiteral("idle-cute");
    QVERIFY(library.isKnown(key));
    QCOMPARE(library.loadedCount(), 0);

    // 第一次：真正解码
    QVERIFY(library.ensureLoaded(key));
    QCOMPARE(library.loadedCount(), 1);
    QCOMPARE(library.decodeAttempts(), 1);
    QCOMPARE(library.decodedTotal(), 1);
    QCOMPARE(library.residentBytes(), static_cast<qint64>(kPosePixels) * kPosePixels * 4);

    // 第二次：命中缓存，**不得**重复解码
    QVERIFY(library.ensureLoaded(key));
    QCOMPARE(library.decodeAttempts(), 1);
    QCOMPARE(library.decodedTotal(), 1);
    QCOMPARE(library.loadedCount(), 1);

    // 空 key 直接拒绝
    QVERIFY(!library.ensureLoaded(QString()));
    QCOMPARE(library.decodeAttempts(), 1);
}

void PoseAssetsTest::ensureLoadedTracksFetchStats()
{
    // M9（预载命中率）口径：统计点 = ensureLoaded（显示期请求），预载不计入
    PoseLibrary library;
    library.startPreload();
    QCOMPARE(library.fetchStats().requests, static_cast<quint64>(0));

    const QString coreKey = PoseLibrary::coreKeys().first();
    QVERIFY2(library.ensureLoaded(coreKey), qPrintable(coreKey));
    QCOMPARE(library.fetchStats().hits, static_cast<quint64>(1));

    const QStringList onDemand = tierExcludedKeys();
    QVERIFY(!onDemand.isEmpty());
    QVERIFY2(library.ensureLoaded(onDemand.first()), qPrintable(onDemand.first()));
    QCOMPARE(library.fetchStats().misses, static_cast<quint64>(1));

    // 未登记 key：第一次走解码路径（记 miss + decodeFail），第二次命中负缓存
    const QString unknown = QStringLiteral("definitely-not-a-pose");
    QVERIFY(!library.ensureLoaded(unknown));
    QCOMPARE(library.fetchStats().decodeFails, static_cast<quint64>(1));
    QVERIFY(!library.ensureLoaded(unknown));
    QCOMPARE(library.fetchStats().negativeHits, static_cast<quint64>(1));

    QCOMPARE(library.fetchStats().requests, static_cast<quint64>(4));
    QVERIFY2(library.hitRate() > 0.24 && library.hitRate() < 0.26,
             qPrintable(QStringLiteral("hitRate=%1").arg(library.hitRate())));

    library.resetFetchStats();
    QCOMPARE(library.fetchStats().requests, static_cast<quint64>(0));
    QCOMPARE(library.hitRate(), 0.0);
}

void PoseAssetsTest::negativeCacheAvoidsRepeatedFailure()
{
    PoseLibrary library;
    const QString key = QStringLiteral("definitely-not-a-pose");
    QVERIFY(!library.isKnown(key));
    QCOMPARE(library.failedCount(), 0);

    // 第一次失败：记负缓存
    QVERIFY(!library.ensureLoaded(key));
    QCOMPARE(library.failedCount(), 1);
    QCOMPARE(library.loadedCount(), 0);

    // 第二次：负缓存命中 —— 不再重复走加载路径、不再重复告警
    QVERIFY(!library.ensureLoaded(key));
    QVERIFY(!library.ensureLoaded(key));
    QCOMPARE(library.failedCount(), 1);
    QCOMPARE(library.loadedCount(), 0);

    // 未登记 key 拼不出资源路径，因此根本不会进入解码器
    QCOMPARE(library.decodeAttempts(), 0);
}

void PoseAssetsTest::onDemandLoadFillsCacheAndStaysUnderCapacity()
{
    PoseLibrary library;
    library.startPreload();
    QCOMPARE(library.loadedCount(), library.coreCount());

    // 逐张按需加载所有「非档位」pose：应全部成功、全部进缓存，且总量不超过容量上限
    const QStringList onDemand = tierExcludedKeys();
    for (const QString &key : onDemand) {
        QVERIFY2(library.ensureLoaded(key), qPrintable(key));
        QVERIFY2(library.loadedCount() <= library.capacity(),
                 qPrintable(QStringLiteral("超出容量: %1 > %2")
                                .arg(library.loadedCount())
                                .arg(library.capacity())));
    }
    QCOMPARE(library.failedCount(), 0);
    // 解码次数 = core 12（startPreload 同步）+ 非档位 59（逐张按需）= 71。
    // warm 22 张在本用例中**不会**被解码：其补齐由 QTimer 驱动，而本例不跑 event loop。
    QCOMPARE(library.decodedTotal(), library.coreCount() + onDemand.size());
    // 关键：解码次数（71）远多于缓存槽位（36）⇒ LRU 逐出确实生效，
    // 否则 93 张会重新变成「全部常驻」，路径 A 的收益就丢了。
    QVERIFY2(library.decodedTotal() > library.loadedCount(),
             "逐出未生效：解码次数应多于当前缓存条目数");
    QVERIFY2(library.loadedCount() <= library.capacity(), "缓存应被容量上限约束");
    QVERIFY2(library.residentBytes() <= 10LL * 1024 * 1024,
             qPrintable(QStringLiteral("residentBytes=%1 超过 M3 目标 10 MiB")
                            .arg(library.residentBytes())));
}

void PoseAssetsTest::residentBytesMatchesCacheSize()
{
    PoseLibrary library;
    library.startPreload();
    const int n = library.loadedCount();
    QCOMPARE(library.residentBytes(), static_cast<qint64>(n) * kPosePixels * kPosePixels * 4);
    QVERIFY(n > 0);
    // 关键回归护栏：不再全量常驻（旧版 startPreload 会把 93 张全部塞进缓存）
    QVERIFY2(n < core::kPoseCount,
             qPrintable(QStringLiteral("loadedCount=%1 应小于 %2").arg(n).arg(core::kPoseCount)));
}

// ---------------------------------------------------------------------------
// 5b. EX13/O1：字节预算（docs/ROADMAP-EX13.md §1.1）
// ---------------------------------------------------------------------------

void PoseAssetsTest::byteBudgetEvictsByBytes()
{
    const QPixmap probe = makeProbePixmap(QStringLiteral("budget"));
    QVERIFY(!probe.isNull());
    const qint64 one = static_cast<qint64>(kPosePixels) * kPosePixels * 4;

    PoseLibrary library;
    // 默认预算沿用 M3 现值 10 MiB（与「40 条 × 256KB」等价）
    QCOMPARE(library.budgetBytes(), static_cast<qint64>(10) * 1024 * 1024);

    // 预算收到 2 张：入第 3 张时，最久未用的 a 必须按**字节**判据被逐出
    library.setBudgetBytes(one * 2);
    QVERIFY(library.put(QStringLiteral("a"), probe));
    QVERIFY(library.put(QStringLiteral("b"), probe));
    QCOMPARE(library.residentBytes(), one * 2);
    QVERIFY(library.put(QStringLiteral("c"), probe));
    QCOMPARE(library.loadedCount(), 2);
    QCOMPARE(library.residentBytes(), one * 2);
    QVERIFY2(!library.isLoaded(QStringLiteral("a")), "字节超预算应逐出最久未用项");
    QVERIFY(library.isLoaded(QStringLiteral("b")));
    QVERIFY(library.isLoaded(QStringLiteral("c")));

    // 收缩预算到 1 张：立即逐出到 1 张，且保留**最近使用**的那张
    QVERIFY(!library.take(QStringLiteral("c")).isNull());
    library.setBudgetBytes(one);
    QCOMPARE(library.loadedCount(), 1);
    QVERIFY(library.isLoaded(QStringLiteral("c")));

    // 非正预算视为不变（防御非法调用，与 setCapacity 同口径）
    library.setBudgetBytes(0);
    library.setBudgetBytes(-5);
    QCOMPARE(library.budgetBytes(), one);
}

void PoseAssetsTest::putRejectsOversizedPixmap()
{
    const QPixmap probe = makeProbePixmap(QStringLiteral("small"));
    QVERIFY(!probe.isNull());

    PoseLibrary library;
    QVERIFY(library.put(QStringLiteral("small"), probe));
    const qint64 before = library.residentBytes();

    // 2048×2048×4 = 16 MiB > 10 MiB 预算：必须**拒收**，且不改动既有条目
    QPixmap huge(2048, 2048);
    huge.fill(Qt::transparent);
    QVERIFY(!huge.isNull());
    QVERIFY2(!library.put(QStringLiteral("huge"), huge), "单条超预算应被拒收");

    QCOMPARE(library.loadedCount(), 1);
    QCOMPARE(library.residentBytes(), before);
    QVERIFY(library.isLoaded(QStringLiteral("small")));
    QVERIFY(!library.isLoaded(QStringLiteral("huge")));
}

// ---------------------------------------------------------------------------
// 6. 索引一致性（A1~A9，docs/POSE-ASSETS.md §S1.3）
//
// 真源 = assets/poses/poses.json；生成物 = src/core/PoseNames.h + assets/assets.qrc 的 poses 段。
// 这一组断言把「三方手工同步」变成机器门禁：任何一处漏改都会在 CTest 阶段失败。
// ---------------------------------------------------------------------------

namespace {

QString readSourceText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QJsonArray loadPoseIndex()
{
    const QString text = readSourceText(QStringLiteral(WHALEPET_POSES_JSON));
    if (text.isEmpty()) {
        return {};
    }
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        return {};
    }
    return doc.object().value(QStringLiteral("poses")).toArray();
}

QStringList entryField(const QJsonArray &index, const char *field)
{
    QStringList out;
    out.reserve(index.size());
    for (const QJsonValue &value : index) {
        out.append(value.toObject().value(QLatin1String(field)).toString());
    }
    return out;
}

QStringList indexTier(const QJsonArray &index, const char *tier)
{
    QStringList out;
    for (const QJsonValue &value : index) {
        const QJsonObject entry = value.toObject();
        if (entry.value(QStringLiteral("preload")).toString() == QLatin1String(tier)) {
            out.append(entry.value(QStringLiteral("key")).toString());
        }
    }
    return out;
}

QString sortedUpperDiff(const QSet<QString> &a, const QSet<QString> &b)
{
    const QSet<QString> onlyA = a - b;
    const QSet<QString> onlyB = b - a;
    QStringList left(onlyA.begin(), onlyA.end());
    QStringList right(onlyB.begin(), onlyB.end());
    left.sort();
    right.sort();
    return QStringLiteral("仅前者:%1 仅后者:%2").arg(left.join(QLatin1Char(',')), right.join(QLatin1Char(',')));
}

} // namespace

void PoseAssetsTest::indexCoversEveryPoseOnDisk()
{
    const QJsonArray index = loadPoseIndex();
    QVERIFY2(!index.isEmpty(),
             qPrintable(QStringLiteral("poses.json 缺失或为空：%1").arg(QStringLiteral(WHALEPET_POSES_JSON))));
    QCOMPARE(index.size(), core::kPoseCount);

    const QDir dir(QStringLiteral(WHALEPET_POSES_DIR));
    const QStringList webp = dir.entryList({QStringLiteral("*.webp")}, QDir::Files, QDir::Name);
    QSet<QString> disk;
    for (const QString &name : webp) {
        disk.insert(QFileInfo(name).completeBaseName());
    }
    QSet<QString> indexed;
    for (const QString &file : entryField(index, "file")) {
        indexed.insert(file);
    }
    QVERIFY2(disk == indexed, qPrintable(sortedUpperDiff(disk, indexed)));
}

void PoseAssetsTest::indexMatchesGeneratedHeader()
{
    const QString header = readSourceText(QStringLiteral(WHALEPET_POSE_NAMES_H));
    QVERIFY2(!header.isEmpty(), "PoseNames.h 读取失败");
    static const QRegularExpression pairRe(QStringLiteral("\\{\"([^\"]+)\",\\s*\"([^\"]+)\"\\}"));

    QStringList keys;
    QStringList files;
    auto matches = pairRe.globalMatch(header);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        keys.append(match.captured(1));
        files.append(match.captured(2));
    }

    const QJsonArray index = loadPoseIndex();
    QVERIFY2(!index.isEmpty(), "poses.json 缺失或为空");
    // 顺序也必须一致：索引数组顺序 = 生成顺序（不按字母重排）
    QCOMPARE(keys, entryField(index, "key"));
    QCOMPARE(files, entryField(index, "file"));
}

void PoseAssetsTest::indexMatchesQrcEntries()
{
    const QString qrc = readSourceText(QStringLiteral(WHALEPET_QRC_FILE));
    QVERIFY2(!qrc.isEmpty(), "assets.qrc 读取失败");
    static const QRegularExpression aliasRe(QStringLiteral("alias=\"poses/([^\"]+)\\.webp\""));

    QStringList aliases;
    auto matches = aliasRe.globalMatch(qrc);
    while (matches.hasNext()) {
        aliases.append(matches.next().captured(1));
    }

    const QJsonArray index = loadPoseIndex();
    QVERIFY2(!index.isEmpty(), "poses.json 缺失或为空");
    QCOMPARE(aliases, entryField(index, "file"));
}

void PoseAssetsTest::indexCategoriesAndNamesFollowTemplate()
{
    const QJsonArray index = loadPoseIndex();
    QVERIFY2(!index.isEmpty(), "poses.json 缺失或为空");

    const QStringList categories{QStringLiteral("core"), QStringLiteral("meme"), QStringLiteral("work"),
                                QStringLiteral("daily"), QStringLiteral("weather"), QStringLiteral("game"),
                                QStringLiteral("festival"), QStringLiteral("react"), QStringLiteral("peek")};
    static const QRegularExpression templateRe(
        QStringLiteral("^dsh-whale-(?:state-[a-z0-9-]+|peek-[a-z0-9-]+)$"));

    for (const QJsonValue &value : index) {
        const QJsonObject entry = value.toObject();
        const QString key = entry.value(QStringLiteral("key")).toString();
        const QString file = entry.value(QStringLiteral("file")).toString();
        const QString category = entry.value(QStringLiteral("category")).toString();

        QString expectedCategory = QStringLiteral("core");
        if (key.endsWith(QStringLiteral("-peek")) || key.endsWith(QStringLiteral("-bottom"))) {
            expectedCategory = QStringLiteral("peek");
        } else {
            for (const QString &prefix : categories) {
                if (prefix == QLatin1String("core") || prefix == QLatin1String("peek")) {
                    continue;
                }
                if (key.startsWith(prefix + QLatin1Char('-'))) {
                    expectedCategory = prefix;
                    break;
                }
            }
        }
        QVERIFY2(category == expectedCategory,
                 qPrintable(QStringLiteral("%1: category=%2 期望 %3").arg(key, category, expectedCategory)));

        QString expectedFile;
        if (expectedCategory == QLatin1String("peek")) {
            // home-bottom 是「底边探头」（scene=bottom），不是「home 场景」
            QString scene = key;
            if (scene.endsWith(QStringLiteral("-peek"))) {
                scene.chop(5);
            } else if (scene.endsWith(QStringLiteral("-bottom"))) {
                scene = QStringLiteral("bottom");
            }
            expectedFile = QStringLiteral("dsh-whale-peek-") + scene;
        } else {
            expectedFile = QStringLiteral("dsh-whale-state-") + key;
        }
        QVERIFY2(file == expectedFile,
                 qPrintable(QStringLiteral("%1: file=%2 期望 %3（S4.1 命名模板）").arg(key, file, expectedFile)));
        QVERIFY2(templateRe.match(file).hasMatch(), qPrintable(file));
    }
}

void PoseAssetsTest::indexEntriesAreClassified()
{
    const QJsonArray index = loadPoseIndex();
    QVERIFY2(!index.isEmpty(), "poses.json 缺失或为空");

    const QSet<QString> statuses{QStringLiteral("active"), QStringLiteral("lazy"),
                                 QStringLiteral("reserved"), QStringLiteral("retired")};
    const QSet<QString> tiers{QStringLiteral("core"), QStringLiteral("warm"), QStringLiteral("none")};

    for (const QJsonValue &value : index) {
        const QJsonObject entry = value.toObject();
        const QString key = entry.value(QStringLiteral("key")).toString();
        const QString status = entry.value(QStringLiteral("status")).toString();
        const QString preload = entry.value(QStringLiteral("preload")).toString();
        const QString note = entry.value(QStringLiteral("note")).toString();

        QVERIFY2(statuses.contains(status), qPrintable(QStringLiteral("%1: 非法 status=%2").arg(key, status)));
        QVERIFY2(tiers.contains(preload), qPrintable(QStringLiteral("%1: 非法 preload=%2").arg(key, preload)));
        // A7：非 active 必须写明归档理由
        if (status != QLatin1String("active")) {
            QVERIFY2(!note.isEmpty(), qPrintable(QStringLiteral("%1: %2 必须写 note").arg(key, status)));
        }
        // 只有「有真实引用」的资源才允许占用预载档位
        if (preload != QLatin1String("none")) {
            QVERIFY2(status == QLatin1String("active"),
                     qPrintable(QStringLiteral("%1: preload=%2 但 status=%3").arg(key, preload, status)));
        }
    }
}

void PoseAssetsTest::indexActiveEntriesHaveRealReferences()
{
    const QJsonArray index = loadPoseIndex();
    QVERIFY2(!index.isEmpty(), "poses.json 缺失或为空");

    for (const QJsonValue &value : index) {
        const QJsonObject entry = value.toObject();
        const QString key = entry.value(QStringLiteral("key")).toString();
        if (entry.value(QStringLiteral("status")).toString() != QLatin1String("active")) {
            continue;
        }
        const QJsonArray refs = entry.value(QStringLiteral("refs")).toArray();
        QVERIFY2(!refs.isEmpty(),
                 qPrintable(QStringLiteral("%1: active 但没有 refs（跑 tools/audit_poses.py --write-refs）").arg(key)));
        for (const QJsonValue &ref : refs) {
            // refs 是**仓库根相对**路径（形如 src/core/DesktopEdge.h）
            const QString rel = ref.toString();
            const QFileInfo info(QStringLiteral(WHALEPET_ROOT "/") + rel);
            QVERIFY2(info.exists(), qPrintable(QStringLiteral("%1: ref 不存在 %2").arg(key, rel)));
            const QString text = readSourceText(info.absoluteFilePath());
            QVERIFY2(text.contains(QLatin1Char('"') + key + QLatin1Char('"')),
                     qPrintable(QStringLiteral("%1: %2 里已无该 key 字面量（索引过期）").arg(key, rel)));
        }
    }
}

void PoseAssetsTest::indexPreloadTiersDriveLibrary()
{
    const QJsonArray index = loadPoseIndex();
    QVERIFY2(!index.isEmpty(), "poses.json 缺失或为空");

    QStringList coreFromIndex = indexTier(index, "core");
    QStringList warmFromIndex = indexTier(index, "warm");
    QVERIFY(!coreFromIndex.isEmpty());
    QVERIFY(!warmFromIndex.isEmpty());

    // 兜底白名单必须与索引一致：否则「索引失效 → 回退」会静默改变预载行为
    QStringList coreFallback = PoseLibrary::coreKeys();
    QStringList warmFallback = PoseLibrary::warmKeys();
    coreFromIndex.sort();
    warmFromIndex.sort();
    coreFallback.sort();
    warmFallback.sort();
    QCOMPARE(coreFallback, coreFromIndex);
    QCOMPARE(warmFallback, warmFromIndex);

    PoseLibrary library;
    QVERIFY2(library.tierFromIndex(), "PoseLibrary 未从 poses.json 读到档位（走了代码兜底）");
    QCOMPARE(library.coreCount(), coreFromIndex.size());
    QCOMPARE(library.warmCount(), warmFromIndex.size());
}

void PoseAssetsTest::poseCountIsDerivedFromCatalog()
{
    const QString header = readSourceText(QStringLiteral(WHALEPET_POSE_NAMES_H));
    QVERIFY2(!header.isEmpty(), "PoseNames.h 读取失败");
    // A5：kPoseCount 必须是派生量，不能是手写常量（中间插入条目会静默丢尾项）
    QVERIFY2(header.contains(QStringLiteral("std::size(kPoses)")),
             "kPoseCount 必须由 std::size(kPoses) 派生");
    QCOMPARE(core::kPoseCount, 92);
}

// ---------------------------------------------------------------------------
// 7. 运行日志（EX12）：级别过滤 + 落盘
// ---------------------------------------------------------------------------

void PoseAssetsTest::appLogWritesLevelFilteredFile()
{
    // 不用 QTemporaryDir：处理器会一直持有文件句柄，析构时删不掉目录会打 QTemporaryDir 警告。
    // 改用一个固定的临时子目录，测试开始时清掉上次的日志。
    const QString dirPath = QDir::temp().filePath(QStringLiteral("whalepet-applog-test"));
    QDir(dirPath).removeRecursively();

    applog::install(dirPath);
    applog::setLevel(applog::Level::Info);

    const QString token = QStringLiteral("whalepet-log-probe-%1")
                              .arg(QCoreApplication::applicationPid());
    qInfo().noquote() << token;
    qDebug().noquote() << token + QStringLiteral("-debug-suppressed");

    const QString file = applog::currentLogFile();
    QVERIFY2(!file.isEmpty(), "日志文件未创建（AppLog::install / handler 未生效）");
    QFile handle(file);
    QVERIFY2(handle.open(QIODevice::ReadOnly), qPrintable(file));
    const QString text = QString::fromUtf8(handle.readAll());

    QVERIFY2(text.contains(token), "info 级别消息未落盘");
    QVERIFY2(!text.contains(QStringLiteral("-debug-suppressed")),
             "info 级别下 debug 消息不应落盘（级别过滤失效）");
    QVERIFY2(text.contains(QStringLiteral("[info]")), "日志行缺少级别标记");
    QVERIFY2(file.contains(QStringLiteral("logs")), qPrintable(file));

    applog::setLevel(applog::Level::Debug);
}

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QApplication app(argc, argv);

    if (QGuiApplication::screens().isEmpty()) {
        qWarning() << "No screen available; skipping pose assets test.";
        return 77; // CTest SKIP_RETURN_CODE
    }

    PoseAssetsTest tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_pose_assets.moc"
