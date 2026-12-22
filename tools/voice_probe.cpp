// voice_probe —— EX14 语音链路探针（**开发期工具，不注册为 CTest、不随发布包分发**）。
//
// 目的：把「语音包 → 语音键 → 查表 → AudioService → 扬声器」逐层打印出来，
// 并真的播一段，用于「配好语音包却听不到声音」的现场定位（见 docs/pitfalls/ex14/P-126）。
//
// 用法（offscreen 下同样能出声：音频后端与 QPA 平台无关）：
//   $env:QT_QPA_PLATFORM = "offscreen"
//   $env:PATH = "D:\Qt-debug\bin;$env:PATH"
//   build\Debug\voice_probe.exe -p <语音包目录> -t "今天心情怎么样呀？" -v 70
//
// 退出码：0 = 链路各层均正常并已起播；1 = 某一层失败（日志里能看到是哪一层）。

#include "view/AudioService.h"
#include "viewmodel/AudioKey.h"
#include "viewmodel/AudioRules.h"
#include "viewmodel/VoicePackLoader.h"

#include <QCommandLineParser>
#include <QDebug>
#include <QFileInfo>
#include <QGuiApplication>
#include <QTimer>

namespace {

int fail(const QString &message)
{
    qCritical().noquote() << "[probe] ✗" << message;
    return 1;
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("voice_probe"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("EX14 语音链路探针"));
    parser.addHelpOption();
    QCommandLineOption packOpt(QStringLiteral("p"), QStringLiteral("语音包目录"), QStringLiteral("dir"));
    QCommandLineOption textOpt(QStringLiteral("t"), QStringLiteral("台词文本"), QStringLiteral("text"));
    QCommandLineOption volOpt(QStringLiteral("v"), QStringLiteral("音量 0-100"), QStringLiteral("n"),
                              QStringLiteral("70"));
    parser.addOption(packOpt);
    parser.addOption(textOpt);
    parser.addOption(volOpt);
    parser.process(app);

    const QString packDir = parser.value(packOpt);
    const QString text = parser.value(textOpt);
    const int volume = parser.value(volOpt).toInt();
    if (packDir.isEmpty() || text.isEmpty()) {
        parser.showHelp(1);
    }

    qInfo().noquote() << "[probe] QPA 平台 =" << QGuiApplication::platformName();

    // ---- 1. 语音包 ----
    whalepet::viewmodel::VoicePackLoader loader;
    const bool loaded = loader.load(packDir);
    qInfo().noquote() << QStringLiteral("[probe] 1) 装载语音包 %1 → %2（条目 %3，音色 %4%5）")
                             .arg(packDir,
                                  loaded ? QStringLiteral("成功") : QStringLiteral("失败"),
                                  QString::number(loader.count()),
                                  loader.voiceName().isEmpty() ? QStringLiteral("未知")
                                                               : loader.voiceName(),
                                  loader.error().isEmpty() ? QString()
                                                           : QStringLiteral("，原因：") + loader.error());
    if (!loaded) {
        return fail(QStringLiteral("语音包不可用"));
    }

    // ---- 2. 语音键 ----
    const QString key = whalepet::viewmodel::voiceKey(text);
    qInfo().noquote() << QStringLiteral("[probe] 2) 文本 =「%1」").arg(text);
    qInfo().noquote() << QStringLiteral("[probe]    键   = %1").arg(key);

    // ---- 3. 查表 ----
    whalepet::viewmodel::VoiceItem item;
    if (!loader.lookup(key, &item)) {
        return fail(QStringLiteral("manifest 中查不到该键（文本与配音时不一致，或该条未覆盖）"));
    }
    qInfo().noquote() << QStringLiteral("[probe] 3) 命中 → %1（%2 s，%3 字节）")
                             .arg(item.file)
                             .arg(item.durSec)
                             .arg(QFileInfo(item.file).size());

    // ---- 4. 播放 ----
    whalepet::AudioService audio;
    qInfo().noquote() << QStringLiteral("[probe] 4) AudioService.ready() = %1（未初始化时为乐观值）")
                             .arg(audio.ready() ? QStringLiteral("true") : QStringLiteral("false"));
    audio.play(item.file, whalepet::viewmodel::perceptualVolume(volume));
    qInfo().noquote() << QStringLiteral("[probe]    音量 %1%% → 有效 %2%%；播放调用 %3 次")
                             .arg(QString::number(volume),
                                  QString::number(whalepet::viewmodel::perceptualVolume(volume)),
                                  QString::number(audio.playCount()));

    // ---- 5. 收尾：给解码与出声留时间，再报告状态 ----
    QTimer::singleShot(4000, &app, [&audio] {
        qInfo().noquote() << QStringLiteral("[probe] 5) 4 秒后：播放调用 %1 次，失败 %2 次，槽位 %3，ready = %4")
                                 .arg(audio.playCount())
                                 .arg(audio.failCount())
                                 .arg(audio.slotCount())
                                 .arg(audio.ready() ? QStringLiteral("true") : QStringLiteral("false"));
        audio.stop();
        QCoreApplication::quit();
    });

    return app.exec();
}
