#include "mainwindow.h"
#include "version.h"
#include <QDockWidget>
#include <QStatusBar>
#include <QFileDialog>
#include <QApplication>
#include <QHelpEvent>
#include <QToolTip>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QDir>
#include <QTranslator>
#include <QLibraryInfo>
#include "firmwarewidget.h"
#include "devicetreedockwidget.h"
#include "discoverdockwidget.h"
#include "configdockwidget.h"
#include "progtextview.h"
#include "plcmanager.h"
#include "mainmenu.h"
#include "logdockwidget.h"
#include "watchdockwidget.h"
#include "commandmanager.h"
#include "firmwarerepositorydialog.h"
#include "appsettings.h"
#include "statusbadgelabel.h"
#include "connectionstatuslabel.h"

// === КЛАСС РЕАЛИЗАЦИИ (PIMPL) ===
class MainWindowPrivate {
public:
    MainWindow *q_ptr;
    MainWindowPrivate(MainWindow *q) : q_ptr(q) {}

    plcManager *lbplc = nullptr;
    QPointer<DeviceTreeDockWidget> treeDock = nullptr;
    QPointer<DiscoverDockWidget> discoverDock = nullptr;
    QPointer<LogDockWidget> logDock = nullptr;
    QMap<QString, ConfigDockWidget*> configDocks;
    QMap<QString, ProgTextView*> progDocks;
    QMap<QString, WatchDockWidget*> watchDocks;
    MainMenu *menu = nullptr;
    FirmwareWidget *fwWidget = nullptr;
    firmwareAnalyzer *repo = nullptr;
    QMetaObject::Connection scanConnection;

    ConfigDockWidget* CreateConfDockWidget(const QString &key, const QString &name);
    ProgTextView* OpenProgramFile(const QString &filePath);
    void CreateConfig(const plc::CommandContext &ctx, const QString &content = {});
    QList<QDockWidget*> getDocksInArea(Qt::DockWidgetArea area) const;
    void tabifyDockWidgetTo(QDockWidget *dock, Qt::DockWidgetArea area);
    void checkTreeAndStartScan(const plc::CommandContext &ctx);
    void setupStatusLabel(QLabel* label, bool active, const QString& text, const QString& tooltip);

};

// === РЕАЛИЗАЦИЯ ПРИВАТНЫХ МЕТОДОВ (из MainWindowPrivate) ===
ConfigDockWidget *MainWindowPrivate::CreateConfDockWidget(const QString &key, const QString &name)
{
    ConfigDockWidget* dock = nullptr;
    if (configDocks.contains(key)) {
        dock = configDocks[key];
    } else {
        dock = new ConfigDockWidget(name, q_ptr);
        dock->setAttribute(Qt::WA_DeleteOnClose);

        configDocks.insert(key, dock);
        tabifyDockWidgetTo(dock, Qt::RightDockWidgetArea);
        const auto tabBars = q_ptr->findChildren<QTabBar *>();
        for (QTabBar *tabBar : tabBars) {
            tabBar->installEventFilter(q_ptr);
        }

        QObject::connect(dock, &ConfigDockWidget::pathChanged,
                CommandManager::instance(), &CommandManager::confPathChanged);

        QObject::connect(dock, &ConfigDockWidget::isTasksRecived,
                         CommandManager::instance(), &CommandManager::confIsTasksRecived);


        QObject::connect(dock, &QObject::destroyed, q_ptr, [this, key, dock]() {
            debugApp() << "destroy ConfDockWidget: "<<key;
            configDocks.remove(key);
            CommandManager::instance()->resetActiveDocument(dock);
            // Если это был последний док, разрываем соединение
            if (configDocks.isEmpty() && scanConnection) {
                QObject::disconnect(scanConnection);
                scanConnection = QMetaObject::Connection();
            }
        });
        if (!scanConnection) {
            scanConnection = QObject::connect(lbplc, &plcManager::confCompleted, q_ptr, [this](const plc::CommandContext &ctx){
                this->checkTreeAndStartScan(ctx);
                if (lbplc->connectionMode() == plcManager::ConnectionMode::RTUMode && ctx.rtu.addr != -1){
                    if (treeDock)
                        treeDock->updateRtuSettings(ctx);
                }
            });
        }
    }
    return dock;
}

