#include "devicetreedockwidget.h"
#include <QVBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>
#include <QBrush>
#include <QColor>
#include <QStatusBar>
#include <QIcon>
#include <QStyle>
#include "logmanager.h"
#include "commandmanager.h"
#include "appsettings.h"
#include "mainwindow.h"

namespace {

QIcon fullColorIcon(const QIcon &source)
{
    QIcon result;
    const QList<int> sizes = {16, 20, 24, 32, 48};
    for (int side : sizes) {
        const QPixmap pixmap = source.pixmap(side, side, QIcon::Normal, QIcon::Off);
        if (pixmap.isNull())
            continue;
        for (QIcon::Mode mode : {QIcon::Normal, QIcon::Disabled,
                                 QIcon::Active, QIcon::Selected}) {
            result.addPixmap(pixmap, mode, QIcon::Off);
            result.addPixmap(pixmap, mode, QIcon::On);
        }
    }
    return result;
}

} // namespace


DeviceTreeDockWidget::DeviceTreeDockWidget(QWidget *parent)
    : QDockWidget(tr("Tree View"), parent), lbplc(plcManager::instanse()),
    m_firmwareAnalyzer(CommandManager::instance()->getFirmwareAnalyzer()),
    p_mainWindow(static_cast<MainWindow*>(parent))
{
    QWidget *content = new QWidget(this);
    setWidget(content);
    QVBoxLayout *layout = new QVBoxLayout(content);
    treeView = new QTreeView(this);
    treeModel = new QStandardItemModel(this);
    treeView->setModel(treeModel);
    treeView->setHeaderHidden(true);
    treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    treeView->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(treeView, &QTreeView::customContextMenuRequested,
            this, &DeviceTreeDockWidget::showContextMenu);
    connect(treeView, &QTreeView::expanded,
            this, &DeviceTreeDockWidget::onTreeExpanded);

    layout->addWidget(treeView);
    connect(treeView, &QTreeView::doubleClicked, this,
            [this](const QModelIndex &index){
                if (!index.isValid()) return;
                if (!index.parent().isValid()) {
                    emit requestConfig(index.data(ctxRole).value<plc::CommandContext>());
                    return;
                }

                if (index.data(FileItemRole).toBool()) {
                    const QString filePath = index.data(FilePathRole).toString();
                    if (!filePath.isEmpty())
                        emit requestProgramFile(filePath);
                    return;
                }

                QModelIndex programIndex;
                if (index.data(ProgramItemRole).toBool())
                    programIndex = index;
                else if (index.data(ProgramPathItemRole).toBool())
                    programIndex = index.parent();

                if (!programIndex.isValid())
                    return;

                const QString filePath = programIndex.data(ProgramPathRole).toString();
                if (!filePath.isEmpty())
                    emit requestProgramFile(filePath);
            }
            );
    connect(lbplc, &plcManager::showMessage, this, [this](const QString &title, const QString &message){
        QMessageBox::information(this, title, message);
    });
    connect(lbplc, &plcManager::restartAllCompleted, this, [this]
            (const plc::CommandContext &ctx){
                QMessageBox::information(this, tr("Перезагрузить все"),
                                         QString(tr("Команда на перезагрузку всех модулей %1 отправлена")).arg(ctx.name));
            });

    connect(lbplc, &plcManager::configReceived, this, [this](const plc::CommandContext &ctx, const QString &) {
        if (lbplc->connectionMode() != plcManager::ConnectionMode::RTUMode)
            return;

        if (ctx.name.isEmpty() || containsName(ctx.name))
            return;

        if (QStandardItem *plcRoot = findPlcRoot(ctx.ipv6)) {
            plcRoot -> setData(QVariant::fromValue(ctx), ctxRole);
            plcRoot->setText(ctx.name);
        }
    });
}

void DeviceTreeDockWidget::setFileSearchPatterns(const QStringList &patterns)
{
    m_sourceFileManager.setPatterns(patterns);
    for (int row = 0; row < treeModel->rowCount(); ++row) {
        QStandardItem *plcRoot = treeModel->item(row);
        if (plcRoot)
            rebuildSourceFilesTree(plcRoot);
    }
}

QStringList DeviceTreeDockWidget::fileSearchPatterns() const
{
    return m_sourceFileManager.patterns();
}

