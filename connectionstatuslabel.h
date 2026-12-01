#ifndef CONNECTIONSTATUSLABEL_H
#define CONNECTIONSTATUSLABEL_H

#include "statusbadgelabel.h"
#include "plcmanager.h"

class ConnectionStatusLabel : public StatusBadgeLabel
{
    Q_OBJECT
public:
    explicit ConnectionStatusLabel(QWidget *parent = nullptr);

protected:
    bool event(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void refreshDisplay();
    void onRtuBusyChanged(bool busy);

private:
    QString buildTcpToolTip() const;
    QString buildRtuToolTip() const;

    plcManager *m_plc = nullptr;
    int m_activeRtuOps = 0;
};

#endif // CONNECTIONSTATUSLABEL_H
