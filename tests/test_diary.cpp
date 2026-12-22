#include <QtTest>

#include <QFile>
#include <QSet>
#include <QTemporaryDir>

#include "core/DiaryScript.h"
#include "model/Database.h"
#include "model/SettingsData.h"
#include "model/SettingsRepo.h"
#include "viewmodel/DiaryCorpus.h"
#include "viewmodel/DiaryService.h"

using namespace whalepet;

class TestDiary : public QObject {
    Q_OBJECT

private slots:
    void scriptFinalTextAndValidation();
    void scriptValidationRejectsBadOps();
    void shouldTriggerRules();
    void diaryCorpusParsesDocument();
    void builtinDiaryCorpusIsUsable();
    void settingsRoundTrip();
    void serviceWithoutEmulatorReportsErrorAndDoesNotConsumeDay();
};

void TestDiary::scriptFinalTextAndValidation()
{
    const std::vector<core::DiaryOp> ops = {
        { core::DiaryOpKind::Text, "今天主人出门了。", 0 },
        { core::DiaryOpKind::Text, "其实有点想主人", 0 },
        { core::DiaryOpKind::Pause, "", 1100 },
        { core::DiaryOpKind::Text, "（划掉）", 0 },
        { core::DiaryOpKind::Text, "才没有呢。", 0 },
        { core::DiaryOpKind::Save, "", 0 },
    };
    std::string error;
    QVERIFY2(core::validateDiaryOps(ops, &error), error.c_str());
    QCOMPARE(QString::fromStdString(core::diaryFinalText(ops)),
             QStringLiteral("今天主人出门了。其实有点想主人（划掉）才没有呢。"));
    QVERIFY(core::diaryEstimatedDurationMs(ops) > 0);

    // backspace / enter 参与最终正文推算
    const std::vector<core::DiaryOp> editOps = {
        { core::DiaryOpKind::Text, "abc", 0 },
        { core::DiaryOpKind::Backspace, "", 1 },
        { core::DiaryOpKind::Enter, "", 0 },
        { core::DiaryOpKind::Text, "好", 0 },
    };
    QCOMPARE(QString::fromStdString(core::diaryFinalText(editOps)), QStringLiteral("ab\n好"));
}

void TestDiary::scriptValidationRejectsBadOps()
{
    std::string error;
    QVERIFY(!core::validateDiaryOps({}, &error));
    QVERIFY(!core::validateDiaryOps({ { core::DiaryOpKind::Text, "", 0 } }, &error));
    QVERIFY(!core::validateDiaryOps({ { core::DiaryOpKind::Pause, "", -1 } }, &error));
    QVERIFY(!core::validateDiaryOps({ { core::DiaryOpKind::Backspace, "", 0 } }, &error));
    QVERIFY(!core::validateDiaryOps({ { core::DiaryOpKind::Backspace, "", 5 } }, &error));
    QVERIFY(!core::validateDiaryOps({ { core::DiaryOpKind::Save, "", 0 } }, &error));
}

void TestDiary::shouldTriggerRules()
{
    QVERIFY(!core::diaryShouldTrigger(false, "2026-12-22", "", 200000));
    QVERIFY(!core::diaryShouldTrigger(true, "2026-12-22", "2026-12-22", 200000));
    QVERIFY(!core::diaryShouldTrigger(true, "2026-12-22", "2026-12-21", 99999));
    QVERIFY(core::diaryShouldTrigger(true, "2026-12-22", "2026-12-21", 100000));
    QVERIFY(core::diaryShouldTrigger(true, "2026-12-22", "", 100000));
    QVERIFY(!core::diaryShouldTrigger(true, "", "", 200000));
}