void DeviceTreeDockWidget::updateDevice(const plc::CommandContext &ctx, const QMap<qsizetype, lbprocess::scaninfo> &scan)
{
    QStandardItem* plcRoot = findPlcRoot(ctx.ipv6);
    QModelIndex rootIndex;

    // Если не нашли, создаем новый корень
    if (!plcRoot) {
        plcRoot = createPlcRoot(ctx);
        treeModel->appendRow(plcRoot);
        rootIndex = plcRoot->index();
        applyPendingPath(plcRoot, ctx.ipv6);
    } else {
        // Обновляем только модули, сохраняя поддерево TASKS и PathRole.
        for (int row = plcRoot->rowCount() - 1; row >= 0; --row) {
            QStandardItem *child = plcRoot->child(row);
            if (child && (child->data(TaskRootRole).toBool()
                          || child->data(FileRootRole).toBool()))
                continue;
            plcRoot->removeRow(row);
        }
        setPlcRootName(plcRoot, ctx.name);
        rootIndex = plcRoot->index();
    }

    bool allModulesMatch = true;

    // Итерируем по результатам сканирования
    for (auto it = scan.begin(); it != scan.end(); ++it) {
        const auto &info = it.value();
        // Создаем элементы для двух колонок
        QStandardItem *col1 = new QStandardItem(QString("Slot %1: %2").arg(it.key()).arg(info.devtype));
        col1->setData(it.key(), slotRole);
        col1->setData(info.devtype, ModuleTypeRole);
        col1->setData(info.version, InstalledVersionRole);
        col1->setData(true, ModuleItemRole);
        // 2. Делаем их жирными
        QFont boldFont = col1->font();
        boldFont.setBold(true);
        col1->setFont(boldFont);
        if (info.master)
            col1->setText(col1->text() + " [MASTER]");
        // Добавляем их в модель как одну строку перед служебными разделами.
        const int serviceRow = firstServiceRow(plcRoot);
        if (serviceRow >= 0)
            plcRoot->insertRow(serviceRow, col1);
        else
            plcRoot->appendRow(col1);
        // Теперь добавляем подробности ВНУТРЬ (как подветки)
        col1->appendRow(new QStandardItem("MAC: " + info.mac));

        QStandardItem *versionItem =
            new QStandardItem(tr("Version: ") + info.version);
        versionItem->setData(true, VersionInfoRole);
        col1->appendRow(versionItem);

        col1->appendRow(new QStandardItem(tr("Serial: ") + info.data.value(0)));

        if (m_firmwareLoaded || ensureFirmwareRepository())
        {
            if (!updateFirmwareStatus(col1)){
                allModulesMatch = false;
            }
        }else{
            allModulesMatch = false;
        }
    }

    // Красим корень ПЛК и сохраняем состояние во флаг
    updatePlcRootStatus(plcRoot, allModulesMatch);
    // Раскрываем дерево
    treeView->expand(rootIndex);
}

bool DeviceTreeDockWidget::containsName(const QString &name)
{
    for (int i = 0; i < treeModel->rowCount(); ++i) {
        auto *item = treeModel->item(i);
        if (item->text() == name)
            return true;
    }
    return false;
}

