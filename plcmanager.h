#ifndef PLCMANAGER_H
#define PLCMANAGER_H

#include <QObject>
#include <QPointer>
#include "lbprocess.h"
#include "discover.h"
#include "lbclient.h"
#include "lbupload.h"
#include "lbtoolchain.h"

class WatchSession;

namespace plc {
struct CommandContext {
    QString name;
    QHostAddress ipv6;
    int slot = -1;

    discover::ModbusRtuSettings rtu;

    bool isSlot() const { return slot != -1; }
    QString displayName() const {
        return isSlot() ? QString("%1/slot %2").arg(name).arg(slot) : name;
    }
    QString ipv6str() const {
        if (ipv6.protocol() == QAbstractSocket::IPv6Protocol)
            return QHostAddress(ipv6.toIPv6Address()).toString();
        else if (ipv6.protocol() == QAbstractSocket::IPv4Protocol)
            return ipv6.toString();
        return QString();
    }
};
}

using SerialPortList = QList<QSerialPortInfo>;
using SerialPortIterator = SerialPortList::const_iterator;

using RtuProfileList = QList<discover::ModbusRtuSettings>;
using RtuProfileIterator = RtuProfileList::const_iterator;

class plcManager : public QObject
{
    Q_OBJECT
    friend class WatchSession;

public:
    // explicit plcManager(QObject *parent = nullptr);
    // virtual ~plcManager();
    enum class ConnectionMode {
        TCPMode,
        RTUMode
    };
    Q_ENUM(ConnectionMode)

    enum class ProgramOperation {
        Build,
        BuildAll,
        Upload,
        UploadAll
    };
    Q_ENUM(ProgramOperation)

    enum class ToolchainOperation {
        None,
        Verify,
        Install,
        Remove
    };
    Q_ENUM(ToolchainOperation)
    static plcManager* instanse()
    {
        static plcManager inst;
        return &inst;
    }

    void scanDevice(const plc::CommandContext &ctx);
    void requestConfig(const plc::CommandContext &ctx);
    void startDiscover();
    bool startFirmware(const plc::CommandContext &ctx, const QString &filePath,
                       const QString &checkMessage,
                       const QString &startMessage,
                       const QString &lbkey = "ota");
    void stopFirmware();
    void startConf(const plc::CommandContext &ctx, const QString &yamlFilePath);
    void startFirmwareAll(const plc::CommandContext &ctx, const QString &filePath,
                          const QString &checkMessage,
                          const QString &startMessage,
                          const QStringList &otaSlots);
    void startRestartAll (const plc::CommandContext &ctx);
    void startFbootDownload(const plc::CommandContext &ctx, const QString &filePath);
    void startLog (const plc::CommandContext &ctx, const QString &flag, const QString &fileName = {});
    void stopLog();
    void startDiscoverRTU(const RtuProfileList &profiles, const int startAddr, const int endAddr, const int timeOut);

    bool startBuild(const lbupload::request &req);
    bool startBuildAll(const lbupload::request &req);
    bool startUpload(const plc::CommandContext &ctx, const lbupload::request &req);
    bool startUploadAll(const plc::CommandContext &ctx, const lbupload::request &req);
    bool isProgramOperationRunning() const;
    ProgramOperation currentProgramOperation() const;

    bool verifyToolchain();
    bool installToolchain(const lbtoolchain::request &req = lbtoolchain::request{});
    bool removeToolchain();
    bool cancelToolchain();
    bool isToolchainOperationRunning() const;
    bool isToolchainCancellable() const;
    ToolchainOperation currentToolchainOperation() const;
    lbtoolchain::Stage toolchainStage() const;
    qint64 toolchainProgressReceived() const;
    qint64 toolchainProgressTotal() const;
    lbtoolchain::status toolchainStatus() const;
    QString toolchainLastError() const;

    template <typename F>
    void lbc_executeCommand(const plc::CommandContext &ctx,
                            const QStringList &args,
                            const QString &boxTitle,
                            F messageBuilder){
        LBclient *lbc = new LBclient(this, args);
        if (!configureClientTransport(lbc, ctx)) {
            delete lbc;
            return;
        }
        // lbc->setTCPaddr(ctx.ipv6str(), port, ctx.ipv6.scopeId());
        if (ctx.isSlot()) lbc->setSlot(ctx.slot);
        connect(lbc, &LBclient::ExecuteCompleted, this,
                [this, lbc, ctx, boxTitle, messageBuilder]
                (const QString& lbhost, const QStringList& result, const QString& message, const QModbusDevice::Error error){
                    emit showMessage(boxTitle, messageBuilder(result));
                    lbc->deleteLater();
                }
                );
        connect(lbc, &LBclient::lbDisconnect, this, [this]
                (const QString &lbhost, const QString &message, const QModbusDevice::Error error){
                    if (!message.isEmpty())
                        emit eventOccurred(message);
                });
        lbc->Execute();
    }

    WatchSession* startWatch(const plc::CommandContext &ctx, const QStringList &arg, QObject *p_watchDock = nullptr);
    QStringList activeWatchKeys() const;

