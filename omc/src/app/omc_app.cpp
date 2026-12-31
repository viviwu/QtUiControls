/**
* @file
* @brief OmcApp 实现：命令行解析、登录会话循环与离线截图
* @author wuxw
*/

#include "app/omc_app.h"

#include "app/omc_config.h"
#include "app/omc_store.h"
#include "net/omc_api_client.h"
#include "net/omc_remote_repository.h"
#include "qu_input_dialog.h"
#include "qu_notice_dialog.h"
#include "storage/record_repository.h"
#include "view/login_window.h"
#include "view/omc_main_window.h"
#include "view/omc_module_page.h"
#include "view/omc_theme.h"
#include "view/record_edit_dialog.h"
#include "view/role_permission_dialog.h"
#include "view/site_manager_dialog.h"
#include "viewmodel/record_view_model.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QDate>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QJsonObject>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QRegularExpression>
#include <QTextStream>
#include <QTimer>

namespace {

OmcSite preferredSite(const OmcConfig &config)
{
    const QString lastIp = QSettings().value(QStringLiteral("lastSiteIp")).toString();
    for (const OmcSite &site : config.sites) {
        if (site.ip == lastIp)
            return site;
    }
    return config.sites.isEmpty() ? OmcSite{QStringLiteral("QW"), QStringLiteral("127.0.0.1")} : config.sites.first();
}

OmcSite siteForHost(const OmcConfig &config, const QString &host)
{
    for (const OmcSite &site : config.sites) {
        if (site.ip == host)
            return site;
    }
    return OmcSite{QStringLiteral("自定义站点"), host};
}

/// 由接口登录结果组装界面使用的登录用户（角色名称按权限编号映射）
OmcUser userFromClient(const OmcApiClient &client, const QString &fallbackUsername)
{
    OmcUser user;
    user.username = client.username().isEmpty() ? fallbackUsername : client.username();
    user.password.clear();
    user.name = client.displayName().isEmpty() ? user.username : client.displayName();
    if (client.hasPermission(10000))
        user.role = QStringLiteral("系统管理员");
    else if (client.hasPermission(10001))
        user.role = QStringLiteral("业务运营人员");
    else
        user.role = QStringLiteral("管理员");
    return user;
}

} // namespace