void DeviceTreeDockWidget::showContextMenu(const QPoint &pos)
{
    // Получаем индекс элемента, на который кликнули
    QModelIndex index = treeView->indexAt(pos);
    if (!index.isValid()) return;

    if (indexBelongsToFiles(index)) {
        QModelIndex filesIndex = index;
        while (filesIndex.isValid() && !filesIndex.data(FileRootRole).toBool())
            filesIndex = filesIndex.parent();
        const QPersistentModelIndex plcRootIndex(filesIndex.parent());
        const QStandardItem *plcRoot = treeModel->itemFromIndex(filesIndex.parent());

        QMenu menu(this);
        QAction *scanAction = menu.addAction(tr("Сканировать"));
        scanAction->setEnabled(plcRoot && !plcRoot->data(PathRole).toString().isEmpty());
        connect(scanAction, &QAction::triggered, this,
                [this, plcRootIndex]() {
                    if (!plcRootIndex.isValid())
                        return;
                    QStandardItem *rootItem = treeModel->itemFromIndex(plcRootIndex);
                    if (!rootItem)
                        return;
                    rebuildSourceFilesTree(rootItem);
                    refreshProgramPaths(rootItem);
                });
        menu.exec(treeView->viewport()->mapToGlobal(pos));
        return;
    }

    const bool isRoot = !index.parent().isValid();
    const bool isModule = index.data(ModuleItemRole).toBool();

    // MAC / Version / Serial are informational rows,
    // not command targets.
    if (!isRoot && !isModule)
        return;

    plc::CommandContext ctx;
    if (isRoot) {
        // ctx.name = index.data().toString();
        // ctx.ipv6 = index.data(Qt::UserRole).value<QHostAddress>();
        ctx = index.data(ctxRole).value<plc::CommandContext>();
    } else {
        // ctx.name = index.parent().data().toString();
        // ctx.ipv6 = index.parent().data(Qt::UserRole).value<QHostAddress>();
        ctx = index.parent().data(ctxRole).value<plc::CommandContext>();
        ctx.slot = index.data(slotRole).toInt();
    }

    QMenu menu(this);
    const bool rootWithoutSlots = isRoot && !rootHasSlots(index);

    // --- Только для Устройства ---
    if (isRoot) {
        QAction *getConfigAction = menu.addAction(QString(tr("Запросить конфигурацию у %1")).arg(ctx.name));
        QFont font = getConfigAction->font();
        font.setBold(true);
        getConfigAction->setFont(font);
        getConfigAction->setEnabled(!rootWithoutSlots);
        connect(getConfigAction, &QAction::triggered, this, [this, ctx]() {
            emit requestConfig(ctx);
        });

        QAction *update = menu.addAction(tr("Обновить"));
        connect(update, &QAction::triggered, this, [this, ctx](){
            emit requestUpdate(ctx);
        });

        QAction *removeAction = menu.addAction(QString(tr("Удалить %1")).arg(ctx.name));
        connect(removeAction, &QAction::triggered, this, [this, index]() {
            treeModel->removeRow(index.row());
        });

        QAction *restartAll = menu.addAction(tr("Перезагрузить все"));
        restartAll->setEnabled(!rootWithoutSlots);
        connect(restartAll, &QAction::triggered, this,
                [this, ctx](){
                    debugApp()<<tr("Перезагрузить все команда отправлена");
                    lbplc->startRestartAll(ctx);
                });

        QAction *fsformat = menu.addAction(tr("Сбросить к заводским"));
        fsformat->setEnabled(!rootWithoutSlots);
        connect(fsformat, &QAction::triggered, this, [this, ctx](){
            auto reply = QMessageBox::question(this,
                                               tr("Подтверждение сброса"),
                                               QString(tr("Вы уверены, что хотите сбросить устройство %1 к заводским настройкам?")).arg(ctx.name),
                                               QMessageBox::Yes | QMessageBox::No,
                                               QMessageBox::No); // Кнопка по умолчанию
            if (reply == QMessageBox::Yes)
                lbplc->lbc_executeCommand(ctx, {"fsformat"}, "Сброс к заводским", [ctx, this] (const QStringList& res){
                    return QString(tr("%1 сброшено к заводским настройкам. Требуется перезагрузка."))
                        .arg(ctx.name);
                });
        });

        QAction *flashAll = menu.addAction(QString(tr("Прошить все модули %1")).arg(ctx.name));
        flashAll->setEnabled(!rootWithoutSlots);
        connect(flashAll, &QAction::triggered, this, [this, ctx, index](){
            if (AppSettings::getFirmwareIgnoreCPU())
                emit requestFlashAll(ctx, getIgnoreCPUslots(index));
            else
                emit requestFlashAll(ctx);
        });

        QAction *flashAllNeed = menu.addAction(QString(tr("Прошить необходимые модули %1")).arg(ctx.name));
        QStringList need;
        if (AppSettings::getFirmwareIgnoreCPU())
            need = getIgnoreCPUslots(index, getMismatchedSlots(index));
        else
            need = getMismatchedSlots(index);
        if (index.data(PlcUpToDateRole).toBool() || AppSettings::firmwareRepositoryRoot().isEmpty() ||
            need.isEmpty()) {
            flashAllNeed->setEnabled(false);
            if (need.isEmpty() && !index.data(PlcUpToDateRole).toBool())
                flashAllNeed->setStatusTip(tr("Включена опция: Игнорировать процессорный модуль при групповой прошивке"));
        }
        if (rootWithoutSlots)
            flashAllNeed->setEnabled(false);
        connect(flashAllNeed, &QAction::triggered, this, [this, ctx, index, need](){
            emit requestFlashAll(ctx, need, false);
        });

        if (p_mainWindow) {
            // Отслеживаем, над каким пунктом меню сейчас находится курсор мыши
            connect(&menu, &QMenu::hovered, this, [this](QAction *action) {
                if (action && !action->statusTip().isEmpty()) {
                    // Отправляем подсказку в StatusBar главного окна приложения
                    p_mainWindow->statusBar()->showMessage(action->statusTip());
                } else {
                    // Очищаем статус-бар, если у элемента нет подсказки
                    p_mainWindow->statusBar()->clearMessage();
                }
            });
        }

        QAction *fboot = menu.addAction(QString(tr("Загрузить fboot в %1")).arg(ctx.name));
        fboot->setEnabled(!rootWithoutSlots);
        connect(fboot, &QAction::triggered, this, [this, ctx](){
            emit requestFboot(ctx);
        });

        QAction *nofboot = menu.addAction(QString(tr("Удалить fboot в %1")).arg(ctx.name));
        nofboot->setEnabled(!rootWithoutSlots);
        connect(nofboot, &QAction::triggered, this, [this, ctx]() {
            lbplc->lbc_executeCommand(ctx, {"nofboot"}, tr("Удалить fboot"), [ctx](const QStringList&) {
                return QString(tr("Команда на удаление fboot %1 отправлена")).arg(ctx.displayName());
            });
        });
    }

    menu.addSeparator();
    QAction *uptimeAction = CommandManager::instance()->getUptimeAction(ctx, &menu);
    QAction *restartAction = CommandManager::instance()->getRestartAction(ctx, &menu);
    QAction *flashAction = CommandManager::instance()->getFlashAction(ctx, &menu);
    menu.addSeparator();

    QMenu *logMenu = CommandManager::instance()->getLogMenu(ctx, &menu);

    if (rootWithoutSlots) {
        uptimeAction->setEnabled(false);
        restartAction->setEnabled(false);
        flashAction->setEnabled(false);
        logMenu->menuAction()->setEnabled(false);
        logMenu->setEnabled(false);
    }

    menu.exec(treeView->viewport()->mapToGlobal(pos));

}

void DeviceTreeDockWidget::onTreeExpanded(const QModelIndex &index)
{
    if (!index.isValid())
        return;

    QStandardItem *moduleItem = treeModel->itemFromIndex(index);

    if (!moduleItem
        || !moduleItem->data(ModuleItemRole).toBool()) {
        return;
    }

    const QString moduleType =
        moduleItem->data(ModuleTypeRole).toString().trimmed();

    if (moduleType.isEmpty()
        || moduleType.compare(
               QStringLiteral("unknown"),
               Qt::CaseInsensitive) == 0) {

        if (QStandardItem *versionItem =
                versionInfoItem(moduleItem)) {

            versionItem->setBackground(QBrush());

            versionItem->setToolTip(
                tr("Тип модуля не определён, ") +
                tr("сравнение версии недоступно")
                );
        }

        return;
    }

    if (!ensureFirmwareRepository()) {
        if (QStandardItem *versionItem =
                versionInfoItem(moduleItem)) {

            versionItem->setBackground(QBrush());

            versionItem->setToolTip(
                tr("Репозиторий прошивок не настроен"));
        }
        return;
    }

    updateFirmwareStatus(moduleItem);
}

