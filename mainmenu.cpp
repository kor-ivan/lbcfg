#include "mainmenu.h"
#include "commandmanager.h"
#include "configdockwidget.h"
#include "progtextview.h"
#include <QApplication>
#include <QMessageBox>
#include "mainwindow.h"
#include "devicetreedockwidget.h"
#include "discoverdockwidget.h"
#include "logdockwidget.h"
#include <QProcess>
#include <QDir>
#include <QSerialPort>
#include "rtusettingsdialog.h"
#include "settingsdialog.h"
#ifdef Q_OS_LINUX
#include "appsettings.h"
#endif

MainMenu::MainMenu(MainWindow *mainWindow)
    : QObject{mainWindow}, p_mainWindow(mainWindow), p_menuBar(mainWindow->menuBar())
{

    initFileMenu(p_menuBar);
    initEditMenu(p_menuBar);
    initViewMenu(p_menuBar);
    initPlcMenu(p_menuBar);
    initHelpMenu(p_menuBar);

    connect(CommandManager::instance(), &CommandManager::activeDocumentChanged,
            this, &MainMenu::updateMenuState);
}

void MainMenu::updateMenuState(DocumentDockWidget *activeWidget)
{
    if (!activeWidget){
        saveAction->setEnabled(false);
        saveAsAction->setEnabled(false);
        saveAction->setText(tr("&Сохранить"));
        saveAsAction->setText(tr("Сохранить &как..."));
        return;
    }
    const QString name = activeWidget->displayName();
    saveAction->setEnabled(true);
    saveAction->setText(QString(tr("&Сохранить %1")).arg(name));
    saveAsAction->setEnabled(true);
    saveAsAction->setText(QString(tr("Сохранить %1 &как...")).arg(name));
}

void MainMenu::initFileMenu(QMenuBar *menuBar)
{
    QMenu *fileMenu = menuBar->addMenu(tr("&Файл"));

    QAction *newAction = fileMenu->addAction(tr("&Новая конфигурация"));
    newAction->setShortcut(QKeySequence::New);
    connect(newAction, &QAction::triggered, this, &MainMenu::newConfigurationRequested);

    QAction *openAction = fileMenu->addAction(tr("&Открыть..."));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainMenu::openFileRequested);

    saveAction = fileMenu->addAction(tr("&Сохранить"));
    saveAction->setShortcut(QKeySequence::Save);
    saveAction->setEnabled(false);
    connect(saveAction, &QAction::triggered, this, [](){
        if (DocumentDockWidget *document = CommandManager::instance()->getActiveDocument())
            document->saveFile();
    });
    CommandManager::instance()->setSaveAction(saveAction);

    saveAsAction = fileMenu->addAction(tr("Сохранить &как..."));
    saveAsAction->setEnabled(false);
    connect(saveAsAction, &QAction::triggered, this, [](){
        if (DocumentDockWidget *document = CommandManager::instance()->getActiveDocument())
            document->saveFileAs();
    });
    CommandManager::instance()->setSaveAsAction(saveAsAction);

    fileMenu->addSeparator();

#if defined(Q_OS_WIN)

    QAction *openCmdAction = fileMenu->addAction(tr("Открыть консоль cmd..."));
    connect(openCmdAction, &QAction::triggered, this, [](){
        QString lbmbcDir = QCoreApplication::applicationDirPath();
        QDir dir(lbmbcDir);
        if (!dir.exists()) {
            dir.mkpath(".");
        }

        QString nativePath = QDir::toNativeSeparators(lbmbcDir);

        QString program = "cmd.exe";
        QStringList arguments;
        arguments << "/c"
                  << "start"
                  << "cmd.exe"
                  << "/K"
                  << "cd" << "/d" << nativePath;

        QProcess::startDetached(program, arguments, lbmbcDir);
    });

    QAction *openPowerShellAction = fileMenu->addAction(tr("Открыть консоль PowerShell..."));
    connect(openPowerShellAction, &QAction::triggered, this, [](){
        QString lbmbcDir = QCoreApplication::applicationDirPath();
        QDir dir(lbmbcDir);
        if (!dir.exists()) {
            dir.mkpath(".");
        }
        QString nativePath = QDir::toNativeSeparators(lbmbcDir);
        QString program = "cmd.exe";
        QStringList arguments;
        arguments << "/c"
                  << "start"
                  << "powershell.exe"
                  << "-NoExit"
                  << "-Command"
                  << "Set-Location"
                  << "'" + nativePath + "'";

        QProcess::startDetached(program, arguments, lbmbcDir);
    });