void MainWindowPrivate::CreateConfig(const plc::CommandContext &ctx, const QString &content)
{
    ConfigDockWidget* dock = CreateConfDockWidget(ctx.ipv6str(), ctx.name);
    dock->setConfig(content);
    dock->show();
    dock->raise();
    // dock->setFocus();
}

ProgTextView *MainWindowPrivate::OpenProgramFile(const QString &filePath)
{
    const QString key = QFileInfo(filePath).absoluteFilePath();
    ProgTextView *dock = progDocks.value(key, nullptr);
    if (!dock) {
        dock = new ProgTextView(QFileInfo(key).fileName(), q_ptr);
        if (!dock->openFile(key)) {
            delete dock;
            return nullptr;
        }
        dock->setAttribute(Qt::WA_DeleteOnClose);
        progDocks.insert(key, dock);
        tabifyDockWidgetTo(dock, Qt::RightDockWidgetArea);

        QObject::connect(dock, &QObject::destroyed, q_ptr, [this, key, dock]() {
            debugApp() << "destroy ProgTextView: " << key;
            progDocks.remove(key);
            CommandManager::instance()->resetActiveDocument(dock);
        });
    }

    dock->show();
    dock->raise();
    dock->setFocus();
    return dock;
}

QList<QDockWidget *> MainWindowPrivate::getDocksInArea(Qt::DockWidgetArea area) const
{
    QList<QDockWidget*> result;

    // 1. Находим вообще все QDockWidget, принадлежащие главному окну
    QList<QDockWidget*> allDocks = q_ptr->findChildren<QDockWidget*>();

    // 2. Фильтруем их по текущей области
    for (QDockWidget *dock : std::as_const(allDocks)) {
        if (dock && q_ptr->dockWidgetArea(dock) == area) {
            result.append(dock);
        }
    }

    return result;
}

void MainWindowPrivate::tabifyDockWidgetTo(QDockWidget *dock, Qt::DockWidgetArea area)
{
    QList<QDockWidget*> areaDocks = getDocksInArea(area);

    QDockWidget* targetForTab = nullptr;
    for (QDockWidget* d : std::as_const(areaDocks)) {
        if (d->isVisible()) {
            targetForTab = d;
            break;
        }
    }

    if (targetForTab) {
        q_ptr->tabifyDockWidget(targetForTab, dock);
    } else {
        q_ptr->addDockWidget(area, dock);
    }
}

void MainWindowPrivate::checkTreeAndStartScan(const plc::CommandContext &ctx)
{
    if(!(treeDock->containsName(ctx.name)))
        lbplc->scanDevice(ctx);
}

void MainWindowPrivate::setupStatusLabel(QLabel* label, bool active, const QString& text, const QString& tooltip) {
    label->setText(text);
    label->setToolTip(tooltip);

    if (active) {
        label->setStyleSheet(
            "QLabel {"
            "  background-color: #D4EDDA;"
            "  color: #155724;"
            "  border: 1px solid #C3E6CB;"
            "  padding: 0px 6px;"
            "  border-radius: 3px;"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "}"
            );
    } else {
        label->setStyleSheet(
            "QLabel {"
            "  padding: 2px 8px;"
            "  border-radius: 3px;"
            "  color: #6c757d;"
            "  background-color: transparent;" // Явно сбрасываем фон и рамку
            "  border: none;"
            "}"
            );
    }
}

