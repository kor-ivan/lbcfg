#ifndef PROGTEXTVIEW_H
#define PROGTEXTVIEW_H

#include "documentdockwidget.h"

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

private:
    void showCustomContextMenu(const QPoint &pos);
    void createTextActions();
    void updateTextActionsState() const;
    void updateTitle();
    QPlainTextEdit *editor = nullptr;
    QString currentFilePath;
    QString documentName;
    bool modified = false;
    QAction *undoAction = nullptr;
    QAction *redoAction = nullptr;
    QAction *cutAction = nullptr;
    QAction *copyAction = nullptr;
    QAction *pasteAction = nullptr;
    QAction *deleteAction = nullptr;
    QAction *selectAllAction = nullptr;
    QList<QAction*> persistentTextActions;
};

#endif // PROGTEXTVIEW_H