#endif // Q_OS_WIN
#ifdef Q_OS_LINUX
    QAction *openTerminalAction = fileMenu->addAction(tr("Открыть терминал..."));
    connect(openTerminalAction, &QAction::triggered, this, [](){
        QString lbmbcDir = QCoreApplication::applicationDirPath();

        // Системный симлинк Debian/Ubuntu на дефолтный терминал системы
        QString program = "/usr/bin/x-terminal-emulator";
        QStringList arguments;
        arguments << "--working-directory" << lbmbcDir;
        QProcess::startDetached(program, arguments, lbmbcDir);
    });
    QAction *openTerminalLbAction = fileMenu->addAction(tr("Открыть терминал logicbox..."));
    connect(openTerminalLbAction, &QAction::triggered, this, [](){
        QDir repoDir(AppSettings::firmwareRepositoryRoot());
        repoDir.cd("../bin");
        QString lbmbcDir = repoDir.absolutePath();

        // Системный симлинк Debian/Ubuntu на дефолтный терминал системы
        QString program = "/usr/bin/x-terminal-emulator";
        QStringList arguments;
        arguments << "--working-directory" << lbmbcDir;
        QProcess::startDetached(program, arguments, lbmbcDir);
    });
    connect(fileMenu, &QMenu::aboutToShow, this, [openTerminalLbAction](){
        if (AppSettings::firmwareRepositoryRoot().isEmpty())
            openTerminalLbAction->setEnabled(false);
        else
            openTerminalLbAction->setEnabled(true);
    });
#endif
    fileMenu->addSeparator();
    QAction *exitAction = fileMenu->addAction(tr("&Выход"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, qApp, &QCoreApplication::quit);
}

void MainMenu::initEditMenu(QMenuBar *menuBar)
{
    editMenu = menuBar->addMenu(tr("&Правка"));
    connect(editMenu, &QMenu::aboutToShow, this, &MainMenu::onEditMenuAboutToShow);
}

void MainMenu::initViewMenu(QMenuBar *menuBar)
{
    viewMenu = menuBar->addMenu(tr("&Вид"));

    treeAct = viewMenu->addAction(tr("Дерево устройств"));
    treeAct->setCheckable(true);
    connect(treeAct, &QAction::triggered, this, [this]() {
        if (p_mainWindow->getTreeDock() && p_mainWindow->getTreeDock()->isVisible()) {
            p_mainWindow->getTreeDock()->close(); // Закрываем (и уничтожаем благодаря WA_DeleteOnClose)
        } else {
            auto* dock = p_mainWindow->createTreeDockWidget(); // Создаем заново или открываем
            dock->show();
            dock->raise();
        }
    });

    discAct = viewMenu->addAction(tr("Поиск устройств"));
    discAct->setCheckable(true);
    connect(discAct, &QAction::triggered, this, [this]() {
        if (p_mainWindow->getDiscoverDock() && p_mainWindow->getDiscoverDock()->isVisible()) {
            p_mainWindow->getDiscoverDock()->close();
        } else {
            auto* dock = p_mainWindow->createDiscoverDockWidget();
            dock->show();
            dock->raise();
        }
    });

    logAct = viewMenu->addAction(tr("Логи"));
    logAct->setCheckable(true);
    connect(logAct, &QAction::triggered, this, [this](){
        if (p_mainWindow->getLogDock() && p_mainWindow->getLogDock()->isVisible())
            p_mainWindow->getLogDock()->close();
        else{
            auto *dock = p_mainWindow->createLogDockWidget();
            dock->show();
            dock->raise();
        }
    });

    viewMenu->addSeparator();

    watchMenu = new QMenu(tr("Watch"), viewMenu);
    viewMenu->addMenu(watchMenu);

    createWatch = new QAction(tr("Создать новый"), this);
    createWatch->setShortcut(QKeySequence("Ctrl+W"));
    watchMenu->addAction(createWatch);
    connect(createWatch, &QAction::triggered, this, [this](){
        static QAtomicInt counter(0);
        plc::CommandContext ctx;
        ctx.name = QString(tr("new %1")).arg(counter.fetchAndAddRelaxed(1) + 1);
        WatchDockWidget* watch = p_mainWindow->createWatchDockWidget(ctx);
        watch->show();
        watch->raise();
        watch->setFocus();
    });

    confMenu = new QMenu(tr("Открытые конфигурации"), viewMenu);
    confMenu->setEnabled(false);
    viewMenu->addMenu(confMenu);

    progMenu = new QMenu(tr("Открытые программы"), viewMenu);
    progMenu->setEnabled(false);
    viewMenu->addMenu(progMenu);

    connect(viewMenu, &QMenu::aboutToShow, this, &MainMenu::onViewMenuAboutToShow);
}