// === РЕАЛИЗАЦИЯ КЛАССА MAINWINDOW (ОСНОВНОЙ ИНТЕРФЕЙС) ===

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
    p(new MainWindowPrivate(this))
{
    setWindowIcon(QIcon(QStringLiteral(":/config/resources/logo.ico")));
    p->repo = new firmwareAnalyzer(this, AppSettings::firmwareRepositoryRoot());

    resize(1280, 720);

    QWidget* dummy = new QWidget(this);
    setCentralWidget(dummy);
    dummy->hide(); // Скрываем, чтобы доки сомкнулись в центре

    CommandManager::instance()->setFirmwareAnalyzer(p->repo);

    p->lbplc = plcManager::instanse();
    createTreeDockWidget();
    createDiscoverDockWidget();
    setDockNestingEnabled(true);
    connect(this, &QMainWindow::tabifiedDockWidgetActivated,
            CommandManager::instance(), &CommandManager::checkDockWidget);
    createLogDockWidget();

    // 1. Создаем главное меню
    p->menu = new MainMenu(this);

    connect(p->menu, &MainMenu::openFileRequested, this, [this](){
        QString filePath = QFileDialog::getOpenFileName(this, tr("Открыть конфигурацию"), "", tr("YAML Files (*.yaml *.yml);;All Files (*)"));
        if (!filePath.isEmpty()) {
            QString fileName = QFileInfo(filePath).fileName();
            ConfigDockWidget* dock = p->CreateConfDockWidget(filePath, fileName);

            if (!dock->openFile(filePath)) {
                QMessageBox::critical(this, tr("Ошибка"), tr("Не удалось открыть файл"));
                delete dock;
                return;
            }
            dock->show();
            dock->raise();
            dock->setFocus();
        }
    });

    connect(p->menu, &MainMenu::newConfigurationRequested, this, [this]{
        ConfigDockWidget* dock = p->CreateConfDockWidget(QUuid::createUuid().toString(), tr("noname"));
        dock->show();
        dock->raise();
        dock->setFocus();
    });
    // Создаем строку состояния (Status Bar)
    QStatusBar *statusBar = this->statusBar();

    auto *connectionStatusLabel = new ConnectionStatusLabel(this);
    statusBar->addPermanentWidget(connectionStatusLabel);

    auto *repStatusLabel = new StatusBadgeLabel(this);
    statusBar->addPermanentWidget(repStatusLabel);

    connect(p->repo, &firmwareAnalyzer::updated, this, [this, repStatusLabel, statusBar](const QString &hash) {
        const bool hasHash = !hash.isEmpty();
        const QString text = hasHash ? QString("logicbox: %1").arg(hash) : QString("logicbox: %1").arg(tr("Not found"));
        const QString tip = hasHash ? p->repo->path() : tr("Репозиторий прошивок не настроен");
        statusBar->showMessage(tr("Репозиторий прошивок обновлен"), 3000);
        repStatusLabel->setStatus(hasHash, text, tip);
    });
    p->repo->update();

    statusBar->showMessage(tr("Программа готова к работе"), 5000);

    auto *watchStatusLabel = new StatusBadgeLabel(this);
    statusBar->addPermanentWidget(watchStatusLabel);

    connect(p->lbplc, &plcManager::activeWatchChanged, this, [this, watchStatusLabel](const QStringList &keys) {
        int count = keys.size();
        bool hasConnections = count > 0;
        QString text = hasConnections ? QString(tr("Connected: %1")).arg(count) : tr("No Connections");
        QString tip = hasConnections ? keys.join("\n") : tr("No active watch lists");
        watchStatusLabel->setStatus(hasConnections, text, tip);
    });
    emit p->lbplc->activeWatchChanged(p->lbplc->activeWatchKeys());


    p->fwWidget = new FirmwareWidget(this);
    statusBar->addPermanentWidget(p->fwWidget);


    connect(p->lbplc, &plcManager::firmwareStarted, this, [this]
            (const plc::CommandContext &ctx, const QString &message){
                logApp()<<QString(tr("Firmware started for: %1; name = %2")).arg(ctx.ipv6str(),ctx.name);
                this->statusBar()->showMessage(message);
                p->fwWidget->setFormat(tr("Прошивка: %p%"));
                p->fwWidget->setIndeterminate(false);
                p->fwWidget->setStageToolTip(message);
                p->fwWidget->setProgress(0);
                p->fwWidget->showStatus();
            });
    connect(p->lbplc, &plcManager::firmwareProgressChanged,
            p->fwWidget, &FirmwareWidget::setProgress);

    connect(p->lbplc, &plcManager::firmwareFinished,
            p->fwWidget, &FirmwareWidget::resetAndHide);

    connect(p->lbplc, &plcManager::toolchainOperationStarted, this,
            [this](plcManager::ToolchainOperation operation) {
                p->fwWidget->showStatus();
                p->fwWidget->setStopVisible(operation == plcManager::ToolchainOperation::Install);
                p->fwWidget->setIndeterminate(true);
                switch (operation) {
                case plcManager::ToolchainOperation::Install:
                    p->fwWidget->setFormat(tr("Подготовка…"));
                    p->fwWidget->setStageToolTip(tr("Установка тулчейна: подготовка…"));
                    break;
                case plcManager::ToolchainOperation::Verify:
                    p->fwWidget->setFormat(tr("Проверка…"));
                    p->fwWidget->setStageToolTip(tr("Проверка тулчейна…"));
                    break;
                case plcManager::ToolchainOperation::Remove:
                    p->fwWidget->setFormat(tr("Удаление…"));
                    p->fwWidget->setStageToolTip(tr("Удаление тулчейна…"));
                    break;
                case plcManager::ToolchainOperation::None:
                    break;
                }
            });

    connect(p->lbplc, &plcManager::toolchainStageChanged, this,
            [this](lbtoolchain::Stage stage) {
                switch (stage) {
                case lbtoolchain::Stage::Checking:
                    p->fwWidget->setIndeterminate(true);
                    p->fwWidget->setFormat(tr("Подготовка…"));
                    p->fwWidget->setStageToolTip(tr("Установка тулчейна: подготовка…"));
                    break;
                case lbtoolchain::Stage::Downloading:
                    p->fwWidget->setIndeterminate(false);
                    p->fwWidget->setFormat(tr("Загрузка: %p%"));
                    p->fwWidget->setStageToolTip(tr("Загрузка архива тулчейна: 0%"));
                    p->fwWidget->setProgress(0);
                    break;
                case lbtoolchain::Stage::Hashing:
                    p->fwWidget->setIndeterminate(false);
                    p->fwWidget->setFormat(tr("Проверка архива: %p%"));
                    p->fwWidget->setStageToolTip(tr("Проверка SHA-256 архива: 0%"));
                    p->fwWidget->setProgress(0);
                    break;
                case lbtoolchain::Stage::Unpacking:
                    p->fwWidget->setIndeterminate(true);
                    p->fwWidget->setFormat(tr("Распаковка…"));
                    p->fwWidget->setStageToolTip(tr("Распаковка архива тулчейна…"));
                    break;
                case lbtoolchain::Stage::Validating:
                    p->fwWidget->setIndeterminate(true);
                    p->fwWidget->setFormat(tr("Проверка…"));
                    p->fwWidget->setStageToolTip(tr("Проверка тулчейна…"));
                    break;
                case lbtoolchain::Stage::Committing:
                    p->fwWidget->setIndeterminate(true);
                    p->fwWidget->setFormat(tr("Завершение…"));
                    p->fwWidget->setStageToolTip(tr("Установка тулчейна: завершение…"));
                    break;
                case lbtoolchain::Stage::Idle:
                case lbtoolchain::Stage::Done:
                case lbtoolchain::Stage::Failed:
                case lbtoolchain::Stage::Cancelled:
                    break;
                }
            });

    connect(p->lbplc, &plcManager::toolchainProgressChanged, this,
            [this](qint64 received, qint64 total) {
                const lbtoolchain::Stage stage = p->lbplc->toolchainStage();
                if (stage != lbtoolchain::Stage::Downloading
                    && stage != lbtoolchain::Stage::Hashing)
                    return;
                const int percent = total > 0
                    ? static_cast<int>((received * 100) / total)
                    : 0;
                const int clamped = qBound(0, percent, 100);
                if (stage == lbtoolchain::Stage::Downloading) {
                    p->fwWidget->setStageToolTip(
                        tr("Загрузка архива тулчейна: %1%").arg(clamped));
                } else {
                    p->fwWidget->setStageToolTip(
                        tr("Проверка SHA-256 архива: %1%").arg(clamped));
                }
                p->fwWidget->setProgress(clamped);
            });

    connect(p->lbplc, &plcManager::toolchainOperationFinished, this,
            [this](plcManager::ToolchainOperation, bool, bool, const QString &) {
                p->fwWidget->resetAndHide();
            });

    connect(p->lbplc, &plcManager::errorOccurred, this, [this](const QString &msg){
        this->statusBar()->showMessage(msg);
    });
    connect(p->lbplc, &plcManager::eventOccurred, this, [this](const QString &msg){
        this->statusBar()->showMessage(msg, 5000);
    });
    connect(p->lbplc, &plcManager::warningOccurred, this, [this](const QString &title, const QString &msg){
        QMessageBox::warning(this, title, msg);
    });
    QObject::connect(p->lbplc, &plcManager::configReceived, this, [this](const plc::CommandContext &ctx, const QString &content) {
        p->CreateConfig(ctx, content);
    });

    connect(p->fwWidget, &FirmwareWidget::stopButtonPressed, this, [this](){
        if (p->lbplc->isToolchainCancellable()) {
            debugApp() << "Cancel toolchain install button pressed";
            p->lbplc->cancelToolchain();
            return;
        }
        debugApp() << "Stop firmware button pressed";
        p->lbplc->stopFirmware();
    });

    connect(p->lbplc, &plcManager::logStarted, this, &MainWindow::createLogDockWidget);
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event); // Обязательно вызываем базу
    // Теперь размеры окна уже реальные (800x600)
    int totalWidth = this->width();

    // Задаем пропорции 1/3 и 2/3
    resizeDocks({p->treeDock, p->discoverDock}, {totalWidth/3, 2*totalWidth/3}, Qt::Horizontal);

    int totalHeight = this->height();
    if (p->discoverDock && p->logDock) {
        resizeDocks({p->discoverDock.get(), p->logDock.get()}, {totalHeight - 150, 150}, Qt::Vertical);
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // Проверяем, что событие происходит на панели вкладок
    QTabBar *tabBar = qobject_cast<QTabBar*>(watched);
    if (tabBar && event->type() == QEvent::ToolTip) {
        QHelpEvent *helpEvent = static_cast<QHelpEvent*>(event);
        // Определяем индекс вкладки, на которую указывает курсор
        int index = tabBar->tabAt(helpEvent->pos());
        if (index != -1) {
            QString tabText = tabBar->tabText(index);
            // Ищем документ, соответствующий этой вкладке
            for (ConfigDockWidget *dock : std::as_const(p->configDocks)) {
                if (dock && dock->windowTitle() == tabText) {
                    QString filePath = dock->getCurrentFilePath();
                    if (!filePath.isEmpty()) {
                        // Выводим подсказку на экран в глобальных координатах курсора
                        QToolTip::showText(helpEvent->globalPos(), filePath, tabBar);
                    } else {
                        // Если пути нет, принудительно скрываем подсказку
                        QToolTip::hideText();
                    }
                    return true; // Сообщаем Qt, что событие полностью обработано
                }
            }
        }
        // Если это вкладка "Discover" или любой другой не наш док, скрываем старый текст
        QToolTip::hideText();
    }
    return QMainWindow::eventFilter(watched, event);
}

