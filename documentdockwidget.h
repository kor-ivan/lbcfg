#ifndef DOCUMENTDOCKWIDGET_H
#define DOCUMENTDOCKWIDGET_H

#include <QDockWidget>
#include <QList>
#include <QString>

class QAction;
class QCloseEvent;

class DocumentDockWidget : public QDockWidget
{
    Q_OBJECT
public:
    explicit DocumentDockWidget(QWidget *parent = nullptr);
    explicit DocumentDockWidget(const QString &title, QWidget *parent = nullptr);
    ~DocumentDockWidget() override;

    virtual bool saveFile();
    virtual bool saveFileAs();
    virtual bool isModified() const;
    virtual QString displayName() const;
    QString getCurrentFilePath() const;
    virtual QList<QAction*> textActions() const = 0;

protected:
    void closeEvent(QCloseEvent *event) override;

    void setModified(bool modified);
    QString documentName() const;
    void setDocumentName(const QString &name);
    void setCurrentFilePath(const QString &filePath);

    virtual bool prepareForSave();
    virtual QString saveDialogTitle() const = 0;
    virtual QString saveDialogFilter() const = 0;
    virtual QString saveDialogStartPath() const;
    virtual QString documentText() const = 0;
    virtual void onDocumentSaved(const QString &filePath, const QString &text) = 0;
    virtual void onCurrentFilePathChanged(const QString &filePath);
    virtual QString closeDialogTitle() const;
    virtual QString closeDialogText() const;

private:
    bool saveFileAsImpl();
    bool writeFile(const QString &filePath);

    QString currentFilePathValue;
    QString documentNameValue;
    bool modified = false;
};

#endif // DOCUMENTDOCKWIDGET_H
