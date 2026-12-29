#ifndef PROGTEXTVIEW_H
#define PROGTEXTVIEW_H

#include "documentdockwidget.h"

class ExtractContextMenu;
class QAction;
class QPlainTextEdit;
class QPoint;

class ProgTextView : public DocumentDockWidget
{
    Q_OBJECT
public:
    explicit ProgTextView(const QString& name, QWidget *parent = nullptr);

    bool openFile(const QString &filePath);
    bool saveFile() override;
    bool saveFileAs() override;
    bool isModified() const override;
    QString displayName() const override;
    QList<QAction*> textActions() const override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void showCustomContextMenu(const QPoint &pos);
    bool writeFile(const QString &filePath);
    void updateTitle();
    QPlainTextEdit *editor = nullptr;
    QString currentFilePath;
    QString documentName;
    bool modified = false;
    ExtractContextMenu *contextActions = nullptr;
};

#endif // PROGTEXTVIEW_H