QStringList DeviceTreeDockWidget::getMismatchedSlots(const QModelIndex &plcIndex) const
{
    QStringList mismatchedSlots;

    // Базовые проверки: репозиторий должен быть загружен, индекс должен быть валидным корневым элементом
    if (!m_firmwareLoaded || !m_firmwareAnalyzer || !plcIndex.isValid())
        return mismatchedSlots;

    QStandardItem *plcRoot = treeModel->itemFromIndex(plcIndex);
    if (!plcRoot)
        return mismatchedSlots;

    const QMap<QString, firmwareAnalyzer::fwinfo> firmwareMap = m_firmwareAnalyzer->getFirmwareMap();

    // Обходим только дочерние модули (слоты) выбранного ПЛК
    for (int row = 0; row < plcRoot->rowCount(); ++row) {
        QStandardItem *moduleItem = plcRoot->child(row);

        // Проверяем, что это элемент модуля
        if (!moduleItem || !moduleItem->data(ModuleItemRole).toBool())
            continue;

        const QString moduleType = moduleItem->data(ModuleTypeRole).toString().trimmed();
        const QString installedVersion = moduleItem->data(InstalledVersionRole).toString().trimmed();

        // Пропускаем неизвестные типы модулей
        if (moduleType.isEmpty() || moduleType.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) == 0)
            continue;

        // Ищем прошивку в репозитории
        auto it = firmwareMap.constFind(moduleType);
        if (it == firmwareMap.constEnd())
            continue;

        const firmwareAnalyzer::fwinfo &repositoryFirmware = it.value();
        const QString repositoryVersion = repositoryFirmware.version.trimmed();

        // Пропускаем, если версия в репозитории не определена
        if (repositoryVersion.isEmpty() || repositoryVersion.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) == 0)
            continue;

        // Проверяем совпадение версий
        const bool matches = firmwareAnalyzer::versionsMatch(installedVersion, repositoryVersion);

        // Если не совпадают — забираем номер слота
        if (!matches) {
            QString slotNumber = moduleItem->data(slotRole).toString();
            if (!mismatchedSlots.contains(slotNumber)) {
                mismatchedSlots.append(slotNumber);
            }
        }
    }

    return mismatchedSlots;
}

QStringList DeviceTreeDockWidget::getIgnoreCPUslots(const QModelIndex &plcIndex, const QStringList &mismatched) const
{
    QStringList ignoreCPUslots;
    QStandardItem *plcRoot = treeModel->itemFromIndex(plcIndex);
    if (!plcRoot)
        return ignoreCPUslots;

    for (int row = 0; row < plcRoot->rowCount(); ++row) {
        QStandardItem *moduleItem = plcRoot->child(row);
        if (!moduleItem || !moduleItem->data(ModuleItemRole).toBool())
            continue;
        const QString moduleType = moduleItem->data(ModuleTypeRole).toString().trimmed();
        QString slotNumber = moduleItem->data(slotRole).toString();
        if (!mismatched.isEmpty() && !mismatched.contains(slotNumber))
            continue;
        if (moduleType.compare("LB241CPU", Qt::CaseInsensitive) == 0){
            continue;
        }
        ignoreCPUslots.append(slotNumber);
    }
    return ignoreCPUslots;
}



QStandardItem *
DeviceTreeDockWidget::versionInfoItem(
    QStandardItem *moduleItem) const
{
    if (!moduleItem)
        return nullptr;

    for (int row = 0;
         row < moduleItem->rowCount();
         ++row) {

        QStandardItem *child = moduleItem->child(row);

        if (child
            && child->data(VersionInfoRole).toBool()) {
            return child;
        }
    }

    return nullptr;
}


bool DeviceTreeDockWidget::ensureFirmwareRepository()
{
    if (m_firmwareLoaded)
        return true;

    QString repositoryRoot = m_repositoryRoot;

    if (repositoryRoot.isEmpty()) {
        repositoryRoot =
            AppSettings::firmwareRepositoryRoot();
    }

    if (!repositoryRoot.isEmpty()
        && loadFirmwareRepository(
            repositoryRoot)) {
        return true;
    }
    return false;
}



void DeviceTreeDockWidget::
reloadFirmwareRepositoryFromSettings()
{
    // m_repositoryPromptDeclined = false;
    m_firmwareLoaded = false;
    m_repositoryRoot.clear();

    clearAllFirmwareStatuses();

    const QString repositoryRoot =
        AppSettings::firmwareRepositoryRoot();

    if (repositoryRoot.isEmpty())
        return;

    if (loadFirmwareRepository(
            repositoryRoot)) {

        updateAllFirmwareStatuses();
    }
}

void DeviceTreeDockWidget::updateRtuSettings(const plc::CommandContext &ctx)
{
    lbplc -> updateRtuSettings(ctx);
    for (int i = 0; i < treeModel->rowCount(); ++i) {
        auto *item = treeModel->item(i);
        auto m_ctx = item->data(ctxRole).value<plc::CommandContext>();
        if (m_ctx.ipv6 == ctx.ipv6){
            m_ctx.rtu = ctx.rtu;
            item -> setData(QVariant::fromValue(ctx), ctxRole);
            return;
        }
    }
}

