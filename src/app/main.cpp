#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>

#include "common/AppLog.h"
#include "common/SingleInstanceGuard.h"
#include "common/StartupTrace.h"
#include "model/DataPaths.h"
#include "view/AssetsResource.h"
#include "view/PetWindow.h"

// 应用版本号的唯一真源是顶层 CMakeLists.txt 的 project(VERSION)（由 cmake/Executables.cmake
// 注入）。此前此处硬编码 "0.2.0"，与已发布的 0.3.0 不一致（P12 文档一致性收口）。
#ifndef WHALEPET_APP_VERSION
#define WHALEPET_APP_VERSION "0.0.0"
#endif

// qt-ui 资源同样内嵌在静态库 whalepet_view 中，静态库资源不会自动注册，
// 需在使用前显式初始化。Q_INIT_RESOURCE 宏**不能出现在命名空间内**（见 docs/pitfalls/）。
static void whalepetInitQtUiResource()
{
    static bool initialized = false;
    if (!initialized) {
        Q_INIT_RESOURCE(qt_ui);
        initialized = true;
    }
}

// assets 资源（立绘 / 台词语料 / 应用图标）的初始化入口在 view/AssetsResource.h
// （全局作用域单一定义）。这里在**任何窗口创建之前**显式调一次，
// 只为让应用图标 :/icon/whalepet.ico 立即可用 —— qInitResources_assets()
// 自带幂等保护，与 PoseView / PoseLibrary 的调用重复无害。

namespace {

// 全局样式表 = default.qss（原样，禁止改写）+ project.qss（仅新增项目控件规则）
QString loadGlobalStyleSheet()
{
    whalepetInitQtUiResource();

    QString sheet;
    const char *files[] = {":/qt-ui/default.qss", ":/qt-ui/project.qss"};
    for (const char *path : files) {
        QFile file(QString::fromLatin1(path));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            // 资源缺失时不崩溃，退回系统默认外观，但要写明原因（不静默）
            qWarning() << "[main] 样式表资源缺失:" << path;
            continue;
        }
        sheet += QString::fromUtf8(file.readAll());
        sheet += QLatin1Char('\n');
    }
    return sheet;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("WhalePet"));
    QApplication::setOrganizationName(QStringLiteral("WhalePet"));
    QApplication::setApplicationVersion(QString::fromLatin1(WHALEPET_APP_VERSION));
    // P12 冷启动分点（docs/PERFORMANCE.md M12）：秒表在静态初始化期启动，
    // 因此本点包含 Qt 应用对象与平台插件初始化耗时。
    whalepet::startupMark("app-created");

    // EX12：日志落盘。必须在 PetWindow 构造之前安装，才能捕获构造期告警；
    // 数据目录解析与 Database 同源（安装目录 data/ → 用户目录 → 内存），
    // 内存模式下退回用户目录，保证日志总能落盘。
    {
        const whalepet::model::DataLocation location = whalepet::model::DataPaths::resolve();
        QString logRoot = location.directory;
        if (logRoot.isEmpty()) {
            logRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        }
        whalepet::applog::install(logRoot);
        whalepet::startupMark("logging-ready");
    }

    // EX13/O3：单实例门（docs/ROADMAP-EX13.md §1.2）。
    // 位置：日志安装之后（保证留痕可落盘）、创建任何窗口与服务之前。
    // 多开会同时造成：内存翻倍 / 双托盘图标 / 全局热键后注册者失效 / SQLite 并发写。
    // 逃生阀 WHALEPET_ALLOW_MULTI=1 供开发期双开与排障；默认启用单实例。
    whalepet::SingleInstanceGuard instanceGuard;
    if (!qEnvironmentVariableIsSet("WHALEPET_ALLOW_MULTI") && !instanceGuard.tryAcquire()) {
        qInfo() << "[SingleInstance] 已有实例在运行，本进程退出。pid:" << instanceGuard.holderPid();
        return 0;
    }

    // 托盘常驻：关闭窗口不应退出进程，退出统一走菜单/托盘。
    QApplication::setQuitOnLastWindowClosed(false);

    // 必须在 setStyleSheet 之前：Windows 原生样式会忽略部分 QSS 规则，
    // Fusion 让样式表取值确定可预测（接线要求，非外观设计）。
    if (QStyle *fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        app.setStyle(fusion);
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
#endif

    app.setStyleSheet(loadGlobalStyleSheet());
    whalepet::startupMark("qss-loaded");

    // 应用图标（assets/icon/whalepet.ico，随 assets.qrc 内嵌）：
    // 在创建任何窗口之前设置，对话框 / 面板都会继承。
    whalepetInitAssetsResource();
    app.setWindowIcon(QIcon(QStringLiteral(":/icon/whalepet.ico")));
    whalepet::startupMark("assets-ready");

    whalepet::PetWindow window;
    whalepet::startupMark("window-built");
    window.showPet();
    whalepet::startupMark("pet-shown");

    return app.exec();
}
