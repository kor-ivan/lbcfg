#include "connectionstatuslabel.h"
#include "discoverdockwidget.h"
#include <QHelpEvent>
#include <QToolTip>
#include <QMouseEvent>

ConnectionStatusLabel::ConnectionStatusLabel(QWidget *parent)
    : StatusBadgeLabel(parent),
    m_plc(plcManager::instanse())
{
    connect(m_plc, &plcManager::connectionModeChanged, this, [this](plcManager::ConnectionMode) {
        m_activeRtuOps = 0;
        refreshDisplay();
    });
    connect(m_plc, &plcManager::currentPortChanged, this, &ConnectionStatusLabel::refreshDisplay);
    connect(m_plc, &plcManager::currentProfileChanged, this, &ConnectionStatusLabel::refreshDisplay);
    connect(m_plc, &plcManager::rtuBusyChanged, this, &ConnectionStatusLabel::onRtuBusyChanged);
    setCursor(Qt::PointingHandCursor);
    refreshDisplay();
}

bool ConnectionStatusLabel::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip) {
        const QString tip = (m_plc->connectionMode() == plcManager::ConnectionMode::TCPMode)
        ? buildTcpToolTip()
        : buildRtuToolTip();
        setToolTip(tip);
        auto *helpEvent = static_cast<QHelpEvent*>(event);
        QToolTip::showText(helpEvent->globalPos(), tip, this);
        return true;
    }
    return StatusBadgeLabel::event(event);
}

void ConnectionStatusLabel::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (m_activeRtuOps > 0) {
            return;
        }

        const auto nextMode = (m_plc->connectionMode() == plcManager::ConnectionMode::TCPMode)
                                  ? plcManager::ConnectionMode::RTUMode
                                  : plcManager::ConnectionMode::TCPMode;
        m_plc->setConnectionMode(nextMode);
        return;
    }

    StatusBadgeLabel::mousePressEvent(event);
}

void ConnectionStatusLabel::refreshDisplay()
{
    if (m_plc->connectionMode() == plcManager::ConnectionMode::TCPMode) {
        setBadge(BadgeColor::Green, QStringLiteral("TCP Mode"), buildTcpToolTip());
        return;
    }

    if (m_activeRtuOps > 0) {
        setBadge(BadgeColor::Red, QStringLiteral("RTU Mode: processing"), buildRtuToolTip());
        return;
    }

    const auto &ports = m_plc->serialPorts();
    const auto portIt = m_plc->currentPortIt();
    const QString portStr = (portIt != ports.cend()) ? portIt->portName() : tr("No port");

    const auto &profiles = m_plc->rtuProfiles();
    const auto profIt = m_plc->currentProfileIt();
    const QString profStr = (profIt != profiles.cend())
                                ? DiscoverDockWidget::formatRtuProfile(*profIt)
                                : QStringLiteral("?/?/?/?");

    setBadge(BadgeColor::Yellow,
             QStringLiteral("RTU Mode: %1/%2").arg(portStr, profStr),
             buildRtuToolTip());
}

void ConnectionStatusLabel::onRtuBusyChanged(bool busy)
{
    if (busy) {
        ++m_activeRtuOps;
    } else if (m_activeRtuOps > 0) {
        --m_activeRtuOps;
    }
    refreshDisplay();
}

QString ConnectionStatusLabel::buildTcpToolTip() const
{
    const QList<QNetworkInterface> ifaces = discover::getlbIfDiscover();
    if (ifaces.isEmpty()) {
        return tr("Доступные сетевые интерфейсы не найдены");
    }

    QStringList lines;
    lines << tr("Доступные сетевые интерфейсы:");
    for (const QNetworkInterface &iface : ifaces) {
        lines << QStringLiteral("• %1 (%2)").arg(iface.humanReadableName()).arg(iface.index());

        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            const QHostAddress ip = entry.ip();
            if (!ip.isNull()) {
                lines << QStringLiteral("  %1").arg(ip.toString());
            }
        }
    }

    return lines.join('\n');
}

QString ConnectionStatusLabel::buildRtuToolTip() const
{
    const auto ports = discover::getlbSerialDiscover();
    if (ports.isEmpty()) {
        return tr("Доступные COM-порты не найдены");
    }

    QStringList lines;
    lines << tr("Доступные COM-порты:");
    for (const QSerialPortInfo &info : ports) {
        const QString desc = info.description().isEmpty()
        ? info.portName()
        : QStringLiteral("%1 (%2)").arg(info.portName(), info.description());
        lines << QStringLiteral("• %1").arg(desc);
    }
    return lines.join('\n');
}
