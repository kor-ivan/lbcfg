#include "plcmanager.h"
#include "logmanager.h"
#include "watchsession.h"
#include "appsettings.h"
#include "discoverdockwidget.h"
#include <QEventLoop>


plcManager::plcManager()
{}

void plcManager::scanDevice(const plc::CommandContext &ctx)
{
    logApp() << QString(tr("Starting scan process for: %1; IF = %2; name = %3; rtu = %4")).arg(ctx.ipv6str(), ctx.ipv6.scopeId(), ctx.name, QString::number(ctx.rtu.addr));
    lbprocess *lbproc = new lbprocess(this);
    if (!configureClientTransport(lbproc->getLBclient(), ctx)){
        delete lbproc;
        return;
    }
    connect(lbproc, &lbprocess::finished, this,
            [lbproc](int code){
                logApp() << tr("disconnect, error code: ") << code;
                lbproc->deleteLater();
            }
            );
    lbproc->setNumOfVarRetries(AppSettings::getMaxConfigReadRetries());
    connect(lbproc, &lbprocess::outMessage, this,
            [ctx](const QString &lbstr, const QString &message, const QModbusDevice::Error error){
                if(error==QModbusDevice::NoError)
                    logPLC(ctx.name)<<lbstr;
                else
                    debugPLC()<<message;
            }
            );
    connect(lbproc, &lbprocess::scanCompleted, this,
            [ctx, this](const QMap<qsizetype, lbprocess::scaninfo>& scan){
                for (auto i = scan.begin(); i != scan.end(); ++i) {
                    debugPLC()<<i.key()<<i.value();
                }
                emit scanCompleted(ctx, scan);
            }
            );
    lbproc->run(lbprocess::scan, {"sys.serial"});
}

void plcManager::requestConfig(const plc::CommandContext &ctx)
{
    logApp()<<QString(tr("Starting request config process for: %1; IF = %2; name = %3")).arg(ctx.ipv6str(), ctx.ipv6.scopeId(), ctx.name);
    LBclient *lbc = new LBclient(this, {"getconf"});
    if (!configureClientTransport(lbc, ctx)){
        delete lbc;
        return;
    }
    connect(lbc, &LBclient::ExecuteCompletedJson, this,
            [lbc, this, ctx](const QString& lbhost, const QJsonObject& Qjo, const QString& message, const QModbusDevice::Error error){
                if(error==QModbusDevice::NoError){
                    QString yamlContent = lbyaml::getlbconf(Qjo,
                                                            lbyaml::retainY,
                                                            AppSettings::getMaxFlowLevel(),
                                                            static_cast<YAML::EmitterStyle::value>(AppSettings::getStyleYamlArray()));
                    logPLC(ctx.name, LogCatcher::Debug) << "# BEGIN YAML";
                    logPLC(ctx.name, LogCatcher::Debug, LogCatcher::wrapYes)<<yamlContent;
                    logPLC(ctx.name, LogCatcher::Debug) << "# END YAML";
                    logApp() << tr("Request config is completed for:") << lbhost;

                    plc::CommandContext updatedCtx = ctx;

                    if (m_mode == ConnectionMode::RTUMode && updatedCtx.name == "noname" && !Qjo.isEmpty()) {
                        auto jit = Qjo.find("hostname");
                        if (jit != Qjo.end() && jit->isString())
                            updatedCtx.name = jit->toString();
                        const QString key = updatedCtx.ipv6str();
                        if (last_ldmap.contains(key)) {
                            last_ldmap[key].name = updatedCtx.name;
                        }
                    }

                    emit configReceived(updatedCtx, yamlContent);
                }
                else{
                    logPLC(ctx.name) << message;
                    emit errorOccurred(message);
                }
                lbc->deleteLater();
            }
            );
    lbc->Execute();
}

void plcManager::startDiscover()
{
    if (discoverRunning){
        logApp() << tr("Discover allready runing");
        return;
    }
    logApp() << tr("Discover runing");
    activeDiscover = new discover(this);
    connect(activeDiscover, &discover::discoverCompleted, this,
            [this] (const QMap<QString, discover::lbinfo>& DiscoverMap, const discover::discoverError error, const QString errorStr){
                discoverRunning = false;
                if (error != discover::NoError){
                    emit errorOccurred(errorStr);
                    return;
                }
                last_ldmap = DiscoverMap;
                emit discoverCompleted(DiscoverMap);
                activeDiscover->deleteLater();
            }
            );
    discoverRunning = true;
    emit discoverStarting();
    activeDiscover -> execute();
}