void MainMenu::initPlcMenu(QMenuBar *menuBar)
{
    plcMenu = menuBar->addMenu(tr("&ПЛК"));
    connect(plcMenu, &QMenu::aboutToShow, this, &MainMenu::onPlcMenuAboutToShow);
}


void MainMenu::initHelpMenu(QMenuBar *menuBar)
{
    QMenu *helpMenu = menuBar->addMenu(tr("&Справка"));

    QAction *aboutAct = helpMenu->addAction(tr("&О программе..."));
    aboutAct->setStatusTip(tr("Показать информацию о приложении"));

    connect(aboutAct, &QAction::triggered, this, [this]() {
        QMessageBox *aboutBox = new QMessageBox(p_mainWindow);
        aboutBox->setAttribute(Qt::WA_DeleteOnClose);
        aboutBox->setWindowTitle(tr("О программе lbcfg"));
        aboutBox->setIcon(QMessageBox::Information);

        aboutBox->setTextInteractionFlags(Qt::TextSelectableByMouse);

        QString styledVersion = QString("<span style='color: #0066cc; font-weight: bold; cursor: text;'>%1</span>")
                                    .arg(QCoreApplication::applicationVersion());

        QString infoText = QString(tr("<h3>Конфигуратор ПЛК %1</h3>"
                                      "<p>Версия %2</p>"
                                      "<p>Программа предназначена для сканирования устройств, "
                                      "редактирования файлов конфигурации YAML/YML и безопасной "
                                      "загрузки прошивок в ПЛК.</p>"
                                      "<p>Данное программное обеспечение использует библиотеку Qt, "
                                      "распространяемую на условиях лицензии GNU Lesser General Public License (LGPL) версии 3. "
                                      "Вы имеете право пересобирать приложение с измененной версией библиотеки Qt в соответствии с условиями LGPLv3.</p>"
                                      "<p>Подробную информацию о лицензии Qt можно найти в меню 'О библиотеке Qt'.</p>"))
                               .arg(QCoreApplication::organizationName(), styledVersion);

        aboutBox->setText(infoText);
        aboutBox->show();

    });

    QAction *aboutQtAct = helpMenu->addAction(tr("О библиотеке &Qt..."));

    connect(aboutQtAct, &QAction::triggered, this, [this]() {
        QMessageBox::aboutQt(p_mainWindow, tr("О библиотеке Qt"));
    });
}

