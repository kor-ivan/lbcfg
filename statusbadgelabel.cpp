#include "statusbadgelabel.h"

StatusBadgeLabel::StatusBadgeLabel(QWidget *parent)
    : QLabel(parent)
{
    setAlignment(Qt::AlignCenter);
    setFixedHeight(20);
    setBadge(BadgeColor::Neutral, QString());
}

void StatusBadgeLabel::setStatus(bool active, const QString &text, const QString &tooltip)
{
    setBadge(active ? BadgeColor::Green : BadgeColor::Neutral, text, tooltip);
}

void StatusBadgeLabel::setBadge(BadgeColor color, const QString &text, const QString &tooltip)
{
    setText(text);
    setToolTip(tooltip);

    switch (color) {
    case BadgeColor::Green:
        setStyleSheet(QStringLiteral(
            "QLabel {"
            "  background-color: #D4EDDA;"
            "  color: #155724;"
            "  border: 1px solid #C3E6CB;"
            "  padding: 0px 6px;"
            "  border-radius: 3px;"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "}"
            ));
        break;
    case BadgeColor::Yellow:
        setStyleSheet(QStringLiteral(
            "QLabel {"
            "  background-color: #FFF3CD;"
            "  color: #856404;"
            "  border: 1px solid #FFEEBA;"
            "  padding: 0px 6px;"
            "  border-radius: 3px;"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "}"
            ));
        break;
    case BadgeColor::Red:
        setStyleSheet(QStringLiteral(
            "QLabel {"
            "  background-color: #FFCDD2;"
            "  color: #721C24;"
            "  border: 1px solid #F5C6CB;"
            "  padding: 0px 6px;"
            "  border-radius: 3px;"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "}"
            ));
        break;
    case BadgeColor::Neutral:
    default:
        setStyleSheet(QStringLiteral(
            "QLabel {"
            "  padding: 2px 8px;"
            "  border-radius: 3px;"
            "  color: #6c757d;"
            "  background-color: transparent;"
            "  border: none;"
            "}"
            ));
        break;
    }
}

