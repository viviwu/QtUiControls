/**
* @file
* @brief RecordApp 实现
* @author wuxw
*/

#include "app/record_app.h"

#include "app/record_config.h"
#include "storage/record_repository.h"
#include "view/record_edit_dialog.h"
#include "view/record_manager_window.h"
#include "view/record_theme.h"
#include "viewmodel/record_view_model.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QJsonObject>
#include <QMessageBox>
#include <QPixmap>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTimer>

namespace {

QString extensionForBackend(StorageBackend backend)
{
    switch (backend) {
    case StorageBackend::Sqlite:
        return QStringLiteral(".db");
    case StorageBackend::Json:
        return QStringLiteral(".json");
    case StorageBackend::Csv:
        return QStringLiteral(".csv");
    }
    return QStringLiteral(".db");
}

} // namespace

int RecordApp::run(QApplication &app, const QString &defaultConfigPath)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSizeF(13.0);
    app.setFont(font);
    app.setStyleSheet(recordManagerStyleSheet());

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("配置驱动的表格 / 表单 / 持久化示例（addressbook）"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption(QCommandLineOption(QStringList() << QStringLiteral("c") << QStringLiteral("config"),
                                        QStringLiteral("字段与存储配置文件（JSON）"), QStringLiteral("path"),
                                        defaultConfigPath));
    parser.addOption(QCommandLineOption(QStringList() << QStringLiteral("s") << QStringLiteral("storage"),
                                        QStringLiteral("存储后端：sqlite | json | csv（默认取配置文件）"),
                                        QStringLiteral("backend")));
    parser.addOption(QCommandLineOption(QStringList() << QStringLiteral("d") << QStringLiteral("data"),
                                        QStringLiteral("数据文件 / 数据库路径（默认写入应用数据目录）"),
                                        QStringLiteral("path")));
    parser.addOption(QCommandLineOption(QStringLiteral("memory"),
                                        QStringLiteral("使用 SQLite 内存数据库（退出后不保留数据）")));
    parser.addOption(QCommandLineOption(QStringLiteral("no-seed"),
                                        QStringLiteral("存储为空时不写入示例数据")));
    parser.addOption(QCommandLineOption(QStringLiteral("shot"),
                                        QStringLiteral("将主窗口渲染为 PNG 后退出"), QStringLiteral("path")));
    parser.addOption(QCommandLineOption(QStringLiteral("shot-dialog"),
                                        QStringLiteral("打开新建 / 编辑弹窗并渲染为 PNG 后退出"),
                                        QStringLiteral("path")));
    parser.addOption(QCommandLineOption(QStringLiteral("dialog-mode"),
                                        QStringLiteral("配合 --shot-dialog：create | edit（默认 edit）"),
                                        QStringLiteral("mode")));
    parser.addOption(QCommandLineOption(QStringLiteral("autotest"),
                                        QStringLiteral("运行内置端到端自测后退出")));
    parser.process(app);

    const bool headless = parser.isSet(QStringLiteral("autotest")) || parser.isSet(QStringLiteral("shot"))
        || parser.isSet(QStringLiteral("shot-dialog"));
    auto reportError = [headless](const QString &message) {
        if (headless) {
            qCritical().noquote() << message;
        } else {
            QMessageBox::critical(nullptr, QStringLiteral("addressbook"), message);
        }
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

    RecordConfig config;
    QString error;
    if (!RecordConfig::loadFromFile(configPath, &config, &error)) {
        reportError(error);
        return 1;
    }

    if (parser.isSet(QStringLiteral("autotest")))
        return runAutoTest(config);

    StorageBackend backend = config.defaultBackend;
    if (parser.isSet(QStringLiteral("storage"))) {
        const QString backendText = parser.value(QStringLiteral("storage"));
        if (!storageBackendFromString(backendText, &backend)) {
            reportError(QStringLiteral("不支持的存储后端：%1（可选 sqlite / json / csv）").arg(backendText));
            return 1;
        }
    }

    QString location;
    if (parser.isSet(QStringLiteral("memory"))) {
        backend = StorageBackend::Sqlite;
        location = QStringLiteral(":memory:");
    } else if (parser.isSet(QStringLiteral("data"))) {
        location = parser.value(QStringLiteral("data"));
    } else {
        QString fileName = config.storageFile;
        if (backend != config.defaultBackend) {
            fileName = QFileInfo(fileName).completeBaseName() + extensionForBackend(backend);
        }
        QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (directory.isEmpty())
            directory = QDir::currentPath();
        if (!QDir().mkpath(directory)) {
            reportError(QStringLiteral("无法创建应用数据目录：%1").arg(directory));
            return 1;
        }
        location = QDir(directory).filePath(fileName);
    }

    const std::unique_ptr<RecordRepository> repository = createRecordRepository(backend);
    if (!repository || !repository->open(location, config.schema, &error)) {
        reportError(error.isEmpty() ? QStringLiteral("无法创建存储后端") : error);
        return 1;
    }

    if (!parser.isSet(QStringLiteral("no-seed")) && !config.seedFile.isEmpty()) {
        if (!QFileInfo::exists(config.seedFile)) {
            reportError(QStringLiteral("示例数据文件不存在：%1").arg(config.seedFile));
            return 1;
        }
        int inserted = 0;
        if (!repository->seedFromJsonFile(config.seedFile, &inserted, &error)) {
            reportError(error);
            return 1;
        }
    }

    qInfo().noquote() << QStringLiteral("配置文件：%1").arg(config.configPath);
    qInfo().noquote() << QStringLiteral("数据存储：%1 → %2").arg(storageBackendName(backend), location);

    RecordViewModel viewModel(repository.get());
    RecordManagerWindow window(&viewModel);
    window.show();

    const QString shotDialogPath = parser.value(QStringLiteral("shot-dialog"));
    if (!shotDialogPath.isEmpty()) {
        const bool createMode = parser.value(QStringLiteral("dialog-mode")).trimmed().toLower()
            == QLatin1String("create");
        bool saved = false;
        QTimer::singleShot(450, &app, [&]() {
            auto *dialog = new RecordEditDialog(
                config.schema,
                createMode ? RecordEditDialog::Mode::Create : RecordEditDialog::Mode::Edit,
                &window);
            dialog->setConfirmationsEnabled(false);
            if (!createMode) {
                const std::optional<QJsonObject> record = viewModel.recordById(viewModel.currentId());
                if (record)
                    dialog->setRecord(*record);
            }
            dialog->show();
            QTimer::singleShot(350, dialog, [&, dialog, shotDialogPath]() {
                saved = dialog->grab().save(shotDialogPath);
                if (!saved)
                    qCritical().noquote() << QStringLiteral("弹窗截图保存失败：%1").arg(shotDialogPath);
                dialog->close();
                app.quit();
            });
        });
        app.exec();
        return saved ? 0 : 2;
    }

    const QString shotPath = parser.value(QStringLiteral("shot"));
    if (!shotPath.isEmpty()) {
        bool saved = false;
        QTimer::singleShot(500, &app, [&]() {
            const QPixmap pixmap = window.grab();
            saved = pixmap.save(shotPath);
            if (!saved)
                qCritical().noquote() << QStringLiteral("截图保存失败：%1").arg(shotPath);
            app.quit();
        });
        app.exec();
        return saved ? 0 : 2;
    }

    return app.exec();
}
