#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "view/PoseView.h"
#include "viewmodel/CorpusLoader.h"
#include "viewmodel/PetController.h"

// EX10：外部语料库（docs/CORPUS.md）
//
// 覆盖点：
//   * 内置 JSON 语料完整（126 题 / 390 答；场景台词非空）；
//   * 文件头校验（format / version / entries）；
//   * line / dialogue 条目的字段规则与非法条目隔离；
//   * 目录遍历：根 + 2 层子目录、隐藏目录跳过、按相对路径排序、坏文件不连坐；
//   * 合并语义：重复问答 id 保留首次；外部只追加；
//   * 图形化输入的落盘语义：appendEntry 追加不覆盖、importFile 同名加序号。

namespace {

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(content) == content.size();
}

QByteArray lineDoc(const QString &scene, const QString &text, const QString &name = QStringLiteral("t"))
{
    QJsonObject entry{ { QStringLiteral("type"), QStringLiteral("line") },
                       { QStringLiteral("scene"), scene },
                       { QStringLiteral("text"), text } };
    QJsonObject root{ { QStringLiteral("format"), QStringLiteral("whalepet-corpus") },
                      { QStringLiteral("version"), 1 },
                      { QStringLiteral("name"), name },
                      { QStringLiteral("entries"), QJsonArray{ entry } } };
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QByteArray dialogueDoc(const QString &id, const QString &question, const QString &answer)
{
    QJsonObject answers{ { QStringLiteral("0"), QJsonArray{ answer } },
                         { QStringLiteral("1"), QJsonArray{ QStringLiteral("b") } },
                         { QStringLiteral("2"), QJsonArray{ QStringLiteral("c") } } };
    QJsonObject entry{ { QStringLiteral("type"), QStringLiteral("dialogue") },
                       { QStringLiteral("id"), id },
                       { QStringLiteral("category"), QStringLiteral("normal") },
                       { QStringLiteral("question"), question },
                       { QStringLiteral("answers"), answers } };
    QJsonObject root{ { QStringLiteral("format"), QStringLiteral("whalepet-corpus") },
                      { QStringLiteral("version"), 1 },
                      { QStringLiteral("entries"), QJsonArray{ entry } } };
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

} // namespace

class CorpusTest : public QObject {
    Q_OBJECT
private slots:
    void builtinCorpusIsComplete();
    void rejectsWrongHeader();
    void parsesLineAndDialogueEntries();
    void directoryTraversalRules();
    void duplicateDialogueIdKeepsFirst();
    void appendEntryAppendsAndRefusesBrokenFile();
    void importFileCopiesAndRenames();
    void externalCorpusAppendsAtRuntimeAndCanBeDisabled();
};

void CorpusTest::builtinCorpusIsComplete()
{
#ifdef WHALEPET_CORPUS_DIR
    const QString dir = QString::fromUtf8(WHALEPET_CORPUS_DIR);
    QVERIFY2(QFileInfo::exists(dir + QStringLiteral("/builtin-lines.json")), "缺少内置台词 JSON");
    QVERIFY2(QFileInfo::exists(dir + QStringLiteral("/builtin-dialogue.json")), "缺少内置问答 JSON");

    whalepet::viewmodel::CorpusLoadResult result;
    const char *const names[] = { "builtin-lines.json", "builtin-dialogue.json" };
    for (const char *name : names) {
        QFile file(dir + QStringLiteral("/") + QString::fromLatin1(name));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(whalepet::viewmodel::CorpusLoader::parseDocument(file.fileName(), file.readAll(),
                                                                 &result));
    }
    QCOMPARE(result.filesFailed(), 0);
    QVERIFY2(result.lineCount() > 700, qPrintable(QStringLiteral("lines=%1").arg(result.lineCount())));
    QCOMPARE(result.questionCount(), 126);
    QCOMPARE(result.answerCount(), 390);
#else
    QSKIP("未定义 WHALEPET_CORPUS_DIR，跳过内置语料检查");
#endif
}

void CorpusTest::rejectsWrongHeader()
{
    whalepet::viewmodel::CorpusLoadResult result;

    QVERIFY(!whalepet::viewmodel::CorpusLoader::parseDocument(
        QStringLiteral("bad-format.json"),
        R"({"format":"other","version":1,"entries":[]})", &result));
    QVERIFY(!whalepet::viewmodel::CorpusLoader::parseDocument(
        QStringLiteral("bad-version.json"),
        R"({"format":"whalepet-corpus","version":9,"entries":[]})", &result));
    QVERIFY(!whalepet::viewmodel::CorpusLoader::parseDocument(
        QStringLiteral("bad-json.json"), "{ not json", &result));
    QVERIFY(!whalepet::viewmodel::CorpusLoader::parseDocument(
        QStringLiteral("no-entries.json"),
        R"({"format":"whalepet-corpus","version":1})", &result));
    QCOMPARE(result.filesFailed(), 4);
    QVERIFY(result.lines.isEmpty());

    // 合法空包：结构正确即成功（没有条目不是错误）
    QVERIFY(whalepet::viewmodel::CorpusLoader::parseDocument(
        QStringLiteral("empty.json"),
        R"({"format":"whalepet-corpus","version":1,"entries":[]})", &result));
}

void CorpusTest::parsesLineAndDialogueEntries()
{
    whalepet::viewmodel::CorpusLoadResult result;
    const QByteArray doc = R"({
        "format":"whalepet-corpus","version":1,"name":"mixed",
        "entries":[
            {"type":"line","scene":"click.head","text":"你好"},
            {"type":"line","scene":"","text":"缺场景"},
            {"type":"line","scene":"click.head","text":""},
            {"type":"dialogue","id":"q1","category":"normal","question":"吃了吗？",
             "answers":{"0":["吃了"],"1":["没吃"],"2":["你猜"]}},
            {"type":"dialogue","id":"q2","category":"bogus","question":"非法类别",
             "answers":{"0":["x"]}},
            {"type":"dialogue","id":"q3","category":"sensitive","question":"没有回答",
             "answers":{}},
            {"type":"unknown","scene":"x"},
            "not-an-object"
        ]})";
    QVERIFY(whalepet::viewmodel::CorpusLoader::parseDocument(QStringLiteral("mixed.json"), doc,
                                                             &result));

    QCOMPARE(result.lineCount(), 1);
    QCOMPARE(result.questionCount(), 1);
    QCOMPARE(result.answerCount(), 3);
    QCOMPARE(result.questions.first().id, QStringLiteral("q1"));
    QCOMPARE(result.questions.first().answers.size(), 3);
    // 非法条目逐条告警，但文件整体仍算成功
    QVERIFY(result.files.last().ok);
    QVERIFY(result.warnings.size() >= 4);
}

