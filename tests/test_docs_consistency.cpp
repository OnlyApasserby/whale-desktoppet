#include <QtTest>

#include <QFile>
#include <QRegularExpression>

#include "core/Achievements.h"
#include "core/DialoguePoseRules.h"
#include "core/PoseNames.h"
#include "minigame/MiniGameRegistry.h"
#include "viewmodel/CorpusLoader.h"

// P12：文档一致性门禁（docs/PERFORMANCE.md / docs/NEXT-DIRECTIONS.md E2）。
//
// 目的：把「文档里写的计数」与「代码 / 资源里的唯一真源」绑成可失败断言，
//       避免再次出现 GAMEPLAY 写「三个小游戏」而实际四款、README 写 32 个
//       测试目标而实际更多这类口径漂移。
//
// 边界：
//   - 只断言**稳定**的常量与结构化数据（constexpr 计数、cmake 的 add_test 行、
//     资源文件行数），不断言发布记录里的「CTest N/N」这类环境相关叙述；
//   - 语料量只断「文档 = 资源」这一对，不回写历史快照数字；
//   - 文档措辞变动导致匹配失败时，失败信息会打印实测值，按提示更新文档即可。
//
// 路径由 CMake 注入（WHALEPET_DOCS_DIR / WHALEPET_CORPUS_DIR / WHALEPET_CMAKE_DIR /
// WHALEPET_SOURCE_DIR），未定义时跳过，保证在无源码树的机器上不误报。

namespace {

QString readText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

// 返回第一个捕获组的整数值；未匹配返回 -1
int captureInt(const QString &text, const QRegularExpression &pattern)
{
    const QRegularExpressionMatch match = pattern.match(text);
    return match.hasMatch() ? match.captured(1).toInt() : -1;
}

// EX10：内置语料已迁移为 JSON（docs/CORPUS.md），文档口径直接对 JSON 计数
whalepet::viewmodel::CorpusLoadResult loadBuiltinCorpusFromDisk()
{
    whalepet::viewmodel::CorpusLoadResult result;
#ifdef WHALEPET_CORPUS_DIR
    const QString dir = QString::fromUtf8(WHALEPET_CORPUS_DIR);
    const char *const names[] = { "builtin-lines.json", "builtin-dialogue.json" };
    for (const char *name : names) {
        const QString path = dir + QStringLiteral("/") + QString::fromLatin1(name);
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            continue;
        }
        whalepet::viewmodel::CorpusLoader::parseDocument(path, file.readAll(), &result);
    }
#endif
    return result;
}

} // namespace

class DocsConsistencyTest : public QObject {
    Q_OBJECT
private slots:
    void poseCountMatchesDoc();
    void achievementCountMatchesDoc();
    void miniGameCountMatchesDoc();
    void dialogueCorpusMatchesDocAndAsset();
    void dialoguePosePoolMatchesCode();
    void testTargetCountMatchesDoc();
    void projectQssCoversFocusStates();
    void defaultQssHasNoNewFocusRules();
    void projectVersionMatchesReleaseLedger();
};

void DocsConsistencyTest::poseCountMatchesDoc()
{
#ifdef WHALEPET_DOCS_DIR
    const QString readme = readText(QString::fromUtf8(WHALEPET_DOCS_DIR) + QStringLiteral("/README.md"));
    QVERIFY2(!readme.isEmpty(), "docs/README.md 读取失败");

    const int documented = captureInt(readme, QRegularExpression(QStringLiteral("合计\\s*\\**\\s*(\\d+)\\s*张")));
    QVERIFY2(documented > 0, "docs/README.md 未找到「合计 N 张」的立绘计数");
    QVERIFY2(documented == whalepet::core::kPoseCount,
             qPrintable(QStringLiteral("文档立绘数=%1，代码 kPoseCount=%2").arg(documented).arg(whalepet::core::kPoseCount)));
#else
    QSKIP("未定义 WHALEPET_DOCS_DIR，跳过文档一致性检查");
#endif
}

void DocsConsistencyTest::achievementCountMatchesDoc()
{
#ifdef WHALEPET_DOCS_DIR
    const QString gameplay =
        readText(QString::fromUtf8(WHALEPET_DOCS_DIR) + QStringLiteral("/GAMEPLAY.md"));
    QVERIFY2(!gameplay.isEmpty(), "docs/GAMEPLAY.md 读取失败");

    const int documented =
        captureInt(gameplay, QRegularExpression(QStringLiteral("成就系统[（(]\\s*(\\d+)\\s*项")));
    QVERIFY2(documented > 0, "docs/GAMEPLAY.md 未找到「成就系统（N 项）」");
    QVERIFY2(documented == whalepet::core::kAchievementCount,
             qPrintable(QStringLiteral("文档成就数=%1，代码 kAchievementCount=%2")
                            .arg(documented)
                            .arg(whalepet::core::kAchievementCount)));
#else
    QSKIP("未定义 WHALEPET_DOCS_DIR，跳过文档一致性检查");
#endif
}