void TestDiary::diaryCorpusParsesDocument()
{
    const QByteArray doc = R"({
        "format": "whalepet-corpus", "version": 1,
        "entries": [
            {"type":"line","scene":"x","text":"ignored"},
            {"type":"diary","id":"d1","ops":[
                {"op":"text","text":"正文"},
                {"op":"pause","ms":800},
                {"op":"text","text":"（划掉）"}
            ]},
            {"type":"diary","id":"d1","ops":[{"op":"text","text":"重复"}]},
            {"type":"diary","id":"bad","ops":[{"op":"dance"}]},
            {"type":"diary","id":"empty","ops":[]}
        ]
    })";
    viewmodel::DiaryCorpus corpus;
    QString error;
    QVERIFY2(viewmodel::DiaryCorpusLoader::parseDocument(doc, &corpus, &error), qPrintable(error));
    QCOMPARE(corpus.count(), 1);
    QCOMPARE(QString::fromStdString(corpus.entries.at(0).id), QStringLiteral("d1"));
    QCOMPARE(corpus.entries.at(0).ops.size(), 3);
    QCOMPARE(QString::fromStdString(core::diaryFinalText(corpus.entries.at(0).ops)),
             QStringLiteral("正文（划掉）"));
    QVERIFY(corpus.warnings.size() >= 2);

    QVERIFY(!viewmodel::DiaryCorpusLoader::parseDocument(
        R"({"format":"other","version":1,"entries":[]})", &corpus, &error));
    QVERIFY(!viewmodel::DiaryCorpusLoader::parseDocument(
        R"({"format":"whalepet-corpus","version":2,"entries":[]})", &corpus, &error));
    QVERIFY(!viewmodel::DiaryCorpusLoader::parseDocument(
        R"({"format":"whalepet-corpus","version":1,"entries":[{"type":"line"}]})",
        &corpus, &error));
}

void TestDiary::builtinDiaryCorpusIsUsable()
{
#ifdef WHALEPET_CORPUS_DIR
    const QString path = QString::fromUtf8(WHALEPET_CORPUS_DIR) + QStringLiteral("/builtin-diary.json");
    QVERIFY2(QFile::exists(path), qPrintable(path));
    viewmodel::DiaryCorpus corpus;
    QString error;
    QVERIFY2(viewmodel::DiaryCorpusLoader::loadFile(path, &corpus, &error), qPrintable(error));
    QVERIFY2(corpus.count() >= 8, qPrintable(QString::number(corpus.count())));

    QSet<QString> ids;
    int withPause = 0;
    int withBracketMark = 0;
    for (const core::DiaryEntry &entry : corpus.entries) {
        const QString id = QString::fromStdString(entry.id);
        QVERIFY(!ids.contains(id));
        ids.insert(id);
        QVERIFY(!entry.ops.empty());
        QVERIFY(!core::diaryFinalText(entry.ops).empty());
        for (const core::DiaryOp &op : entry.ops) {
            if (op.kind == core::DiaryOpKind::Pause) {
                ++withPause;
                QVERIFY(op.value >= 500);
            }
        }
        if (QString::fromStdString(core::diaryFinalText(entry.ops)).contains(QStringLiteral("（划掉）"))) {
            ++withBracketMark;
        }
    }
    QCOMPARE(withPause, corpus.count());
    QCOMPARE(withBracketMark, corpus.count());
#else
    QSKIP("未定义 WHALEPET_CORPUS_DIR，跳过内置日记语料检查");
#endif
}

void TestDiary::settingsRoundTrip()
{
    model::Database db;
    QVERIFY(db.openMemory());
    model::SettingsRepo repo(&db);
    model::SettingsData data;
    QVERIFY(!data.diaryEnabled);
    data.diaryEnabled = true;
    data.diaryEmulatorPath = QStringLiteral("D:/tools/KeyboardInputEmulator.exe");
    QVERIFY(repo.save(data));

    model::SettingsData loaded;
    QVERIFY(repo.load(loaded));
    QVERIFY(loaded.diaryEnabled);
    QCOMPARE(loaded.diaryEmulatorPath, data.diaryEmulatorPath);

    model::SettingsData defaults;
    QVERIFY(repo.load(defaults));
    defaults.diaryEnabled = false;
    QVERIFY(repo.save(defaults));
    model::SettingsData loadedAgain;
    QVERIFY(repo.load(loadedAgain));
    QVERIFY(!loadedAgain.diaryEnabled);
}

void TestDiary::serviceWithoutEmulatorReportsErrorAndDoesNotConsumeDay()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    viewmodel::DiaryService service(temp.path());
    service.setCanTrigger([]() { return true; });
    service.setIdleProvider([]() { return qint64(100000); });
    service.setEnabled(true);
    service.pollNow();
    QVERIFY(!service.sessionActive());
    QVERIFY(!service.lastError().isEmpty());
    QVERIFY(service.lastError().contains(QStringLiteral("KeyboardInputEmulator")));
    QVERIFY(service.lastTriggerDay().isEmpty()); // 工具缺失不消耗当日次数
    service.setEnabled(false);
    QVERIFY(!service.running());
}

QTEST_GUILESS_MAIN(TestDiary)
#include "test_diary.moc"