void DeviceTreeDockWidget::updateTask(const plc::CommandContext &ctx, const QMap<quint32, QList<lbyaml::tasks> > &tasksMap)
{
    debugApp() << tr("New tasks recived for: ") << ctx.name << tr("size: ") << tasksMap.size();

    if (ctx.ipv6.isNull()) {
        debugApp() << tr("Tasks update skipped: invalid IPv6 address");
        return;
    }

    QStandardItem *plcRoot = findPlcRoot(ctx.ipv6);
    if (!plcRoot) {
        // Пустая карта без существующего корня не создаёт новое дерево.
        if (tasksMap.isEmpty())
            return;

        plcRoot = createPlcRoot(ctx);
        treeModel->appendRow(plcRoot);
        applyPendingPath(plcRoot, ctx.ipv6);
    } else {
        setPlcRootName(plcRoot, ctx.name);
    }

    removeTasksRoot(plcRoot);

    QStandardItem *tasksRoot = nullptr;
    if (!tasksMap.isEmpty()) {
        tasksRoot = new QStandardItem(QStringLiteral("CYCLIC"));
        tasksRoot->setData(true, TaskRootRole);
        QFont tasksFont = tasksRoot->font();
        tasksFont.setBold(true);
        tasksRoot->setFont(tasksFont);

        for (auto it = tasksMap.constBegin(); it != tasksMap.constEnd(); ++it) {
            const quint32 taskNum = it.key();
            const QList<lbyaml::tasks> &programs = it.value();

            QStandardItem *taskItem = new QStandardItem(QStringLiteral("TASK %1").arg(taskNum));
            taskItem->setData(true, TaskItemRole);
            taskItem->setData(taskNum, TaskNumberRole);

            if (!programs.isEmpty()) {
                const lbyaml::tasks &first = programs.constFirst();
                taskItem->setData(first.period, TaskPeriodRole);
                taskItem->setData(first.maxrun, TaskMaxRunRole);
                taskItem->setToolTip(tr("Period: %1 ms\nMax run: %2 ms")
                                         .arg(first.period)
                                         .arg(first.maxrun));
            }

            for (const lbyaml::tasks &program : programs) {
                const QString file = program.prg.file;
                QString displayName = QFileInfo(file).fileName();
                if (displayName.isEmpty())
                    displayName = file;

                QString progText = QStringLiteral("PROG %1").arg(program.prg.num);
                if (!displayName.isEmpty())
                    progText += QStringLiteral(" - ") + displayName;

                QStandardItem *programItem = new QStandardItem(progText);
                programItem->setData(true, ProgramItemRole);
                programItem->setData(program.prg.num, ProgramNumberRole);
                programItem->setData(program.prg.enable, ProgramEnabledRole);
                programItem->setData(file, ProgramFileRole);

                QStandardItem *enableItem = new QStandardItem(
                    QString(tr("Enable: %1"))
                        .arg(program.prg.enable ? QStringLiteral("y")
                                                : QStringLiteral("n")));
                enableItem->setData(true, ProgramEnableItemRole);
                programItem->appendRow(enableItem);

                QStandardItem *pathItem = new QStandardItem();
                pathItem->setData(true, ProgramPathItemRole);
                programItem->appendRow(pathItem);

                taskItem->appendRow(programItem);
            }

            tasksRoot->appendRow(taskItem);
        }

        plcRoot->appendRow(tasksRoot);
        refreshProgramPaths(plcRoot);
    }

    rebuildSourceFilesTree(plcRoot);

    treeView->expand(plcRoot->index());
    if (tasksRoot)
        treeView->expand(tasksRoot->index());
}

void DeviceTreeDockWidget::updatePath(const plc::CommandContext &ctx, const QString &path)
{
    debugApp() << tr("New Path recived for: ") << ctx.name << tr(", path: ") << path;

    if (ctx.ipv6.isNull()) {
        debugApp() << tr("Path update skipped: invalid IPv6 address");
        return;
    }

    QStandardItem *plcRoot = findPlcRoot(ctx.ipv6);
    if (!plcRoot) {
        // Корень ещё не создан — применим путь при его появлении.
        m_pendingPaths.insert(ctx.ipv6, path);
        return;
    }

    m_pendingPaths.remove(ctx.ipv6);
    applyPathToRoot(plcRoot, path);
}

bool DeviceTreeDockWidget::loadFirmwareRepository(const QString &repositoryRoot)
{
    // m_firmwareAnalyzer->setPath(
    //     repositoryRoot);

    // m_firmwareAnalyzer->update();

    if (m_firmwareAnalyzer->error()
        != firmwareAnalyzer::ok) {
        QMessageBox::warning(
            this,
            tr("Репозиторий прошивок"),
            m_firmwareAnalyzer->errorString());
        return false;
    }

    const QMap<QString, firmwareAnalyzer::fwinfo>
        firmwareMap =
            m_firmwareAnalyzer->getFirmwareMap();

    if (firmwareMap.isEmpty()) {
        QMessageBox::warning(
            this,
            tr("Репозиторий прошивок"),
            QString(
                tr("В каталоге firmware "
                 "не найдено ни одной "
                 "распознанной прошивки:\n%1"))
                .arg(repositoryRoot));

        return false;
    }

    m_repositoryRoot =
        repositoryRoot;

    m_firmwareLoaded = true;

    // AppSettings::setFirmwareRepositoryRoot(
    //     m_repositoryRoot);

    const QList<firmwareAnalyzer::fwinfo> rejected =
        m_firmwareAnalyzer->getRejectedFirmware();

    for (const firmwareAnalyzer::fwinfo &info
         : rejected) {

        debugApp()
            << "Firmware rejected:"
            << info.sourcePath
            << info.err
            << info.errStr;
    }

    return true;
}