bool plcManager::startFirmware(const plc::CommandContext &ctx, const QString &filePath, const QString &checkMessage, const QString &startMessage, const QString &lbkey)
{
    if (activeOtaClient) {
        emit eventOccurred(checkMessage);
        return false;
    }

    emit firmwareStarted(ctx, startMessage);
    activeOtaClient = new LBclient(this, {lbkey});
    activeOtaClient -> setMaxOtaTimeOutCount(AppSettings::getMaxFirmwareRetries());
    if (!configureClientTransport(activeOtaClient, ctx)) {
        delete activeOtaClient;
        return false;
    }
    // activeOtaClient->setTCPaddr(ctx.ipv6str(), port, ctx.ipv6.scopeId());
    activeOtaClient->setOtaFilename(filePath);
    if (ctx.slot != -1)
        activeOtaClient->setSlot(ctx.slot);

    connect(activeOtaClient, &LBclient::ExecuteCompleted, this, [this, ctx]
            (const QString& lbhost, const QStringList& result, const QString& message, const QModbusDevice::Error error){
        prcOtaSender(ctx, result, message, error);
    });
    connect(activeOtaClient, &LBclient::lbDisconnect, this,
            [this, ctx](const QString& lbhost, const QString& message, const QModbusDevice::Error error) {
                if (!message.isEmpty()){
                    emit eventOccurred(message);
                    logPLC(ctx.name) << message << error;
                }
                emit firmwareFinished();
                if (activeOtaClient)
                    activeOtaClient->deleteLater();
            });

    activeOtaClient->Execute();
    return true;
}

void plcManager::stopFirmware()
{
    if (!activeOtaClient)
        return;

    QObject::disconnect(activeOtaClient, nullptr, this, nullptr);
    activeOtaClient->lbDisconnectDevice();

    if (prcActiveOtaClient) {
        prcActiveOtaClient->deleteLater();
    }
    if (activeOtaClient)
        activeOtaClient->deleteLater();
    emit firmwareFinished();
}

void plcManager::startConf(const plc::CommandContext &ctx, const QString &yamlFilePath)
{
    logApp() << tr("Starting conf process for:") << ctx.name;

    LBclient *lbc = new LBclient(this, {"conf"});
    if (!configureClientTransport(lbc, ctx)) {
        delete lbc;
        return;
    }

    QString ifce;
    if (m_mode == ConnectionMode::TCPMode) {
        ifce = getIf(ctx.ipv6str());
    }

    auto m_ctx = QSharedPointer<plc::CommandContext>::create(ctx);
    m_ctx->ipv6.setScopeId(ifce);
    if (m_mode == ConnectionMode::RTUMode && m_currentPortIt != m_serialPorts.cend()) {
        m_ctx->rtu.portName = m_currentPortIt->portName();
    }

    connect(lbc, &LBclient::newRtuSettings, this, [m_ctx]
            (const int addr, const int baudRate, const int dataBits, const int parity, const int stopBits){
                m_ctx->rtu.addr = addr;
                m_ctx->rtu.baudRate = baudRate;
                m_ctx->rtu.dataBits = dataBits;
                m_ctx->rtu.parity = parity;
                m_ctx->rtu.stopBits = stopBits;
            });

    lbc->setlbHost(ctx.name, yamlFilePath, ifce);

    connect(lbc, &LBclient::ExecuteCompletedStr, this, [this, m_ctx]
            (const QString& lbstr, const QString& message, const QModbusDevice::Error error){
                if (lbstr!="OK")
                    emit errorOccurred(lbstr);
                else
                    emit eventOccurred(lbstr);
                logPLC(m_ctx->name) << lbstr;
            });
    connect(lbc, &LBclient::lbDisconnect, this, [lbc, m_ctx, this]
            (const QString& lbhost, const QString& message, const QModbusDevice::Error error){
                logApp() << message << tr("disconnect") << lbhost;
                emit confCompleted(*m_ctx);
                lbc->deleteLater();
            });
    lbc->Execute();
}

void plcManager::startFirmwareAll(const plc::CommandContext &ctx, const QString &filePath, const QString &checkMessage, const QString &startMessage, const QStringList &otaSlots)
{
    if (activeOtaClient) {
        emit eventOccurred(checkMessage);
        return;
    }
    logPLC() << QString(tr("The command to flash all modules has been launched %1")).
                arg(AppSettings::getFirmwareIgnoreCPU()?tr("with the option: ignore the processor module"):"");
    prcActiveOtaClient = new lbprocess(this, static_cast<lbprocess::Strategy>(AppSettings::getFirmwareStrtegy()));

    activeOtaClient = prcActiveOtaClient->getLBclient();
    if (!configureClientTransport(activeOtaClient, ctx)) {
        delete prcActiveOtaClient;
        return;
    }
    activeOtaClient -> setMaxOtaTimeOutCount(AppSettings::getMaxFirmwareRetries());
    prcActiveOtaClient->setOtaPath(filePath);
    prcActiveOtaClient->setNumOfVarRetries(AppSettings::getMaxConfigReadRetries());
    if (!otaSlots.isEmpty())
        prcActiveOtaClient -> setPreOtaSlot(otaSlots);
    emit firmwareStarted(ctx, startMessage);
    connect(prcActiveOtaClient, &lbprocess::outMessage, this, [this, ctx]
            (const QString& lbstr, const QString& message, const QModbusDevice::Error error){
                if (!message.isEmpty()){
                    emit eventOccurred(message);
                    logPLC(ctx.name) << message << error;
                }
            });
    connect(prcActiveOtaClient, &lbprocess::outOta, this, [this, ctx]
            (const QString& lbhost, const QStringList& result, const QString& message, const QModbusDevice::Error error){
                prcOtaSender(ctx, result, message, error);
            });
    connect(prcActiveOtaClient, &lbprocess::finished, this,
            [this](int code){
                logApp() << tr("disconnect, error code: ") << code;
                emit firmwareFinished();
                prcActiveOtaClient->deleteLater();
            }
            );

    prcActiveOtaClient->run(lbprocess::autoota);
}