void CorpusTest::directoryTraversalRules()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString root = tmp.path();

    QVERIFY(writeFile(root + QStringLiteral("/01-a.json"),
                      lineDoc(QStringLiteral("s.a"), QStringLiteral("A"))));
    QVERIFY(writeFile(root + QStringLiteral("/sub/02-b.json"),
                      lineDoc(QStringLiteral("s.b"), QStringLiteral("B"))));
    // 第 2 层：应加载
    QVERIFY(writeFile(root + QStringLiteral("/sub/deep/03-c.json"),
                      lineDoc(QStringLiteral("s.c"), QStringLiteral("C"))));
    // 第 3 层：超出 kMaxDepth（2）→ 不加载
    QVERIFY(writeFile(root + QStringLiteral("/sub/deep/deeper/04-d.json"),
                      lineDoc(QStringLiteral("s.d"), QStringLiteral("D"))));
    // 隐藏目录：不加载
    QVERIFY(writeFile(root + QStringLiteral("/.hidden/05-e.json"),
                      lineDoc(QStringLiteral("s.e"), QStringLiteral("E"))));
    // 非 JSON：不加载
    QVERIFY(writeFile(root + QStringLiteral("/06-f.txt"),
                      lineDoc(QStringLiteral("s.f"), QStringLiteral("F"))));
    // 坏文件：不连坐
    QVERIFY(writeFile(root + QStringLiteral("/07-broken.json"), "{ broken"));

    const whalepet::viewmodel::CorpusLoadResult result =
        whalepet::viewmodel::CorpusLoader::loadDirectory(root);

    QStringList scenes;
    for (const whalepet::viewmodel::CorpusLine &line : result.lines) {
        scenes.append(line.scene);
    }
    // 按相对路径排序：01-a → sub/02-b → sub/deep/03-c
    QCOMPARE(scenes, (QStringList{ QStringLiteral("s.a"), QStringLiteral("s.b"),
                                   QStringLiteral("s.c") }));
    QCOMPARE(result.filesOk(), 3);
    QCOMPARE(result.filesFailed(), 1);
    QVERIFY(!result.warnings.isEmpty());

    // 目录不存在 = 空结果 + 一条告警，不抛错
    const whalepet::viewmodel::CorpusLoadResult missing =
        whalepet::viewmodel::CorpusLoader::loadDirectory(root + QStringLiteral("/nope"));
    QVERIFY(missing.lines.isEmpty());
    QVERIFY(!missing.warnings.isEmpty());
}

