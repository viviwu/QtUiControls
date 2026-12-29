/**
* @file
* @brief addressbook 示例入口：加载 config/addressbook.json，启动配置驱动的记录管理应用
* @author wuxw
*/

#include "app/record_app.h"

#include <QApplication>
#include <QCoreApplication>

#ifndef ADDRESSBOOK_DEFAULT_CONFIG
#define ADDRESSBOOK_DEFAULT_CONFIG "config/addressbook.json"
#endif

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("RecordFramework"));
    QCoreApplication::setApplicationName(QStringLiteral("addressbook"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    RecordApp recordApp;
    return recordApp.run(app, QStringLiteral(ADDRESSBOOK_DEFAULT_CONFIG));
}