MainWindow::~MainWindow() {}

QPointer<DeviceTreeDockWidget> MainWindow::getTreeDock() const
{
    return p->treeDock.get();
}

QPointer<DiscoverDockWidget> MainWindow::getDiscoverDock() const
{
    return p->discoverDock.get();
}



DeviceTreeDockWidget *MainWindow::createTreeDockWidget()
{
    if (p->treeDock)
        return p->treeDock.get();
    p->treeDock = new DeviceTreeDockWidget(this);
    p->treeDock->setAttribute(Qt::WA_DeleteOnClose); // Чтобы док уничтожался при нажатии на крестик
    p->treeDock->setWindowTitle("Device Tree");
    p->treeDock->setAllowedAreas(Qt::AllDockWidgetAreas);

    connect(CommandManager::instance(), &CommandManager::requestFlash, this, [this]
            (const plc::CommandContext &ctx){
                QString filePath = QFileDialog::getOpenFileName(
                    this,
                    tr("Загрузить прошивку ..."),
                    "",
                    tr("LogicBox Firmware (*.bin *.bin.xz *.xz);;BIN Files (*.bin);;XZ compressed (*.xz);;All Files (*)"));
                if (!filePath.isEmpty()) {
                    p->lbplc->startFirmware(ctx, filePath,
                                            tr("Загрузка уже выполняется, дождитесь окончания"),
                                            QString(tr("Загрузка прошивки в %1 ...")).arg(ctx.displayName()));
                }
            });
    connect(p->treeDock, &DeviceTreeDockWidget::requestFlashAll, this, [this]
            (const plc::CommandContext &ctx, const QStringList &otaSlots, const bool pathRequest){
        QString filePath;
        if (pathRequest)
            filePath = QFileDialog::getExistingDirectory(this, tr("Выберите директорию для прошивки ..."), "", QFileDialog::DontResolveSymlinks);
        else
            filePath = AppSettings::firmwareRepositoryRoot();
                if (!filePath.isEmpty()) {
                    p->lbplc->startFirmwareAll(ctx, filePath,
                                               tr("Загрузка уже выполняется, дождитесь окончания"),
                                               QString(tr("Загрузка прошивки в %1 ...")).arg(ctx.displayName()), otaSlots);
                }
            });
    connect(p->treeDock, &DeviceTreeDockWidget::requestFboot, this, [this]
            (const plc::CommandContext &ctx){
                QString filePath = QFileDialog::getOpenFileName(this, tr("Загрузить fboot ..."), "", tr("Fboot Files (*.fboot);;All Files (*)"));
                if (!filePath.isEmpty()) {
                    p->lbplc->startFirmware(ctx, filePath,
                                            tr("Загрузка уже выполняется, дождитесь окончания"),
                                            QString(tr("Загрузка fboot в %1 ...")).arg(ctx.displayName()),
                                            "fboot");
                }
            });
    connect(p->treeDock, &DeviceTreeDockWidget::requestUpdate,
            p->lbplc, &plcManager::scanDevice);
    connect(p->treeDock, &DeviceTreeDockWidget::requestConfig,
            p->lbplc, &plcManager::requestConfig);
    connect(p->treeDock, &DeviceTreeDockWidget::requestProgramFile,
            this, [this](const QString &filePath) {
                if (!p->OpenProgramFile(filePath)) {
                    QMessageBox::warning(this, tr("Ошибка"),
                                         tr("Не удалось открыть файл программы:\n%1").arg(filePath));
                }
            });

    connect(p->lbplc, &plcManager::scanCompleted, this, [this]
            (const plc::CommandContext &ctx, const QMap<qsizetype, lbprocess::scaninfo> &scanData){
        if (!p->treeDock)
            createTreeDockWidget();
        // qDebug() << "into scanCompleted.." << ctx.ipv6;
        p->treeDock->updateDevice(ctx, scanData);
        p->treeDock->show();
        p->treeDock->raise();
        p->treeDock->setFocus();
    });

    connect(CommandManager::instance(), &CommandManager::requestUpdatePath,
            p->treeDock, &DeviceTreeDockWidget::updatePath);

    connect(CommandManager::instance(), &CommandManager::requestUpdateTask,
            p->treeDock, &DeviceTreeDockWidget::updateTask);

    p->tabifyDockWidgetTo(p->treeDock, Qt::LeftDockWidgetArea);

    return p->treeDock.get();
}

