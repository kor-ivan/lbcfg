#ifndef COMMANDMANAGER_H
#define COMMANDMANAGER_H

#include <QObject>
#include <QPointer>
#include "documentdockwidget.h"
#include "watchdockwidget.h"
#include "firmwareanalyzer.h"

class CommandManager : public QObject
{
    Q_OBJECT
public:
    // explicit CommandManager(QObject *parent = nullptr);
    // Синглтон Майерса
    static CommandManager* instance() {
        static CommandManager inst;
        return &inst;
    }

    DocumentDockWidget* getActiveDocument() const;
    bool isNullActiveDocument() const;
    void resetActiveDocument(DocumentDockWidget *document);
    void checkDockWidget(QDockWidget *dock);

    QAction *getSaveAction() const;
    void setSaveAction(QAction *newSaveAction);

    QAction *getSaveAsAction() const;
    void setSaveAsAction(QAction *newSaveAsAction);

    QMenu *getLogMenu(const plc::CommandContext &ctx, QMenu *parentMenu,
                      const QString &text = tr("Запросить лог"));

    QAction *getConfAction() const;
    void setConfAction(QAction *newConfAction);

    WatchDockWidget* getActiveWatchDockWidget() const;

    QAction *getUptimeAction (const plc::CommandContext &ctx, QMenu *menu);
    QAction *getRestartAction (const plc::CommandContext &ctx, QMenu *menu);
    QAction *getFlashAction (const plc::CommandContext &ctx, QMenu *menu);

    firmwareAnalyzer *getFirmwareAnalyzer() const;
    void setFirmwareAnalyzer(firmwareAnalyzer *newFirmwareAnalyzer);

    void confPathChanged(const plc::CommandContext &ctx, const QString& path);
    void confIsTasksRecived(const plc::CommandContext &ctx, const QMap<quint32, QList<lbyaml::tasks>>& tasksMap);

signals:
    void activeDocumentChanged(DocumentDockWidget *newWidget);
    void requestFlash(const plc::CommandContext &ctx);
    void requestUpdateTask(const plc::CommandContext &ctx, const QMap<quint32, QList<lbyaml::tasks>>& tasksMap);
    void requestUpdatePath(const plc::CommandContext &ctx, const QString& path);

private:
    CommandManager();
    ~CommandManager() = default;
    CommandManager(const CommandManager&) = delete;
    CommandManager& operator=(const CommandManager&) = delete;
    plcManager *lbplc = nullptr;
    QPointer<DocumentDockWidget> activeDocument = nullptr;
    QPointer<WatchDockWidget> activeWatchDockWidget = nullptr;

    QAction *saveAction = nullptr;
    QAction *saveAsAction = nullptr;
    QPointer<QAction> confAction = nullptr;

    inline QString toBold(const QString &text);
    firmwareAnalyzer *m_firmwareAnalyzer = nullptr;
};

#endif // COMMANDMANAGER_H
