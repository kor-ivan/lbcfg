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
    QList<QAction*> textActions() const override;

protected:
    QString saveDialogTitle() const override;
    QString saveDialogFilter() const override;
    QString documentText() const override;
    void onDocumentSaved(const QString &filePath, const QString &text) override;
    QString closeDialogTitle() const override;
    QString closeDialogText() const override;

private:
    void showCustomContextMenu(const QPoint &pos);
    void updateTitle();
    QPlainTextEdit *editor = nullptr;
    QString originalText;
    ExtractContextMenu *contextActions = nullptr;
};

#endif // PROGTEXTVIEW_H
