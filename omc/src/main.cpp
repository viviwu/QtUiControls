/**
* @file
* @brief OMC 客户端入口：加载配置并启动应用
* @author wuxw
*/

#include "app/omc_app.h"

#include <QApplication>
#include <QResource>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    Q_INIT_RESOURCE(omc_resources);
    OmcApp omcApp;
    return omcApp.run(app, QStringLiteral(OMC_DEFAULT_CONFIG));
}
