#include "devicetreedockwidget.h"
#include <QVBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>
#include <QBrush>
#include <QColor>
#include <QStatusBar>
#include "logmanager.h"
#include "commandmanager.h"
#include "appsettings.h"
#include "mainwindow.h"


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
                if (!index.parent().isValid()){
                    emit requestConfig(index.data(ctxRole).value<plc::CommandContext>());
                }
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

void DeviceTreeDockWidget::updateDevice(const plc::CommandContext &ctx, const QMap<qsizetype, lbprocess::scaninfo> &scan)
{
    QStandardItem* plcRoot = findPlcRoot(ctx.ipv6);
    QModelIndex rootIndex;

    // Если не нашли, создаем новый корень
    if (!plcRoot) {
        plcRoot = new QStandardItem(ctx.name);
        // plcRoot->setData(QVariant::fromValue(ctx.ipv6), Qt::UserRole);
        plcRoot -> setData(QVariant::fromValue(ctx), ctxRole);
        QFont rootFont = plcRoot->font();
        rootFont.setBold(true);
        rootFont.setPointSize(rootFont.pointSize());
        plcRoot->setFont(rootFont);
        treeModel->appendRow(plcRoot);
        rootIndex = treeModel->index(treeModel->rowCount() - 1, 0);
    }else{
        plcRoot->removeRows(0, plcRoot->rowCount());
        plcRoot->setText(ctx.name);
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
        // Добавляем их в модель как одну строку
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
    // --- Только для Устройства ---
    if (isRoot) {
        QAction *getConfigAction = menu.addAction(QString(tr("Запросить конфигурацию у %1")).arg(ctx.name));
        QFont font = getConfigAction->font();
        font.setBold(true);
        getConfigAction->setFont(font);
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
        connect(restartAll, &QAction::triggered, this,
                [this, ctx](){
                    debugApp()<<tr("Перезагрузить все команда отправлена");
                    lbplc->startRestartAll(ctx);
                });

        QAction *fsformat = menu.addAction(tr("Сбросить к заводским"));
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
        connect(fboot, &QAction::triggered, this, [this, ctx](){
            emit requestFboot(ctx);
        });

        QAction *nofboot = menu.addAction(QString(tr("Удалить fboot в %1")).arg(ctx.name));
        connect(nofboot, &QAction::triggered, this, [this, ctx]() {
            lbplc->lbc_executeCommand(ctx, {"nofboot"}, tr("Удалить fboot"), [ctx](const QStringList&) {
                return QString(tr("Команда на удаление fboot %1 отправлена")).arg(ctx.displayName());
            });
        });
    }

    menu.addSeparator();
    CommandManager::instance()->getUptimeAction(ctx, &menu);
    CommandManager::instance()->getRestartAction(ctx, &menu);
    CommandManager::instance()->getFlashAction(ctx, &menu);
    menu.addSeparator();

    CommandManager::instance()->getLogMenu(ctx, &menu);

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
}

void DeviceTreeDockWidget::updatePath(const plc::CommandContext &ctx, const QString &path)
{
    debugApp() << tr("New Path recived for: ") << ctx.name << tr(", path: ") << path;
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
    if (m_firmwareLoaded && allModulesMatch && plcRoot->rowCount() > 0) {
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

// QString DeviceTreeDockWidget::toBold(const QString &text)
// {
//     return QString("<b>%1</b>").arg(text);
// }