void DocsConsistencyTest::miniGameCountMatchesDoc()
{
#ifdef WHALEPET_DOCS_DIR
    const QString gameplay =
        readText(QString::fromUtf8(WHALEPET_DOCS_DIR) + QStringLiteral("/GAMEPLAY.md"));
    QVERIFY2(!gameplay.isEmpty(), "docs/GAMEPLAY.md 读取失败");

    const int documented = captureInt(gameplay, QRegularExpression(QStringLiteral("(\\d+)\\s*款小游戏")));
    QVERIFY2(documented > 0, "docs/GAMEPLAY.md 未找到「N 款小游戏」");

    whalepet::MiniGameRegistry registry;
    whalepet::registerBuiltinMiniGames(registry);
    QVERIFY2(documented == registry.count(),
             qPrintable(QStringLiteral("文档小游戏数=%1，已注册=%2").arg(documented).arg(registry.count())));
#else
    QSKIP("未定义 WHALEPET_DOCS_DIR，跳过文档一致性检查");
#endif
}

void DocsConsistencyTest::dialogueCorpusMatchesDocAndAsset()
{
#if defined(WHALEPET_DOCS_DIR) && defined(WHALEPET_CORPUS_DIR)
    const QString readme = readText(QString::fromUtf8(WHALEPET_DOCS_DIR) + QStringLiteral("/README.md"));
    QVERIFY2(!readme.isEmpty(), "docs/README.md 读取失败");

    const QRegularExpressionMatch match =
        QRegularExpression(QStringLiteral("(\\d+)\\s*题\\s*/\\s*(\\d+)\\s*条回答")).match(readme);
    QVERIFY2(match.hasMatch(), "docs/README.md 未找到「N 题 / M 条回答」");
    const int documentedQuestions = match.captured(1).toInt();
    const int documentedAnswers = match.captured(2).toInt();

    const whalepet::viewmodel::CorpusLoadResult corpus = loadBuiltinCorpusFromDisk();
    QVERIFY2(!corpus.questions.isEmpty(), "assets/corpus/builtin-dialogue.json 读取失败");
    const int questions = corpus.questionCount();
    const int answers = corpus.answerCount();

    QVERIFY2(documentedQuestions == questions,
             qPrintable(QStringLiteral("文档题数=%1，语料=%2").arg(documentedQuestions).arg(questions)));
    QVERIFY2(documentedAnswers == answers,
             qPrintable(QStringLiteral("文档回答数=%1，语料=%2").arg(documentedAnswers).arg(answers)));
#else
    QSKIP("未定义 WHALEPET_DOCS_DIR / WHALEPET_CORPUS_DIR，跳过语料一致性检查");
#endif
}

void DocsConsistencyTest::dialoguePosePoolMatchesCode()
{
#ifdef WHALEPET_DOCS_DIR
    const QString readme = readText(QString::fromUtf8(WHALEPET_DOCS_DIR) + QStringLiteral("/README.md"));
    QVERIFY2(!readme.isEmpty(), "docs/README.md 读取失败");

    const int documented =
        captureInt(readme, QRegularExpression(QStringLiteral("按题立绘池[（(]\\s*(\\d+)\\s*条")));
    QVERIFY2(documented > 0, "docs/README.md 未找到「按题立绘池（N 条）」");
    QVERIFY2(documented == whalepet::core::kDialoguePoseRuleCount,
             qPrintable(QStringLiteral("文档立绘池=%1，代码=%2")
                            .arg(documented)
                            .arg(whalepet::core::kDialoguePoseRuleCount)));
#else
    QSKIP("未定义 WHALEPET_DOCS_DIR，跳过文档一致性检查");
#endif
}