void CorpusTest::duplicateDialogueIdKeepsFirst()
{
    whalepet::viewmodel::CorpusLoadResult result;
    QVERIFY(whalepet::viewmodel::CorpusLoader::parseDocument(
        QStringLiteral("first.json"), dialogueDoc(QStringLiteral("q-dup"),
                                                  QStringLiteral("第一次"), QStringLiteral("a")),
        &result));
    QVERIFY(whalepet::viewmodel::CorpusLoader::parseDocument(
        QStringLiteral("second.json"), dialogueDoc(QStringLiteral("q-dup"),
                                                   QStringLiteral("第二次"), QStringLiteral("z")),
        &result));

    QCOMPARE(result.questionCount(), 1);
    QCOMPARE(result.questions.first().question, QStringLiteral("第一次"));
    QVERIFY(result.warnings.join(QLatin1Char('\n')).contains(QStringLiteral("保留首次")));
}

void CorpusTest::appendEntryAppendsAndRefusesBrokenFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString dir = tmp.path();

    const QJsonObject entry{ { QStringLiteral("type"), QStringLiteral("line") },
                             { QStringLiteral("scene"), QStringLiteral("custom.one") },
                             { QStringLiteral("text"), QStringLiteral("第一条") } };
    QString error;
    QVERIFY2(whalepet::viewmodel::CorpusLoader::appendEntry(dir, entry, &error),
             qPrintable(error));

    const QJsonObject second{ { QStringLiteral("type"), QStringLiteral("line") },
                              { QStringLiteral("scene"), QStringLiteral("custom.two") },
                              { QStringLiteral("text"), QStringLiteral("第二条") } };
    QVERIFY(whalepet::viewmodel::CorpusLoader::appendEntry(dir, second, &error));

    const QString path = dir + QStringLiteral("/") + whalepet::viewmodel::CorpusLoader::customFileName();
    QVERIFY(QFileInfo::exists(path));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    QCOMPARE(root.value(QStringLiteral("format")).toString(), QStringLiteral("whalepet-corpus"));
    QCOMPARE(root.value(QStringLiteral("entries")).toArray().size(), 2);

    // 已存在坏文件：拒绝覆盖（不静默丢数据）
    QVERIFY(writeFile(path, "{ broken"));
    QVERIFY(!whalepet::viewmodel::CorpusLoader::appendEntry(dir, entry, &error));
    QVERIFY(error.contains(QStringLiteral("拒绝覆盖")));
}

void CorpusTest::importFileCopiesAndRenames()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString sourceDir = tmp.path() + QStringLiteral("/src");
    const QString targetDir = tmp.path() + QStringLiteral("/dst");
    const QString source = sourceDir + QStringLiteral("/pack.json");
    QVERIFY(writeFile(source, lineDoc(QStringLiteral("s.import"), QStringLiteral("导入"))));

    QString saved;
    QString error;
    QVERIFY2(whalepet::viewmodel::CorpusLoader::importFile(targetDir, source, &saved, &error),
             qPrintable(error));
    QCOMPARE(QFileInfo(saved).fileName(), QStringLiteral("pack.json"));

    // 同名再导入 → 加序号，绝不覆盖
    QString saved2;
    QVERIFY(whalepet::viewmodel::CorpusLoader::importFile(targetDir, source, &saved2, &error));
    QCOMPARE(QFileInfo(saved2).fileName(), QStringLiteral("pack-1.json"));

    // 非法 JSON 拒绝导入
    const QString broken = sourceDir + QStringLiteral("/broken.json");
    QVERIFY(writeFile(broken, "{ nope"));
    QString ignored;
    QVERIFY(!whalepet::viewmodel::CorpusLoader::importFile(targetDir, broken, &ignored, &error));

    QVERIFY(QFileInfo::exists(targetDir + QStringLiteral("/pack.json")));
    QVERIFY(QFileInfo::exists(targetDir + QStringLiteral("/pack-1.json")));
}

void CorpusTest::externalCorpusAppendsAtRuntimeAndCanBeDisabled()
{
    // 运行时集成：PetController 重建语料后，外部场景可被状态机取用；关闭外部即回落内置。
    whalepet::PoseView view;
    whalepet::PetController controller(&view, nullptr);
    const int builtinLines = controller.lineTable().size();
    QVERIFY2(builtinLines > 0, "内置语料未加载（qrc 初始化失败？）");

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeFile(tmp.path() + QStringLiteral("/pack.json"),
                      lineDoc(QStringLiteral("custom.test"), QStringLiteral("外部台词"))));

    const whalepet::viewmodel::CorpusLoadResult result =
        controller.reloadCorpus(tmp.path(), true);
    QCOMPARE(result.filesOk(), 1);
    QCOMPARE(result.lineCount(), 1);
    QVERIFY(controller.lineTable().hasScene("custom.test"));
    QCOMPARE(controller.lineTable().size(), builtinLines + 1);

    // 关闭外部语料：清空重建，自定义场景消失、内置规模恢复
    controller.reloadCorpus(tmp.path(), false);
    QVERIFY(!controller.lineTable().hasScene("custom.test"));
    QCOMPARE(controller.lineTable().size(), builtinLines);
}

QTEST_MAIN(CorpusTest)
#include "test_corpus.moc"