void plcManager::startRestartAll(const plc::CommandContext &ctx)
{
    debugApp()<<"plcManager::startRestartAll for"<<ctx.ipv6<<ctx.ipv6.scopeId();
    lbprocess *prc = new lbprocess(this);

    if (!configureClientTransport(prc->getLBclient(), ctx)){
        delete prc;
        return;
    }
    // lbc->setTCPaddr(ctx.ipv6str(), port, ctx.ipv6.scopeId());
    prc->getLBclient() -> setMaxOtaTimeOutCount(AppSettings::getMaxFirmwareRetries());

    prc->setNumOfVarRetries(AppSettings::getMaxConfigReadRetries());
    connect(prc, &lbprocess::outMessage, this, [this]
            (const QString& lbstr, const QString& message, const QModbusDevice::Error error){
                emit eventOccurred(lbstr);
            });    
    connect(prc, &lbprocess::finished, this,
            [prc, ctx, this](int code){
                logApp() << tr("disconnect, error code: ") << code;
                emit restartAllCompleted(ctx);
                prc->deleteLater();
            }
            );

    prc->run(lbprocess::restartall);
}

plcManager::ProgramOperation plcManager::programOperationFromMode(lbupload::Mode mode)
{
    switch (mode) {
    case lbupload::Mode::Build:
        return ProgramOperation::Build;
    case lbupload::Mode::BuildAll:
        return ProgramOperation::BuildAll;
    case lbupload::Mode::Upload:
        return ProgramOperation::Upload;
    case lbupload::Mode::UploadAll:
        return ProgramOperation::UploadAll;
    }
    return ProgramOperation::Build;
}

QString plcManager::programOperationTitle(ProgramOperation operation)
{
    switch (operation) {
    case ProgramOperation::Build:
        return tr("Сборка");
    case ProgramOperation::BuildAll:
        return tr("Сборка всех программ");
    case ProgramOperation::Upload:
        return tr("Загрузка");
    case ProgramOperation::UploadAll:
        return tr("Загрузка всех программ");
    }
    return tr("Операция");
}

bool plcManager::startBuild(const lbupload::request &req)
{
    return startProgramOperation(lbupload::Mode::Build, nullptr, req);
}

bool plcManager::startBuildAll(const lbupload::request &req)
{
    return startProgramOperation(lbupload::Mode::BuildAll, nullptr, req);
}

bool plcManager::startUpload(const plc::CommandContext &ctx, const lbupload::request &req)
{
    return startProgramOperation(lbupload::Mode::Upload, &ctx, req);
}

bool plcManager::startUploadAll(const plc::CommandContext &ctx, const lbupload::request &req)
{
    return startProgramOperation(lbupload::Mode::UploadAll, &ctx, req);
}

bool plcManager::isProgramOperationRunning() const
{
    return !activeProgramOperation.isNull();
}

plcManager::ProgramOperation plcManager::currentProgramOperation() const
{
    return m_programOperation;
}

lbtoolchain *plcManager::ensureToolchain()
{
    if (m_toolchain)
        return m_toolchain;

    m_toolchain = new lbtoolchain(this);

    connect(m_toolchain, &lbtoolchain::stageChanged, this,
            [this](lbtoolchain::Stage stage) {
                m_toolchainStage = stage;
                emit toolchainStageChanged(stage);
            });
    connect(m_toolchain, &lbtoolchain::progress, this,
            [this](qint64 received, qint64 total) {
                m_toolchainReceived = received;
                m_toolchainTotal = total;
                emit toolchainProgressChanged(received, total);
            });
    connect(m_toolchain, &lbtoolchain::isInstallFinished, this,
            [this](bool ok, const QString &error) {
                if (m_toolchainOperation != ToolchainOperation::Install)
                    return;
                const bool cancelled = m_toolchainCancelRequested;
                m_toolchainLastError = (ok || cancelled) ? QString() : error;
                m_toolchainStatus = lbtoolchain::status{};
                if (ok) {
                    m_toolchainStatus.installed = lbtoolchain::isInstalled();
                    m_toolchainStatus.version = lbtoolchain::version();
                    m_toolchainStatus.binDir = lbtoolchain::binDir();
                }
                finishToolchainOperation(ToolchainOperation::Install, ok, cancelled, error);
            });
    connect(m_toolchain, &lbtoolchain::isVerifyFinished, this,
            [this](const lbtoolchain::status &st) {
                if (m_toolchainOperation != ToolchainOperation::Verify)
                    return;
                const bool cancelled = m_toolchainCancelRequested;
                m_toolchainStatus = st;
                const bool ok = st.installed && !cancelled;
                m_toolchainLastError = ok ? QString() : st.error;
                finishToolchainOperation(ToolchainOperation::Verify,
                                         ok, cancelled, st.error);
            });
    connect(m_toolchain, &lbtoolchain::isRemoveFinished, this,
            [this](bool ok, const QString &path, const QString &error) {
                if (m_toolchainOperation != ToolchainOperation::Remove)
                    return;
                m_toolchainStatus = lbtoolchain::status{};
                m_toolchainLastError = ok ? QString() : error;
                Q_UNUSED(path);
                finishToolchainOperation(ToolchainOperation::Remove, ok, false, error);
            });

    return m_toolchain;
}