    plc::CommandContext getctx(const QString &ipv6, const QString &name = {});
    plc::CommandContext getctx(const QHostAddress &host, const QString &name = {});
    const QMap<QString, discover::lbinfo>& getldmap() const;

    ConnectionMode connectionMode() const { return m_mode; }
    void setConnectionMode(ConnectionMode mode);
    void refreshSerialPorts(const QString &preferredPortName = QString());

    RtuProfileList rtuProfiles() const;
    RtuProfileIterator currentProfileIt() const;
    void setCurrentProfileIt(const RtuProfileIterator &newCurrentProfileIt);
    SerialPortList serialPorts() const;
    SerialPortIterator currentPortIt() const;
    void setCurrentPortIt(const SerialPortIterator &newCurrentPortIt);
    void reloadRtuProfiles();
    void stopDiscover();
    bool isDiscoverRunning() const { return discoverRunning; }
    void updateRtuSettings(const plc::CommandContext &ctx);

signals:
    void scanCompleted(const plc::CommandContext &ctx, const QMap<qsizetype, lbprocess::scaninfo> &scanData);
    void configReceived(const plc::CommandContext &ctx, const QString &yamlContent);
    void errorOccurred(const QString &message);
    void eventOccurred(const QString &message);
    void warningOccurred(const QString &title, const QString &message);
    void discoverStarting();
    void discoverCompleted(const QMap<QString, discover::lbinfo>& DiscoverMap);
    void discoverStopped();
    void firmwareStarted(const plc::CommandContext &ctx, const QString &message);
    void firmwareProgressChanged(int prc);
    void firmwareFinished();
    void logStarted();
    void logFinished();
    void confCompleted(const plc::CommandContext &ctx);
    void showMessage(const QString &title, const QString &message);
    void restartAllCompleted(const plc::CommandContext &ctx);
    void activeWatchChanged(const QStringList &keys);

    void programOperationStarted(plcManager::ProgramOperation operation);
    void programOutputLine(const QString &line);
    void programOperationFinished(plcManager::ProgramOperation operation, int code);

    void toolchainOperationStarted(plcManager::ToolchainOperation operation);
    void toolchainStageChanged(lbtoolchain::Stage stage);
    void toolchainProgressChanged(qint64 received, qint64 total);
    void toolchainStatusChanged();
    void toolchainOperationFinished(plcManager::ToolchainOperation operation,
                                    bool ok, bool cancelled, const QString &error);

    void connectionModeChanged(plcManager::ConnectionMode mode);
    // void rtuProfilesUpdated(const RtuProfileList &profiles);
    // void serialPortsUpdated(const SerialPortList &ports);
    void rtuDeviceDiscovered(const discover::lbinfo& info);
    void currentPortChanged();
    void currentProfileChanged();
    void rtuBusyChanged(bool busy);



private:
    plcManager();
    ~plcManager() = default;
    plcManager(const plcManager&) = delete;
    plcManager& operator=(const plcManager&) = delete;
    static constexpr int port = 502;
    bool discoverRunning = false;
    QPointer<discover> activeDiscover;
    QPointer<lbupload> activeProgramOperation;
    ProgramOperation m_programOperation = ProgramOperation::Build;
    bool startProgramOperation(lbupload::Mode mode, const plc::CommandContext *ctx,
                               const lbupload::request &req);
    static ProgramOperation programOperationFromMode(lbupload::Mode mode);
    static QString programOperationTitle(ProgramOperation operation);

    QPointer<lbtoolchain> m_toolchain;
    ToolchainOperation m_toolchainOperation = ToolchainOperation::None;
    lbtoolchain::Stage m_toolchainStage = lbtoolchain::Stage::Idle;
    qint64 m_toolchainReceived = 0;
    qint64 m_toolchainTotal = 0;
    bool m_toolchainCancelRequested = false;
    lbtoolchain::status m_toolchainStatus;
    QString m_toolchainLastError;
    lbtoolchain *ensureToolchain();
    void finishToolchainOperation(ToolchainOperation operation, bool ok,
                                  bool cancelled, const QString &error);
    QPointer<LBclient> activeOtaClient;
    QPointer<lbprocess> prcActiveOtaClient;
    QPointer<LBclient> activeLogClient;
    void prcOtaSender(const plc::CommandContext &ctx, const QStringList &result, const QString &message, const QModbusDevice::Error error);

    QMap<QString, WatchSession*> activeWatchSessions;
    QMap<QString, discover::lbinfo> last_ldmap;
    bool SearchDiscoverRuning = false;
    QString getFastIfce(const discover::lbinfo &val);
    QString getIf(const QString &ipv6);

    ConnectionMode m_mode = ConnectionMode::TCPMode;
    bool configureClientTransport(LBclient *lbc, const plc::CommandContext &ctx);
    SerialPortList m_serialPorts;
    SerialPortIterator m_currentPortIt = m_serialPorts.cend();

    RtuProfileList m_rtuProfiles;
    RtuProfileIterator m_currentProfileIt = m_rtuProfiles.cend();
    discover::ModbusRtuSettings getRtu(const QString &ipv6);
    bool ensureSerialPortAvailable(const QString &fallbackPortName = QString());


};

#endif // PLCMANAGER_H