DiscoverDockWidget *MainWindow::createDiscoverDockWidget()
{
    if (p->discoverDock)
        return p->discoverDock.get();
    p->discoverDock = new DiscoverDockWidget(this);
    p->discoverDock->setAttribute(Qt::WA_DeleteOnClose);
    p->discoverDock->setWindowTitle("Discover");
    p->discoverDock->setAllowedAreas(Qt::AllDockWidgetAreas);
    connect(p->discoverDock, &DiscoverDockWidget::newConfig,
            this, [this] (const plc::CommandContext &ctx){
                p->CreateConfig(ctx);
            }
            );
    connect(p->discoverDock, &DiscoverDockWidget::deviceSelected,
            p->lbplc, &plcManager::scanDevice);
    connect(p->discoverDock, &DiscoverDockWidget::requestConfig,
            p->lbplc, &plcManager::requestConfig);

    p->tabifyDockWidgetTo(p->discoverDock, Qt::RightDockWidgetArea);
    return p->discoverDock.get();
}

LogDockWidget *MainWindow::createLogDockWidget()
{
    if (p->logDock) return p->logDock.get();

    p->logDock = new LogDockWidget(this);
    addDockWidget(Qt::RightDockWidgetArea, p->logDock.get());

    if (p->getDocksInArea(Qt::RightDockWidgetArea).isEmpty()) {
        splitDockWidget(p->discoverDock.get(), p->logDock.get(), Qt::Vertical);
    }
    p->logDock->setAllowedAreas(Qt::AllDockWidgetAreas);
    connect(p->lbplc, &plcManager::logStarted, p->logDock, &LogDockWidget::onLogStarted);
    connect(p->lbplc, &plcManager::logFinished, p->logDock, &LogDockWidget::onLogFinished);
    connect(p->logDock, &LogDockWidget::stopButtonPressed, p->lbplc, &plcManager::stopLog);
    connect(p->logDock, &QObject::destroyed, p->lbplc, [this](){
        disconnect(p->lbplc, &plcManager::logFinished, p->logDock, &LogDockWidget::onLogFinished);
        p->lbplc->stopLog();
    });

    return p->logDock.get();
}