void MainMenu::onEditMenuAboutToShow()
{
    editMenu->clear();
    QList<QAction*> actions = activeTextActions();

    if (actions.isEmpty()) {
        QAction *emptyAct = editMenu->addAction(tr("Нет активного редактора"));
        emptyAct->setEnabled(false);
        // return;
    }
    else
    {
        for (QAction *act : std::as_const(actions))
            editMenu->addAction(act);
    }

    editMenu->addSeparator();

    QAction *firmwareRepositoryAction =
        editMenu->addAction(
        tr("Репозиторий прошивок..."));

    firmwareRepositoryAction->setStatusTip(
        tr("Изменить корневой каталог репозитория LogicBox с папкой firmware"));

    connect(
        firmwareRepositoryAction,
        &QAction::triggered,
        this,
        [this]() {
            p_mainWindow->editFirmwareRepositorySettings();
        });

    QAction *firmwareReposiporyUpdate = editMenu->addAction(tr("Сканировать репозиторий..."));
    firmwareReposiporyUpdate->setStatusTip(tr("Сканировать репозиторий прошивок после git pull"));
    connect(firmwareReposiporyUpdate, &QAction::triggered, this, [this](){
        CommandManager::instance()->getFirmwareAnalyzer()->update();
        p_mainWindow->getTreeDock()->reloadFirmwareRepositoryFromSettings();
    });

    editMenu->addSeparator();
    plcManager *mgr = plcManager::instanse();
    const bool rtuEnabled = (mgr->connectionMode() == plcManager::ConnectionMode::RTUMode);
    QAction *rtuModeAct = editMenu->addAction(tr("RTU режим"));
    rtuModeAct->setCheckable(true);
    rtuModeAct->setChecked(rtuEnabled);
    connect(rtuModeAct, &QAction::toggled, this, [mgr](bool checked) {
        mgr->setConnectionMode(checked ? plcManager::ConnectionMode::RTUMode
                                       : plcManager::ConnectionMode::TCPMode);
    });

    QMenu *rs485Menu = editMenu->addMenu(tr("Параметры RS-485"));
    rs485Menu->setEnabled(rtuEnabled);
    if (rtuEnabled) {
        const auto &profiles = mgr->rtuProfiles();
        const auto currentProfileIt = mgr->currentProfileIt();

        for (auto it = profiles.cbegin(); it != profiles.cend(); ++it) {
            const QString label = DiscoverDockWidget::formatRtuProfile(*it);
            QAction *profAct = rs485Menu->addAction(label);
            profAct->setCheckable(true);
            profAct->setChecked(it == currentProfileIt);
            connect(profAct, &QAction::triggered, this, [mgr, it]() {
                mgr->setCurrentProfileIt(it);
            });
        }

        rs485Menu->addSeparator();
        QAction *editProfilesAct = rs485Menu->addAction(tr("Настроить..."));
        connect(editProfilesAct, &QAction::triggered, this, [this, mgr]() {
            RtuSettingsDialog dlg(p_mainWindow);
            if (dlg.exec() == QDialog::Accepted) {
                mgr->reloadRtuProfiles();
            }
        });
    }

    QMenu *portMenu = editMenu->addMenu(tr("Порт"));
    portMenu->setEnabled(rtuEnabled);
    if (rtuEnabled) {
        mgr->refreshSerialPorts();
        const auto &ports = mgr->serialPorts();
        const auto currentPortIt = mgr->currentPortIt();

        if (ports.isEmpty()) {
            QAction *noPortsAct = portMenu->addAction(tr("Нет доступных портов"));
            noPortsAct->setEnabled(false);
        }else{
            for (auto it = ports.cbegin(); it != ports.cend(); ++it) {
                const QString label = it->description().isEmpty()
                ? it->portName()
                : QString("%1 (%2)").arg(it->portName(), it->description());
                QAction *pAct = portMenu->addAction(label);
                pAct->setCheckable(true);
                pAct->setChecked(it == currentPortIt);

                connect(pAct, &QAction::triggered, this, [mgr, it]() {
                    mgr->setCurrentPortIt(it);
                });
            }
        }
    }

    editMenu->addSeparator();

    QAction *SettingsAction = editMenu->addAction(tr("Параметры"));
    connect(SettingsAction, &QAction::triggered, this, [this](){
        SettingsDialog dialog(p_mainWindow);
        dialog.exec();
    });
}

void MainMenu::onViewMenuAboutToShow()
{
    treeAct->setChecked(p_mainWindow->getTreeDock() && p_mainWindow->getTreeDock()->isVisible());
    discAct->setChecked(p_mainWindow->getDiscoverDock() && p_mainWindow->getDiscoverDock()->isVisible());
    logAct->setChecked(p_mainWindow->getLogDock() && p_mainWindow->getLogDock()->isVisible());

    auto watchActions = watchMenu->actions();
    for (QAction *action : std::as_const(watchActions)) {
        if (action != createWatch) {
            watchMenu->removeAction(action);
            action->deleteLater(); // Безопасное удаление из памяти Qt
        }
    }

    confMenu->clear();
    auto openWatch = p_mainWindow->getWatchDocks();

    if (!openWatch.isEmpty()){

        for (auto *watch : std::as_const(openWatch)){
            QAction *watchAct = watchMenu->addAction(watch->getPlcName());

            if (CommandManager::instance()->getActiveWatchDockWidget() == watch){
                watchAct->setCheckable(true);
                watchAct->setChecked(true);
            }

            connect(watchAct, &QAction::triggered, this, [watch](){
                watch->show();
                watch->raise();
                watch->setFocus();
            });
        }
    }

    QList<ConfigDockWidget*> openConf = p_mainWindow->getConfigDocks();

    if (!openConf.isEmpty()) {
        confMenu->setEnabled(true);

        for (ConfigDockWidget *dock : std::as_const(openConf)) {
            QAction *docAct = confMenu->addAction(dock->getPlcName());

            // Если этот файл сейчас редактируется (активен) — ставим галочку
            if (CommandManager::instance()->getActiveDocument() == dock) {
                docAct->setCheckable(true);
                docAct->setChecked(true);
            }

            // По клику переключаемся на этот файл
            connect(docAct, &QAction::triggered, this, [dock]() {
                dock->show();
                dock->raise();
                dock->setFocus();
            });
        }
    }else{
        confMenu->setEnabled(false);
    }

    progMenu->clear();
    QList<ProgTextView*> openProg = p_mainWindow->getProgDocks();

    if (!openProg.isEmpty()) {
        progMenu->setEnabled(true);

        for (ProgTextView *dock : std::as_const(openProg)) {
            QAction *docAct = progMenu->addAction(dock->displayName());

            // Если этот файл сейчас редактируется (активен) — ставим галочку
            if (CommandManager::instance()->getActiveDocument() == dock) {
                docAct->setCheckable(true);
                docAct->setChecked(true);
            }

            // По клику переключаемся на этот файл
            connect(docAct, &QAction::triggered, this, [dock]() {
                dock->show();
                dock->raise();
                dock->setFocus();
            });
        }
    } else {
        progMenu->setEnabled(false);
    }
}