void plcManager::finishToolchainOperation(ToolchainOperation operation, bool ok,
                                          bool cancelled, const QString &error)
{
    m_toolchainOperation = ToolchainOperation::None;
    m_toolchainCancelRequested = false;
    m_toolchainReceived = 0;
    m_toolchainTotal = 0;

    if (operation == ToolchainOperation::Verify) {
        emit toolchainStatusChanged();
        emit toolchainOperationFinished(operation, ok, cancelled, error);
        return;
    }

    const bool install = operation == ToolchainOperation::Install;
    const QString title = install ? tr("Установка тулчейна") : tr("Удаление тулчейна");

    if (cancelled) {
        logApp() << tr("%1 отменена").arg(title);
        emit toolchainStatusChanged();
        emit toolchainOperationFinished(operation, false, true, error);
        emit eventOccurred(tr("%1 отменена").arg(title));
        return;
    }

    if (ok) {
        logApp() << tr("%1 завершена").arg(title);
        emit toolchainStatusChanged();
        emit toolchainOperationFinished(operation, true, false, QString());
        emit eventOccurred(tr("%1 завершена").arg(title));
        return;
    }

    logApp() << tr("%1: ошибка: %2").arg(title, error);
    emit toolchainStatusChanged();
    emit toolchainOperationFinished(operation, false, false, error);
    emit errorOccurred(tr("%1: %2").arg(title, error));
}

bool plcManager::verifyToolchain()
{
    if (m_toolchainOperation != ToolchainOperation::None) {
        emit eventOccurred(tr("Операция с тулчейном уже выполняется"));
        return false;
    }

    lbtoolchain *tc = ensureToolchain();
    m_toolchainOperation = ToolchainOperation::Verify;
    m_toolchainStage = lbtoolchain::Stage::Checking;
    m_toolchainCancelRequested = false;
    m_toolchainLastError.clear();
    emit toolchainOperationStarted(m_toolchainOperation);
    tc->verify();
    return true;
}

bool plcManager::installToolchain(const lbtoolchain::request &req)
{
    if (m_toolchainOperation != ToolchainOperation::None) {
        emit eventOccurred(tr("Операция с тулчейном уже выполняется"));
        return false;
    }
    if (isProgramOperationRunning()) {
        emit eventOccurred(tr("Нельзя установить тулчейн во время сборки или загрузки"));
        return false;
    }

    lbtoolchain *tc = ensureToolchain();
    m_toolchainOperation = ToolchainOperation::Install;
    m_toolchainStage = lbtoolchain::Stage::Checking;
    m_toolchainCancelRequested = false;
    m_toolchainReceived = 0;
    m_toolchainTotal = 0;
    m_toolchainLastError.clear();
    logApp() << tr("Запуск установки тулчейна");
    emit toolchainOperationStarted(m_toolchainOperation);
    tc->install(req);
    return true;
}

bool plcManager::removeToolchain()
{
    if (m_toolchainOperation != ToolchainOperation::None) {
        emit eventOccurred(tr("Операция с тулчейном уже выполняется"));
        return false;
    }
    if (isProgramOperationRunning()) {
        emit eventOccurred(tr("Нельзя удалить тулчейн во время сборки или загрузки"));
        return false;
    }

    lbtoolchain *tc = ensureToolchain();
    m_toolchainOperation = ToolchainOperation::Remove;
    m_toolchainStage = lbtoolchain::Stage::Idle;
    m_toolchainCancelRequested = false;
    m_toolchainReceived = 0;
    m_toolchainTotal = 0;
    m_toolchainLastError.clear();
    logApp() << tr("Запуск удаления тулчейна");
    emit toolchainOperationStarted(m_toolchainOperation);
    tc->remove();
    return true;
}