WatchDockWidget *MainWindow::createWatchDockWidget(const plc::CommandContext &ctx)
{
    WatchDockWidget* dock = nullptr;
    if (p->watchDocks.contains(ctx.name))
        dock = p->watchDocks[ctx.name];
    else{
        dock = new WatchDockWidget(ctx, this);
        dock->setAttribute(Qt::WA_DeleteOnClose);
        // if (!ctx.ipv6str().isEmpty())
        //     dock->setIpv6(ipv6);
        p->watchDocks.insert(ctx.name, dock);
        p->tabifyDockWidgetTo(dock, Qt::LeftDockWidgetArea);

        connect(dock, &QObject::destroyed, this, [this, ctx]() {
            debugApp() << "destroy WatchDockWidget: "<< ctx.name;
            p->watchDocks.remove(ctx.name);
        });
    }
    return dock;
}

void MainWindow::editFirmwareRepositorySettings(const bool whithOutDialog)
{
    QString repositoryRoot;
    if (!whithOutDialog)
    {
        FirmwareRepositoryDialog dialog(this);

        if (dialog.exec() != QDialog::Accepted)
            return;
        // CommandManager::instance()->getFirmwareAnalyzer()->update();

        repositoryRoot =
            dialog.repositoryPath();
    }
    else
        repositoryRoot = AppSettings::firmwareRepositoryRoot();

    p->repo->setPath(repositoryRoot);

    p->repo->update();

    if (repositoryRoot.isEmpty()) {
        if (p->treeDock) {
            p->treeDock->reloadFirmwareRepositoryFromSettings();
        }

        statusBar()->showMessage(
            tr("Путь к репозиторию прошивок сброшен"),
            5000);

        return;
    }

    if (p->treeDock) {
        p->treeDock->reloadFirmwareRepositoryFromSettings();
    }

    statusBar()->showMessage(
        tr("Репозиторий прошивок: %1")
            .arg(QDir::toNativeSeparators(repositoryRoot)),
        5000);
}