void MainMenu::onPlcMenuAboutToShow()
{
    plcMenu->clear();

    if (logMenu)
        logMenu->deleteLater();
    logMenu = new QMenu(tr("Запросить лог у..."), plcMenu);
    connect(logMenu, &QMenu::aboutToShow, this, [this](){
        const auto &ldmap = plcManager::instanse()->getldmap();
        for (auto it = ldmap.begin(); it != ldmap.end(); ++it){
            auto ctx = plcManager::instanse()->getctx(it.key(), it.value().name);
            CommandManager::instance()->getLogMenu(ctx, logMenu, it.value().name);
        }
    });
    if (connectMenu)
        connectMenu->deleteLater();
    connectMenu = new QMenu(tr("Подключиться к..."), plcMenu);


    QAction *discoverAction = plcMenu->addAction(tr("Сканироавть"));
    connect(discoverAction, &QAction::triggered, this, [this](){
        if (!p_mainWindow->getDiscoverDock().get()){
            auto dock = p_mainWindow->createDiscoverDockWidget();
            dock->show();
            dock->raise();
            dock->setFocus();
        }
        plcManager::instanse()->startDiscover();
    });

    QAction *confAction = CommandManager::instance()->getConfAction();
    DocumentDockWidget *active = CommandManager::instance()->getActiveDocument();
    if (confAction && active){

        // confAction->setText(QString("Сконфигурировать %1")
        //                         .arg(active->getPlcName()));
        plcMenu->addAction(confAction);
    }
    else{
        confAction = plcMenu->addAction(tr("Сконфигурировать"));
        confAction->setEnabled(false);
    }

    plcMenu->addMenu(logMenu);
    if (p_mainWindow->getDiscoverDock().get())
    {
        const auto &ldmap = plcManager::instanse()->getldmap();
        if (!ldmap.isEmpty())
            logMenu->setEnabled(true);
        else
            logMenu->setEnabled(false);
    }else
        logMenu->setEnabled(false);

    plcMenu->addMenu(connectMenu);
    auto watchDocks = p_mainWindow->getWatchDocks();
    if (!watchDocks.isEmpty()){
        connectMenu->setEnabled(true);
        QList<WatchDockWidget*> connectedWatch;
        for (auto w : std::as_const(watchDocks)) {
            QAction *wA = connectMenu->addAction(w->getPlcName());
            if (w->isConnected()){
                wA->setCheckable(true);
                wA->setChecked(true);
                connectedWatch.append(w);
            }
            connect(wA, &QAction::triggered, this, [w](){
                w->toggleConnection();
            });
        }
        if (!connectedWatch.isEmpty()){
            auto disconnectAll = connectMenu->addAction(tr("Отключить все"));
            connect(disconnectAll, &QAction::triggered, this, [connectedWatch](){
                for (auto w : connectedWatch)
                    w->toggleConnection();
            });
        }
    }else{
        connectMenu->setEnabled(false);
    }
}

QList<QAction *> MainMenu::activeTextActions() const
{
    // Запрашиваем у Медиатора просто активный виджет
    DocumentDockWidget *active = CommandManager::instance()->getActiveDocument();
    if (!active) return QList<QAction*>();

    return active->textActions();
}