int OmcApp::run(QApplication &app, const QString &defaultConfigPath)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSizeF(13.0);
    app.setFont(font);

    QCoreApplication::setOrganizationName(QStringLiteral("CSCO"));
    QCoreApplication::setApplicationName(QStringLiteral("omc"));
    QCoreApplication::setApplicationVersion(QStringLiteral("2.0.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/brand/csco-logo-mark.png")));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("CSP-OMC 运营运维管理端（不接入行情 API）"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption(QCommandLineOption(QStringList() << QStringLiteral("c") << QStringLiteral("config"),
                                        QStringLiteral("应用配置文件（JSON）"), QStringLiteral("path"),
                                        defaultConfigPath));
    parser.addOption(QCommandLineOption(QStringList() << QStringLiteral("d") << QStringLiteral("data-dir"),
                                        QStringLiteral("本地仓储数据目录（默认写入应用数据目录）"), QStringLiteral("dir")));
#ifdef FAKE_DATA_MODE
    parser.addOption(QCommandLineOption(QStringLiteral("no-seed"),
                                        QStringLiteral("FAKE_DATA_MODE：本地数据文件不存在时不写入示例数据")));
#endif
    parser.addOption(QCommandLineOption(QStringLiteral("host"),
                                        QStringLiteral("直接以指定站点 IP 在线登录并进入主窗口（配合 --user / --password）"),
                                        QStringLiteral("ip")));
    parser.addOption(QCommandLineOption(QStringLiteral("user"),
                                        QStringLiteral("配合 --host：登录账号（默认取配置中的首个账号）"),
                                        QStringLiteral("name")));
    parser.addOption(QCommandLineOption(QStringLiteral("password"),
                                        QStringLiteral("配合 --host：登录密码"), QStringLiteral("pwd")));
    parser.addOption(QCommandLineOption(QStringLiteral("online-check"),
                                        QStringLiteral("配合 --host：在线校验全部模块查询与系统配置临时记录增改删后退出")));
    parser.addOption(QCommandLineOption(QStringLiteral("shot"),
                                        QStringLiteral("将主窗口渲染为 PNG 后退出"), QStringLiteral("path")));
    parser.addOption(QCommandLineOption(QStringLiteral("shot-module"),
                                        QStringLiteral("配合 --shot：截图前打开指定模块标签页"), QStringLiteral("key")));
    parser.addOption(QCommandLineOption(QStringLiteral("shot-login"),
                                        QStringLiteral("将登录窗口渲染为 PNG 后退出"), QStringLiteral("path")));
    parser.addOption(QCommandLineOption(QStringLiteral("shot-dialog"),
                                        QStringLiteral("打开指定弹窗并渲染为 PNG 后退出"), QStringLiteral("path")));
    parser.addOption(QCommandLineOption(QStringLiteral("dialog-module"),
                                        QStringLiteral("配合 --shot-dialog：弹窗所属模块 key"), QStringLiteral("key")));
    parser.addOption(QCommandLineOption(QStringLiteral("dialog-kind"),
                                        QStringLiteral("配合 --shot-dialog：edit | permissions | password | site"),
                                        QStringLiteral("kind"), QStringLiteral("edit")));
    parser.addOption(QCommandLineOption(QStringLiteral("autotest"),
                                        QStringLiteral("运行内置端到端自测后退出")));
    parser.addOption(QCommandLineOption(QStringLiteral("theme"),
                                        QStringLiteral("界面配色：system（跟随系统）| light（典雅白）| dark（时尚黑）"),
                                        QStringLiteral("mode")));
    parser.process(app);

    if (parser.isSet(QStringLiteral("theme"))) {
        bool themeOk = false;
        const OmcTheme::Mode requested = OmcTheme::modeFromKey(parser.value(QStringLiteral("theme")), &themeOk);
        if (themeOk)
            OmcTheme::setMode(requested, false); // 命令行仅本次生效，不覆盖用户保存的偏好
        else
            qWarning().noquote() << QStringLiteral("未知主题参数：%1（可选 system / light / dark）")
                                        .arg(parser.value(QStringLiteral("theme")));
    }
    OmcTheme::apply(&app);

    const bool headless = parser.isSet(QStringLiteral("autotest")) || parser.isSet(QStringLiteral("shot"))
        || parser.isSet(QStringLiteral("shot-login")) || parser.isSet(QStringLiteral("shot-dialog"));
    // --online-check 也按无界面处理：出错直接打印，不弹出阻塞的模态提示框
    const bool quietErrors = headless || parser.isSet(QStringLiteral("online-check"));
    auto reportError = [quietErrors](const QString &message) {
        if (quietErrors)
            qCritical().noquote() << message;
        else
            QMessageBox::critical(nullptr, QStringLiteral("CSP-OMC"), message);
    };

    QString configPath = parser.value(QStringLiteral("config"));
    if (configPath.isEmpty())
        configPath = defaultConfigPath;
    if (!configPath.isEmpty() && !QFileInfo::exists(configPath)) {
        const QString fallback = QDir(QCoreApplication::applicationDirPath())
                                     .filePath(QStringLiteral("config/") + QFileInfo(configPath).fileName());
        if (QFileInfo::exists(fallback))
            configPath = fallback;
    }
    if (configPath.isEmpty()) {
        reportError(QStringLiteral("未指定配置文件，请使用 --config <path>"));
        return 1;
    }

    OmcConfig config;
    QString error;
    if (!OmcConfig::loadFromFile(configPath, &config, &error)) {
        reportError(error);
        return 1;
    }
    app.setApplicationVersion(config.version);

    if (parser.isSet(QStringLiteral("autotest")))
        return runAutoTest(config);

    QString dataDir = parser.value(QStringLiteral("data-dir"));
    if (dataDir.isEmpty()) {
        dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (dataDir.isEmpty())
            dataDir = QDir::current().filePath(QStringLiteral("omc-data"));
        if (!QDir().mkpath(dataDir)) {
            reportError(QStringLiteral("无法创建数据目录：%1").arg(dataDir));
            return 1;
        }
    } else if (!QDir().mkpath(dataDir)) {
        reportError(QStringLiteral("无法创建数据目录：%1").arg(dataDir));
        return 1;
    }
    bool seed = true;
#ifdef FAKE_DATA_MODE
    seed = !parser.isSet(QStringLiteral("no-seed"));
#endif
    const QString host = parser.value(QStringLiteral("host")).trimmed();
    const QString loginUser = parser.value(QStringLiteral("user")).trimmed().isEmpty()
        ? (config.users.isEmpty() ? QStringLiteral("admin") : config.users.first().username)
        : parser.value(QStringLiteral("user")).trimmed();
    const QString loginPassword = parser.value(QStringLiteral("password"));

    if (headless) {
        return runScreenshots(app, config, dataDir, seed, parser.value(QStringLiteral("shot-login")),
                              parser.value(QStringLiteral("shot")),
                              parser.value(QStringLiteral("shot-module")),
                              parser.value(QStringLiteral("shot-dialog")),
                              parser.value(QStringLiteral("dialog-module")),
                              parser.value(QStringLiteral("dialog-kind")),
                              host, loginUser, loginPassword);
    }

    if (config.users.isEmpty() || config.sites.isEmpty()) {
        reportError(QStringLiteral("配置缺少管理员账号或登录站点"));
        return 1;
    }

    OmcApiClient apiClient;
#ifdef FAKE_DATA_MODE
    apiClient.enableFakeData(&config, dataDir, seed);
#endif

    // 运行一个主窗口会话，返回是否需要回到登录窗口（主动退出登录或会话失效）
    auto runWindowSession = [&](OmcStore &store, const OmcUser &user, const OmcSite &site, bool online) {
        OmcMainWindow window(&config, &store, user, site);
        bool wantsLogout = false;
        bool expiredShown = false;
        QObject::connect(&window, &OmcMainWindow::logoutRequested, &window, [&window, &wantsLogout]() {
            wantsLogout = true;
            window.close();
        });
        if (online) {
            QObject::connect(&apiClient, &OmcApiClient::sessionExpired, &window,
                             [&window, &wantsLogout, &expiredShown]() {
                                 if (expiredShown)
                                     return;
                                 expiredShown = true;
                                 wantsLogout = true;
                                 window.setConfirmationsEnabled(false);
                                 QUNoticeDialog::alert(&window, QStringLiteral("登录会话已失效"),
                                                       QStringLiteral("当前登录会话已失效，请重新登录。"),
                                                       QStringLiteral("重新登录"));
                                 window.close();
                             });
        }
        window.show();
        app.exec();
        return wantsLogout;
    };

    // --host：命令行直接在线登录并进入主窗口（自动化验证 / 快捷启动）
    if (!host.isEmpty()) {
        if (loginPassword.isEmpty()) {
            reportError(QStringLiteral("使用 --host 在线登录时请通过 --password 提供登录密码"));
            return 1;
        }
        apiClient.setHost(host);
        const OmcApiResponse response = apiClient.login(loginUser, loginPassword);
        if (!response.ok()) {
            reportError(QStringLiteral("登录站点 %1 失败：%2").arg(host, response.message()));
            return 1;
        }
        OmcStore store(&config, dataDir, seed);
        store.setApiClient(&apiClient);
        if (parser.isSet(QStringLiteral("online-check"))) {
            const int result = runOnlineCheck(config, store);
            apiClient.logout();
            return result;
        }
        runWindowSession(store, userFromClient(apiClient, loginUser), siteForHost(config, host), true);
        apiClient.logout();
        return 0;
    }

    while (true) {
        LoginWindow login(&config, &apiClient);
        if (login.exec() != QDialog::Accepted)
            return 0;

        OmcStore store(&config, dataDir, seed);
        store.setApiClient(&apiClient);
        const bool wantsLogout = runWindowSession(store, login.user(), login.site(), true);
        apiClient.logout();
        if (!wantsLogout)
            break;
    }
    return 0;
}

