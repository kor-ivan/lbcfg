#include "commandmanager.h"
#include <QApplication>
#include "configdockwidget.h"
#include "logmanager.h"
#include "qmenu.h"
#include <QFileDialog>

CommandManager::CommandManager() :
    lbplc(plcManager::instanse())
{
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *oldFocus, QWidget *newFocus){
        Q_UNUSED(oldFocus);
        if (!newFocus) return;
        QWidget *parentCheck = newFocus;
        QDockWidget *foundDock = nullptr;
        while (parentCheck) {
            foundDock = qobject_cast<QDockWidget*>(parentCheck);
            if (foundDock)
                break;
            parentCheck = parentCheck->parentWidget();
        }
        if (foundDock){
            checkDockWidget(foundDock);
        }
    });
}

QString CommandManager::toBold(const QString &text)
{
    return QString("<b>%1</b>").arg(text);
}

firmwareAnalyzer *CommandManager::getFirmwareAnalyzer() const
{
    return m_firmwareAnalyzer;
}

void CommandManager::setFirmwareAnalyzer(firmwareAnalyzer* newFirmwareAnalyzer)
{
    m_firmwareAnalyzer = newFirmwareAnalyzer;
}

void CommandManager::confPathChanged(const plc::CommandContext &ctx, const QString &path)
{
    emit requestUpdatePath(ctx, path);
}

void CommandManager::confIsTasksRecived(const plc::CommandContext &ctx, const QMap<quint32, QList<lbyaml::tasks> > &tasksMap)
{
    emit requestUpdateTask(ctx, tasksMap);
}

WatchDockWidget *CommandManager::getActiveWatchDockWidget() const
{
    return activeWatchDockWidget.get();
}

QAction *CommandManager::getUptimeAction(const plc::CommandContext &ctx, QMenu *menu)
{
    QAction *getUptime = menu->addAction(tr("Время работы"));
    connect(getUptime, &QAction::triggered, this, [this, ctx]() {
        lbplc->lbc_executeCommand(ctx, {"get", "sys.uptime"}, tr("Время работы"), [ctx, this](const QStringList& res) {
            QString uptime = res.isEmpty() ? toBold("none") : toBold(res.at(0));
            return QString(tr("Время работы %1 %2 сек")).arg(ctx.displayName(), uptime);
        });
    });
    return getUptime;
}

QAction *CommandManager::getRestartAction(const plc::CommandContext &ctx, QMenu *menu)
{
    QAction *restart = menu->addAction(tr("Перезагрузить"));
    connect(restart, &QAction::triggered, this, [this, ctx]() {
        lbplc->lbc_executeCommand(ctx, {"set", "sys.restart=1"}, tr("Перезагрузка"), [ctx](const QStringList&) {
            return QString(tr("Команда на перезагрузку %1 отправлена")).arg(ctx.displayName());
        });
    });
    return restart;
}

QAction *CommandManager::getFlashAction(const plc::CommandContext &ctx, QMenu *menu)
{
    QAction *flash = menu->addAction(tr("Загрузить прошивку ..."));
    connect(flash, &QAction::triggered, this, [this, ctx](){
        emit requestFlash(ctx);
    });
    return flash;
}

QAction *CommandManager::getConfAction() const
{
    return confAction.get();
}

void CommandManager::setConfAction(QAction *newConfAction)
{
    confAction = newConfAction;
}

QAction *CommandManager::getSaveAsAction() const
{
    return saveAsAction;
}

void CommandManager::setSaveAsAction(QAction *newSaveAsAction)
{
    saveAsAction = newSaveAsAction;
}

QMenu *CommandManager::getLogMenu(const plc::CommandContext &ctx, QMenu *parentMenu, const QString &text)
{
    QMenu *logMenu = parentMenu->addMenu(text);
    QAction *logAll = logMenu->addAction(tr("Запросить весь лог"));
    connect(logAll, &QAction::triggered, logAll, [this, ctx](){
        lbplc->startLog(ctx, "a");
    });

    QAction *logLast100 = logMenu->addAction(tr("Запросить 100 сообщений"));
    connect(logLast100, &QAction::triggered, logLast100, [this, ctx](){
        lbplc->startLog(ctx, "a100");
    });

    QAction *logLast100f = logMenu->addAction(tr("Запросить 100 и следовать"));
    connect(logLast100f, &QAction::triggered, logLast100f, [this, ctx](){
        lbplc->startLog(ctx, "a100f");
    });

    QAction *logAllToFile = logMenu->addAction(tr("Запросить весь лог в файл..."));
    connect(logAllToFile, &QAction::triggered, logLast100f, [this, ctx, parentMenu](){
        QString fileName = QFileDialog::getSaveFileName(
            parentMenu,
            tr("Сохранить лог как..."),
            QString("log_%1").arg(ctx.displayName()).replace('/', '_'),
            tr("Log Files (*.log);;Text Files (*.txt);;All Files (*)")
            );
        if (fileName.isEmpty())
            return;
        lbplc->startLog(ctx, "a", fileName);
    });
    return logMenu;
}

QAction *CommandManager::getSaveAction() const
{
    return saveAction;
}

void CommandManager::setSaveAction(QAction *newSaveAction)
{
    saveAction = newSaveAction;
}

void CommandManager::checkDockWidget(QDockWidget *dock)
{
    DocumentDockWidget *documentDock = qobject_cast<DocumentDockWidget*>(dock);
    if (documentDock) {
        debugApp() << tr("Выбран документ: ") << documentDock;
        activeDocument = documentDock;
        ConfigDockWidget *configDock = qobject_cast<ConfigDockWidget*>(documentDock);
        confAction = configDock ? configDock->getConfigureAction() : nullptr;
        emit activeDocumentChanged(documentDock);
    }
    WatchDockWidget *watchDock = qobject_cast<WatchDockWidget*>(dock);
    if (watchDock){
        debugApp() << tr("Выбран WatchDockWidget: ") << watchDock;
        activeWatchDockWidget = watchDock;
    }
}


DocumentDockWidget *CommandManager::getActiveDocument() const
{
    return activeDocument.get();
}

bool CommandManager::isNullActiveDocument() const
{
    return activeDocument.isNull();
}

void CommandManager::resetActiveDocument(DocumentDockWidget *document)
{
    if (activeDocument && activeDocument != document)
        return;

    activeDocument.clear();
    confAction.clear();
    emit activeDocumentChanged(nullptr);
}