bool plcManager::cancelToolchain()
{
    if (m_toolchainOperation != ToolchainOperation::Install || !m_toolchain)
        return false;
    m_toolchainCancelRequested = true;
    logApp() << tr("Отмена установки тулчейна");
    m_toolchain->cancel();
    return true;
}

bool plcManager::isToolchainOperationRunning() const
{
    return m_toolchainOperation != ToolchainOperation::None;
}

bool plcManager::isToolchainCancellable() const
{
    return m_toolchainOperation == ToolchainOperation::Install;
}

plcManager::ToolchainOperation plcManager::currentToolchainOperation() const
{
    return m_toolchainOperation;
}

lbtoolchain::Stage plcManager::toolchainStage() const
{
    return m_toolchainStage;
}

qint64 plcManager::toolchainProgressReceived() const
{
    return m_toolchainReceived;
}

qint64 plcManager::toolchainProgressTotal() const
{
    return m_toolchainTotal;
}

lbtoolchain::status plcManager::toolchainStatus() const
{
    return m_toolchainStatus;
}

QString plcManager::toolchainLastError() const
{
    return m_toolchainLastError;
}

bool plcManager::startProgramOperation(lbupload::Mode mode, const plc::CommandContext *ctx,
                                       const lbupload::request &req)
{
    if (activeProgramOperation) {
        emit eventOccurred(tr("Операция сборки/загрузки уже выполняется"));
        return false;
    }
    if (m_toolchainOperation == ToolchainOperation::Install
        || m_toolchainOperation == ToolchainOperation::Remove) {
        const QString message = tr("Дождитесь завершения операции с тулчейном");
        logApp() << message;
        emit eventOccurred(message);
        return false;
    }

    auto *operation = new lbupload(this);
    const bool needsClient = (mode == lbupload::Mode::Upload || mode == lbupload::Mode::UploadAll);
    const bool usesRtu = needsClient && m_mode == ConnectionMode::RTUMode;
    if (needsClient && ctx) {
        if (!configureClientTransport(operation->getLBclient(), *ctx)) {
            delete operation;
            return false;
        }
        if (ctx->isSlot())
            operation->getLBclient()->setSlot(ctx->slot);
    }

    const ProgramOperation kind = programOperationFromMode(mode);
    connect(operation, &lbupload::outputLine, this, [this](const QString &line) {
        logApp() << line;
        emit programOutputLine(line);
    });
    connect(operation, &lbupload::finished, this,
            [this, operation, kind, usesRtu](int code) {
                if (activeProgramOperation == operation)
                    activeProgramOperation.clear();

                if (usesRtu)
                    emit rtuBusyChanged(false);

                const QString title = programOperationTitle(kind);
                const QString message = code == 0
                    ? tr("%1 завершена").arg(title)
                    : tr("%1 завершена с ошибкой (код %2)").arg(title).arg(code);
                logApp() << message;
                emit programOperationFinished(kind, code);
                if (code == 0)
                    emit eventOccurred(message);
                else
                    emit errorOccurred(message);
                operation->deleteLater();
            });

    activeProgramOperation = operation;
    m_programOperation = kind;
    logApp() << tr("Запуск операции:") << programOperationTitle(kind);
    emit programOperationStarted(kind);
    operation->run(mode, req);
    return true;
}

void plcManager::startLog(const plc::CommandContext &ctx, const QString &flag, const QString &fileName)
{
    if (activeLogClient){
        logApp() << tr("Log is already running, stop the current log one first");
        return;
    }
    logApp()<<QString(tr("StartLog for %1 if %3 slot %2"))
                      .arg(ctx.ipv6str()).arg(ctx.slot).arg(ctx.ipv6.scopeId())
               << activeLogClient.get();

    activeLogClient = new LBclient (this, {"log", flag});
    if (ctx.slot!=-1)
        activeLogClient->setSlot(ctx.slot);
    if (!configureClientTransport(activeLogClient, ctx)) {
        delete activeLogClient;
        return;
    }
    // activeLogClient->setTCPaddr(ctx.ipv6str(), port, ctx.ipv6.scopeId());

    QPointer<QFile> logFile;

    if (!fileName.isEmpty()) {
        logFile = new QFile(fileName, activeLogClient);
        if (!logFile->open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Append)) {
            debugApp() << tr("Failed to open log file for writing:") << fileName;
            if (activeLogClient)
                activeLogClient->deleteLater();
            return;
        } else {
            QTextStream stream(logFile);
            stream << QString("--- Log started at %1 ---\n")
                          .arg(QDateTime::currentDateTime().toString(Qt::ISODate));
            logApp() << tr("Log started:") << fileName;
        }
    }

    connect(activeLogClient, &LBclient::ExecuteCompletedStr, this,
            [this, ctx, fileName, logFile, lineCount = 0]
            (const QString& lbstr, const QString& message, const QModbusDevice::Error error) mutable {
                if (error==QModbusDevice::NoError){
                    if (fileName.isEmpty())
                        rawPLC(ctx)<<lbstr;
                    else{
                        QTextStream stream(logFile);
                        stream << '\n' << lbstr;
                        lineCount++;
                        if (lineCount % 100 == 0)
                            logApp() << QString(tr("[%1] Write line to file: %2")).arg(ctx.ipv6str()).arg(lineCount);
                    }
                }
                else
                    emit errorOccurred(lbstr);
            });
    connect(activeLogClient, &LBclient::lbDisconnect, this, [this, logFile, fileName]
            (const QString& lbhost, const QString& message, const QModbusDevice::Error){
                if (!message.isEmpty())
                    debugPLC()<<message;
                if (logFile && logFile->isOpen()){
                    QTextStream stream(logFile);
                    stream << QString("\n--- Log finished at %1 ---")
                                  .arg(QDateTime::currentDateTime().toString(Qt::ISODate));
                    logFile->close();
                    logApp() << tr("Log finished:") << fileName;
                }
                if (activeLogClient)
                    activeLogClient->deleteLater();
                emit logFinished();
            });
    emit logStarted();
    activeLogClient->Execute();
}

