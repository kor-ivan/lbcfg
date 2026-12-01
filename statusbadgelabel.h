#ifndef STATUSBADGELABEL_H
#define STATUSBADGELABEL_H

#include <QLabel>
#include <QObject>

class StatusBadgeLabel : public QLabel
{
    Q_OBJECT
public:
    explicit StatusBadgeLabel(QWidget *parent = nullptr);
    enum class BadgeColor {
        Neutral,
        Green,
        Yellow,
        Red
    };
    void setStatus(bool active, const QString &text, const QString &tooltip = QString());
    void setBadge(BadgeColor color, const QString &text, const QString &tooltip = QString());
};

#endif // STATUSBADGELABEL_H
