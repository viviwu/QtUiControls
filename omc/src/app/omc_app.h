/**
* @file
* @brief OmcApp：OMC 客户端应用入口（命令行参数、登录流程、数据目录、截图与自测）
* @author wuxw
*/

#pragma once

#include <QString>

class QApplication;
class OmcConfig;
class OmcStore;

/**
 * @brief OMC 客户端应用入口
 *
 * 负责应用样式与字体初始化、配置加载、登录 → 主窗口会话循环、离线截图与内置端到端自测。
 * 本客户端不接入行情 API（quote_api / quote_spi），也不包含行情监测与配额状态栏。
 */
class OmcApp {
public:
    int run(QApplication &app, const QString &defaultConfigPath);

private:
    int runAutoTest(const OmcConfig &config);
    int runOnlineCheck(const OmcConfig &config, OmcStore &store);
    int runScreenshots(QApplication &app, const OmcConfig &config, const QString &dataDir, bool seed,
                       const QString &shotLoginPath, const QString &shotPath, const QString &shotModule,
                       const QString &shotDialogPath, const QString &dialogModule,
                       const QString &dialogKind, const QString &host, const QString &user,
                       const QString &password, bool offline);
};