void plcManager::stopLog()
{
    if (!activeLogClient)
        return;
    if (activeLogClient)
        activeLogClient->deleteLater();
    emit logFinished();
}

void plcManager::startDiscoverRTU(const RtuProfileList &profiles, const int startAddr, const int endAddr, const int timeOut)
{
    if (discoverRunning) {
        logApp() << tr("Discover already running");
        return;
    }

    if (!ensureSerialPortAvailable()) {
        return;
    }

    const QString portName = m_currentPortIt->portName();
    RtuProfileList rtuList = profiles.isEmpty()
                                 ? (m_rtuProfiles.isEmpty() ? AppSettings::getRtuProfiles() : m_rtuProfiles)
                                 : profiles;
    for (auto &cfg : rtuList) {
        cfg.portName = portName;
    }
    logApp() << QString(tr("RTU Discover on %1 (addrs %2..%3, timeout %4 ms)"))
                    .arg(portName).arg(startAddr).arg(endAddr).arg(timeOut);

    activeDiscover = new discover(this);
    connect(activeDiscover, &discover::SendingRtuResponse, this,
            [this](const discover::ModbusRtuSettings &rtu) {
                logApp() << QString(tr("RTU опрос: %1, адрес %2 (%3)"))
                                       .arg(rtu.portName).arg(rtu.addr)
                        .arg(DiscoverDockWidget::formatRtuProfile(rtu));
            });
    connect(activeDiscover, &discover::discoverCompleted, this,
            [this](const QMap<QString, discover::lbinfo>& DiscoverMap,
                   const discover::discoverError error,
                   const QString errorStr) {
                discoverRunning = false;
                if (error != discover::NoError)
                    emit errorOccurred(errorStr);
                else
                    last_ldmap = DiscoverMap;
                emit discoverCompleted(DiscoverMap);
                emit rtuBusyChanged(false);
                activeDiscover->deleteLater();
            });
    connect(activeDiscover, &discover::rtuResponseReceived, this,
            [this](const discover::lbinfo &info) {
                const QString key = lbyaml::MacToIPv6(info.mac);
                last_ldmap.insert(key, info);
                emit rtuDeviceDiscovered(info);
            });

    discoverRunning = true;
    emit discoverStarting();
    last_ldmap.clear();
    if (m_mode == ConnectionMode::RTUMode)
        emit rtuBusyChanged(true);
    activeDiscover->executeRtu(rtuList, startAddr, endAddr, timeOut);
}

WatchSession *plcManager::startWatch(const plc::CommandContext &ctx, const QStringList &arg, QObject *p_watchDock)
{
    if (activeWatchSessions.contains(ctx.name)) {
        logApp() << tr("WatchSession for key") << ctx.name << tr("already exists. Returning existing session");
        return activeWatchSessions.value(ctx.name);
    }

    logApp() << tr("Creating new WatchSession for key:") << ctx.name;
    WatchSession *session = new WatchSession(ctx, arg, p_watchDock);
    activeWatchSessions.insert(ctx.name, session);
    emit activeWatchChanged(activeWatchSessions.keys());
    connect(session, &WatchSession::watchErrorOccurred, this, &plcManager::errorOccurred);
    connect(session, &QObject::destroyed, this, [this, ctx]() {
        activeWatchSessions.remove(ctx.name);
        emit activeWatchChanged(activeWatchSessions.keys());
        debugApp() << tr("WatchSession removed from manager for key:") << ctx.name;
    });
    return session;
}

QStringList plcManager::activeWatchKeys() const
{
    return activeWatchSessions.keys();
}

QString plcManager::getFastIfce(const discover::lbinfo &val)
{
    auto minIt = std::min_element(val.delay.constBegin(), val.delay.constEnd());
    auto minIndex = std::distance(val.delay.constBegin(), minIt);
    if (SearchDiscoverRuning) SearchDiscoverRuning = false;
    QString ifce = val.ifindex.at(minIndex);
    debugApp() << QString(tr("preferred interface is %1 whith %2 ms")).arg(ifce).arg(val.delay.at(minIndex));
    return ifce;
}