bool DeviceTreeDockWidget::updateFirmwareStatus(
    QStandardItem *moduleItem)
{
    if (!moduleItem || !m_firmwareLoaded)
        return true;

    QStandardItem *versionItem =
        versionInfoItem(moduleItem);


    if (!versionItem)
        return true;

    versionItem->setBackground(QBrush());
    versionItem->setToolTip(QString());

    const QString moduleType =
        moduleItem
            ->data(ModuleTypeRole)
            .toString()
            .trimmed();

    const QString installedVersion =
        moduleItem
            ->data(InstalledVersionRole)
            .toString()
            .trimmed();

    // Пропускаем неизвестные модули, они не ломают общую валидность
    if (moduleType.isEmpty() || moduleType.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) == 0)
        return true;

    const QMap<QString, firmwareAnalyzer::fwinfo>
        firmwareMap =
            m_firmwareAnalyzer->getFirmwareMap();

    const auto it =
        firmwareMap.constFind(moduleType);

    if (it == firmwareMap.constEnd()) {
        versionItem->setToolTip(
            QString(
                tr("Устройство: %1\n"
                 "В репозитории нет "
                 "распознанной прошивки для %2"))
                .arg(
                    installedVersion,
                    moduleType));
        return false;
    }

    const firmwareAnalyzer::fwinfo
        &repositoryFirmware = it.value();

    const QString repositoryVersion =
        repositoryFirmware.version.trimmed();

    if (repositoryVersion.isEmpty()
        || repositoryVersion.compare(
               QStringLiteral("unknown"),
               Qt::CaseInsensitive) == 0) {

        versionItem->setToolTip(
            QString(
                tr("Устройство: %1\n"
                 "Файл: %2\n"
                 "Версия прошивки в репозитории "
                 "не определена"))
                .arg(
                    installedVersion,
                    repositoryFirmware.sourcePath));

        return false;
    }

    const bool matches =
        firmwareAnalyzer::versionsMatch(
            installedVersion,
            repositoryVersion);

    if (matches) {
        versionItem->setBackground(
            QBrush(
                QColor(
                    SoftGreen)));
    }

    versionItem->setToolTip(
        QString(
            tr("Модуль: %1\n"
             "Устройство: %2\n"
             "Для сравнения: %3\n"
             "Репозиторий: %4\n"
             "Статус: %5\n"
             "Файл: %6"))
            .arg(
                moduleType,
                installedVersion,
                firmwareAnalyzer::normalizeVersion(
                    installedVersion),
                repositoryVersion,
                matches
                    ? tr("версии совпадают")
                    : tr("версии не совпадают"),
                repositoryFirmware.sourcePath));
    return matches;
}


void DeviceTreeDockWidget::clearAllFirmwareStatuses()
{
    for (int rootRow = 0;
         rootRow < treeModel->rowCount();
         ++rootRow) {

        QStandardItem *root =
            treeModel->item(rootRow);

        if (!root)
            continue;

        updatePlcRootStatus(root, false);

        for (int moduleRow = 0;
             moduleRow < root->rowCount();
             ++moduleRow) {

            QStandardItem *moduleItem =
                root->child(moduleRow);

            if (!moduleItem
                || !moduleItem
                        ->data(ModuleItemRole)
                        .toBool()) {
                continue;
            }

            if (QStandardItem *versionItem =
                    versionInfoItem(moduleItem)) {

                versionItem->setBackground(
                    QBrush());

                versionItem->setToolTip(
                    tr("Репозиторий прошивок "
                        "не настроен"));
            }
        }
    }
}

void DeviceTreeDockWidget::updatePlcRootStatus(QStandardItem *plcRoot, bool allModulesMatch)
{
    if (!plcRoot)
        return;
    if (m_firmwareLoaded && allModulesMatch && hasModuleChildren(plcRoot)) {
        plcRoot->setBackground(QBrush(SoftGreen));
        plcRoot->setData(true, PlcUpToDateRole);
    } else {
        plcRoot->setBackground(QBrush()); // Сброс фона
        plcRoot->setData(false, PlcUpToDateRole);
    }
}


void DeviceTreeDockWidget::updateAllFirmwareStatuses()
{
    if (!m_firmwareLoaded)
        return;

    // m_mismatchedSlots.clear();

    for (int rootRow = 0;
         rootRow < treeModel->rowCount();
         ++rootRow) {

        QStandardItem *root =
            treeModel->item(rootRow);

        if (!root)
            continue;

        bool allModulesMatch = true;

        for (int moduleRow = 0;
             moduleRow < root->rowCount();
             ++moduleRow) {

            QStandardItem *moduleItem =
                root->child(moduleRow);

            if (moduleItem
                && moduleItem
                       ->data(ModuleItemRole)
                       .toBool()) {

                if (!updateFirmwareStatus(moduleItem)){
                    allModulesMatch = false;
                }
            }
        }
        // Красим корень ПЛК на основе флага соответствия модулей
        updatePlcRootStatus(root, allModulesMatch);
    }
}

QStandardItem *DeviceTreeDockWidget::findPlcRoot(const QHostAddress& ipv6)
{
    for (int i = 0; i < treeModel->rowCount(); ++i) {
        auto *item = treeModel->item(i);
        if (item->data(ctxRole).value<plc::CommandContext>().ipv6 == ipv6)
            return item;
    }
    return nullptr;
}

