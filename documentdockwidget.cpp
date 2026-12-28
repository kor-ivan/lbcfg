#include "documentdockwidget.h"

DocumentDockWidget::DocumentDockWidget(QWidget *parent)
    : QDockWidget(parent)
{
}

DocumentDockWidget::DocumentDockWidget(const QString &title, QWidget *parent)
    : QDockWidget(title, parent)
{
}

DocumentDockWidget::~DocumentDockWidget() = default;