void plcManager::prcOtaSender(const plc::CommandContext &ctx, const QStringList &result, const QString &message, const QModbusDevice::Error error)
{
    if(error==QModbusDevice::NoError){
        int prc = (int)result.value(1, "").toFloat();
        emit firmwareProgressChanged(prc);
    }
    if (!message.isEmpty()){
        logPLC(ctx.name) << message;
        emit errorOccurred(message);
    }
}

const QMap<QString, discover::lbinfo>& plcManager::getldmap() const
{
    return last_ldmap;
}

void plcManager::setConnectionMode(ConnectionMode mode)
{
    if (m_mode == mode)
        return;

    if (mode == ConnectionMode::RTUMode) {
        refreshSerialPorts();
        reloadRtuProfiles();
    }
    if (!last_ldmap.isEmpty())
        last_ldmap.clear();
    m_mode = mode;
    emit connectionModeChanged(m_mode);
}

QString plcManager::getIf(const QString &ipv6)
{
    if (!last_ldmap.isEmpty()){
        if (last_ldmap.contains(ipv6)){
            //Ищем индекс интерфейса с минимальным временем отклика
            if (SearchDiscoverRuning) SearchDiscoverRuning = false;
            return getFastIfce(last_ldmap.value(ipv6));
        }
    }else if (!SearchDiscoverRuning){
        //Если discover ни разу не запускали или ничего не нашли
        startDiscover();
        debugApp() << tr("interface search runing...");
        SearchDiscoverRuning = true;
        QEventLoop loop;
        connect(this, &plcManager::discoverCompleted, &loop, &QEventLoop::quit);
        QTimer::singleShot(5000, &loop, &QEventLoop::quit);
        loop.exec();
        return getIf(ipv6);
    }else{
        SearchDiscoverRuning = false;
        debugApp() << tr("The interface was not found");
    }
    return QString();
}

bool plcManager::configureClientTransport(LBclient *lbc, const plc::CommandContext &ctx)
{
    if (m_mode == ConnectionMode::RTUMode) {
        discover::ModbusRtuSettings rtu = ctx.rtu;
        if ((rtu.portName.isEmpty() || rtu.addr <= 0) && last_ldmap.contains(ctx.ipv6str())) {
            rtu = last_ldmap.value(ctx.ipv6str()).rtuSettings;
        }
        if (rtu.addr <= 0) {
            logApp() << tr("RTU: не задан адрес устройства. Сначала выполните поиск устройств.");
            return false;
        }

        if (!ensureSerialPortAvailable(rtu.portName)) {
            return false;
        }

        auto it = std::find_if(m_rtuProfiles.cbegin(), m_rtuProfiles.cend(),
                               [&rtu](const discover::ModbusRtuSettings &cfg) {
                                   return cfg.baudRate == rtu.baudRate &&
                                          cfg.dataBits == rtu.dataBits &&
                                          cfg.parity   == rtu.parity &&
                                          cfg.stopBits == rtu.stopBits;
                               });

        const QString requestedProfile = DiscoverDockWidget::formatRtuProfile(rtu);

        if (it != m_rtuProfiles.cend()) {
            if (it != m_currentProfileIt) {
                setCurrentProfileIt(it);
                logApp() << tr("Активный профиль RTU изменён на %1.").arg(DiscoverDockWidget::formatRtuProfile(*it));
            }
        } else {
            logApp() << tr("Профиль RTU (%1) не найден в списке. Добавьте профиль в настройки. Операция прервана.").arg(requestedProfile);
            return false;
        }

        lbc->setSerialAddr(m_currentPortIt->portName(), rtu.addr, rtu.baudRate, rtu.dataBits, rtu.parity, rtu.stopBits);
        emit rtuBusyChanged(true);
        connect(lbc, &LBclient::lbDisconnect, this, [this]() {
            emit rtuBusyChanged(false);
        });
        return true;
    }

    lbc->setTCPaddr(ctx.ipv6str(), port,
                    (ctx.ipv6.scopeId().isEmpty())?getIf(ctx.ipv6str()):ctx.ipv6.scopeId());
    return true;
}

discover::ModbusRtuSettings plcManager::getRtu(const QString &ipv6)
{
    discover::ModbusRtuSettings rtu;
    if (!last_ldmap.isEmpty() && last_ldmap.contains(ipv6))
        rtu = last_ldmap.value(ipv6).rtuSettings;
    return rtu;
}