bool DeviceTreeDockWidget::rootHasSlots(const QModelIndex &rootIndex) const
{
    if (!rootIndex.isValid())
        return false;

    QStandardItem *plcRoot = treeModel->itemFromIndex(rootIndex);
    if (!plcRoot)
        return false;

    for (int row = 0; row < plcRoot->rowCount(); ++row) {
        QStandardItem *child = plcRoot->child(row);
        if (child && child->data(slotRole).isValid())
            return true;
    }
    return false;
}

QStandardItem *DeviceTreeDockWidget::findTasksRoot(QStandardItem *plcRoot) const
{
    if (!plcRoot)
        return nullptr;

    for (int row = 0; row < plcRoot->rowCount(); ++row) {
        QStandardItem *child = plcRoot->child(row);
        if (child && child->data(TaskRootRole).toBool())
            return child;
    }
    return nullptr;
}

QStandardItem *DeviceTreeDockWidget::findFilesRoot(QStandardItem *plcRoot) const
{
    if (!plcRoot)
        return nullptr;

    for (int row = 0; row < plcRoot->rowCount(); ++row) {
        QStandardItem *child = plcRoot->child(row);
        if (child && child->data(FileRootRole).toBool())
            return child;
    }
    return nullptr;
}

int DeviceTreeDockWidget::firstServiceRow(QStandardItem *plcRoot) const
{
    if (!plcRoot)
        return -1;

    int firstRow = -1;
    for (int row = 0; row < plcRoot->rowCount(); ++row) {
        QStandardItem *child = plcRoot->child(row);
        if (!child)
            continue;
        if (!child->data(TaskRootRole).toBool() && !child->data(FileRootRole).toBool())
            continue;
        if (firstRow < 0 || row < firstRow)
            firstRow = row;
    }
    return firstRow;
}

bool DeviceTreeDockWidget::indexBelongsToFiles(const QModelIndex &index) const
{
    for (QModelIndex current = index; current.isValid(); current = current.parent()) {
        if (current.data(FileRootRole).toBool())
            return true;
    }
    return false;
}

QStandardItem *DeviceTreeDockWidget::createPlcRoot(const plc::CommandContext &ctx)
{
    QStandardItem *plcRoot = new QStandardItem(ctx.name);
    plcRoot->setData(QVariant::fromValue(ctx), ctxRole);
    QFont rootFont = plcRoot->font();
    rootFont.setBold(true);
    rootFont.setPointSize(rootFont.pointSize());
    plcRoot->setFont(rootFont);
    return plcRoot;
}

void DeviceTreeDockWidget::setPlcRootName(QStandardItem *plcRoot, const QString &name)
{
    if (!plcRoot || name.isEmpty())
        return;

    if (plcRoot->text() != name)
        plcRoot->setText(name);

    plc::CommandContext storedCtx =
        plcRoot->data(ctxRole).value<plc::CommandContext>();
    if (storedCtx.name != name) {
        storedCtx.name = name;
        plcRoot->setData(QVariant::fromValue(storedCtx), ctxRole);
    }
}

void DeviceTreeDockWidget::removeTasksRoot(QStandardItem *plcRoot)
{
    if (!plcRoot)
        return;

    for (int row = plcRoot->rowCount() - 1; row >= 0; --row) {
        QStandardItem *child = plcRoot->child(row);
        if (child && child->data(TaskRootRole).toBool())
            plcRoot->removeRow(row);
    }
}

void DeviceTreeDockWidget::applyPathToRoot(QStandardItem *plcRoot, const QString &path)
{
    if (!plcRoot)
        return;

    plcRoot->setData(path, PathRole);
    refreshRootToolTip(plcRoot);
    refreshProgramPaths(plcRoot);
    rebuildSourceFilesTree(plcRoot);
}

void DeviceTreeDockWidget::applyPendingPath(QStandardItem *plcRoot, const QHostAddress &ipv6)
{
    if (!plcRoot)
        return;

    const auto it = m_pendingPaths.constFind(ipv6);
    if (it == m_pendingPaths.constEnd())
        return;

    applyPathToRoot(plcRoot, it.value());
    m_pendingPaths.remove(ipv6);
}

void DeviceTreeDockWidget::refreshRootToolTip(QStandardItem *plcRoot)
{
    if (!plcRoot)
        return;

    const QString path = plcRoot->data(PathRole).toString();
    if (path.isEmpty()) {
        plcRoot->setToolTip(QString());
        return;
    }
    plcRoot->setToolTip(tr("Path: %1").arg(path));
}

