#ifndef DOCUMENTDOCKWIDGET_H
#define DOCUMENTDOCKWIDGET_H

#include <QDockWidget>
#include <QList>

class QAction;

class DocumentDockWidget : public QDockWidget
{
    Q_OBJECT
public:
    explicit DocumentDockWidget(QWidget *parent = nullptr);
    explicit DocumentDockWidget(const QString &title, QWidget *parent = nullptr);
    ~DocumentDockWidget() override;

    virtual bool saveFile() = 0;
    virtual bool saveFileAs() = 0;
    virtual bool isModified() const = 0;
    virtual QString displayName() const = 0;
    virtual QList<QAction*> textActions() const = 0;
};

#endif // DOCUMENTDOCKWIDGET_H
