#ifndef DEVICETREEDOCKWIDGET_H
#define DEVICETREEDOCKWIDGET_H

#include <QDockWidget>
#include <QTreeView>
#include <QStandardItemModel>
#include <QString>
#include <QHash>
#include "plcmanager.h"
#include "firmwareanalyzer.h"
#include "sourcefilemanager.h"

class MainWindow;

class DeviceTreeDockWidget : public QDockWidget
{
    Q_OBJECT
public:
    explicit DeviceTreeDockWidget(QWidget *parent = nullptr);
    void updateDevice(const plc::CommandContext &ctx,
                      const QMap<qsizetype,lbprocess::scaninfo>& scan);
    bool containsName(const QString& name);

    // void editFirmwareRepository();
    void reloadFirmwareRepositoryFromSettings();
    void updateRtuSettings(const plc::CommandContext &ctx);
    void updateTask(const plc::CommandContext &ctx, const QMap<quint32, QList<lbyaml::tasks>>& tasksMap);
    void updatePath(const plc::CommandContext &ctx, const QString& path);

    void setFileSearchPatterns(const QStringList &patterns);
    QStringList fileSearchPatterns() const;

signals:
    void requestConfig(const plc::CommandContext &ctx);
    void requestUpdate(const plc::CommandContext &ctx);
    // void requestFlash(const plc::CommandContext &ctx);
    void requestFlashAll(const plc::CommandContext &ctx, const QStringList &otaSlots = {}, const bool pathRequest = true);
    void requestFboot(const plc::CommandContext &ctx);
    void requestProgramFile(const QString &filePath);

private slots:
    void showContextMenu(const QPoint& pos);
    void onTreeExpanded(const QModelIndex &index);

private:
    MainWindow *p_mainWindow;
    enum ItemRole {
        ctxRole = Qt::UserRole,
        slotRole,
        ModuleTypeRole,
        InstalledVersionRole,
        ModuleItemRole,
        VersionInfoRole,
        PlcUpToDateRole,
        PathRole,
        TaskRootRole,
        TaskItemRole,
        ProgramItemRole,
        TaskNumberRole,
        TaskPeriodRole,
        TaskMaxRunRole,
        ProgramNumberRole,
        ProgramEnabledRole,
        ProgramFileRole,
        ProgramPathRole,
        ProgramEnableItemRole,
        ProgramPathItemRole,
        FileRootRole,
        FileItemRole,
        FileDirectoryRole,
        FilePathRole,
        FileRelativePathRole
    };

    plcManager *lbplc = nullptr;
    QTreeView *treeView = nullptr;
    QStandardItemModel *treeModel = nullptr;
    firmwareAnalyzer *m_firmwareAnalyzer = nullptr;
    SourceFileManager m_sourceFileManager;

    bool m_firmwareLoaded = false;
    QString m_repositoryRoot;
    QHash<QHostAddress, QString> m_pendingPaths;
    QStringList getMismatchedSlots(const QModelIndex &plcIndex) const;
    QStringList getIgnoreCPUslots(const QModelIndex &plcIndex, const QStringList &mismatched = {}) const;

    QStandardItem *findPlcRoot(const QHostAddress& ipv6);
    QStandardItem *findTasksRoot(QStandardItem *plcRoot) const;
    QStandardItem *findFilesRoot(QStandardItem *plcRoot) const;
    int firstServiceRow(QStandardItem *plcRoot) const;
    bool indexBelongsToFiles(const QModelIndex &index) const;
    QStandardItem *createPlcRoot(const plc::CommandContext &ctx);
    void setPlcRootName(QStandardItem *plcRoot, const QString &name);
    void removeTasksRoot(QStandardItem *plcRoot);
    void applyPathToRoot(QStandardItem *plcRoot, const QString &path);
    void applyPendingPath(QStandardItem *plcRoot, const QHostAddress &ipv6);
    bool rootHasSlots(const QModelIndex &rootIndex) const;
    void refreshRootToolTip(QStandardItem *plcRoot);
    void refreshProgramPaths(QStandardItem *plcRoot);
    void rebuildSourceFilesTree(QStandardItem *plcRoot);
    bool hasModuleChildren(const QStandardItem *plcRoot) const;
    QStandardItem *versionInfoItem(QStandardItem *moduleItem) const;

    bool ensureFirmwareRepository();
    bool loadFirmwareRepository(const QString &repositoryRoot);

    bool updateFirmwareStatus(QStandardItem *moduleItem);
    void updateAllFirmwareStatuses();
    void clearAllFirmwareStatuses();

    const QColor SoftGreen = QColor(QStringLiteral("#C3E6CB"));
    void updatePlcRootStatus(QStandardItem *plcRoot, bool allModulesMatch);
};

#endif // DEVICETREEDOCKWIDGET_H