bool plcManager::ensureSerialPortAvailable(const QString &fallbackPortName)
{
    const QString prevPortName = (m_currentPortIt != m_serialPorts.cend())
    ? m_currentPortIt->portName()
    : fallbackPortName;
    refreshSerialPorts(prevPortName);

    if (m_currentPortIt == m_serialPorts.cend() ||
        (!prevPortName.isEmpty() && m_currentPortIt->portName() != prevPortName)) {
        const QString msg = prevPortName.isEmpty()
        ? tr("RTU: нет доступных COM-портов.")
        : tr("RTU: выбранный COM-порт (%1) недоступен.").arg(prevPortName);
        logApp() << msg;
        emit warningOccurred(tr("Ошибка подключения"), msg);
        return false;
    }

    return true;
}

void plcManager::setCurrentPortIt(const SerialPortIterator &newCurrentPortIt)
{
    if (m_currentPortIt == newCurrentPortIt)
        return;
    m_currentPortIt = newCurrentPortIt;
    emit currentPortChanged();
}

SerialPortIterator plcManager::currentPortIt() const
{
    return m_currentPortIt;
}

SerialPortList plcManager::serialPorts() const
{
    return m_serialPorts;
}

void plcManager::setCurrentProfileIt(const RtuProfileIterator &newCurrentProfileIt)
{
    if (m_currentProfileIt == newCurrentProfileIt)
        return;
    m_currentProfileIt = newCurrentProfileIt;
    emit currentProfileChanged();
}

RtuProfileIterator plcManager::currentProfileIt() const
{
    return m_currentProfileIt;
}

RtuProfileList plcManager::rtuProfiles() const
{
    return m_rtuProfiles;
}

void plcManager::reloadRtuProfiles()
{
    int prevBaud = -1, prevData = -1, prevParity = -1, prevStop = -1;
    const bool hadProfile = (m_currentProfileIt != m_rtuProfiles.cend());
    if (hadProfile) {
        prevBaud   = m_currentProfileIt->baudRate;
        prevData   = m_currentProfileIt->dataBits;
        prevParity = m_currentProfileIt->parity;
        prevStop   = m_currentProfileIt->stopBits;
    }

    m_rtuProfiles = AppSettings::getRtuProfiles();

    if (m_rtuProfiles.isEmpty()) {
        m_currentProfileIt = m_rtuProfiles.cend();
    } else if (hadProfile) {
        auto it = std::find_if(m_rtuProfiles.cbegin(), m_rtuProfiles.cend(),
                               [=](const discover::ModbusRtuSettings &cfg) {
                                   return cfg.baudRate == prevBaud &&
                                          cfg.dataBits == prevData &&
                                          cfg.parity   == prevParity &&
                                          cfg.stopBits == prevStop;
                               });
        m_currentProfileIt = (it != m_rtuProfiles.cend()) ? it : m_rtuProfiles.cbegin();
    } else {
        m_currentProfileIt = m_rtuProfiles.cbegin();
    }

    emit currentProfileChanged();
}

void plcManager::stopDiscover()
{
    if (!discoverRunning)
        return;

    discoverRunning = false;

    if (activeDiscover) {
        QObject::disconnect(activeDiscover, nullptr, this, nullptr);
        activeDiscover->deleteLater();
        activeDiscover.clear();
    }

    logApp() << tr("RTU Discover stopped by user");
    emit rtuBusyChanged(false);
    emit discoverStopped();
}

void plcManager::updateRtuSettings(const plc::CommandContext &ctx)
{
    if (!last_ldmap.isEmpty() && last_ldmap.contains(ctx.ipv6str())){
        last_ldmap[ctx.ipv6str()].rtuSettings = ctx.rtu;
    }
}

void plcManager::refreshSerialPorts(const QString &preferredPortName)
{
    QString targetName = preferredPortName;
    if (targetName.isEmpty() && m_currentPortIt != m_serialPorts.cend()) {
        targetName = m_currentPortIt->portName();
    }

    m_serialPorts = discover::getlbSerialDiscover();

    if (m_serialPorts.isEmpty()) {
        m_currentPortIt = m_serialPorts.cend();
    } else if (!targetName.isEmpty()) {
        auto it = std::find_if(m_serialPorts.cbegin(), m_serialPorts.cend(),
                               [&targetName](const QSerialPortInfo &info) {
                                   return info.portName() == targetName;
                               });
        m_currentPortIt = (it != m_serialPorts.cend()) ? it : m_serialPorts.cbegin();
    } else {
        m_currentPortIt = m_serialPorts.cbegin();
    }

    emit currentPortChanged();
}

plc::CommandContext plcManager::getctx(const QString &ipv6, const QString &name)
{
    plc::CommandContext ctx;
    ctx.ipv6 = QHostAddress(ipv6);
    if (m_mode == ConnectionMode::TCPMode)
        ctx.ipv6.setScopeId(getIf(ctx.ipv6str()));
    if (!name.isEmpty()) ctx.name = name;
    return ctx;
}

plc::CommandContext plcManager::getctx(const QHostAddress &host, const QString &name)
{
    plc::CommandContext ctx;
    ctx.ipv6 = host;
    if (!name.isEmpty()) ctx.name = name;
    return ctx;
}