void DocsConsistencyTest::testTargetCountMatchesDoc()
{
#if defined(WHALEPET_DOCS_DIR) && defined(WHALEPET_CMAKE_DIR)
    const QString readme = readText(QString::fromUtf8(WHALEPET_DOCS_DIR) + QStringLiteral("/README.md"));
    QVERIFY2(!readme.isEmpty(), "docs/README.md 读取失败");

    const int documented =
        captureInt(readme, QRegularExpression(QStringLiteral("当前测试目标数[^0-9]{0,16}(\\d+)\\s*个")));
    QVERIFY2(documented > 0, "docs/README.md 未找到「当前测试目标数：N 个」");

    const QString cmakeDir = QString::fromUtf8(WHALEPET_CMAKE_DIR);
    int registered = 0;
    for (const QString &name : {QStringLiteral("/Tests.cmake"), QStringLiteral("/PluginExamples.cmake")}) {
        const QString text = readText(cmakeDir + name);
        QVERIFY2(!text.isEmpty(), qPrintable(QStringLiteral("cmake 文件读取失败: %1").arg(name)));
        registered += text.count(QRegularExpression(QStringLiteral("add_test\\s*\\(\\s*NAME")));
    }

    QVERIFY2(documented == registered,
             qPrintable(QStringLiteral("文档测试目标数=%1，cmake add_test=%2（Windows 下含 test_dll_plugin）")
                            .arg(documented)
                            .arg(registered)));
#else
    QSKIP("未定义 WHALEPET_DOCS_DIR / WHALEPET_CMAKE_DIR，跳过测试目标数检查");
#endif
}

void DocsConsistencyTest::projectQssCoversFocusStates()
{
#ifdef WHALEPET_SOURCE_DIR
    const QString qss = readText(QString::fromUtf8(WHALEPET_SOURCE_DIR)
                                 + QStringLiteral("/resources/qt-ui/project.qss"));
    QVERIFY2(!qss.isEmpty(), "resources/qt-ui/project.qss 读取失败");

    const QStringList required = {
        QStringLiteral("QPushButton:focus"),    QStringLiteral("QToolButton:focus"),
        QStringLiteral("QCheckBox:focus"),      QStringLiteral("QAbstractItemView:focus"),
        QStringLiteral("QTabBar:focus"),
    };
    for (const QString &selector : required) {
        QVERIFY2(qss.contains(selector), qPrintable(QStringLiteral("project.qss 缺少焦点态: %1").arg(selector)));
    }

    // 颜色必须取自 default.qss 调色板（无彩色、无渐变）
    QVERIFY2(!qss.contains(QStringLiteral("qlineargradient")), "project.qss 不得引入渐变");
#else
    QSKIP("未定义 WHALEPET_SOURCE_DIR，跳过 qss 焦点态检查");
#endif
}

void DocsConsistencyTest::defaultQssHasNoNewFocusRules()
{
#ifdef WHALEPET_SOURCE_DIR
    const QString qss = readText(QString::fromUtf8(WHALEPET_SOURCE_DIR)
                                 + QStringLiteral("/resources/qt-ui/default.qss"));
    QVERIFY2(!qss.isEmpty(), "resources/qt-ui/default.qss 读取失败");

    // 禁改口径：焦点态只能「新增」在 project.qss，不得回改 default.qss
    const QStringList forbidden = {
        QStringLiteral("QPushButton:focus"), QStringLiteral("QCheckBox:focus"),
        QStringLiteral("QTabBar:focus"),     QStringLiteral("QAbstractItemView:focus"),
    };
    for (const QString &selector : forbidden) {
        QVERIFY2(!qss.contains(selector),
                 qPrintable(QStringLiteral("default.qss 不应包含 %1（焦点态只能写在 project.qss）").arg(selector)));
    }
#else
    QSKIP("未定义 WHALEPET_SOURCE_DIR，跳过 default.qss 检查");
#endif
}

void DocsConsistencyTest::projectVersionMatchesReleaseLedger()
{
#if defined(WHALEPET_SOURCE_DIR) && defined(WHALEPET_DOCS_DIR)
    const QString cmake = readText(QString::fromUtf8(WHALEPET_SOURCE_DIR) + QStringLiteral("/CMakeLists.txt"));
    QVERIFY2(!cmake.isEmpty(), "CMakeLists.txt 读取失败");

    const QRegularExpressionMatch versionMatch =
        QRegularExpression(QStringLiteral("project\\(WhalePet\\s+VERSION\\s+([0-9.]+)")).match(cmake);
    QVERIFY2(versionMatch.hasMatch(), "CMakeLists.txt 未找到 project(WhalePet VERSION x.y.z)");
    const QString version = versionMatch.captured(1);

    const QString release = readText(QString::fromUtf8(WHALEPET_DOCS_DIR) + QStringLiteral("/release.md"));
    QVERIFY2(!release.isEmpty(), "docs/release.md 读取失败");
    QVERIFY2(release.contains(QStringLiteral("-") + version + QStringLiteral("-portable")),
             qPrintable(QStringLiteral("docs/release.md 未登记当前版本 %1 的 portable 产物").arg(version)));
#else
    QSKIP("未定义 WHALEPET_SOURCE_DIR / WHALEPET_DOCS_DIR，跳过版本一致性检查");
#endif
}

QTEST_MAIN(DocsConsistencyTest)
#include "test_docs_consistency.moc"