QString MainWindow::getLibraryVersion()
{
    return QStringLiteral(APP_VERSION_STRING);
}

void MainWindow::initLanguage(QApplication &app)
{
    QString currentLang = AppSettings::getAppLanguage();
    if (currentLang == QStringLiteral("system")) {
        currentLang = QLocale::system().name().left(2);
        if (currentLang != QStringLiteral("ru") && currentLang != QStringLiteral("en")) {
            currentLang = QStringLiteral("en");
        }
    }
    // 1. Загрузка системных переводов Qt (ОК, Отмена и т.д.)
    if (currentLang != QStringLiteral("en")) {
        QTranslator *qtTranslator = new QTranslator(&app);
        QString qtBaseFileName = QString("qtbase_") + currentLang;

        if (qtTranslator->load(qtBaseFileName, QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
            app.installTranslator(qtTranslator);
        }
    }
    if (currentLang == QStringLiteral("none")) {
        return;
    }
    QString translationsDir = QCoreApplication::applicationDirPath() + "/translations";
    // 2. Загрузка перевода самого приложения lbcfg
    QTranslator *appTranslator = new QTranslator(&app);
    if (appTranslator->load(QString("lbcfg_") + currentLang,  translationsDir)) {
        app.installTranslator(appTranslator);
    }
}

QList<ConfigDockWidget *> MainWindow::getConfigDocks() const
{
    return p->configDocks.values();
}

QList<ProgTextView *> MainWindow::getProgDocks() const
{
    return p->progDocks.values();
}

QList<WatchDockWidget *> MainWindow::getWatchDocks() const
{
    return p->watchDocks.values();
}

QPointer<LogDockWidget> MainWindow::getLogDock() const
{
    return p->logDock;
}