int OmcApp::runScreenshots(QApplication &app, const OmcConfig &config, const QString &dataDir, bool seed,
                           const QString &shotLoginPath, const QString &shotPath, const QString &shotModule,
                           const QString &shotDialogPath, const QString &dialogModule,
                           const QString &dialogKind, const QString &host, const QString &user,
                           const QString &password)
{
    if (!shotLoginPath.isEmpty()) {
        LoginWindow login(&config);
        login.show();
        bool saved = false;
        QTimer::singleShot(350, &app, [&]() {
            saved = login.grab().save(shotLoginPath);
            if (!saved)
                qCritical().noquote() << QStringLiteral("登录窗口截图保存失败：%1").arg(shotLoginPath);
            app.quit();
        });
        app.exec();
        return saved ? 0 : 2;
    }

    OmcApiClient apiClient;
    OmcStore store(&config, dataDir, seed);
    const OmcUser defaultUser = config.users.isEmpty()
        ? OmcUser{QStringLiteral("admin"), QString(), QStringLiteral("系统管理员"), QStringLiteral("超级管理员")}
        : config.users.first();
    QString effectiveHost = host;
    QString loginUser = user;
    QString loginPassword = password;
    bool online = false;
#ifdef FAKE_DATA_MODE
    apiClient.enableFakeData(&config, dataDir, seed);
    if (loginUser.trimmed().isEmpty())
        loginUser = defaultUser.username;
    else
        loginUser = loginUser.trimmed();
    if (loginPassword.isEmpty()) {
        for (const OmcUser &configured : config.users) {
            if (configured.username == loginUser) {
                loginPassword = configured.password;
                break;
            }
        }
    }
    if (effectiveHost.trimmed().isEmpty())
        effectiveHost = preferredSite(config).ip;
    apiClient.setHost(effectiveHost);
    const OmcApiResponse fakeResponse = apiClient.login(loginUser, loginPassword);
    if (!fakeResponse.ok()) {
        qCritical().noquote() << QStringLiteral("模拟数据登录失败：%1").arg(fakeResponse.message());
        return 3;
    }
    store.setApiClient(&apiClient);
    online = true;
#else
    online = !host.isEmpty();
    if (online) {
        apiClient.setHost(host);
        const OmcApiResponse response = apiClient.login(loginUser, loginPassword);
        if (!response.ok()) {
            qCritical().noquote() << QStringLiteral("在线登录失败（%1）：%2").arg(host, response.message());
            return 3;
        }
        store.setApiClient(&apiClient);
    }
#endif
    const OmcUser currentUser = online ? userFromClient(apiClient, loginUser) : defaultUser;
    const OmcSite currentSite = online ? siteForHost(config, effectiveHost) : preferredSite(config);
    OmcMainWindow window(&config, &store, currentUser, currentSite);
    window.setConfirmationsEnabled(false);
    window.show();
    if (!shotModule.isEmpty())
        window.openModule(shotModule);

    bool ok = true;
    QTimer::singleShot(480, &app, [&]() {
        if (!shotPath.isEmpty()) {
            if (!window.grab().save(shotPath)) {
                qCritical().noquote() << QStringLiteral("主窗口截图保存失败：%1").arg(shotPath);
                ok = false;
            }
        }
        if (shotDialogPath.isEmpty()) {
            app.quit();
            return;
        }

        QDialog *dialog = nullptr;
        const QString moduleKey = dialogModule.isEmpty()
            ? (dialogKind == QLatin1String("permissions") ? QStringLiteral("adminuser_role")
                                                           : QStringLiteral("indi_trader"))
            : dialogModule;
        const OmcModuleDef *def = config.module(moduleKey);

        if (dialogKind == QLatin1String("permissions")) {
            const QString key = def ? moduleKey : QStringLiteral("adminuser_role");
            OmcModulePage *page = window.openModule(key);
            QJsonObject record;
            if (page && page->viewModel() && page->viewModel()->currentRecord())
                record = *page->viewModel()->currentRecord();
            auto *dlg = new RolePermissionDialog(record.value(QStringLiteral("name")).toString(),
                                                 config.permissions.value(key),
                                                 RolePermissionDialog::parseIds(record.value(QStringLiteral("permission_ids")).toString()),
                                                 &window);
            dlg->show();
            dialog = dlg;
        } else if (dialogKind == QLatin1String("password")) {
            auto *dlg = new QUInputDialog(&window);
            dlg->setMode(QUInputDialog::Mode::Password);
            dlg->setTitle(QStringLiteral("重置登录密码"));
            dlg->setLabelText(QStringLiteral("为「林晓雯」设置新的登录密码，长度不少于 6 位。"));
            dlg->setMinimumLength(6);
            dlg->show();
            dialog = dlg;
        } else if (dialogKind == QLatin1String("site")) {
            auto *dlg = new SiteManagerDialog(config.sites, &window);
            dlg->show();
            dialog = dlg;
        } else if (def) {
            OmcModulePage *page = window.openModule(moduleKey);
            QJsonObject record;
            if (page && page->viewModel() && page->viewModel()->currentRecord())
                record = *page->viewModel()->currentRecord();
            auto *dlg = new RecordEditDialog(def->schema, RecordEditDialog::Mode::Edit, &window);
            dlg->setConfirmationsEnabled(false);
            dlg->setDeleteVisible(def->canDelete);
            dlg->setReadOnlyView(!def->canEdit);
            dlg->setRecord(record);
            dlg->show();
            dialog = dlg;
        }

        QTimer::singleShot(360, &app, [&, dialog]() {
            if (dialog) {
                if (!dialog->grab().save(shotDialogPath)) {
                    qCritical().noquote() << QStringLiteral("弹窗截图保存失败：%1").arg(shotDialogPath);
                    ok = false;
                }
                dialog->close();
            }
            app.quit();
        });
    });
    app.exec();
    return ok ? 0 : 2;
}