void DeviceTreeDockWidget::refreshProgramPaths(QStandardItem *plcRoot)
{
    if (!plcRoot)
        return;

    QStandardItem *tasksRoot = findTasksRoot(plcRoot);
    if (!tasksRoot)
        return;

    const QString rootPath = plcRoot->data(PathRole).toString();
    const QIcon fileFoundIcon = style()->standardIcon(QStyle::SP_DialogApplyButton);
    const QIcon fileMissingIcon =
        fullColorIcon(style()->standardIcon(QStyle::SP_DialogCancelButton));

    for (int taskRow = 0; taskRow < tasksRoot->rowCount(); ++taskRow) {
        QStandardItem *taskItem = tasksRoot->child(taskRow);
        if (!taskItem || !taskItem->data(TaskItemRole).toBool())
            continue;

        for (int progRow = 0; progRow < taskItem->rowCount(); ++progRow) {
            QStandardItem *programItem = taskItem->child(progRow);
            if (!programItem || !programItem->data(ProgramItemRole).toBool())
                continue;

            const QString file = programItem->data(ProgramFileRole).toString();
            const QString fullPath = m_sourceFileManager.resolveProgramPath(rootPath, file);
            const SourceFileManager::ProgramFileState fileState =
                m_sourceFileManager.programFileState(rootPath, file);
            const bool fileMissing = fileState == SourceFileManager::ProgramFileState::Missing;

            programItem->setData(fullPath, ProgramPathRole);
            programItem->setToolTip(fullPath);

            for (int childRow = 0; childRow < programItem->rowCount(); ++childRow) {
                QStandardItem *child = programItem->child(childRow);
                if (!child || !child->data(ProgramPathItemRole).toBool())
                    continue;

                child->setText(tr("File: %1").arg(fullPath));
                child->setEnabled(!fileMissing);
                if (fileState == SourceFileManager::ProgramFileState::Available) {
                    child->setIcon(fileFoundIcon);
                    child->setToolTip(fullPath);
                } else if (fileState == SourceFileManager::ProgramFileState::Missing) {
                    child->setIcon(fileMissingIcon);
                    child->setToolTip(tr("Файл не найден: %1").arg(fullPath));
                } else {
                    child->setIcon(QIcon());
                    child->setToolTip(fullPath);
                }
            }
        }
    }
}

void DeviceTreeDockWidget::rebuildSourceFilesTree(QStandardItem *plcRoot)
{
    if (!plcRoot)
        return;

    QStandardItem *filesRoot = findFilesRoot(plcRoot);
    if (!findTasksRoot(plcRoot)) {
        if (filesRoot)
            plcRoot->removeRow(filesRoot->row());
        return;
    }

    const QString rootPath = plcRoot->data(PathRole).toString();
    const SourceFileManager::ScanResult scanResult = m_sourceFileManager.scan(rootPath);
    const QIcon folderIcon = style()->standardIcon(QStyle::SP_DirIcon);
    const QIcon fileIcon = style()->standardIcon(QStyle::SP_FileIcon);

    if (!scanResult.rootValid) {
        if (filesRoot)
            plcRoot->removeRow(filesRoot->row());
        return;
    }

    if (!filesRoot) {
        filesRoot = new QStandardItem(folderIcon, QStringLiteral("FILES"));
        filesRoot->setData(true, FileRootRole);
        QFont filesFont = filesRoot->font();
        filesFont.setBold(true);
        filesRoot->setFont(filesFont);

        int insertRow = -1;
        for (int row = 0; row < plcRoot->rowCount(); ++row) {
            QStandardItem *child = plcRoot->child(row);
            if (child && child->data(TaskRootRole).toBool()) {
                insertRow = row;
                break;
            }
        }
        if (insertRow >= 0)
            plcRoot->insertRow(insertRow, filesRoot);
        else
            plcRoot->appendRow(filesRoot);
    } else {
        while (filesRoot->rowCount() > 0)
            filesRoot->removeRow(0);
    }

    filesRoot->setData(scanResult.rootPath, FilePathRole);
    filesRoot->setToolTip(scanResult.rootPath);

    QHash<QString, QStandardItem *> directoryItems;
    for (const SourceFileManager::Entry &entry : scanResult.files) {
        const QStringList segments =
            entry.relativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (segments.isEmpty())
            continue;

        QStandardItem *parentItem = filesRoot;
        QString relativeDirectory;
        for (int segmentIndex = 0; segmentIndex < segments.size() - 1; ++segmentIndex) {
            const QString &segment = segments.at(segmentIndex);
            if (!relativeDirectory.isEmpty())
                relativeDirectory += QLatin1Char('/');
            relativeDirectory += segment;

            QStandardItem *directoryItem = directoryItems.value(relativeDirectory, nullptr);
            if (!directoryItem) {
                directoryItem = new QStandardItem(folderIcon, segment);
                directoryItem->setData(true, FileDirectoryRole);
                const QString directoryPath =
                    QDir::cleanPath(QDir(scanResult.rootPath).filePath(relativeDirectory));
                directoryItem->setData(directoryPath, FilePathRole);
                directoryItem->setData(relativeDirectory, FileRelativePathRole);
                directoryItem->setToolTip(directoryPath);

                int insertRow = 0;
                while (insertRow < parentItem->rowCount()) {
                    QStandardItem *sibling = parentItem->child(insertRow);
                    if (!sibling || !sibling->data(FileDirectoryRole).toBool())
                        break;
                    ++insertRow;
                }
                parentItem->insertRow(insertRow, directoryItem);
                directoryItems.insert(relativeDirectory, directoryItem);
            }
            parentItem = directoryItem;
        }

        QStandardItem *fileItem = new QStandardItem(fileIcon, segments.constLast());
        fileItem->setData(true, FileItemRole);
        fileItem->setData(entry.absolutePath, FilePathRole);
        fileItem->setData(entry.relativePath, FileRelativePathRole);
        fileItem->setToolTip(entry.absolutePath);
        parentItem->appendRow(fileItem);
    }
}

bool DeviceTreeDockWidget::hasModuleChildren(const QStandardItem *plcRoot) const
{
    if (!plcRoot)
        return false;

    for (int row = 0; row < plcRoot->rowCount(); ++row) {
        const QStandardItem *child = plcRoot->child(row);
        if (child && child->data(ModuleItemRole).toBool())
            return true;
    }
    return false;
}

// QString DeviceTreeDockWidget::toBold(const QString &text)
// {
//     return QString("<b>%1</b>").arg(text);
// }
