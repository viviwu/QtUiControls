/**
* @file
* @brief RecordApp：通用记录管理应用入口（命令行参数、配置加载、存储选择、截图与自测）
* @author wuxw
*/

#pragma once

#include <QString>

class QApplication;
struct RecordConfig;

/**
 * @brief 配置驱动的通用记录管理应用
 *
 * 业务入口只需提供默认配置文件路径，即可获得完整的表格 / 表单 / 搜索 / CRUD / 持久化能力。
 */
class RecordApp {
public:
    int run(QApplication &app, const QString &defaultConfigPath);

private:
    int runAutoTest(const RecordConfig &config);
};