int OmcApp::runOnlineCheck(const OmcConfig &config, OmcStore &store)
{
    int passed = 0;
    int failed = 0;
    QTextStream out(stdout);
    auto check = [&](bool condition, const QString &name) {
        if (condition) {
            ++passed;
            out << QStringLiteral("  [ OK ] %1").arg(name) << Qt::endl;
        } else {
            ++failed;
            out << QStringLiteral("  [FAIL] %1").arg(name) << Qt::endl;
        }
    };

    const QString today = QDate::currentDate().toString(QStringLiteral("yyyyMMdd"));
    out << QStringLiteral("==> 在线模块查询校验（%1 个模块）").arg(config.modules.size()) << Qt::endl;
    for (const OmcModuleDef &def : config.modules) {
        RecordRepository *repo = store.repository(def.key);
        if (!repo) {
            check(false, QStringLiteral("%1 打开仓储：%2").arg(def.key, store.errorFor(def.key)));
            continue;
        }
        RecordQuery query;
        query.offset = 0;
        query.limit = 20;
        query.dateField = def.api.dateField;
        if (def.api.dateRange) {
            query.beginDate = QStringLiteral("20230101");
            query.endDate = today;
        }
        QString error;
        const RecordPage page = repo->queryPage(query, &error);
        check(error.isEmpty(), QStringLiteral("%1 查询（%2）%3")
                                   .arg(def.key, def.api.listPath,
                                        error.isEmpty() ? QStringLiteral(" rows=%1 total=%2")
                                                              .arg(page.rows.size())
                                                              .arg(page.totalCount)
                                                        : QStringLiteral("：") + error));
    }

    // 带字段条件查询：一次返回全部匹配、忽略分页
    if (RecordRepository *orderRepo = store.repository(QStringLiteral("order"))) {
        RecordQuery query;
        query.limit = 20;
        query.dateField = QStringLiteral("create_time");
        query.beginDate = QStringLiteral("20230101");
        query.endDate = today;
        query.filters.insert(QStringLiteral("symbol"), QStringLiteral("000001.SZ"));
        QString error;
        const RecordPage page = orderRepo->queryPage(query, &error);
        check(error.isEmpty() && !page.rows.isEmpty() && page.totalCount == page.rows.size()
                  && page.rows.size() > 20,
              QStringLiteral("order 按 symbol 条件查询一次返回全部匹配（%1 条）").arg(page.rows.size()));
    }

    // 服务端分页：offset/limit 直接作为接口参数，每次翻页都是独立的在线请求
    if (RecordRepository *orderRepo = store.repository(QStringLiteral("order"))) {
        RecordQuery first;
        first.limit = 5;
        first.offset = 0;
        first.dateField = QStringLiteral("create_time");
        first.beginDate = QStringLiteral("20230101");
        first.endDate = today;
        RecordQuery second = first;
        second.offset = 5;
        auto idOf = [](const RecordPage &page) {
            return page.rows.isEmpty()
                ? qint64(-1)
                : page.rows.first().value(QStringLiteral("id")).toVariant().toLongLong();
        };
        QString error;
        const RecordPage page1 = orderRepo->queryPage(first, &error);
        const bool firstOk = error.isEmpty();
        const RecordPage page2 = orderRepo->queryPage(second, &error);
        check(firstOk && error.isEmpty() && page1.rows.size() == 5 && page2.rows.size() == 5
                  && idOf(page1) != idOf(page2) && page1.totalCount == page2.totalCount
                  && page1.totalCount > 10,
              QStringLiteral("order 服务端分页 offset=0/5 limit=5 返回不同页（首条 %1 / %2，total=%3）")
                  .arg(idOf(page1))
                  .arg(idOf(page2))
                  .arg(page1.totalCount));
        check(page1.rows.size() == 5 && page2.rows.size() == 5 && page1.totalCount > 10,
              QStringLiteral("order 分页仅返回当页 5 条记录（未整表拉取）"));
        static const QRegularExpression isoTime(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2}"));
        const QString createTime = page1.rows.isEmpty()
            ? QString()
            : page1.rows.first().value(QStringLiteral("create_time")).toString();
        const QString updateTime = page1.rows.isEmpty()
            ? QString()
            : page1.rows.first().value(QStringLiteral("update_time")).toString();
        check(isoTime.match(createTime).hasMatch() && isoTime.match(updateTime).hasMatch(),
              QStringLiteral("order 17 位数字时间戳解析为 ISO 时间（create_time=%1，update_time=%2）")
                  .arg(createTime, updateTime));
    }

    // 证券交易规则：接口要求必须带 stock_code
    if (RecordRepository *secRepo = store.repository(QStringLiteral("sec_info"))) {
        RecordQuery query;
        query.limit = 20;
        query.filters.insert(QStringLiteral("stock_code"), QStringLiteral("000001"));
        QString error;
        const RecordPage page = secRepo->queryPage(query, &error);
        check(error.isEmpty() && !page.rows.isEmpty(),
              QStringLiteral("sec_info 按 stock_code 条件查询命中 %1 条%2")
                  .arg(page.rows.size())
                  .arg(error.isEmpty() ? QString() : QStringLiteral("：") + error));
    }

    // 角色权限读取（权限配置弹窗回填）
    if (RecordRepository *roleRepo = store.repository(QStringLiteral("adminuser_role"))) {
        if (auto *remote = dynamic_cast<OmcRemoteRepository *>(roleRepo)) {
            RecordQuery query;
            query.limit = 1;
            QString error;
            const RecordPage page = remote->queryPage(query, &error);
            const qint64 roleId = page.rows.isEmpty()
                ? 0
                : page.rows.first().value(QStringLiteral("id")).toVariant().toLongLong();
            const QList<int> ids = remote->fetchRolePermissionIds(roleId, &error);
            check(roleId > 0 && error.isEmpty(),
                  QStringLiteral("adminuser_role 读取角色 %1 的权限编号（%2 项）%3")
                      .arg(roleId)
                      .arg(ids.size())
                      .arg(error.isEmpty() ? QString() : QStringLiteral("：") + error));
        }
    }

    // 系统配置模块：临时记录新增 / 修改 / 删除（校验写接口与动作清理）
    if (RecordRepository *configRepo = store.repository(QStringLiteral("config"))) {
        QJsonObject record;
        record.insert(QStringLiteral("module_name"), QStringLiteral("OMC_ONLINE_CHECK"));
        record.insert(QStringLiteral("instance_name"), QStringLiteral("tmp"));
        record.insert(QStringLiteral("config_item_name"), QStringLiteral("autotest"));
        record.insert(QStringLiteral("config_item_value"), QStringLiteral("1"));
        record.insert(QStringLiteral("description"), QStringLiteral("临时校验记录，可安全删除"));
        QString error;
        const std::optional<QJsonObject> inserted = configRepo->insert(record, &error);
        check(inserted.has_value(), QStringLiteral("config 新增临时记录%1")
                                        .arg(error.isEmpty() ? QString() : QStringLiteral("：") + error));
        if (inserted) {
            const qint64 id = inserted->value(QStringLiteral("id")).toVariant().toLongLong();
            QJsonObject updated = *inserted;
            updated.insert(QStringLiteral("description"), QStringLiteral("临时校验记录（已修改）"));
            const std::optional<QJsonObject> after = configRepo->update(updated, &error);
            check(after.has_value()
                      && after->value(QStringLiteral("description")).toString()
                          == QStringLiteral("临时校验记录（已修改）"),
                  QStringLiteral("config 修改临时记录%1")
                      .arg(error.isEmpty() ? QString() : QStringLiteral("：") + error));
            check(configRepo->remove(id, &error), QStringLiteral("config 删除临时记录%1")
                                                      .arg(error.isEmpty() ? QString() : QStringLiteral("：") + error));
        }
    }

    out << QStringLiteral("OMC online check: %1 passed, %2 failed").arg(passed).arg(failed) << Qt::endl;
    return failed == 0 ? 0 : 4;
}
